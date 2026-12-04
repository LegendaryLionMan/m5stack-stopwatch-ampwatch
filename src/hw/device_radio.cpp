#include "hw/device_radio.h"

#include <AudioFileSource.h>
#include <AudioFileSourceBuffer.h>
#include <AudioGeneratorAAC.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutput.h>
#include <HTTPClient.h>
#include <M5Unified.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <memory>
#include <new>

#include "hw/device_feedback.h"
#include "perf_bench.h"
#include "watch/watch_state.h"
#if STOPWATCH_BENCH
#include <esp_timer.h>
#endif

namespace watch {
namespace hw {
namespace {

constexpr size_t kStreamBufBytes = 256U * 1024U;
constexpr size_t kFallbackStreamBufBytes = 24U * 1024U;
constexpr size_t kBufferStartBytes = 48U * 1024U;
constexpr size_t kBufferLowBytes = 12U * 1024U;
constexpr uint32_t kBufferWaitMs = 4000;
constexpr uint32_t kWifiWaitMs = 15000;
constexpr uint32_t kStreamStallMs = 8000;
constexpr uint32_t kRadioTaskStackBytes = 10240;

constexpr size_t buffer_start_threshold(size_t capacity) {
  return std::min(kBufferStartBytes, capacity * 3U / 4U);
}

constexpr size_t buffer_low_threshold(size_t capacity) {
  return std::min(kBufferLowBytes, capacity / 4U);
}

static_assert(buffer_start_threshold(kStreamBufBytes) == kBufferStartBytes);
static_assert(buffer_low_threshold(kStreamBufBytes) == kBufferLowBytes);
static_assert(buffer_start_threshold(kFallbackStreamBufBytes) == 18U * 1024U);
static_assert(buffer_low_threshold(kFallbackStreamBufBytes) == 6U * 1024U);

class AudioOutputM5Speaker : public AudioOutput {
 public:
  AudioOutputM5Speaker(m5::Speaker_Class* m5sound, uint8_t virtual_ch)
      : m5sound_(m5sound), virtual_ch_(virtual_ch) {}

  void setup() {
    m5sound_->setBufferReleaseCallback(this, bufferReleased);
  }

  typedef void (*MonitorFn)(void* arg, const int16_t* stereo, size_t frames);
  void setMonitor(MonitorFn fn, void* arg) {
    monitor_ = fn;
    monitor_arg_ = arg;
  }

  bool begin() override {
    frames_ = 0;
    buf_pos_ = 0;
    eq_lp_l_ = 0;
    eq_lp_r_ = 0;
#if STOPWATCH_BENCH
    last_flush_us_ = 0;
#endif
    return true;
  }

  void setEqMode(uint8_t mode) {
    eq_mode_.store(mode < 4U ? mode : 0U, std::memory_order_relaxed);
  }

  bool ConsumeSample(int16_t sample[2]) override {
    if (buf_pos_ < kBufSamples) {
      int32_t l = sample[0];
      int32_t r = sample[1];
      const uint8_t eq = eq_mode_.load(std::memory_order_relaxed);
      if (eq != 1U) {  // 1 == Flat bypass.
        eq_lp_l_ += (l - eq_lp_l_) >> 4;
        eq_lp_r_ += (r - eq_lp_r_) >> 4;
        if (eq == 0U) {  // BassBoost (~+3 dB sub/low boost).
          l += (eq_lp_l_ * 3) >> 3;
          r += (eq_lp_r_ * 3) >> 3;
        } else if (eq == 2U) {  // Vocal (gentle bass trim + mid presence).
          l -= eq_lp_l_ >> 2;
          r -= eq_lp_r_ >> 2;
        } else {  // Loudness contour (bass + bright crispness).
          const int32_t hi_l = l - eq_lp_l_;
          const int32_t hi_r = r - eq_lp_r_;
          l += (eq_lp_l_ >> 2) + (hi_l >> 3);
          r += (eq_lp_r_ >> 2) + (hi_r >> 3);
        }
        if (l > 32767) l = 32767;
        if (l < -32768) l = -32768;
        if (r > 32767) r = 32767;
        if (r < -32768) r = -32768;
      }
      buffers_[buf_idx_][buf_pos_] = static_cast<int16_t>(l);
      buffers_[buf_idx_][buf_pos_ + 1U] = static_cast<int16_t>(r);
      buf_pos_ += 2U;
      return true;
    }
    flush();
    return false;
  }

  void flush() override {
    if (buf_pos_ == 0U) return;
    const uint32_t sub_frames = static_cast<uint32_t>(buf_pos_ / 2U);
#if STOPWATCH_BENCH
    const int64_t flush_now_us = esp_timer_get_time();
    const uint32_t gap_us =
        (last_flush_us_ > 0 && flush_now_us > last_flush_us_)
            ? static_cast<uint32_t>(flush_now_us - last_flush_us_)
            : 0U;
    last_flush_us_ = flush_now_us;
    const bool underrun =
        (frames_ > 0U) && (m5sound_->isPlaying(virtual_ch_) == 0U);
    const uint32_t wait_t0 = millis();
#endif
    busy_[buf_idx_].store(true, std::memory_order_release);
    const bool queued =
        m5sound_->playRaw(buffers_[buf_idx_], buf_pos_, hertz, true, 1, virtual_ch_);
    if (queued) {
      frames_ += sub_frames;
    } else {
      busy_[buf_idx_].store(false, std::memory_order_release);
    }
    if (monitor_ != nullptr) {
      monitor_(monitor_arg_, queued ? buffers_[buf_idx_] : nullptr,
               queued ? sub_frames : 0U);
    }
    buf_idx_ = (buf_idx_ + 1U) % kBufCount;
    buf_pos_ = 0U;
    while (busy_[buf_idx_].load(std::memory_order_acquire)) {
      vTaskDelay(1);
    }
#if STOPWATCH_BENCH
    const uint32_t wait_ms = millis() - wait_t0;
    watch::bench::record_audio_flush(queued ? sub_frames : 0U, hertz, underrun,
                                     !queued, gap_us, wait_ms);
#endif
  }

  bool stop() override {
    flush();
    for (size_t i = 0; i < kBufCount; ++i) {
      while (busy_[i].load(std::memory_order_acquire)) {
        vTaskDelay(1);
      }
    }
    if (monitor_ != nullptr) {
      monitor_(monitor_arg_, nullptr, 0U);
    }
    return true;
  }

  uint32_t getFrames() const { return frames_; }
  uint32_t getRate() const { return hertz; }

 private:
  static constexpr size_t kBufCount = 4;
  static constexpr size_t kBufSamples = 2048;  // 1024 stereo frames (~23 ms/slot).

  static void bufferReleased(void* args, const void* data, uint8_t) {
    auto* self = static_cast<AudioOutputM5Speaker*>(args);
    for (size_t i = 0; i < kBufCount; ++i) {
      if (data == self->buffers_[i]) {
        self->busy_[i].store(false, std::memory_order_release);
      }
    }
  }

  m5::Speaker_Class* m5sound_ = nullptr;
  uint8_t virtual_ch_ = 0;
  int16_t buffers_[kBufCount][kBufSamples] = {};
  std::atomic<bool> busy_[kBufCount] = {};
  size_t buf_pos_ = 0;
  size_t buf_idx_ = 0;
  uint32_t frames_ = 0;
  MonitorFn monitor_ = nullptr;
  void* monitor_arg_ = nullptr;
  std::atomic<uint8_t> eq_mode_{0};
  int32_t eq_lp_l_ = 0;
  int32_t eq_lp_r_ = 0;
  int64_t last_flush_us_ = 0;
};

portMUX_TYPE s_radio_mux = portMUX_INITIALIZER_UNLOCKED;

struct RadioCmd {
  bool pending = false;
  bool play = false;
  uint32_t seq = 0;
  uint8_t station_idx = 0;
  char name[kStationNameBytes] = "";
  char url[kStationUrlBytes] = "";
};

RadioCmd s_cmd;
RadioSnapshot s_snap;
std::atomic<uint32_t> s_cmd_seq{0};
std::atomic<bool> s_want_wifi{false};
std::atomic<bool> s_radio_active{false};
uint8_t s_vu_smoothed = 0;
uint8_t s_bass_smoothed = 0;
uint8_t s_treble_smoothed = 0;
int32_t s_meter_lp = 0;
int32_t s_meter_prev = 0;

uint8_t* s_stream_buf = nullptr;
size_t s_stream_capacity = 0;
void* s_mp3_workspace = nullptr;
AudioOutputM5Speaker s_audio_out(&M5.Speaker, kRadioSpeakerChannel);
TaskHandle_t s_radio_task = nullptr;

uint8_t scale_peak_to_steps(uint32_t peak, uint32_t ref_scale, uint8_t max_steps) {
  const float norm = static_cast<float>(peak) / static_cast<float>(ref_scale);
  const float clamped = norm > 1.0f ? 1.0f : (norm < 0.0f ? 0.0f : norm);
  const float curved = sqrtf(clamped);
  int blocks = static_cast<int>(lroundf(curved * static_cast<float>(max_steps)));
  if (blocks < 1 && peak > 120U) blocks = 1;
  if (blocks > max_steps) blocks = max_steps;
  return static_cast<uint8_t>(blocks);
}

void update_vu_from_pcm(void*, const int16_t* stereo, size_t frames) {
  uint8_t target_vu = 0U;
  uint8_t target_bass = 0U;
  uint8_t target_treb = 0U;
  if (stereo != nullptr && frames > 0U) {
    uint32_t peak = 0U;
    uint32_t bass_peak = 0U;
    uint32_t treb_peak = 0U;
    const size_t stride = frames > 64U ? 2U : 1U;
    for (size_t i = 0; i < frames; i += stride) {
      const int32_t mono =
          (static_cast<int32_t>(stereo[i * 2U]) + static_cast<int32_t>(stereo[i * 2U + 1U])) >> 1;
      s_meter_lp += (mono - s_meter_lp) >> 4;  // ~350 Hz low-pass for Bass envelope.
      const int32_t hp = mono - s_meter_lp;
      const int32_t diff = mono - s_meter_prev;
      s_meter_prev = mono;
      const int32_t treb = (abs(hp) + abs(diff)) >> 1;

      const uint32_t amp = static_cast<uint32_t>(abs(mono));
      const uint32_t b_amp = static_cast<uint32_t>(abs(s_meter_lp));
      const uint32_t t_amp = static_cast<uint32_t>(treb);
      if (amp > peak) peak = amp;
      if (b_amp > bass_peak) bass_peak = b_amp;
      if (t_amp > treb_peak) treb_peak = t_amp;
    }
    target_vu = scale_peak_to_steps(peak, 24000U, 24U);
    target_bass = scale_peak_to_steps(bass_peak, 14000U, 46U);
    target_treb = scale_peak_to_steps(treb_peak, 13000U, 46U);
  }
  const auto smooth_step = [](uint8_t cur, uint8_t tgt) -> uint8_t {
    if (tgt >= cur) return tgt;
    return static_cast<uint8_t>((static_cast<uint16_t>(cur) * 3U + tgt) / 4U);
  };
  s_vu_smoothed = smooth_step(s_vu_smoothed, target_vu);
  s_bass_smoothed = smooth_step(s_bass_smoothed, target_bass);
  s_treble_smoothed = smooth_step(s_treble_smoothed, target_treb);
  const uint32_t hz = s_audio_out.getRate();
  portENTER_CRITICAL(&s_radio_mux);
  s_snap.vu_level = s_vu_smoothed;
  s_snap.bass_level = s_bass_smoothed;
  s_snap.treble_level = s_treble_smoothed;
  if (hz > 0U && hz <= 65535U) s_snap.sample_hz = static_cast<uint16_t>(hz);
  portEXIT_CRITICAL(&s_radio_mux);
}

void set_snapshot_status(RadioStatus status, const char* error_msg = nullptr) {
  portENTER_CRITICAL(&s_radio_mux);
  s_snap.status = status;
  if (error_msg != nullptr) {
    snprintf(s_snap.error_msg, sizeof(s_snap.error_msg), "%s", error_msg);
  } else if (status != RadioStatus::Error) {
    s_snap.error_msg[0] = '\0';
  }
  if (status == RadioStatus::Stopped || status == RadioStatus::Error) {
    s_snap.vu_level = 0;
    s_snap.bass_level = 0;
    s_snap.treble_level = 0;
    s_snap.buffer_pct = 0;
  }
  portEXIT_CRITICAL(&s_radio_mux);
}

void set_snapshot_title(const char* title) {
  if (title == nullptr) return;
  portENTER_CRITICAL(&s_radio_mux);
  snprintf(s_snap.stream_title, sizeof(s_snap.stream_title), "%s", title);
  portEXIT_CRITICAL(&s_radio_mux);
}

class RadioHttpSource : public AudioFileSource {
 public:
  typedef void (*TitleCb)(const char* title);

  explicit RadioHttpSource(uint32_t expected_cmd_seq, TitleCb title_cb)
      : expected_seq_(expected_cmd_seq), title_cb_(title_cb) {}

  ~RadioHttpSource() override { close(); }

  bool open(const char* url) override {
    close();
    if (!is_valid_stream_url(url)) {
      snprintf(last_error_, sizeof(last_error_), "%s", "BAD URL");
      return false;
    }

    char current_url[kStationUrlBytes] = {};
    snprintf(current_url, sizeof(current_url), "%s", url);

    for (int redir = 0; redir < 4; ++redir) {
      if (aborted()) {
        snprintf(last_error_, sizeof(last_error_), "%s", "CANCELLED");
        return false;
      }
      const bool is_https =
          (strncmp(current_url, "https://", 8) == 0 ||
           strncmp(current_url, "HTTPS://", 8) == 0);
      WiFiClient* client = nullptr;
      if (is_https) {
        tls_client_.reset(new WiFiClientSecure());
        if (!tls_client_) {
          snprintf(last_error_, sizeof(last_error_), "%s", "NO MEM");
          return false;
        }
        // Internet radio endpoints use arbitrary public CAs; skip fixed-CA pinning.
        tls_client_->setInsecure();
        tls_client_->setTimeout(6000);
        client = tls_client_.get();
      } else {
        plain_client_.reset(new WiFiClient());
        if (!plain_client_) {
          snprintf(last_error_, sizeof(last_error_), "%s", "NO MEM");
          return false;
        }
        plain_client_->setTimeout(6000);
        client = plain_client_.get();
      }

      http_.setReuse(false);
      http_.setConnectTimeout(6000);
      http_.setTimeout(6000);
      http_.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

      if (!http_.begin(*client, current_url)) {
        snprintf(last_error_, sizeof(last_error_), "%s", "CONNECT ERR");
        close();
        return false;
      }

      static const char* kHeaders[] = {
          "icy-metaint", "icy-name", "icy-br", "content-type", "location"};
      http_.collectHeaders(kHeaders, sizeof(kHeaders) / sizeof(kHeaders[0]));
      http_.addHeader("Icy-MetaData", "1");
      http_.addHeader("User-Agent", "RadioWatch-S3/1.0");
      http_.addHeader("Connection", "close");

      const int code = http_.GET();
      if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
        String loc = http_.header("location");
        http_.end();
        plain_client_.reset();
        tls_client_.reset();
        if (!is_valid_stream_url(loc.c_str())) {
          snprintf(last_error_, sizeof(last_error_), "%s", "BAD REDIR");
          return false;
        }
        snprintf(current_url, sizeof(current_url), "%s", loc.c_str());
        continue;
      }

      if (code != 200) {
        if (code <= 0) {
          snprintf(last_error_, sizeof(last_error_), "%s", "CONN FAIL");
        } else {
          snprintf(last_error_, sizeof(last_error_), "HTTP %d", code);
        }
        close();
        return false;
      }

      stream_ = http_.getStreamPtr();
      if (stream_ == nullptr) {
        snprintf(last_error_, sizeof(last_error_), "%s", "NO STREAM");
        close();
        return false;
      }
      stream_->setNoDelay(true);

      const String metaint_str = http_.header("icy-metaint");
      icy_metaint_ = static_cast<uint32_t>(strtoul(metaint_str.c_str(), nullptr, 10));
      icy_remaining_ = icy_metaint_;

      const String br_str = http_.header("icy-br");
      const unsigned long br = strtoul(br_str.c_str(), nullptr, 10);
      bitrate_kbps_ = static_cast<uint16_t>(br > 9999UL ? 9999UL : br);

      const String ct = http_.header("content-type");
      codec_ = detect_codec_from_content_type(ct.c_str(), current_url);

      const String icy_name = http_.header("icy-name");
      if (icy_name.length() > 0 && title_cb_ != nullptr) {
        char clean_name[kRadioTitleBytes] = {};
        sanitize_stream_title(icy_name.c_str(), clean_name, sizeof(clean_name));
        if (clean_name[0] != '\0') {
          title_cb_(clean_name);
        }
      }

      open_ = true;
      pos_ = 0;
      last_data_ms_ = millis();
      return true;
    }

    snprintf(last_error_, sizeof(last_error_), "%s", "TOO MANY REDIR");
    return false;
  }

  uint32_t read(void* data, uint32_t len) override {
    return read_internal(data, len, true);
  }

  uint32_t readNonBlock(void* data, uint32_t len) override {
    return read_internal(data, len, false);
  }

  uint32_t read_internal(void* data, uint32_t len, bool block) {
    if (!open_ || stream_ == nullptr || data == nullptr || len == 0U) return 0U;
#if STOPWATCH_BENCH
    const int64_t nr_t0 = esp_timer_get_time();
    bool empty_hit = false;
#endif
    uint8_t* dst = static_cast<uint8_t*>(data);
    uint32_t total = 0U;

    while (total < len) {
      if (aborted()) {
        open_ = false;
#if STOPWATCH_BENCH
        watch::bench::record_net_read(
            static_cast<uint32_t>(esp_timer_get_time() - nr_t0), empty_hit);
#endif
        return total;
      }

      const int avail = stream_->available();
      if (avail <= 0) {
        if (total == 0U) {
#if STOPWATCH_BENCH
          empty_hit = true;
#endif
        }
        if (!stream_->connected()) {
          open_ = false;
          break;
        }
        if (!block || total > 0U) break;
        if (millis() - last_data_ms_ > kStreamStallMs) {
          snprintf(last_error_, sizeof(last_error_), "%s", "STREAM STALL");
          open_ = false;
          break;
        }
        vTaskDelay(1);
        continue;
      }

      last_data_ms_ = millis();

      if (icy_metaint_ > 0U && icy_remaining_ == 0U) {
        if (!block && avail < 1) break;
        const int len_byte = stream_->read();
        if (len_byte < 0) break;
        const size_t meta_bytes = static_cast<size_t>(len_byte) * 16U;
        if (meta_bytes > 0U) {
          char meta_buf[512] = {};
          size_t got = 0U;
          const uint32_t meta_t0 = millis();
          while (got < meta_bytes && !aborted() && (millis() - meta_t0 < 600U)) {
            if (stream_->available() > 0) {
              const int ch = stream_->read();
              if (ch < 0) break;
              if (got + 1U < sizeof(meta_buf)) {
                meta_buf[got] = static_cast<char>(ch);
              }
              ++got;
            } else if (!stream_->connected()) {
              open_ = false;
              break;
            } else {
              vTaskDelay(1);
            }
          }
          if (got < sizeof(meta_buf)) {
            meta_buf[got] = '\0';
          } else {
            meta_buf[sizeof(meta_buf) - 1U] = '\0';
          }
          char title[kRadioTitleBytes] = {};
          if (parse_icy_stream_title(meta_buf, title, sizeof(title)) &&
              title_cb_ != nullptr) {
            title_cb_(title);
          }
        }
        icy_remaining_ = icy_metaint_;
        continue;
      }

      uint32_t want = len - total;
      if (want > static_cast<uint32_t>(avail)) want = static_cast<uint32_t>(avail);
      if (icy_metaint_ > 0U && want > icy_remaining_) want = icy_remaining_;
      if (want > 4096U) want = 4096U;

      const int got = stream_->readBytes(dst + total, want);
      if (got <= 0) {
        if (!stream_->connected()) open_ = false;
        break;
      }
      const uint32_t ugot = static_cast<uint32_t>(got);
      total += ugot;
      pos_ += ugot;
      if (icy_metaint_ > 0U) {
        icy_remaining_ -= ugot;
      }
    }
#if STOPWATCH_BENCH
    watch::bench::record_net_read(
        static_cast<uint32_t>(esp_timer_get_time() - nr_t0), empty_hit);
#endif
    return total;
  }

  bool close() override {
    open_ = false;
    stream_ = nullptr;
    http_.end();
    plain_client_.reset();
    tls_client_.reset();
    return true;
  }

  bool isOpen() override { return open_; }
  uint32_t getPos() override { return pos_; }
  uint32_t getSize() override { return 0; }

  RadioCodec codec() const { return codec_; }
  uint16_t bitrate_kbps() const { return bitrate_kbps_; }
  const char* last_error() const { return last_error_; }

 private:
  bool aborted() const { return s_cmd_seq.load(std::memory_order_acquire) != expected_seq_; }

  uint32_t expected_seq_ = 0;
  TitleCb title_cb_ = nullptr;
  std::unique_ptr<WiFiClient> plain_client_;
  std::unique_ptr<WiFiClientSecure> tls_client_;
  HTTPClient http_;
  WiFiClient* stream_ = nullptr;
  bool open_ = false;
  uint32_t pos_ = 0;
  uint32_t icy_metaint_ = 0;
  uint32_t icy_remaining_ = 0;
  uint32_t last_data_ms_ = 0;
  uint16_t bitrate_kbps_ = 0;
  RadioCodec codec_ = RadioCodec::Mp3;
  char last_error_[kRadioErrorBytes] = "STREAM ERR";
};

bool has_pending_cmd(uint32_t my_seq) {
  return s_cmd_seq.load(std::memory_order_acquire) != my_seq;
}

uint8_t stream_fill_percent(size_t fill, size_t capacity) {
  return static_cast<uint8_t>(std::min(fill, capacity) * 100U / capacity);
}

bool wait_for_buffer(AudioFileSourceBuffer* buff, size_t capacity,
                     uint32_t my_seq, bool* timed_out) {
  *timed_out = false;
  const uint32_t start_ms = millis();
  while (buff->getFillLevel() < buffer_start_threshold(capacity)) {
    if (has_pending_cmd(my_seq)) return false;
    const uint32_t fill = buff->getFillLevel();
    portENTER_CRITICAL(&s_radio_mux);
    s_snap.buffer_pct = stream_fill_percent(fill, capacity);
    portEXIT_CRITICAL(&s_radio_mux);
    if (!buff->isOpen()) break;
    if (millis() - start_ms >= kBufferWaitMs) {
      *timed_out = true;
      break;
    }
    buff->loop();
    vTaskDelay(1);
  }
  return true;
}

void radio_task_entry(void*) {
  RadioHttpSource* source = nullptr;
  AudioFileSourceBuffer* buff = nullptr;
  AudioGenerator* decoder = nullptr;
  uint32_t active_seq = 0;
  uint8_t active_idx = 0;
  char active_name[kStationNameBytes] = "";
  char active_url[kStationUrlBytes] = "";
  bool want_play = false;
  bool starved = false;

  auto cleanup_pipeline = [&]() {
    if (decoder != nullptr) {
      decoder->stop();
      delete decoder;
      decoder = nullptr;
    }
    if (buff != nullptr) {
      buff->close();
      delete buff;
      buff = nullptr;
    }
    if (source != nullptr) {
      source->close();
      delete source;
      source = nullptr;
    }
    s_audio_out.stop();
  };

  for (;;) {
    bool start_new = false;
    bool stop_now = false;

    portENTER_CRITICAL(&s_radio_mux);
    if (s_cmd.pending) {
      s_cmd.pending = false;
      active_seq = s_cmd.seq;
      want_play = s_cmd.play;
      if (want_play) {
        active_idx = s_cmd.station_idx;
        snprintf(active_name, sizeof(active_name), "%s", s_cmd.name);
        snprintf(active_url, sizeof(active_url), "%s", s_cmd.url);
        s_snap.want_playing = true;
        s_snap.active_station = active_idx;
        snprintf(s_snap.station_name, sizeof(s_snap.station_name), "%s", active_name);
        s_snap.stream_title[0] = '\0';
        s_snap.error_msg[0] = '\0';
        s_snap.codec = RadioCodec::Unknown;
        s_snap.bitrate_kbps = 0;
        start_new = true;
      } else {
        s_snap.want_playing = false;
        stop_now = true;
      }
    }
    portEXIT_CRITICAL(&s_radio_mux);

    if (stop_now) {
      cleanup_pipeline();
      s_radio_active.store(false, std::memory_order_release);
      s_want_wifi.store(false, std::memory_order_release);
      set_snapshot_status(RadioStatus::Stopped);
      set_snapshot_title("");
      vTaskDelay(pdMS_TO_TICKS(25));
      continue;
    }

    if (start_new) {
      cleanup_pipeline();
      starved = false;
      if (s_stream_capacity == 0) {
        s_radio_active.store(false, std::memory_order_release);
        s_want_wifi.store(false, std::memory_order_release);
        portENTER_CRITICAL(&s_radio_mux);
        s_snap.want_playing = false;
        portEXIT_CRITICAL(&s_radio_mux);
        set_snapshot_status(RadioStatus::Error, "BUF MEM");
        set_snapshot_title("Stream buffer unavailable");
        continue;
      }
      s_want_wifi.store(true, std::memory_order_release);
      s_radio_active.store(true, std::memory_order_release);
      set_snapshot_status(RadioStatus::Connecting);
      set_snapshot_title("Connecting to Wi-Fi...");

      const uint32_t wifi_t0 = millis();
      while (WiFi.status() != WL_CONNECTED && !has_pending_cmd(active_seq)) {
        if (millis() - wifi_t0 >= kWifiWaitMs) break;
        vTaskDelay(pdMS_TO_TICKS(50));
      }
      if (has_pending_cmd(active_seq)) continue;
      if (WiFi.status() != WL_CONNECTED) {
        log_push_fmt("radio: wifi timeout (%s)", active_name);
        s_radio_active.store(false, std::memory_order_release);
        s_want_wifi.store(false, std::memory_order_release);
        portENTER_CRITICAL(&s_radio_mux);
        s_snap.want_playing = false;
        portEXIT_CRITICAL(&s_radio_mux);
        set_snapshot_status(RadioStatus::Error, "WIFI OFF");
        set_snapshot_title("No Wi-Fi connection");
        continue;
      }

      WiFi.setSleep(false);
      set_snapshot_title("Connecting stream...");
      source = new RadioHttpSource(active_seq, set_snapshot_title);
      if (source == nullptr || !source->open(active_url)) {
        const char* err = (source != nullptr) ? source->last_error() : "NO MEM";
        log_push_fmt("radio: open fail %s (%s)", active_name, err);
        char err_copy[kRadioErrorBytes] = {};
        snprintf(err_copy, sizeof(err_copy), "%s", err);
        cleanup_pipeline();
        if (has_pending_cmd(active_seq)) continue;
        s_radio_active.store(false, std::memory_order_release);
        s_want_wifi.store(false, std::memory_order_release);
        portENTER_CRITICAL(&s_radio_mux);
        s_snap.want_playing = false;
        portEXIT_CRITICAL(&s_radio_mux);
        set_snapshot_status(RadioStatus::Error, err_copy);
        set_snapshot_title(err_copy);
        continue;
      }

      const RadioCodec codec = source->codec();
      const uint16_t br = source->bitrate_kbps();
      portENTER_CRITICAL(&s_radio_mux);
      s_snap.codec = codec;
      s_snap.bitrate_kbps = br;
      portEXIT_CRITICAL(&s_radio_mux);

      set_snapshot_status(RadioStatus::Buffering);
      buff = new (std::nothrow)
          AudioFileSourceBuffer(source, s_stream_buf, s_stream_capacity);
      if (buff == nullptr) {
        cleanup_pipeline();
        s_radio_active.store(false, std::memory_order_release);
        s_want_wifi.store(false, std::memory_order_release);
        set_snapshot_status(RadioStatus::Error, "BUF MEM");
        continue;
      }
      uint8_t dummy = 0;
      buff->read(&dummy, 0);

      bool timed_out = false;
      if (!wait_for_buffer(buff, s_stream_capacity, active_seq, &timed_out)) {
        cleanup_pipeline();
        continue;
      }
      starved = timed_out;

      if (codec == RadioCodec::Aac) {
        decoder = new AudioGeneratorAAC();
      } else if (s_mp3_workspace != nullptr) {
        decoder = new AudioGeneratorMP3(s_mp3_workspace,
                                        AudioGeneratorMP3::preAllocSize());
      } else {
        decoder = new AudioGeneratorMP3();
      }

      if (decoder == nullptr || !decoder->begin(buff, &s_audio_out)) {
        log_push_fmt("radio: codec start fail (%s)", active_name);
        cleanup_pipeline();
        if (has_pending_cmd(active_seq)) continue;
        s_radio_active.store(false, std::memory_order_release);
        s_want_wifi.store(false, std::memory_order_release);
        portENTER_CRITICAL(&s_radio_mux);
        s_snap.want_playing = false;
        portEXIT_CRITICAL(&s_radio_mux);
        set_snapshot_status(RadioStatus::Error, "CODEC ERR");
        set_snapshot_title("Unsupported stream");
        continue;
      }

      log_push_fmt("radio: LIVE #%u %s (%s %uk)",
                   static_cast<unsigned>(active_idx + 1U), active_name,
                   radio_codec_label(codec), static_cast<unsigned>(br));
      set_snapshot_status(RadioStatus::Playing);
      continue;
    }

    if (decoder != nullptr && decoder->isRunning()) {
      const uint32_t fill = buff->getFillLevel();
      const uint32_t sr = s_audio_out.getRate();
      portENTER_CRITICAL(&s_radio_mux);
      s_snap.buffer_pct = stream_fill_percent(fill, s_stream_capacity);
      if (sr >= 8000U && sr <= 96000U) {
        s_snap.sample_hz = static_cast<uint16_t>(sr);
      }
      portEXIT_CRITICAL(&s_radio_mux);

      if (starved) {
        if (fill >= buffer_start_threshold(s_stream_capacity)) {
          starved = false;
          set_snapshot_status(RadioStatus::Playing);
        }
      } else if (fill < buffer_low_threshold(s_stream_capacity) && buff->isOpen()) {
        set_snapshot_status(RadioStatus::Buffering);
        bool timed_out = false;
        if (!wait_for_buffer(buff, s_stream_capacity, active_seq, &timed_out)) {
          continue;
        }
        starved = timed_out;
        set_snapshot_status(RadioStatus::Playing);
      }

      if (has_pending_cmd(active_seq)) {
        continue;
      }
#if STOPWATCH_BENCH
      const int64_t dec_t0 = esp_timer_get_time();
#endif
      const bool loop_ok = decoder->loop();
#if STOPWATCH_BENCH
      watch::bench::record_decode_step(
          static_cast<uint32_t>(esp_timer_get_time() - dec_t0), fill);
#endif
      if (loop_ok) {
        if (buff->getFillLevel() == 0U) {
          vTaskDelay(1);
        } else {
          taskYIELD();
        }
        continue;
      }

      // Stream ended or socket closed.
      const char* err = (source != nullptr) ? source->last_error() : "STREAM END";
      log_push_fmt("radio: stream stopped (%s)", err);
      char err_copy[kRadioErrorBytes] = {};
      snprintf(err_copy, sizeof(err_copy), "%s", err);
      cleanup_pipeline();
      if (!has_pending_cmd(active_seq)) {
        s_radio_active.store(false, std::memory_order_release);
        s_want_wifi.store(false, std::memory_order_release);
        portENTER_CRITICAL(&s_radio_mux);
        s_snap.want_playing = false;
        portEXIT_CRITICAL(&s_radio_mux);
        set_snapshot_status(RadioStatus::Error, err_copy);
      }
      continue;
    }

    vTaskDelay(pdMS_TO_TICKS(25));
  }
}

}  // namespace

bool begin_radio() {
  if (s_radio_task != nullptr) return true;

  s_audio_out.setMonitor(update_vu_from_pcm, nullptr);
  s_audio_out.setup();

  s_stream_capacity = kStreamBufBytes;
  s_stream_buf = static_cast<uint8_t*>(
      heap_caps_malloc(s_stream_capacity, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (s_stream_buf == nullptr) {
    s_stream_capacity = kFallbackStreamBufBytes;
    s_stream_buf = static_cast<uint8_t*>(
        heap_caps_malloc(s_stream_capacity, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  }
  if (s_stream_buf == nullptr) s_stream_capacity = 0;
  s_mp3_workspace = heap_caps_malloc(AudioGeneratorMP3::preAllocSize(),
                                     MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

  const BaseType_t ok = xTaskCreatePinnedToCore(
      radio_task_entry, "radio_dec", kRadioTaskStackBytes, nullptr, 2,
      &s_radio_task, 0);
  if (ok != pdPASS) {
    Serial.println("[radio] failed to create Core-0 radio task.");
    return false;
  }
  Serial.printf("[radio] engine ready (stream_buffer=%u KiB, mp3_prealloc=%s)\n",
                static_cast<unsigned>(s_stream_capacity / 1024U),
                s_mp3_workspace != nullptr ? "ok" : "heap");
  return true;
}

void radio_request_play(uint8_t station_idx, const char* name, const char* url) {
  const uint32_t next_seq = s_cmd_seq.fetch_add(1U, std::memory_order_acq_rel) + 1U;
  portENTER_CRITICAL(&s_radio_mux);
  s_cmd.pending = true;
  s_cmd.play = true;
  s_cmd.seq = next_seq;
  s_cmd.station_idx = station_idx;
  snprintf(s_cmd.name, sizeof(s_cmd.name), "%s", name != nullptr ? name : "STATION");
  snprintf(s_cmd.url, sizeof(s_cmd.url), "%s", url != nullptr ? url : "");
  portEXIT_CRITICAL(&s_radio_mux);
}

void radio_request_stop() {
  const uint32_t next_seq = s_cmd_seq.fetch_add(1U, std::memory_order_acq_rel) + 1U;
  portENTER_CRITICAL(&s_radio_mux);
  s_cmd.pending = true;
  s_cmd.play = false;
  s_cmd.seq = next_seq;
  portEXIT_CRITICAL(&s_radio_mux);
}

void radio_set_eq_mode(RadioEqMode mode) {
  s_audio_out.setEqMode(static_cast<uint8_t>(mode));
}

RadioSnapshot radio_get_snapshot() {
  RadioSnapshot out;
  portENTER_CRITICAL(&s_radio_mux);
  out = s_snap;
  portEXIT_CRITICAL(&s_radio_mux);
  return out;
}

bool radio_wants_wifi() {
  return s_want_wifi.load(std::memory_order_acquire);
}

bool radio_is_active() {
  return s_radio_active.load(std::memory_order_acquire);
}

}  // namespace hw
}  // namespace watch

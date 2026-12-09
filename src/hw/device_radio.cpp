#include "hw/device_radio.h"

#include <AudioFileSource.h>
#include <AudioGeneratorAAC.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutput.h>
#include <HTTPClient.h>
#include <M5Unified.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <esp_wifi.h>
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
constexpr uint32_t kBufferWaitMs = 6000;
constexpr uint32_t kWifiWaitMs = 15000;
constexpr uint32_t kInitialStallMs = 4000;
constexpr uint32_t kStreamStallMs = 8000;
constexpr uint32_t kRadioTaskStackBytes = 10240;
constexpr uint32_t kBusyWaitTimeoutMs = 250;
constexpr int kMaxStreamReconnects = 3;

constexpr size_t buffer_start_threshold(size_t capacity) {
  return std::min(kBufferStartBytes, capacity * 3U / 4U);
}

constexpr size_t buffer_low_threshold(size_t capacity) {
  return std::min(kBufferLowBytes, capacity / 4U);
}

constexpr size_t adaptive_start_threshold(size_t capacity, uint16_t bitrate_kbps) {
  const uint32_t bps = (bitrate_kbps >= 24U && bitrate_kbps <= 512U)
                           ? (static_cast<uint32_t>(bitrate_kbps) * 125U)
                           : 16000U;
  const size_t wanted = std::clamp<size_t>(bps * 3U, 16U * 1024U, kBufferStartBytes);
  return std::min(wanted, buffer_start_threshold(capacity));
}

constexpr size_t adaptive_rebuffer_threshold(size_t capacity, uint16_t bitrate_kbps) {
  const uint32_t bps = (bitrate_kbps >= 24U && bitrate_kbps <= 512U)
                           ? (static_cast<uint32_t>(bitrate_kbps) * 125U)
                           : 16000U;
  const size_t wanted = std::clamp<size_t>(bps * 2U, 12U * 1024U, kBufferStartBytes);
  return std::min(wanted, buffer_start_threshold(capacity));
}

constexpr size_t adaptive_low_threshold(size_t capacity, uint16_t bitrate_kbps) {
  const uint32_t bps = (bitrate_kbps >= 24U && bitrate_kbps <= 512U)
                           ? (static_cast<uint32_t>(bitrate_kbps) * 125U)
                           : 16000U;
  const size_t wanted = std::clamp<size_t>(bps / 2U, 4U * 1024U, kBufferLowBytes);
  return std::min(wanted, buffer_low_threshold(capacity));
}

static_assert(buffer_start_threshold(kStreamBufBytes) == kBufferStartBytes);
static_assert(buffer_low_threshold(kStreamBufBytes) == kBufferLowBytes);
static_assert(buffer_start_threshold(kFallbackStreamBufBytes) == 18U * 1024U);
static_assert(buffer_low_threshold(kFallbackStreamBufBytes) == 6U * 1024U);
static_assert(adaptive_start_threshold(kStreamBufBytes, 128U) == 48000U);
static_assert(adaptive_rebuffer_threshold(kStreamBufBytes, 128U) == 32000U);
static_assert(adaptive_low_threshold(kStreamBufBytes, 128U) == 8000U);
static_assert(adaptive_start_threshold(kStreamBufBytes, 56U) == 21000U);
static_assert(adaptive_rebuffer_threshold(kStreamBufBytes, 56U) == 14000U);
static_assert(adaptive_start_threshold(kFallbackStreamBufBytes, 128U) == 18U * 1024U);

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
    wait_slot_free(buf_idx_);
#if STOPWATCH_BENCH
    const uint32_t wait_ms = millis() - wait_t0;
    watch::bench::record_audio_flush(queued ? sub_frames : 0U, hertz, underrun,
                                     !queued, gap_us, wait_ms);
#endif
  }

  bool stop() override {
    buf_pos_ = 0U;
    for (size_t i = 0; i < kBufCount; ++i) {
      wait_slot_free(i);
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

  bool wait_slot_free(size_t idx) {
    const uint32_t t0 = millis();
    while (busy_[idx].load(std::memory_order_acquire)) {
      if (millis() - t0 >= kBusyWaitTimeoutMs) {
        Serial.println("[radio] spk release cb timeout; clearing slot.");
        busy_[idx].store(false, std::memory_order_release);
        return false;
      }
      vTaskDelay(1);
    }
    return true;
  }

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
TaskHandle_t s_net_task = nullptr;
uint8_t s_net_chunk_buf[4096] = {};

class PsramStreamRing {
 public:
  void reset(uint8_t* buf, size_t cap) {
    buf_ = buf;
    cap_ = cap;
    write_idx_ = 0;
    read_idx_ = 0;
    level_.store(0U, std::memory_order_release);
    total_read_.store(0U, std::memory_order_relaxed);
  }

  size_t capacity() const { return cap_; }
  size_t available() const { return level_.load(std::memory_order_acquire); }
  size_t free_space() const {
    const size_t avail = available();
    return (cap_ > avail) ? (cap_ - avail) : 0U;
  }
  uint32_t total_read() const { return total_read_.load(std::memory_order_relaxed); }

  size_t write(const uint8_t* src, size_t len) {
    if (buf_ == nullptr || cap_ == 0U || src == nullptr || len == 0U) return 0U;
    const size_t avail = level_.load(std::memory_order_acquire);
    const size_t space = (cap_ > avail) ? (cap_ - avail) : 0U;
    const size_t to_write = (len < space) ? len : space;
    if (to_write == 0U) return 0U;
    const size_t first = std::min(to_write, cap_ - write_idx_);
    memcpy(buf_ + write_idx_, src, first);
    if (to_write > first) {
      memcpy(buf_, src + first, to_write - first);
    }
    write_idx_ = (write_idx_ + to_write) % cap_;
    level_.fetch_add(to_write, std::memory_order_release);
    return to_write;
  }

  size_t read(uint8_t* dst, size_t len) {
    if (buf_ == nullptr || cap_ == 0U || dst == nullptr || len == 0U) return 0U;
    const size_t avail = level_.load(std::memory_order_acquire);
    const size_t to_read = (len < avail) ? len : avail;
    if (to_read == 0U) return 0U;
    const size_t first = std::min(to_read, cap_ - read_idx_);
    memcpy(dst, buf_ + read_idx_, first);
    if (to_read > first) {
      memcpy(dst + first, buf_, to_read - first);
    }
    read_idx_ = (read_idx_ + to_read) % cap_;
    level_.fetch_sub(to_read, std::memory_order_release);
    total_read_.fetch_add(static_cast<uint32_t>(to_read), std::memory_order_relaxed);
    return to_read;
  }

 private:
  uint8_t* buf_ = nullptr;
  size_t cap_ = 0;
  size_t write_idx_ = 0;
  size_t read_idx_ = 0;
  std::atomic<size_t> level_{0};
  std::atomic<uint32_t> total_read_{0};
};

PsramStreamRing s_ring;
std::atomic<uint32_t> s_net_req_gen{0};
std::atomic<bool> s_net_busy{false};
std::atomic<bool> s_net_open_done{false};
std::atomic<bool> s_net_open_ok{false};
std::atomic<bool> s_net_done{false};
std::atomic<RadioCodec> s_net_codec{RadioCodec::Unknown};
std::atomic<uint16_t> s_net_bitrate{0};
uint32_t s_net_target_seq = 0;
char s_net_target_url[kStationUrlBytes] = "";
char s_net_error[kRadioErrorBytes] = "STREAM ERR";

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
    if (status == RadioStatus::Error) {
      s_snap.stream_title[0] = '\0';
    }
  }
  portEXIT_CRITICAL(&s_radio_mux);
}

void set_snapshot_title(const char* title) {
  if (title == nullptr) return;
  portENTER_CRITICAL(&s_radio_mux);
  snprintf(s_snap.stream_title, sizeof(s_snap.stream_title), "%s", title);
  portEXIT_CRITICAL(&s_radio_mux);
}

bool has_pending_cmd(uint32_t my_seq) {
  return s_cmd_seq.load(std::memory_order_acquire) != my_seq;
}

bool has_chunked_encoding(const String& hdr) {
  if (hdr.length() == 0) return false;
  String low = hdr;
  low.toLowerCase();
  return low.indexOf("chunked") >= 0;
}

bool resolve_redirect_url(const char* base, const String& loc_in,
                          char* out, size_t out_cap) {
  if (base == nullptr || out == nullptr || out_cap == 0U) return false;
  String loc = loc_in;
  loc.trim();
  if (loc.length() == 0) return false;
  if (loc.startsWith("http://") || loc.startsWith("HTTP://") ||
      loc.startsWith("https://") || loc.startsWith("HTTPS://")) {
    snprintf(out, out_cap, "%s", loc.c_str());
    return is_valid_stream_url(out);
  }
  const char* scheme_end = strstr(base, "://");
  if (scheme_end == nullptr) return false;
  if (loc.startsWith("//")) {
    const size_t scheme_len = static_cast<size_t>(scheme_end - base) + 1U;
    snprintf(out, out_cap, "%.*s%s", static_cast<int>(scheme_len), base, loc.c_str());
    return is_valid_stream_url(out);
  }
  if (loc.startsWith("/")) {
    const char* host_start = scheme_end + 3;
    const char* path_start = strchr(host_start, '/');
    const size_t origin_len = (path_start != nullptr)
                                  ? static_cast<size_t>(path_start - base)
                                  : strlen(base);
    snprintf(out, out_cap, "%.*s%s", static_cast<int>(origin_len), base, loc.c_str());
    return is_valid_stream_url(out);
  }
  return false;
}

class RadioHttpSource {
 public:
  typedef void (*TitleCb)(const char* title);

  explicit RadioHttpSource(uint32_t expected_cmd_seq, TitleCb title_cb)
      : expected_seq_(expected_cmd_seq), title_cb_(title_cb) {}

  ~RadioHttpSource() { close(); }

  bool open(const char* url) {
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

      int code = -1;
      for (int proto_try = 0; proto_try < 2; ++proto_try) {
        const bool use_http10 = (proto_try == 0);
        const bool is_https =
            (strncmp(current_url, "https://", 8) == 0 ||
             strncmp(current_url, "HTTPS://", 8) == 0);
        WiFiClient* client = nullptr;
        if (is_https) {
          tls_client_.reset(new (std::nothrow) WiFiClientSecure());
          if (!tls_client_) {
            snprintf(last_error_, sizeof(last_error_), "%s", "NO MEM");
            return false;
          }
          // Internet radio endpoints use arbitrary public CAs; skip fixed-CA pinning.
          tls_client_->setInsecure();
          tls_client_->setTimeout(4500);
          client = tls_client_.get();
        } else {
          plain_client_.reset(new (std::nothrow) WiFiClient());
          if (!plain_client_) {
            snprintf(last_error_, sizeof(last_error_), "%s", "NO MEM");
            return false;
          }
          plain_client_->setTimeout(4500);
          client = plain_client_.get();
        }

        http_.useHTTP10(use_http10);
        http_.setReuse(false);
        http_.setConnectTimeout(4500);
        http_.setTimeout(4500);
        http_.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

        if (!http_.begin(*client, current_url)) {
          snprintf(last_error_, sizeof(last_error_), "%s", "CONNECT ERR");
          close();
          return false;
        }

        static const char* kHeaders[] = {
            "icy-metaint", "icy-name", "icy-br",
            "content-type", "location", "transfer-encoding"};
        http_.collectHeaders(kHeaders, sizeof(kHeaders) / sizeof(kHeaders[0]));
        http_.addHeader("Icy-MetaData", "1");
        http_.addHeader("User-Agent", "RadioWatch-S3/1.0");
        http_.addHeader("Connection", "close");

        code = http_.GET();
        if (use_http10 && (code == 400 || code == 426 || code == 505)) {
          http_.end();
          plain_client_.reset();
          tls_client_.reset();
          continue;
        }
        break;
      }

      if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
        String loc = http_.header("location");
        http_.end();
        plain_client_.reset();
        tls_client_.reset();
        char next_url[kStationUrlBytes] = {};
        if (!resolve_redirect_url(current_url, loc, next_url, sizeof(next_url))) {
          snprintf(last_error_, sizeof(last_error_), "%s", "BAD REDIR");
          return false;
        }
        snprintf(current_url, sizeof(current_url), "%s", next_url);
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

      chunked_ = has_chunked_encoding(http_.header("transfer-encoding"));
      chunk_state_ = ChunkState::SizeLine;
      chunk_remaining_ = 0U;
      chunk_in_ext_ = false;
      chunk_has_digits_ = false;
      eof_ = false;

      const String metaint_str = http_.header("icy-metaint");
      icy_metaint_ = static_cast<uint32_t>(strtoul(metaint_str.c_str(), nullptr, 10));
      icy_remaining_ = icy_metaint_;
      icy_state_ = IcyState::Audio;
      icy_meta_remaining_ = 0U;
      icy_meta_pos_ = 0U;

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
      got_first_byte_ = false;
      pos_ = 0;
      last_data_ms_ = millis();
      return true;
    }

    snprintf(last_error_, sizeof(last_error_), "%s", "TOO MANY REDIR");
    return false;
  }

  size_t read_audio_chunk(uint8_t* dst, size_t max_len) {
    if (!open_ || stream_ == nullptr || eof_ || dst == nullptr || max_len == 0U) {
      return 0U;
    }
#if STOPWATCH_BENCH
    const int64_t nr_t0 = esp_timer_get_time();
    bool empty_hit = false;
#endif
    size_t total = 0U;

    if (icy_metaint_ == 0U) {
      total = read_http_body(dst, max_len);
#if STOPWATCH_BENCH
      empty_hit = (total == 0U);
      watch::bench::record_net_read(
          static_cast<uint32_t>(esp_timer_get_time() - nr_t0), empty_hit);
      watch::bench::record_net_bytes(static_cast<uint32_t>(total));
#endif
      return total;
    }

    while (total < max_len && open_ && !eof_ && !aborted()) {
      if (icy_state_ == IcyState::Audio) {
        size_t want = max_len - total;
        if (want > icy_remaining_) want = icy_remaining_;
        const size_t got = read_http_body(dst + total, want);
        if (got == 0U) {
#if STOPWATCH_BENCH
          if (total == 0U) empty_hit = true;
#endif
          break;
        }
        total += got;
        pos_ += static_cast<uint32_t>(got);
        icy_remaining_ -= static_cast<uint32_t>(got);
        if (icy_remaining_ == 0U) {
          icy_state_ = IcyState::MetaLen;
        }
      } else if (icy_state_ == IcyState::MetaLen) {
        uint8_t len_b = 0;
        const size_t got = read_http_body(&len_b, 1U);
        if (got == 0U) {
#if STOPWATCH_BENCH
          if (total == 0U) empty_hit = true;
#endif
          break;
        }
        icy_meta_remaining_ = static_cast<size_t>(len_b) * 16U;
        icy_meta_pos_ = 0U;
        if (icy_meta_remaining_ == 0U) {
          icy_remaining_ = icy_metaint_;
          icy_state_ = IcyState::Audio;
        } else {
          icy_state_ = IcyState::MetaData;
        }
      } else {
        uint8_t tmp[64];
        const size_t want =
            (icy_meta_remaining_ < sizeof(tmp)) ? icy_meta_remaining_ : sizeof(tmp);
        const size_t got = read_http_body(tmp, want);
        if (got == 0U) {
#if STOPWATCH_BENCH
          if (total == 0U) empty_hit = true;
#endif
          break;
        }
        for (size_t i = 0; i < got; ++i) {
          if (icy_meta_pos_ + 1U < sizeof(icy_meta_buf_)) {
            icy_meta_buf_[icy_meta_pos_++] = static_cast<char>(tmp[i]);
          }
        }
        icy_meta_remaining_ -= got;
        if (icy_meta_remaining_ == 0U) {
          icy_meta_buf_[icy_meta_pos_] = '\0';
          char title[kRadioTitleBytes] = {};
          if (parse_icy_stream_title(icy_meta_buf_, title, sizeof(title)) &&
              title_cb_ != nullptr) {
            title_cb_(title);
          }
          icy_remaining_ = icy_metaint_;
          icy_state_ = IcyState::Audio;
        }
      }
    }

#if STOPWATCH_BENCH
    watch::bench::record_net_read(
        static_cast<uint32_t>(esp_timer_get_time() - nr_t0), empty_hit);
    watch::bench::record_net_bytes(static_cast<uint32_t>(total));
#endif
    return total;
  }

  void close() {
    open_ = false;
    stream_ = nullptr;
    http_.end();
    plain_client_.reset();
    tls_client_.reset();
  }

  void reset_stall_timer() { last_data_ms_ = millis(); }
  bool isOpen() const { return open_; }
  bool reached_eof() const { return eof_; }
  bool stalled() const {
    const uint32_t limit = got_first_byte_ ? kStreamStallMs : kInitialStallMs;
    return open_ && !eof_ && (millis() - last_data_ms_ > limit);
  }
  RadioCodec codec() const { return codec_; }
  uint16_t bitrate_kbps() const { return bitrate_kbps_; }
  const char* last_error() const { return last_error_; }

 private:
  enum class ChunkState : uint8_t { SizeLine = 0, Data, DataCr, DataLf, Done };
  enum class IcyState : uint8_t { Audio = 0, MetaLen, MetaData };

  bool aborted() const { return has_pending_cmd(expected_seq_); }

  size_t read_http_body(uint8_t* dst, size_t max_len) {
    if (!open_ || stream_ == nullptr || eof_ || dst == nullptr || max_len == 0U) {
      return 0U;
    }
    if (!chunked_) {
      const int avail = stream_->available();
      if (avail <= 0) {
        if (!stream_->connected()) {
          eof_ = true;
          open_ = false;
        }
        return 0U;
      }
      last_data_ms_ = millis();
      size_t want = max_len;
      if (want > static_cast<size_t>(avail)) want = static_cast<size_t>(avail);
      if (want > 4096U) want = 4096U;
      const int got = stream_->readBytes(dst, want);
      if (got <= 0) {
        if (!stream_->connected()) {
          eof_ = true;
          open_ = false;
        }
        return 0U;
      }
      got_first_byte_ = true;
      return static_cast<size_t>(got);
    }

    size_t total = 0U;
    while (total < max_len && open_ && !eof_ && !aborted()) {
      const int avail = stream_->available();
      if (avail <= 0) {
        if (!stream_->connected()) {
          eof_ = true;
          open_ = false;
        }
        break;
      }
      last_data_ms_ = millis();

      if (chunk_state_ == ChunkState::Data) {
        size_t want = max_len - total;
        if (want > chunk_remaining_) want = chunk_remaining_;
        if (want > static_cast<size_t>(avail)) want = static_cast<size_t>(avail);
        if (want > 4096U) want = 4096U;
        const int got = stream_->readBytes(dst + total, want);
        if (got <= 0) {
          if (!stream_->connected()) {
            eof_ = true;
            open_ = false;
          }
          break;
        }
        const size_t ugot = static_cast<size_t>(got);
        total += ugot;
        chunk_remaining_ -= ugot;
        if (chunk_remaining_ == 0U) {
          chunk_state_ = ChunkState::DataCr;
        }
        continue;
      }

      const int ch = stream_->read();
      if (ch < 0) {
        if (!stream_->connected()) {
          eof_ = true;
          open_ = false;
        }
        break;
      }

      if (chunk_state_ == ChunkState::SizeLine) {
        if (ch == '\r') continue;
        if (ch == '\n') {
          if (!chunk_has_digits_) continue;
          chunk_in_ext_ = false;
          chunk_has_digits_ = false;
          if (chunk_remaining_ == 0U) {
            chunk_state_ = ChunkState::Done;
            eof_ = true;
            open_ = false;
          } else {
            chunk_state_ = ChunkState::Data;
          }
        } else if (ch == ';') {
          chunk_in_ext_ = true;
        } else if (!chunk_in_ext_) {
          int hex_val = -1;
          if (ch >= '0' && ch <= '9') hex_val = ch - '0';
          else if (ch >= 'a' && ch <= 'f') hex_val = 10 + (ch - 'a');
          else if (ch >= 'A' && ch <= 'F') hex_val = 10 + (ch - 'A');
          if (hex_val >= 0) {
            chunk_remaining_ = (chunk_remaining_ << 4) + static_cast<size_t>(hex_val);
            chunk_has_digits_ = true;
          }
        }
      } else if (chunk_state_ == ChunkState::DataCr) {
        if (ch == '\r') {
          chunk_state_ = ChunkState::DataLf;
        } else if (ch == '\n') {
          chunk_state_ = ChunkState::SizeLine;
        }
      } else if (chunk_state_ == ChunkState::DataLf) {
        if (ch == '\n') {
          chunk_state_ = ChunkState::SizeLine;
        }
      } else {
        eof_ = true;
        open_ = false;
      }
    }
    if (total > 0U) {
      got_first_byte_ = true;
    }
    return total;
  }

  uint32_t expected_seq_ = 0;
  TitleCb title_cb_ = nullptr;
  std::unique_ptr<WiFiClient> plain_client_;
  std::unique_ptr<WiFiClientSecure> tls_client_;
  HTTPClient http_;
  WiFiClient* stream_ = nullptr;
  bool open_ = false;
  bool eof_ = false;
  bool got_first_byte_ = false;
  bool chunked_ = false;
  ChunkState chunk_state_ = ChunkState::SizeLine;
  size_t chunk_remaining_ = 0;
  bool chunk_in_ext_ = false;
  bool chunk_has_digits_ = false;
  uint32_t pos_ = 0;
  uint32_t icy_metaint_ = 0;
  uint32_t icy_remaining_ = 0;
  IcyState icy_state_ = IcyState::Audio;
  size_t icy_meta_remaining_ = 0;
  size_t icy_meta_pos_ = 0;
  char icy_meta_buf_[512] = {};
  uint32_t last_data_ms_ = 0;
  uint16_t bitrate_kbps_ = 0;
  RadioCodec codec_ = RadioCodec::Mp3;
  char last_error_[kRadioErrorBytes] = "STREAM ERR";
};

class PsramRingAudioSource : public AudioFileSource {
 public:
  PsramRingAudioSource(PsramStreamRing* ring, uint32_t expected_cmd_seq)
      : ring_(ring), expected_seq_(expected_cmd_seq) {}

  bool isOpen() override {
    if (has_pending_cmd(expected_seq_)) return false;
    return !s_net_done.load(std::memory_order_acquire) ||
           (ring_ != nullptr && ring_->available() > 0U);
  }

  uint32_t read(void* data, uint32_t len) override {
    if (ring_ == nullptr || data == nullptr || len == 0U) return 0U;
    while (ring_->available() == 0U) {
      if (has_pending_cmd(expected_seq_) ||
          s_net_done.load(std::memory_order_acquire)) {
        return static_cast<uint32_t>(ring_->read(static_cast<uint8_t*>(data), len));
      }
      vTaskDelay(1);
    }
    return static_cast<uint32_t>(ring_->read(static_cast<uint8_t*>(data), len));
  }

  uint32_t readNonBlock(void* data, uint32_t len) override {
    if (ring_ == nullptr || data == nullptr || len == 0U) return 0U;
    return static_cast<uint32_t>(ring_->read(static_cast<uint8_t*>(data), len));
  }

  bool loop() override { return true; }
  bool close() override { return true; }
  uint32_t getPos() override { return ring_ != nullptr ? ring_->total_read() : 0U; }
  uint32_t getSize() override { return 0U; }

 private:
  PsramStreamRing* ring_ = nullptr;
  uint32_t expected_seq_ = 0;
};

uint8_t stream_fill_percent(size_t fill, size_t capacity) {
  if (capacity == 0U) return 0U;
  return static_cast<uint8_t>(std::min(fill, capacity) * 100U / capacity);
}

bool wait_for_buffer(size_t capacity, size_t target_bytes,
                     uint32_t my_seq, bool* timed_out) {
  *timed_out = false;
  const uint32_t start_ms = millis();
  while (s_ring.available() < target_bytes) {
    if (has_pending_cmd(my_seq)) return false;
    const size_t fill = s_ring.available();
    portENTER_CRITICAL(&s_radio_mux);
    s_snap.buffer_pct = stream_fill_percent(fill, capacity);
    portEXIT_CRITICAL(&s_radio_mux);
    if (s_net_done.load(std::memory_order_acquire)) break;
    if (millis() - start_ms >= kBufferWaitMs) {
      *timed_out = true;
      break;
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
  return true;
}

void wait_net_idle(uint32_t timeout_ms) {
  const uint32_t t0 = millis();
  while (s_net_busy.load(std::memory_order_acquire) &&
         (millis() - t0 < timeout_ms)) {
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void radio_net_task_entry(void*) {
  uint32_t ack_gen = 0;
  for (;;) {
    uint32_t req_gen = s_net_req_gen.load(std::memory_order_acquire);
    while (req_gen == ack_gen) {
      ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(250));
      req_gen = s_net_req_gen.load(std::memory_order_acquire);
    }
    ack_gen = req_gen;

    const uint32_t target_seq = s_net_target_seq;
    char url[kStationUrlBytes] = {};
    snprintf(url, sizeof(url), "%s", s_net_target_url);

    std::unique_ptr<RadioHttpSource> source(
        new (std::nothrow) RadioHttpSource(target_seq, set_snapshot_title));
    if (!source || !source->open(url)) {
      snprintf(s_net_error, sizeof(s_net_error), "%s",
               source ? source->last_error() : "NO MEM");
      if (source) source->close();
      s_net_open_ok.store(false, std::memory_order_release);
      s_net_open_done.store(true, std::memory_order_release);
      s_net_done.store(true, std::memory_order_release);
      s_net_busy.store(false, std::memory_order_release);
      continue;
    }

    s_net_codec.store(source->codec(), std::memory_order_release);
    s_net_bitrate.store(source->bitrate_kbps(), std::memory_order_release);
    s_net_open_ok.store(true, std::memory_order_release);
    s_net_open_done.store(true, std::memory_order_release);

    int reconnects = 0;
    while (!has_pending_cmd(target_seq)) {
      const size_t free_sp = s_ring.free_space();
      if (free_sp < 256U) {
        source->reset_stall_timer();
        vTaskDelay(pdMS_TO_TICKS(2));
        continue;
      }

      const size_t want =
          (free_sp < sizeof(s_net_chunk_buf)) ? free_sp : sizeof(s_net_chunk_buf);
      const size_t got = source->read_audio_chunk(s_net_chunk_buf, want);
      if (got > 0U) {
        s_ring.write(s_net_chunk_buf, got);
        continue;
      }

      if (!source->isOpen() || source->reached_eof() || source->stalled()) {
        const char* err = source->stalled() ? "STREAM STALL" : source->last_error();
        if (!has_pending_cmd(target_seq) && WiFi.status() == WL_CONNECTED &&
            reconnects < kMaxStreamReconnects) {
          ++reconnects;
          Serial.printf("[radio] net reconnect #%d (%s)\n", reconnects, err);
          log_push_fmt("radio: reconnecting %d/%d", reconnects, kMaxStreamReconnects);
          source->close();
          for (int w = 0; w < 30 && !has_pending_cmd(target_seq); ++w) {
            vTaskDelay(pdMS_TO_TICKS(20));
          }
          if (!has_pending_cmd(target_seq) && source->open(url)) {
            continue;
          }
        }
        snprintf(s_net_error, sizeof(s_net_error), "%s",
                 WiFi.status() != WL_CONNECTED ? "WIFI LOST" : err);
        break;
      }

      vTaskDelay(1);
    }

    source->close();
    source.reset();
    s_net_done.store(true, std::memory_order_release);
    s_net_busy.store(false, std::memory_order_release);
  }
}

void radio_task_entry(void*) {
  PsramRingAudioSource* ring_src = nullptr;
  AudioGenerator* decoder = nullptr;
  uint32_t active_seq = 0;
  uint8_t active_idx = 0;
  char active_name[kStationNameBytes] = "";
  char active_url[kStationUrlBytes] = "";
  uint16_t active_br_kbps = 0;
  bool want_play = false;
  bool rebuffering = false;

  auto cleanup_pipeline = [&]() {
    if (decoder != nullptr) {
      decoder->stop();
      delete decoder;
      decoder = nullptr;
    }
    if (ring_src != nullptr) {
      ring_src->close();
      delete ring_src;
      ring_src = nullptr;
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
      wait_net_idle(5000);
      s_radio_active.store(false, std::memory_order_release);
      s_want_wifi.store(false, std::memory_order_release);
      set_snapshot_status(RadioStatus::Stopped);
      set_snapshot_title("");
      vTaskDelay(pdMS_TO_TICKS(25));
      continue;
    }

    if (start_new) {
      cleanup_pipeline();
      wait_net_idle(5000);
      if (has_pending_cmd(active_seq)) continue;
      rebuffering = false;
      active_br_kbps = 0;
      if (s_stream_capacity == 0 || s_net_task == nullptr) {
        log_push("radio: no stream buffer (BUF MEM)");
        s_radio_active.store(false, std::memory_order_release);
        s_want_wifi.store(false, std::memory_order_release);
        portENTER_CRITICAL(&s_radio_mux);
        s_snap.want_playing = false;
        portEXIT_CRITICAL(&s_radio_mux);
        set_snapshot_status(RadioStatus::Error, "BUF MEM");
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
        continue;
      }

      WiFi.setSleep(false);
      esp_wifi_set_ps(WIFI_PS_NONE);
      set_snapshot_title("Connecting stream...");

      s_ring.reset(s_stream_buf, s_stream_capacity);
      s_net_target_seq = active_seq;
      snprintf(s_net_target_url, sizeof(s_net_target_url), "%s", active_url);
      s_net_open_done.store(false, std::memory_order_release);
      s_net_open_ok.store(false, std::memory_order_release);
      s_net_done.store(false, std::memory_order_release);
      s_net_codec.store(RadioCodec::Unknown, std::memory_order_release);
      s_net_bitrate.store(0, std::memory_order_release);
      snprintf(s_net_error, sizeof(s_net_error), "%s", "STREAM ERR");
      s_net_busy.store(true, std::memory_order_release);
      s_net_req_gen.fetch_add(1U, std::memory_order_release);
      xTaskNotifyGive(s_net_task);

      while (!s_net_open_done.load(std::memory_order_acquire) &&
             !has_pending_cmd(active_seq)) {
        vTaskDelay(pdMS_TO_TICKS(10));
      }
      if (has_pending_cmd(active_seq)) {
        wait_net_idle(5000);
        continue;
      }

      if (!s_net_open_ok.load(std::memory_order_acquire)) {
        wait_net_idle(2000);
        if (has_pending_cmd(active_seq)) continue;
        char err_copy[kRadioErrorBytes] = {};
        snprintf(err_copy, sizeof(err_copy), "%s", s_net_error);
        log_push_fmt("radio: open fail %s (%s)", active_name, err_copy);
        s_radio_active.store(false, std::memory_order_release);
        s_want_wifi.store(false, std::memory_order_release);
        portENTER_CRITICAL(&s_radio_mux);
        s_snap.want_playing = false;
        portEXIT_CRITICAL(&s_radio_mux);
        set_snapshot_status(RadioStatus::Error, err_copy);
        continue;
      }

      const RadioCodec codec = s_net_codec.load(std::memory_order_acquire);
      active_br_kbps = s_net_bitrate.load(std::memory_order_acquire);
      portENTER_CRITICAL(&s_radio_mux);
      s_snap.codec = codec;
      s_snap.bitrate_kbps = active_br_kbps;
      portEXIT_CRITICAL(&s_radio_mux);

      set_snapshot_status(RadioStatus::Buffering);
      ring_src = new (std::nothrow) PsramRingAudioSource(&s_ring, active_seq);
      if (ring_src == nullptr) {
        cleanup_pipeline();
        wait_net_idle(5000);
        s_radio_active.store(false, std::memory_order_release);
        s_want_wifi.store(false, std::memory_order_release);
        set_snapshot_status(RadioStatus::Error, "BUF MEM");
        continue;
      }

      bool timed_out = false;
      const size_t start_thresh = adaptive_start_threshold(s_stream_capacity, active_br_kbps);
      if (!wait_for_buffer(s_stream_capacity, start_thresh, active_seq, &timed_out)) {
        cleanup_pipeline();
        wait_net_idle(5000);
        continue;
      }
      rebuffering = timed_out;

      if (codec == RadioCodec::Aac) {
        decoder = new (std::nothrow) AudioGeneratorAAC();
      } else if (s_mp3_workspace != nullptr) {
        decoder = new (std::nothrow) AudioGeneratorMP3(
            s_mp3_workspace, AudioGeneratorMP3::preAllocSize());
      } else {
        decoder = new (std::nothrow) AudioGeneratorMP3();
      }

      if (decoder == nullptr || !decoder->begin(ring_src, &s_audio_out)) {
        log_push_fmt("radio: codec start fail (%s)", active_name);
        cleanup_pipeline();
        wait_net_idle(5000);
        if (has_pending_cmd(active_seq)) continue;
        s_radio_active.store(false, std::memory_order_release);
        s_want_wifi.store(false, std::memory_order_release);
        portENTER_CRITICAL(&s_radio_mux);
        s_snap.want_playing = false;
        portEXIT_CRITICAL(&s_radio_mux);
        set_snapshot_status(RadioStatus::Error, "CODEC ERR");
        continue;
      }

      log_push_fmt("radio: LIVE #%u %s (%s %uk)",
                   static_cast<unsigned>(active_idx + 1U), active_name,
                   radio_codec_label(codec), static_cast<unsigned>(active_br_kbps));
      if (!rebuffering) {
        set_snapshot_status(RadioStatus::Playing);
      }
      continue;
    }

    if (decoder != nullptr && decoder->isRunning()) {
      const size_t fill = s_ring.available();
      const uint32_t sr = s_audio_out.getRate();
      portENTER_CRITICAL(&s_radio_mux);
      s_snap.buffer_pct = stream_fill_percent(fill, s_stream_capacity);
      if (sr >= 8000U && sr <= 96000U) {
        s_snap.sample_hz = static_cast<uint16_t>(sr);
      }
      portEXIT_CRITICAL(&s_radio_mux);

      const size_t rebuf_thresh = adaptive_rebuffer_threshold(s_stream_capacity, active_br_kbps);
      const size_t low_thresh = adaptive_low_threshold(s_stream_capacity, active_br_kbps);
      const bool net_done = s_net_done.load(std::memory_order_acquire);

      if (rebuffering && !net_done) {
        if (fill >= rebuf_thresh) {
          rebuffering = false;
          set_snapshot_status(RadioStatus::Playing);
        } else if (fill == 0U) {
          set_snapshot_status(RadioStatus::Buffering);
          bool timed_out = false;
          if (!wait_for_buffer(s_stream_capacity, rebuf_thresh, active_seq, &timed_out)) {
            continue;
          }
          rebuffering = timed_out;
          if (!timed_out) {
            set_snapshot_status(RadioStatus::Playing);
          }
        }
      } else if (!rebuffering && fill < low_thresh && !net_done) {
        set_snapshot_status(RadioStatus::Buffering);
#if STOPWATCH_BENCH
        watch::bench::record_rebuffer();
#endif
        bool timed_out = false;
        if (!wait_for_buffer(s_stream_capacity, rebuf_thresh, active_seq, &timed_out)) {
          continue;
        }
        rebuffering = timed_out;
        if (!timed_out) {
          set_snapshot_status(RadioStatus::Playing);
        }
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
          static_cast<uint32_t>(esp_timer_get_time() - dec_t0),
          static_cast<uint32_t>(s_ring.available()));
#endif
      if (loop_ok) {
        if (s_ring.available() == 0U) {
          vTaskDelay(1);
        } else {
          taskYIELD();
        }
        continue;
      }

      // Stream ended or socket closed after reconnect retries exhausted.
      wait_net_idle(2000);
      char err_copy[kRadioErrorBytes] = {};
      snprintf(err_copy, sizeof(err_copy), "%s", s_net_error);
      log_push_fmt("radio: stream stopped (%s)", err_copy);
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

#if STOPWATCH_BENCH && defined(STOPWATCH_BENCH_FORCE_BUF_MODE) && (STOPWATCH_BENCH_FORCE_BUF_MODE == 2)
  s_stream_capacity = 0;
  s_stream_buf = nullptr;
#elif STOPWATCH_BENCH && defined(STOPWATCH_BENCH_FORCE_BUF_MODE) && (STOPWATCH_BENCH_FORCE_BUF_MODE == 1)
  s_stream_capacity = kFallbackStreamBufBytes;
  s_stream_buf = static_cast<uint8_t*>(
      heap_caps_malloc(s_stream_capacity, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  if (s_stream_buf == nullptr) s_stream_capacity = 0;
#else
  s_stream_capacity = kStreamBufBytes;
  s_stream_buf = static_cast<uint8_t*>(
      heap_caps_malloc(s_stream_capacity, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (s_stream_buf == nullptr) {
    s_stream_capacity = kFallbackStreamBufBytes;
    s_stream_buf = static_cast<uint8_t*>(
        heap_caps_malloc(s_stream_capacity, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  }
  if (s_stream_buf == nullptr) s_stream_capacity = 0;
#endif
  s_mp3_workspace = heap_caps_malloc(AudioGeneratorMP3::preAllocSize(),
                                     MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

  const BaseType_t net_ok = xTaskCreatePinnedToCore(
      radio_net_task_entry, "radio_net", kRadioTaskStackBytes, nullptr, 1,
      &s_net_task, 0);
  const BaseType_t dec_ok = xTaskCreatePinnedToCore(
      radio_task_entry, "radio_dec", kRadioTaskStackBytes, nullptr, 2,
      &s_radio_task, 0);
  if (net_ok != pdPASS || dec_ok != pdPASS) {
    Serial.println("[radio] failed to create Core-0 radio tasks.");
    return false;
  }
  Serial.printf("[radio] engine ready (stream_buffer=%u KiB, mp3_prealloc=%s)\n",
                static_cast<unsigned>(s_stream_capacity / 1024U),
                s_mp3_workspace != nullptr ? "ok" : "heap");
  return true;
}

void radio_request_play(uint8_t station_idx, const char* name, const char* url) {
  s_want_wifi.store(true, std::memory_order_release);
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

bool radio_wait_stopped(uint32_t timeout_ms) {
  if (!radio_is_active()) return true;
  radio_request_stop();
  const uint32_t t0 = millis();
  while (radio_is_active() && (millis() - t0 < timeout_ms)) {
    delay(10);
  }
  return !radio_is_active();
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

uint16_t radio_stream_buffer_kb() {
  return static_cast<uint16_t>(s_stream_capacity / 1024U);
}

}  // namespace hw
}  // namespace watch

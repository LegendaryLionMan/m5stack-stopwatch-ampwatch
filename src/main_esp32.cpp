#include <Arduino.h>
#include <M5Unified.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <esp_system.h>
#include <esp_wifi.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "hw/device_display.h"
#include "hw/device_feedback.h"
#include "hw/device_portal.h"
#include "hw/device_power.h"
#include "hw/device_radio.h"
#include "hw/device_storage.h"
#include "perf_bench.h"
#include "ui/watch_face.h"
#include "watch/watch_state.h"
#if STOPWATCH_BENCH
#include <esp_timer.h>
#endif

namespace {

constexpr uint32_t kUiRefreshMs = 200;
constexpr uint32_t kVuUiRefreshMs = 70;  // ~14 Hz partial-rect VU meter to leave PSRAM headroom.
constexpr uint32_t kAodUiRefreshMs = 1000;
constexpr uint32_t kVolKeyTimeoutMs = 6000;
constexpr uint32_t kRssiPollMs = 2000;
constexpr uint32_t kWifiSyncIntervalMs = 5u * 60u * 1000u;
constexpr uint32_t kWifiScanTimeoutMs = 7000;
constexpr uint32_t kWifiConnectTimeoutMs = 14000;
constexpr uint32_t kWifiMultiConnectTimeoutMs = 9000;
constexpr uint32_t kNtpSettleWaitMs = 5000;
constexpr uint32_t kDiagnosticIntervalMs = 5000;
constexpr uint32_t kBootHealthyConfirmMs = 10000;
constexpr uint32_t kPowerPollMs = 1000;
constexpr uint32_t kLcdTestMs = 2500;

enum class WifiSyncState : uint8_t {
    Off = 0,
    Scanning = 1,
    Connecting = 2,
    Syncing = 3,
};

watch::State s_state;
watch::WatchConfig s_config;
watch::WatchConfig s_cfg_scratch;
watch::hw::BootHealth s_boot_health;
watch::RadioSleepTimer s_sleep_timer;

uint32_t s_boot_ms = 0;
uint32_t s_last_ui_ms = 0;
uint32_t s_last_wifi_sync_ms = 0;
uint32_t s_wifi_state_since_ms = 0;
uint32_t s_last_diagnostic_ms = 0;
uint32_t s_last_power_poll_ms = 0;
uint32_t s_last_lv_tick_ms = 0;
uint32_t s_last_loop_ms = 0;
uint32_t s_last_activity_ms = 0;
uint32_t s_el_started_ms = 0;
uint32_t s_last_alarm_burst_ms = 0;
uint32_t s_lcd_test_until_ms = 0;
uint32_t s_sleep_retry_after_ms = 0;

uint8_t s_base_brightness = 180;
uint8_t s_browse_station = 0;
uint32_t s_stream_started_ms = 0;
bool s_stream_was_live = false;
bool s_vol_nvs_dirty = false;
uint32_t s_vol_nvs_save_after_ms = 0;
uint32_t s_vol_key_until_ms = 0;
uint32_t s_last_rssi_ms = 0;
bool s_wifi_nosleep_active = false;
#if STOPWATCH_BENCH
bool s_bench_freeze_ui = false;
#endif
int16_t s_last_chime_hour = -1;
int64_t s_last_utc_epoch = 0;
watch::AlarmKey s_alarm_latch;
watch::AlarmOccurrence s_pending_sleep_alarm;
bool s_consume_btnb_on_wake = false;
bool s_woke_or_rejected_this_loop = false;
bool s_el_prev_on = false;
bool s_ntp_requested = false;
volatile bool s_sntp_packet_received = false;
bool s_rtc_synced = false;
bool s_wifi_listener_registered = false;
WifiSyncState s_wifi_sync = WifiSyncState::Off;
bool s_force_wifi_sync_now = true;
uint8_t s_wifi_candidates[watch::kMaxWifiNetworks] = {};
uint8_t s_wifi_candidate_count = 0;
uint8_t s_wifi_candidate_pos = 0;
int8_t s_last_connected_wifi_idx = -1;
watch::ScannedNetwork s_wifi_scan_results[32] = {};

const char * reset_reason_name(esp_reset_reason_t reason) {
    switch (reason) {
    case ESP_RST_UNKNOWN: return "unknown";
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_EXT: return "external";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "int-wdt";
    case ESP_RST_TASK_WDT: return "task-wdt";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep-sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    default: return "other";
    }
}

void sync_config_into_state() {
    snprintf(s_state.city, sizeof(s_state.city), "%s",
             s_config.city[0] != '\0' ? s_config.city : "ZURICH");
    s_state.sound_enabled = s_config.speaker_enabled;
    s_state.haptic_enabled = s_config.haptic_enabled;
    s_state.hourly_chime = s_config.hourly_chime;
    s_state.tilt_wake_enabled = s_config.tilt_wake_enabled;
    s_state.shake_skip_enabled = s_config.shake_skip_enabled;
    s_state.alarm_enabled = s_config.alarm_enabled;
    s_state.alarm_hour = s_config.alarm_hour;
    s_state.alarm_minute = s_config.alarm_minute;
    s_state.quiet_hours = s_config.quiet_hours;
    s_state.retro_melody = s_config.retro_melody;
    s_state.alarm_radio = s_config.alarm_radio;
    s_state.autoplay = s_config.autoplay;
    s_state.radio_volume = s_config.volume;
    s_state.eq_mode = s_config.eq_mode;
    s_state.bluetooth_enabled = false;

    const uint8_t cnt =
        s_config.station_count <= watch::kMaxStations ? s_config.station_count : watch::kMaxStations;
    s_state.station_count = cnt;
    s_state.active_station = (cnt > 0U && s_config.active_station < cnt) ? s_config.active_station : 0U;
    if (cnt > 0U && s_browse_station >= cnt) {
        s_browse_station = s_state.active_station;
    }
    s_state.browse_station = s_browse_station;
    for (size_t i = 0; i < watch::kMaxStations; ++i) {
        if (i < cnt) {
            snprintf(s_state.station_names[i], sizeof(s_state.station_names[i]), "%s",
                     s_config.stations[i].name);
        } else {
            s_state.station_names[i][0] = '\0';
        }
    }
}

void sync_runtime_models_into_state() {
    const uint32_t now_ms = millis();
    const auto rsnap = watch::hw::radio_get_snapshot();
    s_state.radio_status = rsnap.status;
    s_state.radio_codec = rsnap.codec;
    s_state.radio_bitrate_kbps = rsnap.bitrate_kbps;
    s_state.radio_sample_hz = rsnap.sample_hz;
    s_state.radio_buffer_pct = rsnap.buffer_pct;
    s_state.radio_vu_level = rsnap.vu_level;
    s_state.radio_bass_level = rsnap.bass_level;
    s_state.radio_treble_level = rsnap.treble_level;
    s_state.radio_volume = s_config.volume;
    s_state.eq_mode = s_config.eq_mode;
    s_state.browse_station = s_browse_station;
    const bool vk_active =
        (s_vol_key_until_ms != 0U) &&
        (static_cast<int32_t>(s_vol_key_until_ms - now_ms) > 0);
    if (!vk_active) s_vol_key_until_ms = 0U;
    s_state.vol_key_mode =
        vk_active && (watch::ui::current_mode() == watch::ui::FaceMode::Radio) && !s_state.aod_active;
    if (rsnap.status == watch::RadioStatus::Playing) {
        if (!s_stream_was_live) {
            s_stream_was_live = true;
            s_stream_started_ms = now_ms;
        }
        s_state.stream_elapsed_s = (now_ms - s_stream_started_ms) / 1000U;
        s_state.marquee_step = now_ms / 333U;
    } else {
        if (rsnap.status == watch::RadioStatus::Stopped ||
            rsnap.status == watch::RadioStatus::Error) {
            s_stream_was_live = false;
            s_state.stream_elapsed_s = 0U;
        }
        s_state.marquee_step = now_ms / 333U;
    }
    snprintf(s_state.radio_title, sizeof(s_state.radio_title), "%s", rsnap.stream_title);
    snprintf(s_state.radio_error, sizeof(s_state.radio_error), "%s", rsnap.error_msg);

    s_state.sleep_timer_idx = s_sleep_timer.preset_idx;
    s_state.sleep_remaining_s =
        static_cast<uint16_t>((s_sleep_timer.remaining_ms + 999U) / 1000U);

    s_state.portal_active = watch::hw::portal_is_active();
    watch::hw::portal_address(s_state.portal_ip, sizeof(s_state.portal_ip));
    if (s_state.portal_active) {
        snprintf(s_state.portal_ssid, sizeof(s_state.portal_ssid), "%s",
                 watch::hw::portal_ssid());
        snprintf(s_state.portal_pass, sizeof(s_state.portal_pass), "%s",
                 watch::hw::portal_password());
        snprintf(s_state.portal_key, sizeof(s_state.portal_key), "%s",
                 watch::hw::portal_setup_key());
    } else {
        s_state.portal_ssid[0] = '\0';
        s_state.portal_pass[0] = '\0';
        s_state.portal_key[0] = '\0';
    }
    watch::copy_recent_logs_to_state(&s_state);
}

void apply_timezone(const char * tz) {
    if (tz == nullptr || tz[0] == '\0') return;
    setenv("TZ", tz, 1);
    tzset();
}

void sync_feedback_config() {
    watch::hw::FeedbackSettings fb{};
    fb.haptic_enabled = s_config.haptic_enabled;
    fb.speaker_enabled = s_config.speaker_enabled;
    fb.hourly_chime = s_config.hourly_chime;
    fb.tilt_wake_enabled = s_config.tilt_wake_enabled;
    fb.radio_volume_pct = s_config.volume;
    watch::hw::apply_feedback_settings(fb);
    sync_config_into_state();
}

void mark_user_activity(uint32_t now_ms) {
    s_last_activity_ms = now_ms;
    watch::hw::set_cpu_mhz(240);
    if (s_state.aod_active) {
        s_state.aod_active = false;
        M5.Display.setBrightness(
            watch::ui::el_backlight_active() ? 255 : s_base_brightness);
        watch::ui::set_state(s_state);
    }
}

void dismiss_ringing(uint32_t now_ms) {
    if (s_state.alarm_ringing) {
        s_state.alarm_ringing = false;
        watch::hw::stop_ui_feedback();
        watch::log_push("Alarm stopped");
    }
    mark_user_activity(now_ms);
}

bool commit_watch_config(const watch::WatchConfig & candidate) {
    if (!watch::hw::save_watch_config(candidate)) {
        watch::log_push("NVS save failed");
        return false;
    }
    s_config = candidate;
    return true;
}

void start_wifi_sync(uint32_t now);

void start_station(uint8_t idx, uint32_t now, bool save_nvs) {
    if (s_boot_health.safe_mode || s_config.station_count == 0U) return;
    if (idx >= s_config.station_count) idx = 0U;
    s_browse_station = idx;
    if (s_config.active_station != idx) {
        if (save_nvs) {
            s_cfg_scratch = s_config;
            s_cfg_scratch.active_station = idx;
            commit_watch_config(s_cfg_scratch);
        } else {
            s_config.active_station = idx;
        }
    }
    sync_config_into_state();
    mark_user_activity(now);
    watch::hw::radio_request_play(
        idx, s_config.stations[idx].name, s_config.stations[idx].url);
    if (watch::has_saved_wifi(s_config) && WiFi.status() != WL_CONNECTED &&
        s_wifi_sync == WifiSyncState::Off) {
        start_wifi_sync(now);
    }
    watch::log_push_fmt("Tune #%u %s", static_cast<unsigned>(idx + 1U),
                        s_config.stations[idx].name);
}

void stop_radio_playback() {
    watch::hw::radio_request_stop();
    watch::log_push("Radio stopped");
}

void toggle_radio_playback(uint32_t now) {
    if (watch::hw::radio_is_active()) {
        stop_radio_playback();
    } else {
        start_station(s_config.active_station, now, false);
    }
}

void step_station_tune(int delta, uint32_t now) {
    if (s_config.station_count == 0U) return;
    const int cnt = static_cast<int>(s_config.station_count);
    int idx = (static_cast<int>(s_config.active_station) + delta) % cnt;
    if (idx < 0) idx += cnt;
    start_station(static_cast<uint8_t>(idx), now, true);
}

void step_browse_cursor(int delta) {
    if (s_config.station_count == 0U) return;
    const int cnt = static_cast<int>(s_config.station_count);
    int idx = (static_cast<int>(s_browse_station) + delta) % cnt;
    if (idx < 0) idx += cnt;
    s_browse_station = static_cast<uint8_t>(idx);
}

void set_volume_debounced(uint8_t new_vol, uint32_t now) {
    const uint8_t clamped = watch::clamp_volume_pct(new_vol);
    if (s_config.volume != clamped) {
        s_config.volume = clamped;
        watch::hw::set_radio_volume_pct(clamped);
        sync_config_into_state();
        s_vol_nvs_dirty = true;
        s_vol_nvs_save_after_ms = now + 650U;
    }
}

void adjust_volume(int delta, bool wrap_by_10) {
    s_cfg_scratch = s_config;
    if (wrap_by_10) {
        int stepped = ((static_cast<int>(s_cfg_scratch.volume) / 10) + 1) * 10;
        if (stepped > 100) stepped = 0;
        s_cfg_scratch.volume = watch::clamp_volume_pct(stepped);
    } else {
        s_cfg_scratch.volume =
            watch::clamp_volume_pct(static_cast<int>(s_cfg_scratch.volume) + delta);
    }
    commit_watch_config(s_cfg_scratch);
    watch::hw::set_radio_volume_pct(s_config.volume);
    sync_config_into_state();
}

void trigger_lcd_test(uint32_t now_ms) {
    mark_user_activity(now_ms);
    watch::ui::set_mode(watch::ui::FaceMode::Radio);
    s_state.lcd_test_active = true;
    s_lcd_test_until_ms = now_ms + kLcdTestMs;
    watch::hw::play_station_chirp();
    watch::log_push("RADIO LCD test");
    sync_runtime_models_into_state();
    watch::ui::set_state(s_state);
}

void on_sntp_time_synced(struct timeval *) {
    s_sntp_packet_received = true;
}

void log_wifi_event(arduino_event_id_t event, arduino_event_info_t info) {
    switch (event) {
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:
        Serial.println("[wifi] associated with access point.");
        break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
        Serial.printf("[wifi] IP=%s\n", WiFi.localIP().toString().c_str());
        watch::log_push_fmt("IP %s", WiFi.localIP().toString().c_str());
        break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
        if (__atomic_load_n(reinterpret_cast<const uint8_t *>(&s_wifi_sync),
                            __ATOMIC_RELAXED) !=
            static_cast<uint8_t>(WifiSyncState::Off)) {
            Serial.printf("[wifi] disconnected; reason=%u\n",
                          static_cast<unsigned>(
                              info.wifi_sta_disconnected.reason));
        }
        break;
    default:
        break;
    }
}

void set_wifi_sync_state(WifiSyncState next) {
    __atomic_store_n(reinterpret_cast<uint8_t *>(&s_wifi_sync),
                     static_cast<uint8_t>(next), __ATOMIC_RELAXED);
}

void force_wifi_ps(bool enable_sleep) {
    WiFi.setSleep(enable_sleep);
    if ((WiFi.getMode() & WIFI_MODE_STA) != 0) {
        esp_wifi_set_ps(enable_sleep ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
    }
    s_wifi_nosleep_active = !enable_sleep;
}

void cancel_wifi_scan_if_running() {
    if (s_wifi_sync == WifiSyncState::Scanning) {
        WiFi.scanDelete();
        set_wifi_sync_state(WifiSyncState::Off);
    }
}

void build_fallback_wifi_candidates() {
    watch::normalize_wifi_networks(&s_config);
    s_wifi_candidate_count = 0U;
    s_wifi_candidate_pos = 0U;
    if (s_config.wifi_network_count == 0U) return;
    if (s_last_connected_wifi_idx >= 0 &&
        static_cast<uint8_t>(s_last_connected_wifi_idx) < s_config.wifi_network_count) {
        s_wifi_candidates[s_wifi_candidate_count++] =
            static_cast<uint8_t>(s_last_connected_wifi_idx);
    }
    for (uint8_t i = 0U; i < s_config.wifi_network_count; ++i) {
        if (s_last_connected_wifi_idx >= 0 &&
            i == static_cast<uint8_t>(s_last_connected_wifi_idx)) {
            continue;
        }
        s_wifi_candidates[s_wifi_candidate_count++] = i;
    }
}

void begin_wifi_candidate_connect(uint32_t now, uint8_t pos) {
    if (pos >= s_wifi_candidate_count) return;
    const uint8_t idx = s_wifi_candidates[pos];
    if (idx >= s_config.wifi_network_count) return;
    s_wifi_candidate_pos = pos;
    s_wifi_state_since_ms = now;
    set_wifi_sync_state(WifiSyncState::Connecting);
    s_ntp_requested = false;
    s_sntp_packet_received = false;
    s_rtc_synced = false;
    WiFi.mode(watch::hw::portal_softap_active() ? WIFI_AP_STA : WIFI_STA);
    force_wifi_ps(false);  // Disable DTIM modem sleep while linking/streaming.
    WiFi.begin(s_config.wifi_networks[idx].ssid, s_config.wifi_networks[idx].password);
    esp_wifi_set_ps(WIFI_PS_NONE);
    Serial.printf("[wifi] connecting (%u/%u) to '%s'...\n",
                  static_cast<unsigned>(pos + 1U),
                  static_cast<unsigned>(s_wifi_candidate_count),
                  s_config.wifi_networks[idx].ssid);
    watch::log_push_fmt("WiFi try %u/%u",
                        static_cast<unsigned>(pos + 1U),
                        static_cast<unsigned>(s_wifi_candidate_count));
}

void stop_station_radio() {
    if (sntp_enabled()) {
        sntp_stop();
    }
    if (s_wifi_sync == WifiSyncState::Scanning) {
        WiFi.scanDelete();
    }
    WiFi.disconnect(true, true);
    if (!watch::hw::portal_softap_active()) {
        WiFi.mode(WIFI_OFF);
    }
    set_wifi_sync_state(WifiSyncState::Off);
    s_ntp_requested = false;
    s_sntp_packet_received = false;
    s_wifi_nosleep_active = false;
    s_state.wifi_connected = false;
    s_state.wifi_rssi = 0;
    s_state.wifi_ssid[0] = '\0';
}

void reconcile_wifi_after_portal_close(uint32_t now) {
    if (s_boot_health.safe_mode || !watch::has_saved_wifi(s_config)) {
        stop_station_radio();
        return;
    }
    if (!watch::hw::radio_wants_wifi() && s_wifi_sync == WifiSyncState::Off &&
        !s_force_wifi_sync_now && (now - s_last_wifi_sync_ms < kWifiSyncIntervalMs)) {
        stop_station_radio();
    } else if ((WiFi.getMode() & WIFI_MODE_STA) != 0) {
        esp_wifi_set_ps(WIFI_PS_NONE);
    }
}

void start_wifi_sync(uint32_t now) {
    if (!s_wifi_listener_registered) {
        WiFi.onEvent(log_wifi_event);
        s_wifi_listener_registered = true;
    }
    s_force_wifi_sync_now = false;
    watch::normalize_wifi_networks(&s_config);
    if (s_boot_health.safe_mode || !watch::has_saved_wifi(s_config)) {
        stop_station_radio();
        return;
    }
    s_last_wifi_sync_ms = now;
    s_wifi_state_since_ms = now;
    s_ntp_requested = false;
    s_sntp_packet_received = false;
    s_rtc_synced = false;
    if (s_config.wifi_network_count > 1U && !watch::hw::portal_softap_active()) {
        s_wifi_candidate_count = 0U;
        s_wifi_candidate_pos = 0U;
        WiFi.mode(WIFI_STA);
        WiFi.disconnect(false, false);
        set_wifi_sync_state(WifiSyncState::Scanning);
        const int scan_ret = WiFi.scanNetworks(/*async=*/true, /*show_hidden=*/false,
                                               /*passive=*/false, /*max_ms_per_chan=*/120);
        if (scan_ret == WIFI_SCAN_FAILED) {
            Serial.println("[wifi] async scan failed; falling back to saved order.");
            watch::log_push("WiFi scan fail");
            build_fallback_wifi_candidates();
            begin_wifi_candidate_connect(now, 0U);
            return;
        }
        Serial.printf("[wifi] scanning %u saved networks...\n",
                      static_cast<unsigned>(s_config.wifi_network_count));
        watch::log_push("WiFi scan...");
        return;
    }
    build_fallback_wifi_candidates();
    begin_wifi_candidate_connect(now, 0U);
}

bool read_clock(watch::State * state);

void update_network(uint32_t now) {
    if (s_boot_health.safe_mode || !watch::has_saved_wifi(s_config)) {
        if (watch::hw::radio_is_active()) {
            watch::hw::radio_request_stop();
        }
        if (s_wifi_sync != WifiSyncState::Off ||
            (WiFi.getMode() & WIFI_MODE_STA) != 0) {
            stop_station_radio();
        } else {
            s_state.wifi_connected = false;
            s_state.wifi_rssi = 0;
            s_state.wifi_ssid[0] = '\0';
        }
        return;
    }

    const bool radio_needs_wifi = watch::hw::radio_wants_wifi();
    if (s_wifi_sync == WifiSyncState::Off) {
        if (radio_needs_wifi || s_force_wifi_sync_now ||
            (now - s_last_wifi_sync_ms >= kWifiSyncIntervalMs)) {
            start_wifi_sync(now);
        }
        return;
    }

    if (s_wifi_sync == WifiSyncState::Scanning) {
        if (watch::hw::portal_softap_active()) {
            cancel_wifi_scan_if_running();
            build_fallback_wifi_candidates();
            begin_wifi_candidate_connect(now, 0U);
            return;
        }
        const int n = WiFi.scanComplete();
        if (n == WIFI_SCAN_RUNNING) {
            if (now - s_wifi_state_since_ms >= kWifiScanTimeoutMs) {
                Serial.println("[wifi] scan timeout; falling back to saved order.");
                WiFi.scanDelete();
                build_fallback_wifi_candidates();
                begin_wifi_candidate_connect(now, 0U);
            }
            return;
        }
        if (n < 0) {
            Serial.printf("[wifi] scan error=%d; falling back to saved order.\n", n);
            WiFi.scanDelete();
            build_fallback_wifi_candidates();
            begin_wifi_candidate_connect(now, 0U);
            return;
        }
        size_t scanned_count = 0U;
        for (int i = 0; i < n; ++i) {
            const String ss = WiFi.SSID(i);
            if (ss.length() == 0U || ss.length() > 32U) continue;
            const int32_t rssi = WiFi.RSSI(i);
            bool found_dup = false;
            for (size_t j = 0U; j < scanned_count; ++j) {
                if (strcmp(s_wifi_scan_results[j].ssid, ss.c_str()) == 0) {
                    if (rssi > s_wifi_scan_results[j].rssi) s_wifi_scan_results[j].rssi = rssi;
                    found_dup = true;
                    break;
                }
            }
            if (!found_dup && scanned_count < 32U) {
                snprintf(s_wifi_scan_results[scanned_count].ssid,
                         sizeof(s_wifi_scan_results[scanned_count].ssid), "%s", ss.c_str());
                s_wifi_scan_results[scanned_count].rssi = rssi;
                ++scanned_count;
            }
        }
        WiFi.scanDelete();
        s_wifi_candidate_count = static_cast<uint8_t>(
            watch::rank_matching_wifi_networks(
                s_config, s_wifi_scan_results, scanned_count,
                s_wifi_candidates, nullptr, watch::kMaxWifiNetworks));
        s_wifi_candidate_pos = 0U;
        if (s_wifi_candidate_count == 0U) {
            Serial.printf("[wifi] %u APs seen; 0 saved in range.\n",
                          static_cast<unsigned>(scanned_count));
            watch::log_push("WiFi: 0 saved in range");
            if (radio_needs_wifi) {
                build_fallback_wifi_candidates();
                begin_wifi_candidate_connect(now, 0U);
            } else if (!watch::hw::portal_is_active()) {
                stop_station_radio();
            }
            return;
        }
        Serial.printf("[wifi] %u/%u saved networks in range; trying strongest.\n",
                      static_cast<unsigned>(s_wifi_candidate_count),
                      static_cast<unsigned>(s_config.wifi_network_count));
        begin_wifi_candidate_connect(now, 0U);
        return;
    }

    if (WiFi.status() == WL_CONNECTED) {
        s_state.wifi_connected = true;
        if (s_last_rssi_ms == 0U || (now - s_last_rssi_ms >= kRssiPollMs)) {
            s_last_rssi_ms = now;
            s_state.wifi_rssi = static_cast<int8_t>(WiFi.RSSI());
        }
        const bool need_nosleep =
            radio_needs_wifi || watch::hw::radio_is_active() || watch::hw::portal_is_active();
        if (need_nosleep != s_wifi_nosleep_active) {
            force_wifi_ps(!need_nosleep);
        } else if (need_nosleep) {
            wifi_ps_type_t cur_ps = WIFI_PS_NONE;
            if ((WiFi.getMode() & WIFI_MODE_STA) != 0 &&
                esp_wifi_get_ps(&cur_ps) == ESP_OK && cur_ps != WIFI_PS_NONE) {
                esp_wifi_set_ps(WIFI_PS_NONE);
            }
        }
        if (s_wifi_sync == WifiSyncState::Connecting) {
            set_wifi_sync_state(WifiSyncState::Syncing);
            s_wifi_state_since_ms = now;
            if (s_wifi_candidate_pos < s_wifi_candidate_count) {
                const uint8_t idx = s_wifi_candidates[s_wifi_candidate_pos];
                if (idx < s_config.wifi_network_count) {
                    s_last_connected_wifi_idx = static_cast<int8_t>(idx);
                    snprintf(s_state.wifi_ssid, sizeof(s_state.wifi_ssid), "%s",
                             s_config.wifi_networks[idx].ssid);
                }
            }
            if (need_nosleep) {
                esp_wifi_set_ps(WIFI_PS_NONE);
            }
            watch::log_push("WiFi connected");
        }
        if (!s_ntp_requested) {
            sntp_set_time_sync_notification_cb(on_sntp_time_synced);
            configTzTime(s_config.timezone, "pool.ntp.org", "time.cloudflare.com");
            s_ntp_requested = true;
        }
        if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
            s_sntp_packet_received = true;
        }
        const bool ntp_done =
            s_sntp_packet_received || (now - s_wifi_state_since_ms >= kNtpSettleWaitMs);
        if (ntp_done && !radio_needs_wifi && !watch::hw::portal_is_active()) {
            read_clock(&s_state);
            sync_runtime_models_into_state();
            watch::ui::set_state(s_state);
            Serial.printf("[wifi] sync done (ntp=%s); radio sleeping for 5 min.\n",
                          s_sntp_packet_received ? "ok" : "timeout");
            watch::log_push("WiFi sleep (5m)");
            stop_station_radio();
        }
    } else {
        s_state.wifi_connected = false;
        s_state.wifi_rssi = 0;
        s_state.wifi_ssid[0] = '\0';
        const uint32_t connect_timeout_ms =
            (s_wifi_candidate_count > 1U) ? kWifiMultiConnectTimeoutMs
                                          : kWifiConnectTimeoutMs;
        if (!watch::hw::portal_is_active() &&
            (now - s_wifi_state_since_ms >= connect_timeout_ms)) {
            if (static_cast<uint8_t>(s_wifi_candidate_pos + 1U) <
                s_wifi_candidate_count) {
                Serial.println("[wifi] candidate timeout; trying next saved network.");
                WiFi.disconnect(false, false);
                begin_wifi_candidate_connect(
                    now, static_cast<uint8_t>(s_wifi_candidate_pos + 1U));
            } else if (radio_needs_wifi) {
                Serial.println("[wifi] all candidates timed out; retrying scan/connect.");
                s_wifi_state_since_ms = now;
                start_wifi_sync(now);
            } else {
                Serial.println("[wifi] connect timeout; radio sleeping for 5 min.");
                watch::log_push("WiFi timeout (5m)");
                stop_station_radio();
            }
        }
    }
}

void reconcile_rtc_on_boot(const char * tz_str) {
    if (!M5.Rtc.isEnabled() || watch::hw::rtc_time_is_utc()) {
        return;
    }
    m5::rtc_datetime_t rtc;
    if (!M5.Rtc.getDateTime(&rtc) || !rtc.isValid() ||
        rtc.date.year < 2020 ||
        !watch::valid_date(rtc.date.year, rtc.date.month, rtc.date.date) ||
        !watch::valid_time(rtc.time.hours, rtc.time.minutes,
                           rtc.time.seconds)) {
        return;
    }
    const int64_t utc_epoch = watch::rtc_fields_to_utc_epoch(
        rtc.date.year, rtc.date.month, rtc.date.date,
        rtc.time.hours, rtc.time.minutes, rtc.time.seconds,
        false, tz_str);
    timeval tv{};
    tv.tv_sec = static_cast<time_t>(utc_epoch);
    tv.tv_usec = 0;
    settimeofday(&tv, nullptr);

    struct tm utc_tm {};
    const time_t utc_sec = static_cast<time_t>(utc_epoch);
    gmtime_r(&utc_sec, &utc_tm);
    if (M5.Rtc.setDateTime(&utc_tm)) {
        watch::hw::set_rtc_time_is_utc(true);
        watch::log_push("RTC migrated->UTC");
    }
}

bool read_clock(watch::State * state) {
    if (state == nullptr) return false;
    time_t now_epoch = time(nullptr);
    struct tm local {};
    localtime_r(&now_epoch, &local);

    if (local.tm_year + 1900 < 2020 && M5.Rtc.isEnabled()) {
        m5::rtc_datetime_t rtc;
        if (M5.Rtc.getDateTime(&rtc) && rtc.isValid() &&
            rtc.date.year >= 2020 &&
            watch::valid_date(rtc.date.year, rtc.date.month, rtc.date.date) &&
            watch::valid_time(rtc.time.hours, rtc.time.minutes,
                              rtc.time.seconds)) {
            const bool rtc_is_utc = watch::hw::rtc_time_is_utc();
            const int64_t rtc_epoch = watch::rtc_fields_to_utc_epoch(
                rtc.date.year, rtc.date.month, rtc.date.date,
                rtc.time.hours, rtc.time.minutes, rtc.time.seconds,
                rtc_is_utc, s_config.timezone);
            timeval tv{};
            tv.tv_sec = static_cast<time_t>(rtc_epoch);
            tv.tv_usec = 0;
            settimeofday(&tv, nullptr);
            if (!rtc_is_utc) {
                struct tm utc_tm {};
                const time_t utc_sec = static_cast<time_t>(rtc_epoch);
                gmtime_r(&utc_sec, &utc_tm);
                if (M5.Rtc.setDateTime(&utc_tm)) {
                    watch::hw::set_rtc_time_is_utc(true);
                }
            }
            now_epoch = time(nullptr);
            localtime_r(&now_epoch, &local);
        }
    }

    if (local.tm_year + 1900 >= 2020) {
        if (s_sntp_packet_received && !s_rtc_synced && M5.Rtc.isEnabled()) {
            struct tm utc {};
            gmtime_r(&now_epoch, &utc);
            if (M5.Rtc.setDateTime(&utc)) {
                s_rtc_synced = true;
                watch::hw::set_rtc_time_is_utc(true);
            }
        }
        s_last_utc_epoch = static_cast<int64_t>(now_epoch);
        state->time_valid = true;
        state->hour = static_cast<uint8_t>(local.tm_hour);
        state->minute = static_cast<uint8_t>(local.tm_min);
        state->second = static_cast<uint8_t>(local.tm_sec);
        state->weekday = static_cast<uint8_t>(local.tm_wday);
        state->year = static_cast<uint16_t>(local.tm_year + 1900);
        state->month = static_cast<uint8_t>(local.tm_mon + 1);
        state->day = static_cast<uint8_t>(local.tm_mday);
        return true;
    }

    state->time_valid = false;
    return false;
}

void cycle_eq_profile() {
    s_cfg_scratch = s_config;
    s_cfg_scratch.eq_mode = watch::next_eq_mode(s_cfg_scratch.eq_mode);
    commit_watch_config(s_cfg_scratch);
    watch::hw::radio_set_eq_mode(s_config.eq_mode);
    sync_config_into_state();
    watch::log_push_fmt("EQ: %s", watch::radio_eq_label(s_config.eq_mode));
}

void on_watch_touch(watch::ui::TouchAction act, int32_t value) {
    const uint32_t now = millis();
    mark_user_activity(now);
    const auto mode = watch::ui::current_mode();
    switch (act) {
    case watch::ui::TouchAction::None:
        watch::hw::play_key_chirp();
        sync_runtime_models_into_state();
        watch::ui::set_state(s_state);
        return;
    case watch::ui::TouchAction::PrevStation:
        step_station_tune(-1, now);
        watch::hw::play_station_chirp();
        break;
    case watch::ui::TouchAction::Play:
        start_station(s_config.active_station, now, false);
        watch::hw::play_station_chirp();
        break;
    case watch::ui::TouchAction::Stop:
        stop_radio_playback();
        watch::hw::play_key_chirp();
        break;
    case watch::ui::TouchAction::NextStation:
        if (mode == watch::ui::FaceMode::System) {
            s_state.sys_subpage = static_cast<uint8_t>((s_state.sys_subpage + 1U) % 3U);
            watch::hw::play_key_chirp();
        } else if (mode == watch::ui::FaceMode::Presets) {
            start_station(s_browse_station, now, true);
            watch::ui::set_mode(watch::ui::FaceMode::Radio);
            watch::hw::play_station_chirp();
        } else {
            step_station_tune(1, now);
            watch::hw::play_station_chirp();
        }
        break;
    case watch::ui::TouchAction::TogglePlaylist:
        if (mode == watch::ui::FaceMode::Presets) {
            watch::ui::set_mode(watch::ui::FaceMode::Radio);
        } else {
            s_browse_station = s_config.active_station;
            watch::ui::set_mode(watch::ui::FaceMode::Presets);
        }
        watch::hw::play_key_chirp();
        break;
    case watch::ui::TouchAction::CycleEq:
        cycle_eq_profile();
        watch::hw::play_key_chirp();
        break;
    case watch::ui::TouchAction::SelectStationOffset: {
        const uint8_t cnt =
            s_config.station_count <= watch::kMaxStations ? s_config.station_count : watch::kMaxStations;
        if (cnt > 0U) {
            const uint8_t sel = s_browse_station < cnt ? s_browse_station : 0U;
            uint8_t start = 0U;
            if (cnt > 5U && sel >= 2U) {
                start = static_cast<uint8_t>(sel - 2U);
                if (start + 5U > cnt) start = static_cast<uint8_t>(cnt - 5U);
            }
            const uint8_t target = static_cast<uint8_t>(start + value);
            if (target < cnt) {
                start_station(target, now, true);
                watch::ui::set_mode(watch::ui::FaceMode::Radio);
                watch::hw::play_station_chirp();
            }
        }
        break;
    }
    case watch::ui::TouchAction::SetVolumePct:
        set_volume_debounced(static_cast<uint8_t>(watch::clamp_volume_pct(value)), now);
        break;
    case watch::ui::TouchAction::VolDown:
        set_volume_debounced(
            static_cast<uint8_t>(s_config.volume >= 5U ? s_config.volume - 5U : 0U), now);
        if (s_vol_key_until_ms != 0U) s_vol_key_until_ms = now + kVolKeyTimeoutMs;
        watch::hw::play_key_chirp();
        break;
    case watch::ui::TouchAction::VolUp:
        set_volume_debounced(
            static_cast<uint8_t>(s_config.volume <= 95U ? s_config.volume + 5U : 100U), now);
        if (s_vol_key_until_ms != 0U) s_vol_key_until_ms = now + kVolKeyTimeoutMs;
        watch::hw::play_key_chirp();
        break;
    case watch::ui::TouchAction::ToggleVolKeys:
        if (mode == watch::ui::FaceMode::Radio) {
            const bool active =
                (s_vol_key_until_ms != 0U) &&
                (static_cast<int32_t>(s_vol_key_until_ms - now) > 0);
            s_vol_key_until_ms = active ? 0U : (now + kVolKeyTimeoutMs);
            watch::hw::play_key_chirp();
        }
        break;
    case watch::ui::TouchAction::ToggleSystem:
        s_vol_key_until_ms = 0U;
        watch::ui::set_mode(mode == watch::ui::FaceMode::System
                                ? watch::ui::FaceMode::Radio
                                : watch::ui::FaceMode::System);
        watch::hw::play_key_chirp();
        break;
    }
    sync_runtime_models_into_state();
    watch::ui::set_state(s_state);
}

void handle_buttons(uint32_t now) {
    static bool s_btna_consumed_on_press = false;
    static bool s_btnb_consumed_on_press = false;
    if (s_consume_btnb_on_wake) {
        s_btnb_consumed_on_press = true;
        s_consume_btnb_on_wake = false;
    }
    const bool any_edge =
        M5.BtnA.wasPressed() || M5.BtnA.wasHold() || M5.BtnA.wasReleased() ||
        M5.BtnB.wasPressed() || M5.BtnB.wasHold() || M5.BtnB.wasReleased() ||
        M5.Touch.getDetail().wasPressed();
    if (!any_edge) return;

    const bool was_aod = s_state.aod_active;
    mark_user_activity(now);
    const bool vol_keys =
        (watch::ui::current_mode() == watch::ui::FaceMode::Radio) &&
        !was_aod &&
        (s_vol_key_until_ms != 0U) &&
        (static_cast<int32_t>(s_vol_key_until_ms - now) > 0);

    if (M5.BtnA.wasPressed()) {
        s_btna_consumed_on_press = false;
        if (was_aod) {
            s_btna_consumed_on_press = true;
            watch::hw::play_key_chirp();
            sync_runtime_models_into_state();
            watch::ui::set_state(s_state);
            return;
        }
    }
    if (M5.BtnA.wasHold() && !s_btna_consumed_on_press) {
        s_btna_consumed_on_press = true;
        s_vol_key_until_ms = 0U;
        const auto m = watch::ui::current_mode();
        watch::ui::set_mode(m == watch::ui::FaceMode::System
                                ? watch::ui::FaceMode::Radio
                                : watch::ui::FaceMode::System);
        watch::hw::play_key_chirp();
        sync_runtime_models_into_state();
        watch::ui::set_state(s_state);
    }
    if (M5.BtnA.wasReleased() && !M5.BtnA.wasReleasedAfterHold() &&
        !s_btna_consumed_on_press) {
        if (vol_keys) {
            set_volume_debounced(
                static_cast<uint8_t>(s_config.volume >= 5U ? s_config.volume - 5U : 0U), now);
            s_vol_key_until_ms = now + kVolKeyTimeoutMs;
        } else {
            s_vol_key_until_ms = 0U;
            watch::ui::cycle_mode();  // Radio <-> Presets (Full Winamp Playlist).
            if (watch::ui::current_mode() == watch::ui::FaceMode::Presets) {
                s_browse_station = s_config.active_station;
            }
        }
        watch::hw::play_key_chirp();
        sync_runtime_models_into_state();
        watch::ui::set_state(s_state);
    }
    if (M5.BtnA.wasReleased()) {
        s_btna_consumed_on_press = false;
    }

    if (M5.BtnB.wasPressed()) {
        s_btnb_consumed_on_press = false;
        if (was_aod) {
            s_btnb_consumed_on_press = true;
            watch::hw::play_key_chirp();
            sync_runtime_models_into_state();
            watch::ui::set_state(s_state);
            return;
        }
    }

    const bool b_hold = M5.BtnB.wasHold() && !s_btnb_consumed_on_press;
    const bool b_short_release =
        M5.BtnB.wasReleased() && !M5.BtnB.wasReleasedAfterHold() &&
        !s_btnb_consumed_on_press;
    const auto mode = watch::ui::current_mode();
    if (mode == watch::ui::FaceMode::Radio) {
        if (b_hold) {
            s_btnb_consumed_on_press = true;
            s_vol_key_until_ms = 0U;
            toggle_radio_playback(now);
            watch::hw::play_key_chirp();
            sync_runtime_models_into_state();
            watch::ui::set_state(s_state);
        } else if (b_short_release) {
            if (vol_keys) {
                set_volume_debounced(
                    static_cast<uint8_t>(s_config.volume <= 95U ? s_config.volume + 5U : 100U), now);
                s_vol_key_until_ms = now + kVolKeyTimeoutMs;
                watch::hw::play_key_chirp();
            } else {
                step_station_tune(1, now);  // Right button switches directly to next station.
                watch::hw::play_station_chirp();
            }
            sync_runtime_models_into_state();
            watch::ui::set_state(s_state);
        }
    } else if (mode == watch::ui::FaceMode::Presets) {
        if (b_hold) {
            s_btnb_consumed_on_press = true;
            start_station(s_browse_station, now, true);
            watch::ui::set_mode(watch::ui::FaceMode::Radio);
            watch::hw::play_station_chirp();
            sync_runtime_models_into_state();
            watch::ui::set_state(s_state);
        } else if (b_short_release) {
            step_browse_cursor(1);
            watch::hw::play_key_chirp();
            sync_runtime_models_into_state();
            watch::ui::set_state(s_state);
        }
    } else if (mode == watch::ui::FaceMode::System) {
        if (b_hold) {
            s_btnb_consumed_on_press = true;
            if (s_state.sys_subpage == 0U) {
                s_cfg_scratch = s_config;
                s_cfg_scratch.speaker_enabled = !s_cfg_scratch.speaker_enabled;
                if (commit_watch_config(s_cfg_scratch)) {
                    sync_feedback_config();
                    watch::log_push(s_config.speaker_enabled ? "Chirps ON" : "Chirps MUTED");
                }
                watch::hw::trigger_haptic_pulse(35);
                if (s_config.speaker_enabled) watch::hw::play_key_chirp();
            } else if (s_state.sys_subpage == 1U) {
                watch::log_clear();
                watch::log_push("Logs cleared");
                watch::hw::play_key_chirp();
            } else {
                if (watch::hw::portal_is_active()) {
                    watch::hw::stop_portal();
                    reconcile_wifi_after_portal_close(now);
                } else {
                    cancel_wifi_scan_if_running();
                    if (watch::hw::radio_is_active()) {
                        watch::hw::radio_wait_stopped(1500);
                        watch::log_push("Radio stopped");
                    }
                    watch::hw::start_portal(true);
                }
                watch::hw::play_key_chirp();
            }
            sync_runtime_models_into_state();
            watch::ui::set_state(s_state);
        } else if (b_short_release) {
            s_state.sys_subpage = static_cast<uint8_t>((s_state.sys_subpage + 1U) % 3U);
            watch::hw::play_key_chirp();
            sync_runtime_models_into_state();
            watch::ui::set_state(s_state);
        }
    }

    if (M5.BtnB.wasReleased()) {
        s_btnb_consumed_on_press = false;
    }
}

void apply_portal_events(const watch::hw::PortalEvents& ev, uint32_t now) {
    bool refresh = false;
    for (uint8_t i = 0; i < ev.action_count; ++i) {
        const auto act = ev.actions[i];
        switch (act) {
        case watch::hw::PortalAction::ResetConfig: {
            apply_timezone(s_config.timezone);
            read_clock(&s_state);
            s_browse_station = s_config.active_station;
            sync_config_into_state();
            sync_feedback_config();
            if (!watch::has_saved_wifi(s_config)) {
                s_last_connected_wifi_idx = -1;
                watch::hw::radio_wait_stopped(1500);
                stop_station_radio();
            } else {
                const bool was_playing = watch::hw::radio_is_active();
                if (was_playing) {
                    watch::hw::radio_wait_stopped(1500);
                }
                if (s_wifi_sync != WifiSyncState::Off) {
                    stop_station_radio();
                }
                s_last_connected_wifi_idx = -1;
                s_force_wifi_sync_now = true;
                start_wifi_sync(now);
                if (was_playing) {
                    start_station(s_config.active_station, now, false);
                }
            }
            watch::log_push("Config reset NVS");
            refresh = true;
            break;
        }
        case watch::hw::PortalAction::ApplyConfig: {
            apply_timezone(s_config.timezone);
            read_clock(&s_state);
            sync_config_into_state();
            if (ev.feedback_changed) {
                sync_feedback_config();
            }
            bool station_restarted = false;
            if (ev.ssid_cleared || !watch::has_saved_wifi(s_config)) {
                s_last_connected_wifi_idx = -1;
                watch::hw::radio_wait_stopped(1500);
                stop_station_radio();
            } else if (ev.network_changed) {
                const bool was_playing = watch::hw::radio_is_active();
                s_last_connected_wifi_idx = -1;
                if (s_wifi_sync != WifiSyncState::Off) {
                    if (was_playing) {
                        watch::hw::radio_wait_stopped(1500);
                    }
                    stop_station_radio();
                    s_force_wifi_sync_now = true;
                    start_wifi_sync(now);
                    if (was_playing) {
                        start_station(s_config.active_station, now, false);
                        station_restarted = true;
                    }
                } else {
                    s_force_wifi_sync_now = true;
                    start_wifi_sync(now);
                }
            }
            if (ev.station_changed && !station_restarted &&
                watch::hw::radio_is_active()) {
                start_station(s_config.active_station, now, false);
            }
            refresh = true;
            break;
        }
        case watch::hw::PortalAction::EraseCoredump:
            s_state.coredump_present = false;
            s_boot_health.coredump_present = false;
            s_boot_health.coredump_summary[0] = '\0';
            watch::log_push("Coredump erased");
            refresh = true;
            break;
        case watch::hw::PortalAction::PortalOn:
            cancel_wifi_scan_if_running();
            if (watch::hw::radio_is_active()) {
                watch::hw::radio_wait_stopped(1500);
                watch::log_push("Radio stopped");
            }
            watch::hw::start_portal(true);
            refresh = true;
            break;
        case watch::hw::PortalAction::PortalOff:
            watch::hw::stop_portal();
            reconcile_wifi_after_portal_close(now);
            refresh = true;
            break;
        case watch::hw::PortalAction::TestBeep:
            watch::hw::trigger_tone(3800, 90);
            mark_user_activity(now);
            break;
        case watch::hw::PortalAction::TestHaptic:
            watch::hw::trigger_haptic_pulse(70, 220);
            mark_user_activity(now);
            break;
        case watch::hw::PortalAction::ToggleEl:
            watch::ui::toggle_el_backlight();
            mark_user_activity(now);
            refresh = true;
            break;
        case watch::hw::PortalAction::CycleMode:
            watch::ui::cycle_mode();
            if (watch::ui::current_mode() == watch::ui::FaceMode::Presets) {
                s_browse_station = s_config.active_station;
            }
            mark_user_activity(now);
            refresh = true;
            break;
        case watch::hw::PortalAction::RadioToggle:
            toggle_radio_playback(now);
            mark_user_activity(now);
            refresh = true;
            break;
        case watch::hw::PortalAction::RadioNext:
            step_station_tune(1, now);
            mark_user_activity(now);
            refresh = true;
            break;
        case watch::hw::PortalAction::RadioPrev:
            step_station_tune(-1, now);
            mark_user_activity(now);
            refresh = true;
            break;
        case watch::hw::PortalAction::RadioTune:
            start_station(s_config.active_station, now, false);
            mark_user_activity(now);
            refresh = true;
            break;
        case watch::hw::PortalAction::VolumeUp:
            adjust_volume(5, false);
            mark_user_activity(now);
            refresh = true;
            break;
        case watch::hw::PortalAction::VolumeDown:
            adjust_volume(-5, false);
            mark_user_activity(now);
            refresh = true;
            break;
        case watch::hw::PortalAction::SleepCycle:
            watch::sleep_timer_cycle(&s_sleep_timer);
            mark_user_activity(now);
            refresh = true;
            break;
        case watch::hw::PortalAction::ResetSteps:
            watch::hw::reset_step_count();
            s_state.step_count = 0;
            refresh = true;
            break;
        case watch::hw::PortalAction::LcdTest:
            trigger_lcd_test(now);
            break;
        case watch::hw::PortalAction::AlarmToggle:
        case watch::hw::PortalAction::AlarmHour:
        case watch::hw::PortalAction::AlarmMin:
        case watch::hw::PortalAction::AlarmRadioToggle:
            sync_config_into_state();
            mark_user_activity(now);
            refresh = true;
            break;
#if STOPWATCH_BENCH
        case watch::hw::PortalAction::ResetPerf:
            watch::bench::reset();
            break;
        case watch::hw::PortalAction::BenchModeRadio:
            s_bench_freeze_ui = false;
            watch::ui::set_mode(watch::ui::FaceMode::Radio);
            watch::ui::set_el_backlight(false);
            mark_user_activity(now);
            refresh = true;
            break;
        case watch::hw::PortalAction::BenchFreezeUi:
            s_bench_freeze_ui = true;
            break;
        case watch::hw::PortalAction::BenchUnfreezeUi:
            s_bench_freeze_ui = false;
            mark_user_activity(now);
            refresh = true;
            break;
#endif
        }
    }
    if (refresh) {
        sync_runtime_models_into_state();
        watch::ui::set_state(s_state);
    }
}

void maybe_sleep_on_battery(uint32_t now) {
    if (s_config.sleep_timeout_s == 0U) return;
    if (static_cast<int32_t>(now - s_sleep_retry_after_ms) < 0) return;
    if (watch::hw::radio_is_active() || s_state.alarm_ringing ||
        s_wifi_sync != WifiSyncState::Off) {
        return;
    }
    if (watch::hw::portal_is_active() || watch::ui::el_backlight_active()) return;
    if (now - s_last_activity_ms <
        static_cast<uint32_t>(s_config.sleep_timeout_s) * 1000UL) {
        return;
    }

    const uint32_t wake_s = 0U;
    const uint8_t restore_brightness =
        s_state.aod_active ? 28U : s_base_brightness;
    const auto wake =
        watch::hw::enter_battery_light_sleep(restore_brightness, wake_s);
    if (wake == watch::hw::WakeCause::None) {
        s_sleep_retry_after_ms = now + 5000U;
        return;
    }

    const uint32_t wake_ms = millis();
    s_last_loop_ms = wake_ms;
    s_last_lv_tick_ms = wake_ms;
    s_last_ui_ms = wake_ms;
    s_last_power_poll_ms = wake_ms;
    s_woke_or_rejected_this_loop = true;

    M5.update();
    read_clock(&s_state);
    watch::hw::sample_power_and_memory(&s_state);

    if (wake == watch::hw::WakeCause::Rejected) {
        s_sleep_retry_after_ms = wake_ms + 5000U;
        watch::log_push("Sleep rejected; awake");
        sync_runtime_models_into_state();
        watch::ui::set_state(s_state);
        return;
    }

    if (wake == watch::hw::WakeCause::Button) {
        s_state.aod_active = false;
        mark_user_activity(wake_ms);
        s_consume_btnb_on_wake = M5.BtnB.isPressed();
        watch::log_push("Woke from sleep");
    } else {
        s_sleep_retry_after_ms = wake_ms + 2000U;
        watch::log_push("Woke from sleep");
    }
    sync_runtime_models_into_state();
    watch::ui::set_state(s_state);
}

}  // namespace

void setup() {
    Serial.setRxBufferSize(6144);
    Serial.setTxBufferSize(6144);
    Serial.begin(115200);
    s_boot_ms = millis();
    const esp_reset_reason_t reset_reason = esp_reset_reason();
    s_boot_health = watch::hw::begin_storage(reset_reason);
    watch::hw::load_watch_config(&s_config);
    apply_timezone(s_config.timezone);
    watch::sleep_timer_init(&s_sleep_timer, 0);
    s_browse_station = s_config.active_station;

    s_state.safe_mode = s_boot_health.safe_mode;
    s_state.coredump_present = s_boot_health.coredump_present;
    s_state.boot_strikes = s_boot_health.boot_strikes;
    sync_config_into_state();
    watch::log_push_fmt("Boot %s s=%u", reset_reason_name(reset_reason),
                        static_cast<unsigned>(s_boot_health.boot_strikes));

    Serial.printf("[boot] reset_reason=%s (%d), strikes=%u, safe_mode=%s, coredump=%s\n",
                  reset_reason_name(reset_reason),
                  static_cast<int>(reset_reason),
                  static_cast<unsigned>(s_boot_health.boot_strikes),
                  s_boot_health.safe_mode ? "YES" : "no",
                  s_boot_health.coredump_present ? s_boot_health.coredump_summary : "none");
    if (s_boot_health.coredump_present) {
        watch::log_push(s_boot_health.coredump_summary);
    }

    if (!watch::hw::begin_display()) {
        Serial.println("Display setup failed; stopping before UI startup.");
        while (true) delay(1000);
    }
    apply_timezone(s_config.timezone);
    reconcile_rtc_on_boot(s_config.timezone);

    M5.BtnA.setDebounceThresh(8);
    M5.BtnB.setDebounceThresh(8);
    M5.BtnA.setHoldThresh(380);
    M5.BtnB.setHoldThresh(380);
    watch::ui::set_touch_cb(on_watch_touch);

    watch::ui::create(lv_screen_active());
    s_base_brightness = M5.Display.getBrightness();
    if (s_base_brightness == 0) s_base_brightness = 180;

    watch::hw::FeedbackSettings fb{};
    fb.haptic_enabled = s_config.haptic_enabled;
    fb.speaker_enabled = s_config.speaker_enabled;
    fb.hourly_chime = false;
    fb.tilt_wake_enabled = s_config.tilt_wake_enabled;
    fb.radio_volume_pct = s_config.volume;
    watch::hw::begin_feedback(fb);
    watch::hw::begin_radio();
    watch::hw::radio_set_eq_mode(s_config.eq_mode);
    s_state.imu_available = watch::hw::imu_available();

    if (!s_boot_health.safe_mode) {
        start_wifi_sync(millis());
        if (s_config.autoplay && watch::has_saved_wifi(s_config) &&
            s_config.station_count > 0U) {
            start_station(s_config.active_station, millis(), false);
        }
    } else {
        Serial.println("[safe-mode] Radios skipped after >=3 crash strikes.");
        watch::log_push("SAFE MODE active");
    }

    read_clock(&s_state);
    watch::hw::sample_power_and_memory(&s_state);
    sync_runtime_models_into_state();
    watch::ui::set_state(s_state);
    lv_timer_handler();

    const uint32_t now = millis();
    s_last_lv_tick_ms = now;
    s_last_loop_ms = now;
    s_last_activity_ms = now;
    Serial.println("AMP Watch ready (ES8311 WebRadio, BLE=off).");
}

void loop() {
#if STOPWATCH_BENCH
    const int64_t loop_t0 = esp_timer_get_time();
#endif
    watch::hw::poll_display();
    const uint32_t now = millis();
    const uint32_t dt_ms = now - s_last_loop_ms;
    s_last_loop_ms = now;
    lv_tick_inc(now - s_last_lv_tick_ms);
    s_last_lv_tick_ms = now;
    s_woke_or_rejected_this_loop = false;

    if (now - s_boot_ms >= kBootHealthyConfirmMs) {
        watch::hw::mark_boot_healthy();
        if (s_state.boot_strikes != 0 && !s_state.safe_mode) {
            s_state.boot_strikes = 0;
        }
    }

    if (s_state.lcd_test_active &&
        static_cast<int32_t>(now - s_lcd_test_until_ms) >= 0) {
        s_state.lcd_test_active = false;
        watch::ui::set_state(s_state);
    }

    if (watch::sleep_timer_tick(&s_sleep_timer, dt_ms)) {
        stop_radio_playback();
        watch::log_push("Sleep timer ended");
    }

    const auto rsnap = watch::hw::radio_get_snapshot();
    if (s_vol_nvs_dirty && static_cast<int32_t>(now - s_vol_nvs_save_after_ms) >= 0) {
        s_vol_nvs_dirty = false;
        commit_watch_config(s_config);
    }

    handle_buttons(now);

    const auto imu = watch::hw::poll_feedback(
        now, s_state.aod_active || (now - s_last_activity_ms >= 3000U));
    s_state.imu_available = imu.available;
    s_state.step_count = imu.step_count;
    if (imu.tilt_wake_triggered) {
        mark_user_activity(now);
    }
    if (imu.shake_triggered && s_config.shake_skip_enabled &&
        watch::hw::radio_is_active()) {
        mark_user_activity(now);
        step_station_tune(1, now);
        watch::hw::play_station_chirp();
    }

    watch::hw::PortalRuntimeContext pctx{};
    pctx.state = &s_state;
    pctx.config = &s_config;
    pctx.coredump_summary = s_boot_health.coredump_summary;
    pctx.reset_reason = reset_reason_name(esp_reset_reason());
    apply_portal_events(watch::hw::poll_portal_and_serial(pctx), now);

    update_network(now);
    read_clock(&s_state);
    if (now - s_last_power_poll_ms >= kPowerPollMs) {
        s_last_power_poll_ms = now;
        watch::hw::sample_power_and_memory(&s_state);
    }

    const uint32_t el_timeout_ms =
        static_cast<uint32_t>(s_config.el_backlight_s) * 1000UL;
    const bool el_now = watch::ui::el_backlight_active();
    if (el_now && !s_el_prev_on) {
        s_el_started_ms = now;
        M5.Display.setBrightness(255);
    } else if (el_now && (now - s_el_started_ms >= el_timeout_ms)) {
        watch::ui::set_el_backlight(false);
        M5.Display.setBrightness(s_state.aod_active ? 28 : s_base_brightness);
    } else if (!el_now && s_el_prev_on) {
        M5.Display.setBrightness(s_state.aod_active ? 28 : s_base_brightness);
    }
    s_el_prev_on = watch::ui::el_backlight_active();

    const bool radio_active = watch::hw::radio_is_active();
    const bool busy =
        radio_active || s_state.lcd_test_active ||
        (s_wifi_sync != WifiSyncState::Off) || watch::hw::portal_is_active() ||
        s_el_prev_on || (now - s_last_activity_ms < 4000U);
    watch::hw::set_cpu_mhz(busy ? 240 : 80);

    const bool prevent_aod =
        s_state.lcd_test_active || watch::hw::portal_is_active() ||
        s_el_prev_on || (watch::ui::current_mode() == watch::ui::FaceMode::System);
    if (!s_state.aod_active && !prevent_aod && s_config.aod_timeout_s > 0U &&
        (now - s_last_activity_ms >=
         static_cast<uint32_t>(s_config.aod_timeout_s) * 1000UL)) {
        s_state.aod_active = true;
        M5.Display.setBrightness(28);
        if (!radio_active) {
            watch::hw::set_cpu_mhz(80);
        }
        sync_runtime_models_into_state();
        watch::ui::set_state(s_state);
    }

    const auto cur_mode = watch::ui::current_mode();
    const bool vu_live =
        (rsnap.status == watch::RadioStatus::Playing ||
         rsnap.status == watch::RadioStatus::Buffering) &&
        (cur_mode == watch::ui::FaceMode::Radio ||
         cur_mode == watch::ui::FaceMode::Presets);
    const uint32_t refresh_ms =
        s_state.aod_active ? kAodUiRefreshMs : (vu_live ? kVuUiRefreshMs : kUiRefreshMs);
#if STOPWATCH_BENCH
    if (!s_bench_freeze_ui && (now - s_last_ui_ms >= refresh_ms)) {
#else
    if (now - s_last_ui_ms >= refresh_ms) {
#endif
        s_last_ui_ms = now;
        sync_runtime_models_into_state();
        watch::ui::set_state(s_state);
    }
#if STOPWATCH_BENCH
    const int64_t lvgl_t0 = esp_timer_get_time();
    const uint32_t lv_next_ms = s_bench_freeze_ui ? 20U : lv_timer_handler();
    watch::bench::record_lvgl(static_cast<uint32_t>(esp_timer_get_time() - lvgl_t0));
    watch::bench::record_loop(static_cast<uint32_t>(esp_timer_get_time() - loop_t0));
#else
    const uint32_t lv_next_ms = lv_timer_handler();
#endif

    maybe_sleep_on_battery(millis());

    const uint32_t post_now = millis();
    if (post_now - s_last_diagnostic_ms >= kDiagnosticIntervalMs) {
        s_last_diagnostic_ms = post_now;
        int ps_mode = -1;
        if ((WiFi.getMode() & WIFI_MODE_STA) != 0) {
            wifi_ps_type_t cur_ps = WIFI_PS_NONE;
            if (esp_wifi_get_ps(&cur_ps) == ESP_OK) {
                ps_mode = static_cast<int>(cur_ps);
            }
        }
        Serial.printf(
            "[radio] up=%lu dram=%uK psram=%uK hwm=%u cpu=%u bat=%u%%(%umV%s) vbus=%umV wifi=%s ps=%d st=%s aod=%s\n",
            static_cast<unsigned long>(post_now),
            static_cast<unsigned>(s_state.free_dram_kb),
            static_cast<unsigned>(s_state.free_psram_kb),
            static_cast<unsigned>(s_state.stack_hwm_words),
            static_cast<unsigned>(s_state.cpu_mhz),
            static_cast<unsigned>(s_state.battery_percent),
            static_cast<unsigned>(s_state.battery_mv),
            s_state.battery_charging ? "+" : "",
            static_cast<unsigned>(s_state.vbus_mv),
            s_state.wifi_connected ? "on" : "sleep",
            ps_mode,
            watch::radio_status_label(s_state.radio_status),
            s_state.aod_active ? "on" : "off");
    }
    const bool busy_after =
        busy || s_woke_or_rejected_this_loop || s_state.alarm_ringing ||
        (post_now - s_last_activity_ms < 4000U);
    uint32_t loop_delay_ms = 1U;
    if (!busy_after) {
        const uint32_t max_idle_ms = s_state.aod_active ? 20U : 10U;
        loop_delay_ms = (lv_next_ms < max_idle_ms) ? lv_next_ms : max_idle_ms;
        if (loop_delay_ms < 2U) loop_delay_ms = 2U;
    }
    delay(loop_delay_ms);
}

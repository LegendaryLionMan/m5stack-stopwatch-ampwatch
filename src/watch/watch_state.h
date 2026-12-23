#pragma once

#include <stddef.h>
#include <stdint.h>

namespace watch {

static constexpr size_t kMaxStations = 12;
static constexpr size_t kMaxWifiNetworks = 5;
static constexpr size_t kStationNameBytes = 24;
static constexpr size_t kStationUrlBytes = 192;
static constexpr size_t kRadioTitleBytes = 96;
static constexpr size_t kRadioErrorBytes = 32;
static constexpr uint8_t kSleepPresetCount = 4;
static constexpr uint16_t kSleepPresetMinutes[kSleepPresetCount] = {0, 15, 30, 60};
static constexpr uint8_t kMinElBacklightS = 2;
static constexpr uint8_t kMaxElBacklightS = 30;
static constexpr size_t kLogRingCapacity = 24;
static constexpr size_t kLogLineBytes = 64;

enum class RadioStatus : uint8_t {
    Stopped = 0,
    Connecting = 1,
    Buffering = 2,
    Playing = 3,
    Error = 4,
};

enum class RadioCodec : uint8_t {
    Unknown = 0,
    Mp3 = 1,
    Aac = 2,
};

enum class RadioEqMode : uint8_t {
    BassBoost = 0,
    Flat = 1,
    Vocal = 2,
    Loud = 3,
};

struct RadioStation {
    char name[kStationNameBytes] = "";
    char url[kStationUrlBytes] = "";
};

struct WifiCredential {
    char ssid[33] = "";
    char password[65] = "";
};

struct ScannedNetwork {
    char ssid[33] = "";
    int32_t rssi = -127;
};

struct WatchConfig {
    char city[12] = "ZURICH";
    char timezone[48] = "CET-1CEST,M3.5.0,M10.5.0/3";
    char wifi_ssid[33] = "";
    char wifi_password[65] = "";
    WifiCredential wifi_networks[kMaxWifiNetworks] = {};
    uint8_t wifi_network_count = 0;
    bool haptic_enabled = true;
    bool speaker_enabled = true;
    bool hourly_chime = false;
    bool tilt_wake_enabled = true;
    bool shake_skip_enabled = false;
    uint16_t aod_timeout_s = 25;
    uint16_t sleep_timeout_s = 90;
    uint8_t el_backlight_s = 5;
    bool alarm_enabled = false;
    uint8_t alarm_hour = 7;
    uint8_t alarm_minute = 30;
    bool quiet_hours = true;   // Silence hourly chime 23:00-06:59.
    bool retro_melody = true;  // 8-bit chiptune alarm melody fallback.
    bool alarm_radio = true;   // Wake with active web radio station when Wi-Fi ready.
    uint8_t volume = 65;       // 0..100% speaker volume.
    RadioEqMode eq_mode = RadioEqMode::BassBoost;
    uint8_t active_station = 0;
    bool autoplay = false;
    uint8_t station_count = 0;
    RadioStation stations[kMaxStations];

    WatchConfig();
};

struct RadioSleepTimer {
    uint8_t preset_idx = 0;  // 0=OFF, 1=15m, 2=30m, 3=60m.
    uint32_t remaining_ms = 0;
};

struct State {
    bool time_valid = false;
    uint8_t hour = 0;
    uint8_t minute = 0;
    uint8_t second = 0;
    uint8_t weekday = 0;  // Sunday is zero.
    uint16_t year = 2026;
    uint8_t month = 1;
    uint8_t day = 1;
    char city[12] = "ZURICH";

    bool wifi_connected = false;
    int8_t wifi_rssi = 0;
    char wifi_ssid[33] = "";
    bool bluetooth_enabled = false;  // Always false on ESP32-S3 (no Classic A2DP hardware).
    bool portal_active = false;
    char portal_ip[20] = "";
    char portal_ssid[28] = "";
    char portal_pass[16] = "";
    char portal_key[16] = "";

    bool battery_valid = false;
    uint8_t battery_percent = 0;
    bool battery_charging = false;
    int16_t battery_mv = 0;
    int16_t vbus_mv = 0;

    bool imu_available = false;
    uint32_t step_count = 0;

    // Web Radio playback state.
    RadioStatus radio_status = RadioStatus::Stopped;
    RadioCodec radio_codec = RadioCodec::Unknown;
    RadioEqMode eq_mode = RadioEqMode::BassBoost;
    uint16_t radio_bitrate_kbps = 0;
    uint16_t radio_sample_hz = 44100;
    uint8_t radio_buffer_pct = 0;
    uint8_t radio_vu_level = 0;      // 0..24 legacy meter blocks.
    uint8_t radio_bass_level = 0;    // 0..46 Left bezel Bass bars.
    uint8_t radio_treble_level = 0;  // 0..46 Right bezel Treble bars.
    uint8_t radio_volume = 65;
    uint32_t stream_elapsed_s = 0;   // Active stream uptime (not wall clock).
    uint32_t marquee_step = 0;       // 3 Hz (1/3 s) stepped song marquee counter.
    uint8_t station_count = 0;
    uint8_t active_station = 0;
    uint8_t browse_station = 0;
    char station_names[kMaxStations][kStationNameBytes] = {};
    char radio_title[kRadioTitleBytes] = "";
    char radio_error[kRadioErrorBytes] = "";
    uint8_t sleep_timer_idx = 0;
    uint16_t sleep_remaining_s = 0;
    bool vol_key_mode = false;       // Temporary [A] Vol- / [B] Vol+ hardware key override.

    bool sound_enabled = true;
    bool haptic_enabled = true;
    bool hourly_chime = false;
    bool tilt_wake_enabled = true;
    bool shake_skip_enabled = false;
    bool quiet_hours = true;
    bool retro_melody = true;
    bool alarm_radio = true;
    bool autoplay = false;
    bool aod_active = false;
    bool lcd_test_active = false;

    bool alarm_enabled = false;
    uint8_t alarm_hour = 7;
    uint8_t alarm_minute = 30;
    bool alarm_ringing = false;

    bool safe_mode = false;
    bool coredump_present = false;
    uint8_t boot_strikes = 0;
    uint8_t sys_subpage = 0;  // 0=DIAG, 1=LOGS, 2=PORTAL.
    uint16_t free_dram_kb = 0;
    uint16_t free_psram_kb = 0;
    uint16_t stack_hwm_words = 0;
    uint16_t cpu_mhz = 240;

    char log_lines[5][44] = {};
    uint8_t log_line_count = 0;
};

struct LocalDateTime {
    uint16_t year = 1970;
    uint8_t month = 1;
    uint8_t day = 1;
    uint8_t hour = 0;
    uint8_t minute = 0;
    uint8_t second = 0;
    uint8_t weekday = 4;  // Sunday is zero.
    bool is_dst = false;
    int32_t utc_offset_s = 0;
};

struct AlarmKey {
    bool valid = false;
    uint16_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    uint8_t hour = 0;
    uint8_t minute = 0;

    bool operator==(const AlarmKey & o) const {
        return valid == o.valid && year == o.year && month == o.month &&
               day == o.day && hour == o.hour && minute == o.minute;
    }
    bool operator!=(const AlarmKey & o) const { return !(*this == o); }
};

struct AlarmOccurrence {
    bool valid = false;
    int64_t epoch_s = 0;
    AlarmKey key;
};

bool valid_date(int year, int month, int day);
bool valid_time(int hour, int minute, int second);
uint8_t weekday_for_date(int year, int month, int day);
uint8_t display_hour(uint8_t hour, bool use_24_hour);
bool format_clock(const State & state, bool use_24_hour, char * output,
                  size_t output_size);
bool format_hhmm(uint16_t minute_of_day, char * output, size_t output_size);
uint8_t aod_battery_bars(bool battery_valid, uint8_t battery_percent);
uint8_t clamp_el_backlight_s(uint32_t seconds);
uint8_t clamp_volume_pct(int volume);
const char * weekday_name(uint8_t weekday);
const char * radio_status_label(RadioStatus status);
const char * radio_codec_label(RadioCodec codec);
const char * radio_eq_label(RadioEqMode mode);
RadioEqMode next_eq_mode(RadioEqMode mode);
const char * station_subtitle(const char * station_name);

uint8_t populate_default_stations(RadioStation * out, size_t cap);
bool is_valid_stream_url(const char * url);
void sanitize_station_name(const char * src, char * dst, size_t dst_size);
void sanitize_stream_title(const char * src, char * dst, size_t dst_size);
bool parse_icy_stream_title(const char * raw_meta, char * dst, size_t dst_size);
RadioCodec detect_codec_from_content_type(const char * content_type, const char * url);

void sleep_timer_init(RadioSleepTimer * timer, uint8_t preset_idx);
void sleep_timer_cycle(RadioSleepTimer * timer);
bool sleep_timer_tick(RadioSleepTimer * timer, uint32_t dt_ms);

int64_t utc_ymdhms_to_epoch(int year, int month, int day, int hour, int minute,
                            int second);
void epoch_to_utc_ymdhms(int64_t epoch_s, LocalDateTime * out);
bool validate_posix_tz(const char * tz_str);
bool epoch_to_local(int64_t utc_epoch, const char * tz_str, LocalDateTime * out);
int64_t resolve_local_datetime_epoch(int year, int month, int day, uint8_t hour,
                                     uint8_t minute, uint8_t second,
                                     const char * tz_str);
int64_t resolve_local_alarm_epoch(int year, int month, int day, uint8_t hour,
                                  uint8_t minute, const char * tz_str);
int64_t rtc_fields_to_utc_epoch(int year, int month, int day, uint8_t hour,
                                uint8_t minute, uint8_t second, bool rtc_is_utc,
                                const char * tz_str);
AlarmOccurrence next_alarm_occurrence(int64_t now_utc_epoch, const char * tz_str,
                                      const WatchConfig & cfg,
                                      const AlarmKey & latch);
uint32_t alarm_sleep_seconds(int64_t now_utc_epoch, const char * tz_str,
                             const WatchConfig & cfg, const AlarmKey & latch,
                             AlarmOccurrence * out_occ = nullptr);
bool evaluate_awake_alarm(int64_t now_utc_epoch, const char * tz_str,
                          const WatchConfig & cfg, AlarmKey * latch,
                          AlarmOccurrence * fired_occ = nullptr);
bool complete_timer_wake_alarm(const WatchConfig & cfg,
                               const AlarmOccurrence & pending_occ,
                               AlarmKey * latch);

uint16_t alarm_minutes_until(uint8_t now_hour, uint8_t now_minute,
                               uint8_t alarm_hour, uint8_t alarm_minute);
bool alarm_matches(const State & state, const WatchConfig & cfg);
bool should_chime_at_hour(uint8_t hour, const WatchConfig & cfg);
void alarm_cycle_hour(WatchConfig * cfg);
void alarm_cycle_minute_step(WatchConfig * cfg, uint8_t step = 5);

void log_push(const char * line);
void log_push_fmt(const char * fmt, ...);
size_t log_count();
const char * log_newest(size_t offset_from_latest);
bool log_copy_newest(size_t offset_from_latest, char * out, size_t out_size);
size_t log_snapshot_oldest_first(char out[][kLogLineBytes], size_t max_lines);
void log_clear();
void copy_recent_logs_to_state(State * state);

void normalize_wifi_networks(WatchConfig * cfg);
bool has_saved_wifi(const WatchConfig & cfg);
bool wifi_networks_equal(const WatchConfig & a, const WatchConfig & b);
size_t rank_matching_wifi_networks(const WatchConfig & cfg,
                                   const ScannedNetwork * scanned,
                                   size_t scanned_count,
                                   uint8_t * out_indices,
                                   int8_t * out_rssi,
                                   size_t max_out);

bool parse_watch_config_json(const char * json, size_t length, WatchConfig * config,
                             bool allow_credentials = true,
                             char * error_out = nullptr,
                             size_t error_out_size = 0);
bool format_watch_config_json(const WatchConfig & config, bool mask_password,
                              char * out, size_t out_size,
                              bool include_stations = true);

}  // namespace watch

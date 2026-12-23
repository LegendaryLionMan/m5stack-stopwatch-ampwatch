#include "hw/device_storage.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_core_dump.h>
#include <stdio.h>
#include <string.h>

#include <memory>
#include <new>

#include "watch_config.h"

#ifndef WATCH_DEFAULT_CITY
#define WATCH_DEFAULT_CITY "ZURICH"
#endif

#ifndef WATCH_DEFAULT_VOLUME
#define WATCH_DEFAULT_VOLUME 65
#endif

#ifndef WATCH_AUTOPLAY_RADIO
#define WATCH_AUTOPLAY_RADIO false
#endif

namespace watch {
namespace hw {
namespace {

constexpr const char* kBootNs = "radio_boot";
constexpr const char* kLegacyBootNs = "casio_boot";
constexpr const char* kCfgNs = "radio_cfg";
constexpr uint8_t kSafeModeStrikeThreshold = 3;

bool s_boot_marked_healthy = false;
uint8_t s_strikes = 0;
bool s_rtc_utc_loaded = false;
bool s_rtc_utc = false;

bool is_crash_reset(esp_reset_reason_t reason) {
  return reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT ||
         reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT;
}

void populate_compile_defaults(WatchConfig* out) {
  if (out == nullptr) return;
  *out = WatchConfig{};
  snprintf(out->city, sizeof(out->city), "%s", WATCH_DEFAULT_CITY);
  snprintf(out->timezone, sizeof(out->timezone), "%s", WATCH_TIMEZONE);
  snprintf(out->wifi_ssid, sizeof(out->wifi_ssid), "%s", WATCH_WIFI_SSID);
  snprintf(out->wifi_password, sizeof(out->wifi_password), "%s",
           WATCH_WIFI_PASSWORD);
  uint8_t count = 0U;
  if (WATCH_WIFI_SSID[0] != '\0') {
    snprintf(out->wifi_networks[count].ssid, sizeof(out->wifi_networks[count].ssid),
             "%s", WATCH_WIFI_SSID);
    snprintf(out->wifi_networks[count].password,
             sizeof(out->wifi_networks[count].password), "%s",
             WATCH_WIFI_PASSWORD);
    ++count;
  }
#ifdef WATCH_WIFI_SSID_2
  if (count < kMaxWifiNetworks && WATCH_WIFI_SSID_2[0] != '\0') {
    snprintf(out->wifi_networks[count].ssid, sizeof(out->wifi_networks[count].ssid),
             "%s", WATCH_WIFI_SSID_2);
#ifdef WATCH_WIFI_PASSWORD_2
    snprintf(out->wifi_networks[count].password,
             sizeof(out->wifi_networks[count].password), "%s",
             WATCH_WIFI_PASSWORD_2);
#endif
    ++count;
  }
#endif
#ifdef WATCH_WIFI_SSID_3
  if (count < kMaxWifiNetworks && WATCH_WIFI_SSID_3[0] != '\0') {
    snprintf(out->wifi_networks[count].ssid, sizeof(out->wifi_networks[count].ssid),
             "%s", WATCH_WIFI_SSID_3);
#ifdef WATCH_WIFI_PASSWORD_3
    snprintf(out->wifi_networks[count].password,
             sizeof(out->wifi_networks[count].password), "%s",
             WATCH_WIFI_PASSWORD_3);
#endif
    ++count;
  }
#endif
#ifdef WATCH_WIFI_SSID_4
  if (count < kMaxWifiNetworks && WATCH_WIFI_SSID_4[0] != '\0') {
    snprintf(out->wifi_networks[count].ssid, sizeof(out->wifi_networks[count].ssid),
             "%s", WATCH_WIFI_SSID_4);
#ifdef WATCH_WIFI_PASSWORD_4
    snprintf(out->wifi_networks[count].password,
             sizeof(out->wifi_networks[count].password), "%s",
             WATCH_WIFI_PASSWORD_4);
#endif
    ++count;
  }
#endif
#ifdef WATCH_WIFI_SSID_5
  if (count < kMaxWifiNetworks && WATCH_WIFI_SSID_5[0] != '\0') {
    snprintf(out->wifi_networks[count].ssid, sizeof(out->wifi_networks[count].ssid),
             "%s", WATCH_WIFI_SSID_5);
#ifdef WATCH_WIFI_PASSWORD_5
    snprintf(out->wifi_networks[count].password,
             sizeof(out->wifi_networks[count].password), "%s",
             WATCH_WIFI_PASSWORD_5);
#endif
    ++count;
  }
#endif
  out->wifi_network_count = count;
  normalize_wifi_networks(out);
  out->volume = clamp_volume_pct(WATCH_DEFAULT_VOLUME);
  out->autoplay = (WATCH_AUTOPLAY_RADIO != 0);
}

void copy_trimmed(char* dst, size_t cap, const String& src) {
  if (dst == nullptr || cap == 0) return;
  snprintf(dst, cap, "%s", src.c_str());
}

bool write_nvs_str(Preferences& prefs, const char* key, const char* val) {
  if (key == nullptr || val == nullptr) return false;
  const size_t expected = strlen(val);
  const size_t written = prefs.putString(key, val);
  if (expected > 0U) {
    return written == expected;
  }
  return prefs.isKey(key) && prefs.getString(key, "\x01").length() == 0U;
}

}  // namespace

BootHealth begin_storage(esp_reset_reason_t reason) {
  BootHealth health{};
  s_boot_marked_healthy = false;

  const bool has_coredump = (esp_core_dump_image_check() == ESP_OK);
  if (has_coredump) {
    health.coredump_present = true;
    esp_core_dump_summary_t summary{};
    if (esp_core_dump_get_summary(&summary) == ESP_OK) {
      snprintf(health.coredump_summary, sizeof(health.coredump_summary),
               "task=%s pc=0x%08lx",
               summary.exc_task,
               static_cast<unsigned long>(summary.exc_pc));
    } else {
      snprintf(health.coredump_summary, sizeof(health.coredump_summary),
               "%s", "coredump stored in flash");
    }
  }

  Preferences prefs;
  if (prefs.begin(kBootNs, false)) {
    s_strikes = prefs.getUChar("strikes", 0);
    s_rtc_utc = prefs.getBool("rtc_utc", false);
    if (!s_rtc_utc) {
      Preferences legacy;
      if (legacy.begin(kLegacyBootNs, true)) {
        if (legacy.getBool("rtc_utc", false)) {
          s_rtc_utc = true;
          prefs.putBool("rtc_utc", true);
        }
        legacy.end();
      }
    }
    s_rtc_utc_loaded = true;
    if (is_crash_reset(reason)) {
      if (s_strikes < 250) ++s_strikes;
      prefs.putUChar("strikes", s_strikes);
    } else if ((reason == ESP_RST_POWERON || reason == ESP_RST_EXT) &&
               !has_coredump) {
      s_strikes = 0;
      prefs.putUChar("strikes", 0);
    }
    prefs.end();
  }

  health.boot_strikes = s_strikes;
  health.safe_mode = (s_strikes >= kSafeModeStrikeThreshold);
  return health;
}

void mark_boot_healthy() {
  if (s_boot_marked_healthy) return;
  s_boot_marked_healthy = true;
  if (s_strikes == 0) return;
  s_strikes = 0;
  Preferences prefs;
  if (prefs.begin(kBootNs, false)) {
    prefs.putUChar("strikes", 0);
    prefs.end();
  }
}

void reset_boot_strikes() {
  s_strikes = 0;
  Preferences prefs;
  if (prefs.begin(kBootNs, false)) {
    prefs.putUChar("strikes", 0);
    prefs.end();
  }
}

bool erase_coredump() {
  return esp_core_dump_image_erase() == ESP_OK;
}

bool load_watch_config(WatchConfig* out) {
  if (out == nullptr) return false;
  populate_compile_defaults(out);

  Preferences prefs;
  if (!prefs.begin(kCfgNs, false)) {
    return false;
  }
  const bool initialized = prefs.getBool("init", false);
  if (!initialized) {
    prefs.end();
    return false;
  }

  if (prefs.isKey("city")) copy_trimmed(out->city, sizeof(out->city), prefs.getString("city"));
  if (prefs.isKey("tz")) copy_trimmed(out->timezone, sizeof(out->timezone), prefs.getString("tz"));

  if (prefs.isKey("wifi_n")) {
    uint8_t n = prefs.getUChar("wifi_n", 0U);
    if (n > kMaxWifiNetworks) n = static_cast<uint8_t>(kMaxWifiNetworks);
    memset(out->wifi_networks, 0, sizeof(out->wifi_networks));
    out->wifi_ssid[0] = '\0';
    out->wifi_password[0] = '\0';
    out->wifi_network_count = 0U;
    for (uint8_t i = 0U; i < n; ++i) {
      char sk[8], pk[8];
      snprintf(sk, sizeof(sk), "w_s%u", static_cast<unsigned>(i));
      snprintf(pk, sizeof(pk), "w_p%u", static_cast<unsigned>(i));
      if (!prefs.isKey(sk)) continue;
      copy_trimmed(out->wifi_networks[out->wifi_network_count].ssid,
                   sizeof(out->wifi_networks[0].ssid), prefs.getString(sk));
      if (out->wifi_networks[out->wifi_network_count].ssid[0] == '\0') {
        out->wifi_networks[out->wifi_network_count].password[0] = '\0';
        continue;
      }
      if (prefs.isKey(pk)) {
        copy_trimmed(out->wifi_networks[out->wifi_network_count].password,
                     sizeof(out->wifi_networks[0].password),
                     prefs.getString(pk));
      } else {
        out->wifi_networks[out->wifi_network_count].password[0] = '\0';
      }
      ++out->wifi_network_count;
    }
    normalize_wifi_networks(out);
  } else {
    char default_ssid[sizeof(out->wifi_ssid)] = {};
    snprintf(default_ssid, sizeof(default_ssid), "%s", out->wifi_ssid);
    if (prefs.isKey("ssid")) {
      copy_trimmed(out->wifi_ssid, sizeof(out->wifi_ssid), prefs.getString("ssid"));
      if (strcmp(default_ssid, out->wifi_ssid) != 0) {
        out->wifi_password[0] = '\0';
      }
    }
    if (out->wifi_ssid[0] == '\0') {
      out->wifi_password[0] = '\0';
    } else if (prefs.isKey("pass")) {
      copy_trimmed(out->wifi_password, sizeof(out->wifi_password),
                   prefs.getString("pass"));
    }
    out->wifi_network_count = 0U;
    memset(out->wifi_networks, 0, sizeof(out->wifi_networks));
    normalize_wifi_networks(out);
  }

  out->haptic_enabled = prefs.getBool("haptic", out->haptic_enabled);
  out->speaker_enabled = prefs.getBool("spk", out->speaker_enabled);
  out->hourly_chime = prefs.getBool("chime", out->hourly_chime);
  out->tilt_wake_enabled = prefs.getBool("tilt", out->tilt_wake_enabled);
  out->shake_skip_enabled = prefs.getBool("shake_sk", out->shake_skip_enabled);
  out->aod_timeout_s = prefs.getUShort("aod_s", out->aod_timeout_s);
  out->sleep_timeout_s = prefs.getUShort("sleep_s", out->sleep_timeout_s);
  out->el_backlight_s =
      clamp_el_backlight_s(prefs.getUChar("el_s", out->el_backlight_s));
  out->alarm_enabled = prefs.getBool("alarm_en", out->alarm_enabled);
  out->alarm_hour = prefs.getUChar("alarm_h", out->alarm_hour);
  if (out->alarm_hour >= 24U) out->alarm_hour = 7U;
  out->alarm_minute = prefs.getUChar("alarm_m", out->alarm_minute);
  if (out->alarm_minute >= 60U) out->alarm_minute = 30U;
  out->quiet_hours = prefs.getBool("quiet_h", out->quiet_hours);
  out->retro_melody = prefs.getBool("retro", out->retro_melody);
  out->alarm_radio = prefs.getBool("alm_rad", out->alarm_radio);
  out->volume = clamp_volume_pct(prefs.getUChar("vol", out->volume));
  const uint8_t eq_u = prefs.getUChar("eq_m", static_cast<uint8_t>(out->eq_mode));
  out->eq_mode = static_cast<RadioEqMode>(eq_u < 4U ? eq_u : 0U);
  out->autoplay = prefs.getBool("auto", out->autoplay);

  const uint8_t stored_cnt = prefs.getUChar("st_cnt", 0);
  if (stored_cnt >= 1U && stored_cnt <= kMaxStations) {
    std::unique_ptr<RadioStation[]> loaded(
        new (std::nothrow) RadioStation[kMaxStations]);
    if (loaded) {
      uint8_t valid_cnt = 0;
      for (uint8_t i = 0; i < stored_cnt; ++i) {
        char k_name[12];
        char k_url[12];
        snprintf(k_name, sizeof(k_name), "st%u_n", static_cast<unsigned>(i));
        snprintf(k_url, sizeof(k_url), "st%u_u", static_cast<unsigned>(i));
        if (!prefs.isKey(k_name) || !prefs.isKey(k_url)) continue;
        char raw_name[kStationNameBytes] = {};
        char raw_url[kStationUrlBytes] = {};
        copy_trimmed(raw_name, sizeof(raw_name), prefs.getString(k_name));
        copy_trimmed(raw_url, sizeof(raw_url), prefs.getString(k_url));
        sanitize_station_name(raw_name, loaded[valid_cnt].name,
                              sizeof(loaded[valid_cnt].name));
        if (loaded[valid_cnt].name[0] != '\0' && is_valid_stream_url(raw_url)) {
          snprintf(loaded[valid_cnt].url, sizeof(loaded[valid_cnt].url), "%s", raw_url);
          ++valid_cnt;
        }
      }
      if (valid_cnt > 0U) {
        out->station_count = valid_cnt;
        for (size_t i = 0; i < kMaxStations; ++i) {
          out->stations[i] = (i < valid_cnt) ? loaded[i] : RadioStation{};
        }
      }
    }
  }
  out->active_station = prefs.getUChar("st_act", out->active_station);
  if (out->active_station >= out->station_count) {
    out->active_station = 0U;
  }

  prefs.end();
  return true;
}

bool save_watch_config(const WatchConfig& cfg) {
  std::unique_ptr<WatchConfig> clean_ptr(new (std::nothrow) WatchConfig(cfg));
  if (!clean_ptr) return false;
  WatchConfig& clean = *clean_ptr;
  normalize_wifi_networks(&clean);

  Preferences prefs;
  if (!prefs.begin(kCfgNs, false)) return false;

  const uint8_t el_s = clamp_el_backlight_s(clean.el_backlight_s);
  const uint8_t alarm_h = clean.alarm_hour < 24U ? clean.alarm_hour : 7U;
  const uint8_t alarm_m = clean.alarm_minute < 60U ? clean.alarm_minute : 30U;
  const uint8_t vol = clamp_volume_pct(clean.volume);
  const uint8_t st_cnt =
      (clean.station_count >= 1U && clean.station_count <= kMaxStations)
          ? clean.station_count
          : 1U;
  const uint8_t st_act = clean.active_station < st_cnt ? clean.active_station : 0U;
  const char* pass_to_store =
      (clean.wifi_ssid[0] != '\0') ? clean.wifi_password : "";

  bool nets_ok = (prefs.putUChar("wifi_n", clean.wifi_network_count) == 1U);
  for (uint8_t i = 0U; nets_ok && i < kMaxWifiNetworks; ++i) {
    char sk[8], pk[8];
    snprintf(sk, sizeof(sk), "w_s%u", static_cast<unsigned>(i));
    snprintf(pk, sizeof(pk), "w_p%u", static_cast<unsigned>(i));
    if (i < clean.wifi_network_count) {
      nets_ok = write_nvs_str(prefs, sk, clean.wifi_networks[i].ssid) &&
                write_nvs_str(prefs, pk, clean.wifi_networks[i].password);
    } else {
      if (prefs.isKey(sk)) prefs.remove(sk);
      if (prefs.isKey(pk)) prefs.remove(pk);
    }
  }

  bool ok =
      nets_ok &&
      write_nvs_str(prefs, "city", clean.city) &&
      write_nvs_str(prefs, "tz", clean.timezone) &&
      write_nvs_str(prefs, "ssid", clean.wifi_ssid) &&
      write_nvs_str(prefs, "pass", pass_to_store) &&
      prefs.putBool("haptic", clean.haptic_enabled) == 1U &&
      prefs.putBool("spk", clean.speaker_enabled) == 1U &&
      prefs.putBool("chime", clean.hourly_chime) == 1U &&
      prefs.putBool("tilt", clean.tilt_wake_enabled) == 1U &&
      prefs.putBool("shake_sk", clean.shake_skip_enabled) == 1U &&
      prefs.putUShort("aod_s", clean.aod_timeout_s) == sizeof(uint16_t) &&
      prefs.putUShort("sleep_s", clean.sleep_timeout_s) == sizeof(uint16_t) &&
      prefs.putUChar("el_s", el_s) == 1U &&
      prefs.putBool("alarm_en", clean.alarm_enabled) == 1U &&
      prefs.putUChar("alarm_h", alarm_h) == 1U &&
      prefs.putUChar("alarm_m", alarm_m) == 1U &&
      prefs.putBool("quiet_h", clean.quiet_hours) == 1U &&
      prefs.putBool("retro", clean.retro_melody) == 1U &&
      prefs.putBool("alm_rad", clean.alarm_radio) == 1U &&
      prefs.putUChar("vol", vol) == 1U &&
      prefs.putUChar("eq_m", static_cast<uint8_t>(clean.eq_mode) < 4U
                                 ? static_cast<uint8_t>(clean.eq_mode)
                                 : 0U) == 1U &&
      prefs.putBool("auto", clean.autoplay) == 1U &&
      prefs.putUChar("st_cnt", st_cnt) == 1U &&
      prefs.putUChar("st_act", st_act) == 1U;

  for (uint8_t i = 0; ok && i < st_cnt; ++i) {
    char k_name[12];
    char k_url[12];
    snprintf(k_name, sizeof(k_name), "st%u_n", static_cast<unsigned>(i));
    snprintf(k_url, sizeof(k_url), "st%u_u", static_cast<unsigned>(i));
    ok = write_nvs_str(prefs, k_name, clean.stations[i].name) &&
         write_nvs_str(prefs, k_url, clean.stations[i].url);
  }
  if (ok) {
    ok = (prefs.putBool("init", true) == 1U);
  }
  prefs.end();
  return ok;
}

bool reset_watch_config_defaults(WatchConfig* out) {
  Preferences prefs;
  if (!prefs.begin(kCfgNs, false)) return false;
  const bool cleared = prefs.clear();
  prefs.end();
  if (!cleared) return false;
  populate_compile_defaults(out);
  return true;
}

bool rtc_time_is_utc() {
  if (!s_rtc_utc_loaded) {
    Preferences prefs;
    if (prefs.begin(kBootNs, false)) {
      s_rtc_utc = prefs.getBool("rtc_utc", false);
      s_rtc_utc_loaded = true;
      prefs.end();
    }
  }
  return s_rtc_utc;
}

bool set_rtc_time_is_utc(bool is_utc) {
  Preferences prefs;
  if (!prefs.begin(kBootNs, false)) return false;
  const bool ok = (prefs.putBool("rtc_utc", is_utc) == 1U);
  prefs.end();
  if (ok) {
    s_rtc_utc = is_utc;
    s_rtc_utc_loaded = true;
  }
  return ok;
}

}  // namespace hw
}  // namespace watch

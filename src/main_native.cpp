#define SDL_MAIN_HANDLED
#include <SDL.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#define _mkdir(p) mkdir((p), 0755)
#endif
#include <time.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include <ArduinoJson.h>

#include "hw/device_portal.h"
#include "ui/watch_face.h"
#include "watch/watch_json.h"
#include "watch/watch_state.h"

namespace {

volatile bool s_quit = false;
volatile bool s_cycle_mode = false;
volatile bool s_right_btn = false;
volatile bool s_next_btn = false;
volatile bool s_prev_btn = false;
volatile bool s_sleep_btn = false;
volatile bool s_toggle_el = false;
volatile bool s_toggle_aod = false;
volatile bool s_screenshot = false;
lv_display_t * s_display = nullptr;

watch::WatchConfig s_sim_cfg;
watch::RadioSleepTimer s_sim_sleep;
watch::RadioStatus s_sim_radio_status = watch::RadioStatus::Playing;
uint32_t s_last_sim_tick_ms = 0;
uint8_t s_sim_sys_subpage = 0;
uint8_t s_sim_browse = 0;
bool s_sim_aod = false;
bool s_sim_vol_keys = false;

watch::State demo_state() {
    watch::State state;
    const time_t now = time(nullptr);
    const struct tm * local = localtime(&now);
    if (local != nullptr) {
        state.time_valid = true;
        state.hour = static_cast<uint8_t>(local->tm_hour);
        state.minute = static_cast<uint8_t>(local->tm_min);
        state.second = static_cast<uint8_t>(local->tm_sec);
        state.weekday = static_cast<uint8_t>(local->tm_wday);
        state.year = static_cast<uint16_t>(local->tm_year + 1900);
        state.month = static_cast<uint8_t>(local->tm_mon + 1);
        state.day = static_cast<uint8_t>(local->tm_mday);
    }

    snprintf(state.city, sizeof(state.city), "%s", s_sim_cfg.city);
    state.wifi_connected = true;
    state.wifi_rssi = -54;
    state.bluetooth_enabled = false;
    state.battery_valid = true;
    state.battery_percent = 92;
    state.battery_mv = 4120;
    state.vbus_mv = 4980;
    state.imu_available = true;
    state.step_count = 1240;
    state.sound_enabled = s_sim_cfg.speaker_enabled;
    state.haptic_enabled = s_sim_cfg.haptic_enabled;
    state.hourly_chime = s_sim_cfg.hourly_chime;
    state.tilt_wake_enabled = s_sim_cfg.tilt_wake_enabled;
    state.shake_skip_enabled = s_sim_cfg.shake_skip_enabled;
    state.aod_active = s_sim_aod;
    state.sys_subpage = s_sim_sys_subpage;
    state.free_dram_kb = 238;
    state.free_psram_kb = 7960;
    state.stack_hwm_words = 1480;
    state.cpu_mhz = s_sim_aod ? 80 : 240;

    state.station_count = s_sim_cfg.station_count;
    state.active_station = s_sim_cfg.active_station;
    state.browse_station = s_sim_browse;
    for (uint8_t i = 0; i < s_sim_cfg.station_count && i < watch::kMaxStations; ++i) {
        snprintf(state.station_names[i], sizeof(state.station_names[i]), "%s",
                 s_sim_cfg.stations[i].name);
    }
    state.radio_status = s_sim_radio_status;
    state.radio_codec = watch::RadioCodec::Mp3;
    state.eq_mode = s_sim_cfg.eq_mode;
    state.vol_key_mode = s_sim_vol_keys;
    state.radio_bitrate_kbps = 128;
    state.radio_sample_hz = 48000;
    state.radio_buffer_pct = (s_sim_radio_status == watch::RadioStatus::Playing) ? 94 : 64;
    if (s_sim_radio_status == watch::RadioStatus::Playing) {
        const uint32_t t = SDL_GetTicks();
        state.stream_elapsed_s = 183U + (t / 1000U);
        state.marquee_step = t / 333U;
        state.radio_vu_level = static_cast<uint8_t>(10U + ((t / 90U) % 11U));
        state.radio_bass_level = static_cast<uint8_t>(22U + ((t / 70U) % 21U));
        state.radio_treble_level = static_cast<uint8_t>(16U + ((t / 55U) % 24U));
        snprintf(state.radio_title, sizeof(state.radio_title), "%s",
                 "CHET BAKER - ALMOST BLUE (LIVE TOKYO) *** FIP JAZZ");
    } else {
        state.radio_vu_level = 0;
        state.radio_bass_level = 0;
        state.radio_treble_level = 0;
        state.marquee_step = SDL_GetTicks() / 333U;
        snprintf(state.radio_title, sizeof(state.radio_title), "%s",
                 "PRESS PLAY OR [B] NEXT STATION");
    }
    state.radio_volume = s_sim_cfg.volume;
    state.sleep_timer_idx = s_sim_sleep.preset_idx;
    state.sleep_remaining_s = static_cast<uint16_t>((s_sim_sleep.remaining_ms + 999U) / 1000U);

    state.alarm_enabled = s_sim_cfg.alarm_enabled;
    state.alarm_hour = s_sim_cfg.alarm_hour;
    state.alarm_minute = s_sim_cfg.alarm_minute;
    state.quiet_hours = s_sim_cfg.quiet_hours;
    state.retro_melody = s_sim_cfg.retro_melody;
    state.alarm_radio = s_sim_cfg.alarm_radio;

    watch::copy_recent_logs_to_state(&state);
    return state;
}

watch::State qa_connected_state() {
    watch::State state = demo_state();
    state.time_valid = true;
    state.hour = 15;
    state.minute = 59;
    state.second = 24;
    state.weekday = 0;
    state.year = 2026;
    state.month = 11;
    state.day = 29;
    state.aod_active = false;
    state.radio_status = watch::RadioStatus::Playing;
    state.radio_codec = watch::RadioCodec::Mp3;
    state.eq_mode = watch::RadioEqMode::BassBoost;
    state.radio_bitrate_kbps = 128;
    state.radio_sample_hz = 48000;
    state.radio_buffer_pct = 98;
    state.radio_vu_level = 16;
    state.radio_bass_level = 34;
    state.radio_treble_level = 28;
    state.radio_volume = 68;
    state.stream_elapsed_s = 183U;
    state.marquee_step = 0U;
    state.active_station = 2;  // FIP JAZZ
    state.browse_station = 2;
    snprintf(state.radio_title, sizeof(state.radio_title), "%s",
             "CHET BAKER - ALMOST BLUE (LIVE TOKYO)");
    return state;
}

bool save_bmp(const char * path) {
    SDL_Renderer * renderer = static_cast<SDL_Renderer *>(
        lv_sdl_window_get_renderer(s_display));
    if (renderer == nullptr) {
        fprintf(stderr, "No SDL renderer is available for the screenshot.\n");
        return false;
    }
    const int pitch = 468 * 4;
    std::vector<uint8_t> pixels(static_cast<size_t>(468 * 468 * 4));
    if (SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888,
                             pixels.data(), pitch) != 0) {
        fprintf(stderr, "SDL screenshot failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_Surface * surface = SDL_CreateRGBSurfaceWithFormatFrom(
        pixels.data(), 468, 468, 32, pitch, SDL_PIXELFORMAT_ARGB8888);
    if (surface == nullptr) {
        fprintf(stderr, "SDL surface creation failed: %s\n", SDL_GetError());
        return false;
    }
    bool saved = false;
    if (SDL_SaveBMP(surface, path) != 0) {
        fprintf(stderr, "Could not write screenshot %s: %s\n",
                path, SDL_GetError());
    } else {
        printf("Screenshot written to %s\n", path);
        saved = true;
    }
    SDL_FreeSurface(surface);
    return saved;
}

int SDLCALL observe_events(void *, SDL_Event * event) {
    if (event->type == SDL_QUIT) {
        s_quit = true;
    } else if (event->type == SDL_KEYDOWN && event->key.repeat == 0) {
        switch (event->key.keysym.sym) {
            case SDLK_ESCAPE: s_quit = true; break;
            case SDLK_a: s_cycle_mode = true; break;
            case SDLK_b: s_right_btn = true; break;
            case SDLK_s: s_next_btn = true; break;
            case SDLK_r: s_prev_btn = true; break;
            case SDLK_t: s_sleep_btn = true; break;
            case SDLK_l: s_toggle_el = true; break;
            case SDLK_o: s_toggle_aod = true; break;
            case SDLK_p: s_screenshot = true; break;
            default: break;
        }
    }
    return 1;
}

void render_frame(bool force) {
    static uint32_t s_last_elapsed = 0xFFFFFFFFu;
    static uint32_t s_last_marquee = 0xFFFFFFFFu;
    static uint32_t s_last_vu_tick = 0xFFFFFFFFu;
    const watch::State current = demo_state();
    const uint32_t vu_tick = SDL_GetTicks() / 60U;
    const auto mode = watch::ui::current_mode();
    const bool vu_live = (s_sim_radio_status == watch::RadioStatus::Playing) &&
                         (mode == watch::ui::FaceMode::Radio ||
                          mode == watch::ui::FaceMode::Presets);
    if (force || current.stream_elapsed_s != s_last_elapsed ||
        current.marquee_step != s_last_marquee ||
        (vu_live && vu_tick != s_last_vu_tick)) {
        s_last_elapsed = current.stream_elapsed_s;
        s_last_marquee = current.marquee_step;
        s_last_vu_tick = vu_tick;
        watch::ui::set_state(current);
    }
    lv_timer_handler();
}

bool check(const char * name, bool condition, unsigned * passed,
           unsigned * failed) {
    printf("[%s] %s\n", condition ? "PASS" : "FAIL", name);
    if (condition) ++*passed;
    else ++*failed;
    return condition;
}

bool run_tests() {
    unsigned passed = 0;
    unsigned failed = 0;
    constexpr char setup_req[] = "{\"cmd\":\"ping\",\"id\":7}\t\r\n";
    JsonDocument setup_doc;
    const bool setup_ok = watch::deserialize_json_object_exact(
        setup_req, sizeof(setup_req) - 1, &setup_doc);
    const JsonString setup_cmd = setup_doc["cmd"].as<JsonString>();
    JsonDocument arr_doc;
    const bool rejects_arr = !watch::deserialize_json_object_exact("[]", 2, &arr_doc);
    constexpr char trailing_req[] = "{\"cmd\":\"ping\"}extra";
    JsonDocument trail_doc;
    const bool rejects_trail = !watch::deserialize_json_object_exact(
        trailing_req, sizeof(trailing_req) - 1, &trail_doc);
    check("setup JSON enforces single object, JsonString match, and rejects trailing garbage",
          setup_ok && setup_cmd == "ping" && setup_doc["id"].as<int>() == 7 &&
              rejects_arr && rejects_trail,
          &passed, &failed);

    watch::State state;
    state.time_valid = true;
    state.hour = 0;
    state.minute = 7;
    state.second = 9;
    char text[16];

    check("validates leap days and rejects impossible dates",
          watch::valid_date(2024, 2, 29) &&
          !watch::valid_date(2023, 2, 29) &&
          !watch::valid_date(2024, 13, 1),
          &passed, &failed);
    check("maps dates to the correct weekday",
          watch::weekday_for_date(2024, 2, 29) == 4 &&
          strcmp(watch::weekday_name(0), "SUN") == 0 &&
          strcmp(watch::weekday_name(7), "---") == 0,
          &passed, &failed);
    check("validates clock boundaries",
          watch::valid_time(0, 0, 0) && watch::valid_time(23, 59, 59) &&
          !watch::valid_time(24, 0, 0) && !watch::valid_time(12, 60, 0),
          &passed, &failed);

    const bool midnight_24 = watch::format_clock(state, true, text, sizeof(text)) &&
        strcmp(text, "00:07") == 0;
    const bool midnight_12 = watch::format_clock(state, false, text, sizeof(text)) &&
        strcmp(text, "12:07") == 0;
    state.hour = 12;
    const bool noon_12 = watch::format_clock(state, false, text, sizeof(text)) &&
        strcmp(text, "12:07") == 0;
    state.hour = 5;
    const bool morning_12 = watch::format_clock(state, false, text, sizeof(text)) &&
        strcmp(text, "05:07") == 0 &&
        watch::display_hour(0, false) == 12 &&
        watch::display_hour(13, false) == 1 &&
        watch::display_hour(13, true) == 13;
    watch::State invalid_state;
    const bool invalid_clock_rejected =
        !watch::format_clock(invalid_state, true, text, sizeof(text)) &&
        !watch::format_clock(state, true, text, 5);
    check("formats midnight/noon/12h/24h hours and rejects invalid inputs",
          midnight_24 && midnight_12 && noon_12 && morning_12 &&
          invalid_clock_rejected,
          &passed, &failed);

    // Web radio helpers: default stations, URL validation, ICY parsing, codec detection.
    watch::RadioStation def_stations[watch::kMaxStations];
    const uint8_t def_cnt = watch::populate_default_stations(def_stations, watch::kMaxStations);
    const bool urls_ok =
        def_cnt >= 8 &&
        watch::is_valid_stream_url("http://stream.radioparadise.com/mp3-128") &&
        watch::is_valid_stream_url("https://icecast.example.org:8443/live.aac") &&
        !watch::is_valid_stream_url("ftp://bad.host/stream") &&
        !watch::is_valid_stream_url("http://bad host/stream") &&
        !watch::is_valid_stream_url("http:///nohost") &&
        !watch::is_valid_stream_url("");
    char clean_name[watch::kStationNameBytes] = {};
    watch::sanitize_station_name("  fip \n jazz\t90 ", clean_name, sizeof(clean_name));
    char icy_title[watch::kRadioTitleBytes] = {};
    const bool icy_ok =
        watch::parse_icy_stream_title(
            "StreamTitle='Miles Davis &amp; Coltrane - So What';StreamUrl='http://x';",
            icy_title, sizeof(icy_title)) &&
        strcmp(icy_title, "Miles Davis & Coltrane - So What") == 0 &&
        !watch::parse_icy_stream_title("StreamUrl='only';", icy_title, sizeof(icy_title));
    const bool codec_ok =
        watch::detect_codec_from_content_type("audio/aacp", "http://x/s") == watch::RadioCodec::Aac &&
        watch::detect_codec_from_content_type("audio/mpeg", "http://x/s") == watch::RadioCodec::Mp3 &&
        watch::detect_codec_from_content_type("", "https://cdn.ex/stream.aac") == watch::RadioCodec::Aac &&
        strcmp(watch::radio_status_label(watch::RadioStatus::Playing), "LIVE") == 0 &&
        strcmp(watch::radio_codec_label(watch::RadioCodec::Aac), "AAC") == 0;
    check("validates stream URLs, sanitizes names, parses ICY metadata, detects codecs",
          urls_ok && strcmp(clean_name, "FIP JAZZ 90") == 0 && icy_ok && codec_ok,
          &passed, &failed);

    // Sleep timer & volume clamping.
    watch::RadioSleepTimer stmr;
    watch::sleep_timer_init(&stmr, 0);
    const bool st_off = (stmr.preset_idx == 0 && stmr.remaining_ms == 0);
    watch::sleep_timer_cycle(&stmr);  // 15m = 900000 ms
    const bool st_15 = (stmr.preset_idx == 1 && stmr.remaining_ms == 900000U);
    const bool mid_tick = watch::sleep_timer_tick(&stmr, 300000U);
    const bool end_tick = watch::sleep_timer_tick(&stmr, 600000U);
    check("manages radio sleep timer presets, countdown expiration, and volume clamping",
          st_off && st_15 && !mid_tick && end_tick &&
          stmr.preset_idx == 0 && stmr.remaining_ms == 0 &&
          watch::clamp_volume_pct(-10) == 0 &&
          watch::clamp_volume_pct(65) == 65 &&
          watch::clamp_volume_pct(150) == 100,
          &passed, &failed);

    watch::log_clear();
    for (int i = 1; i <= 28; ++i) {
        watch::log_push_fmt("evt-%02d", i);
    }
    watch::State log_state;
    watch::copy_recent_logs_to_state(&log_state);
    check("maintains bounded 24-entry RAM log ring and recent slice",
          watch::log_count() == watch::kLogRingCapacity &&
          strcmp(watch::log_newest(0), "evt-28") == 0 &&
          log_state.log_line_count == 5 &&
          strcmp(log_state.log_lines[4], "evt-28") == 0,
          &passed, &failed);

    watch::WatchConfig cfg;
    snprintf(cfg.wifi_ssid, sizeof(cfg.wifi_ssid), "%s", "KeepNet");
    snprintf(cfg.wifi_password, sizeof(cfg.wifi_password), "%s", "Secret99");
    const char cfg_patch[] =
        "{\"city\":\"geneva\",\"haptic\":false,\"chime\":false,\"aod_s\":15,"
        "\"el_s\":1,\"volume\":85,\"autoplay\":true,\"shake_skip\":true,"
        "\"alarm_radio\":false,\"ssid\":\"NewNet\",\"pass\":\"\","
        "\"stations\":[{\"name\":\"My Jazz\",\"url\":\"https://jazz.example.org/stream\"},"
        "{\"name\":\"Chill\",\"url\":\"http://chill.example.org/mp3\"}],\"active_station\":1}";
    char err_msg[96] = {};
    const bool non_cred_ok = watch::parse_watch_config_json(
        cfg_patch, sizeof(cfg_patch) - 1, &cfg, false, err_msg, sizeof(err_msg));
    const bool cred_kept_on_non_cred =
        strcmp(cfg.wifi_ssid, "KeepNet") == 0 &&
        strcmp(cfg.wifi_password, "Secret99") == 0;
    const bool patch_allowed = watch::parse_watch_config_json(
        cfg_patch, sizeof(cfg_patch) - 1, &cfg, true, err_msg, sizeof(err_msg));
    const bool ssid_change_dropped_pass =
        strcmp(cfg.wifi_ssid, "NewNet") == 0 && cfg.wifi_password[0] == '\0' &&
        cfg.el_backlight_s == watch::kMinElBacklightS;
    const char same_ssid_pw[] = "{\"ssid\":\"NewNet\",\"pass\":\"FreshKey1\"}";
    const bool set_new_pw = watch::parse_watch_config_json(
        same_ssid_pw, sizeof(same_ssid_pw) - 1, &cfg, true);
    const char same_ssid_blank[] = "{\"ssid\":\"NewNet\",\"pass\":\"\"}";
    const bool kept_same_pw = watch::parse_watch_config_json(
        same_ssid_blank, sizeof(same_ssid_blank) - 1, &cfg, true) &&
        strcmp(cfg.wifi_password, "FreshKey1") == 0;
    char masked[2048];
    const bool masked_ok = watch::format_watch_config_json(cfg, true, masked, sizeof(masked), true);
    const char bad_station_json[] =
        "{\"stations\":[{\"name\":\"Bad\",\"url\":\"ftp://nope.org/x\"}]}";
    const watch::WatchConfig before_bad_st = cfg;
    const bool bad_station_rejected =
        !watch::parse_watch_config_json(bad_station_json, sizeof(bad_station_json) - 1,
                                        &cfg, true, err_msg, sizeof(err_msg)) &&
        cfg.station_count == before_bad_st.station_count;
    const char utf8_ssid_json[] =
        "{\"ssid\":\"Caf\xC3\xA9 \xE2\x98\x95\",\"pass\":\"\"}";
    const bool utf8_ssid_ok = watch::parse_watch_config_json(
        utf8_ssid_json, sizeof(utf8_ssid_json) - 1, &cfg, true) &&
        strcmp(cfg.wifi_ssid, "Caf\xC3\xA9 \xE2\x98\x95") == 0;
    check("parses RadioWatch WatchConfig & stations JSON safely and masks secrets",
          non_cred_ok && cred_kept_on_non_cred && patch_allowed &&
          ssid_change_dropped_pass && set_new_pw && kept_same_pw &&
          strcmp(cfg.city, "GENEVA") == 0 && cfg.volume == 85 &&
          cfg.autoplay && cfg.shake_skip_enabled && !cfg.alarm_radio &&
          cfg.station_count == 2 && cfg.active_station == 1 &&
          strcmp(cfg.stations[0].name, "MY JAZZ") == 0 &&
          masked_ok && strstr(masked, "FreshKey1") == nullptr &&
          strstr(masked, "\"wifi_set\":true") != nullptr &&
          strstr(masked, "\"stations\":[") != nullptr &&
          bad_station_rejected && utf8_ssid_ok,
          &passed, &failed);

    static constexpr const char * kZurichTz = "CET-1CEST,M3.5.0,M10.5.0/3";
    watch::WatchConfig sched_cfg;
    sched_cfg.alarm_enabled = true;
    sched_cfg.alarm_hour = 7;
    sched_cfg.alarm_minute = 30;
    watch::AlarmKey latch;
    watch::AlarmOccurrence occ;
    const int64_t late_min_utc = watch::utc_ymdhms_to_epoch(2026, 1, 15, 6, 30, 45);
    const bool awake_late_fires =
        watch::evaluate_awake_alarm(late_min_utc, kZurichTz, sched_cfg, &latch, &occ);
    const bool awake_same_min_dedup =
        !watch::evaluate_awake_alarm(late_min_utc + 10, kZurichTz, sched_cfg, &latch, nullptr);
    watch::AlarmKey wake_latch;
    watch::AlarmOccurrence pending_occ;
    const int64_t pre_wake_utc = watch::utc_ymdhms_to_epoch(2026, 1, 15, 6, 29, 0);
    const uint32_t wake_s =
        watch::alarm_sleep_seconds(pre_wake_utc, kZurichTz, sched_cfg, wake_latch, &pending_occ);
    const bool timer_wake_latched =
        watch::complete_timer_wake_alarm(sched_cfg, pending_occ, &wake_latch) &&
        !watch::evaluate_awake_alarm(watch::utc_ymdhms_to_epoch(2026, 1, 15, 6, 30, 1),
                                     kZurichTz, sched_cfg, &wake_latch, nullptr);
    check("unifies awake and sleep DST-aware alarm latch",
          awake_late_fires && occ.key.month == 1 && occ.key.day == 15 &&
          awake_same_min_dedup && wake_s == 60 && timer_wake_latched &&
          watch::alarm_minutes_until(7, 30, 7, 30) == 0 &&
          watch::alarm_minutes_until(7, 29, 7, 30) == 1,
          &passed, &failed);

    const int64_t legacy_winter_utc =
        watch::rtc_fields_to_utc_epoch(2026, 1, 15, 7, 30, 12, false, kZurichTz);
    const int64_t migrated_winter_utc =
        watch::rtc_fields_to_utc_epoch(2026, 1, 15, 6, 30, 12, true, kZurichTz);
    check("preserves clock across legacy local-RTC upgrade and UTC boot",
          legacy_winter_utc == watch::utc_ymdhms_to_epoch(2026, 1, 15, 6, 30, 12) &&
          migrated_winter_utc == legacy_winter_utc,
          &passed, &failed);

    watch::hw::PortalEvents q;
    q.enqueue_action(watch::hw::PortalAction::RadioToggle);
    q.enqueue_action(watch::hw::PortalAction::RadioNext);
    q.enqueue_action(watch::hw::PortalAction::VolumeUp);
    const bool fifo_ok =
        q.action_count == 3 &&
        q.actions[0] == watch::hw::PortalAction::RadioToggle &&
        q.actions[1] == watch::hw::PortalAction::RadioNext &&
        q.actions[2] == watch::hw::PortalAction::VolumeUp;
    const bool aod_bars_ok =
        watch::aod_battery_bars(false, 80) == 0 &&
        watch::aod_battery_bars(true, 92) == 18 &&
        watch::aod_battery_bars(true, 100) == 20;
    check("preserves FIFO portal actions and AOD battery bars",
          fifo_ok && aod_bars_ok, &passed, &failed);

    lv_init();
    lv_display_t * test_disp = lv_display_create(468, 468);
    static uint32_t test_fb[468 * 8];
    lv_display_set_flush_cb(test_disp, [](lv_display_t * d, const lv_area_t *, uint8_t *) {
        lv_display_flush_ready(d);
    });
    lv_display_set_buffers(test_disp, test_fb, nullptr, sizeof(test_fb),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    watch::ui::create(lv_screen_active());
    watch::ui::set_mode(watch::ui::FaceMode::Radio);
    watch::State bay_st = qa_connected_state();
    watch::ui::set_state(bay_st);
    const uint32_t c0 = watch::ui::radio_bay_render_count();
    // Changing only VU/Bass/Treble or marquee ticks must not trigger radio bay redraw.
    bay_st.second = 25;
    bay_st.radio_vu_level = 20;
    bay_st.radio_bass_level = 41;
    bay_st.radio_treble_level = 33;
    watch::ui::set_state(bay_st);
    const uint32_t c_after_vu = watch::ui::radio_bay_render_count();
    bay_st.radio_status = watch::RadioStatus::Buffering;
    watch::ui::set_state(bay_st);
    const uint32_t c_after_status = watch::ui::radio_bay_render_count();
    bay_st.radio_codec = watch::RadioCodec::Aac;
    watch::ui::set_state(bay_st);
    const uint32_t c_after_codec = watch::ui::radio_bay_render_count();
    check("caches RadioBay on Bass/Treble ticks and invalidates on status/codec changes",
          c_after_vu == c0 && c_after_status == c0 + 1 && c_after_codec == c0 + 2 &&
          watch::next_eq_mode(watch::RadioEqMode::Loud) == watch::RadioEqMode::BassBoost &&
          strcmp(watch::radio_eq_label(watch::RadioEqMode::BassBoost), "BASS+") == 0,
          &passed, &failed);

    JsonDocument exact_doc;
    const char valid_ws[] = "  {\"volume\":70} \r\n";
    const char legacy_flat[] = "{\"id\":1,\"cmd\":\"set_config\",\"volume\":72}";
    const char trail_junk[] = "{\"volume\":70}junk";
    const char concat_obj[] = "{\"volume\":70}{\"volume\":80}";
    const char trail_comment[] = "{\"volume\":70}//c";
    const char lead_comment[] = "/*c*/{\"volume\":70}";
    const char embed_nul[] = "{\"volume\":70}\0x";
    const char trunc_obj[] = "{\"volume\":70";
    watch::WatchConfig frame_cfg;
    char frame_err[64] = {};
    const bool valid_ws_ok =
        watch::deserialize_json_object_exact(valid_ws, sizeof(valid_ws) - 1U, &exact_doc) &&
        watch::parse_watch_config_json(valid_ws, sizeof(valid_ws) - 1U, &frame_cfg, true,
                                       frame_err, sizeof(frame_err)) &&
        frame_cfg.volume == 70;
    const bool legacy_flat_ok =
        watch::parse_watch_config_json(legacy_flat, sizeof(legacy_flat) - 1U, &frame_cfg,
                                       true, frame_err, sizeof(frame_err)) &&
        frame_cfg.volume == 72;
    const bool bad_frames_rejected =
        !watch::deserialize_json_object_exact(trail_junk, sizeof(trail_junk) - 1U, &exact_doc) &&
        !watch::deserialize_json_object_exact(concat_obj, sizeof(concat_obj) - 1U, &exact_doc) &&
        !watch::deserialize_json_object_exact(trail_comment, sizeof(trail_comment) - 1U, &exact_doc) &&
        !watch::deserialize_json_object_exact(lead_comment, sizeof(lead_comment) - 1U, &exact_doc) &&
        !watch::deserialize_json_object_exact(embed_nul, sizeof(embed_nul) - 1U, &exact_doc) &&
        !watch::deserialize_json_object_exact(trunc_obj, sizeof(trunc_obj) - 1U, &exact_doc) &&
        !watch::deserialize_json_object_exact("[1,2]", 5U, &exact_doc) &&
        !watch::deserialize_json_object_exact("123", 3U, &exact_doc) &&
        !watch::deserialize_json_object_exact("  \r\n\t", 5U, &exact_doc) &&
        !watch::deserialize_json_object_exact("", 0U, &exact_doc) &&
        !watch::parse_watch_config_json(trail_junk, sizeof(trail_junk) - 1U, &frame_cfg, true,
                                        frame_err, sizeof(frame_err)) &&
        strcmp(frame_err, "invalid_json") == 0 &&
        frame_cfg.volume == 72;
    check("enforces full-frame JSON object boundaries and accepts valid legacy payloads",
          valid_ws_ok && legacy_flat_ok && bad_frames_rejected,
          &passed, &failed);

    // Multi-Wi-Fi storage, deduplication, rename-safe password isolation & RSSI ranking (BP-02).
    watch::WatchConfig mcfg;
    const char multi_set[] =
        "{\"wifi_networks\":["
        "{\"ssid\":\"HomeNet\",\"pass\":\"secret123\"},"
        "{\"ssid\":\"CafeGuest\",\"clear_pass\":true},"
        "{\"ssid\":\"HomeNet\",\"pass\":\"ignored_dup\"},"
        "{\"ssid\":\"Office5G\",\"pass\":\"officepw\"}]}";
    char merr[40] = {};
    const bool multi_ok =
        watch::parse_watch_config_json(multi_set, sizeof(multi_set) - 1U, &mcfg,
                                       true, merr, sizeof(merr)) &&
        mcfg.wifi_network_count == 3U &&
        strcmp(mcfg.wifi_networks[0].ssid, "HomeNet") == 0 &&
        strcmp(mcfg.wifi_networks[0].password, "secret123") == 0 &&
        strcmp(mcfg.wifi_networks[1].ssid, "CafeGuest") == 0 &&
        mcfg.wifi_networks[1].password[0] == '\0' &&
        strcmp(mcfg.wifi_networks[2].ssid, "Office5G") == 0 &&
        strcmp(mcfg.wifi_networks[2].password, "officepw") == 0 &&
        strcmp(mcfg.wifi_ssid, "HomeNet") == 0 &&
        watch::has_saved_wifi(mcfg);

    // Rename-safe password isolation + preserving password on unchanged SSID.
    const char multi_rename[] =
        "{\"wifi_networks\":["
        "{\"ssid\":\"HomeNet\"},"
        "{\"ssid\":\"OfficeRenamed\"}]}";
    const bool rename_safe =
        watch::parse_watch_config_json(multi_rename, sizeof(multi_rename) - 1U, &mcfg,
                                       true, merr, sizeof(merr)) &&
        mcfg.wifi_network_count == 2U &&
        strcmp(mcfg.wifi_networks[0].password, "secret123") == 0 &&
        strcmp(mcfg.wifi_networks[1].ssid, "OfficeRenamed") == 0 &&
        mcfg.wifi_networks[1].password[0] == '\0';

    // >5 networks rejected.
    const char too_many[] =
        "{\"wifi_networks\":["
        "{\"ssid\":\"A\"},{\"ssid\":\"B\"},{\"ssid\":\"C\"},"
        "{\"ssid\":\"D\"},{\"ssid\":\"E\"},{\"ssid\":\"F\"}]}";
    const bool cap_enforced =
        !watch::parse_watch_config_json(too_many, sizeof(too_many) - 1U, &mcfg,
                                        true, merr, sizeof(merr)) &&
        strcmp(merr, "too_many_wifi_networks") == 0;

    // Masked JSON export hides password and emits has_pass.
    char mjson[3072] = {};
    const bool multi_masked_ok =
        watch::format_watch_config_json(mcfg, true, mjson, sizeof(mjson), false) &&
        strstr(mjson, "secret123") == nullptr &&
        strstr(mjson, "\"has_pass\":true") != nullptr &&
        strstr(mjson, "\"has_pass\":false") != nullptr;

    // Strongest-RSSI ranking with duplicate BSSID max selection.
    watch::ScannedNetwork scans[4] = {};
    snprintf(scans[0].ssid, sizeof(scans[0].ssid), "StrangerNet"); scans[0].rssi = -30;
    snprintf(scans[1].ssid, sizeof(scans[1].ssid), "HomeNet"); scans[1].rssi = -82;
    snprintf(scans[2].ssid, sizeof(scans[2].ssid), "OfficeRenamed"); scans[2].rssi = -58;
    snprintf(scans[3].ssid, sizeof(scans[3].ssid), "HomeNet"); scans[3].rssi = -45;
    uint8_t ranked_idx[watch::kMaxWifiNetworks] = {};
    int8_t ranked_rssi[watch::kMaxWifiNetworks] = {};
    const size_t ranked_n = watch::rank_matching_wifi_networks(
        mcfg, scans, 4, ranked_idx, ranked_rssi, watch::kMaxWifiNetworks);
    const bool rssi_ok =
        ranked_n == 2U &&
        ranked_idx[0] == 0U && ranked_rssi[0] == -45 &&
        ranked_idx[1] == 1U && ranked_rssi[1] == -58;

    watch::WatchConfig mcfg2 = mcfg;
    const bool eq_ok = watch::wifi_networks_equal(mcfg, mcfg2);
    mcfg2.wifi_networks[0].password[0] = 'X';
    const bool neq_ok = !watch::wifi_networks_equal(mcfg, mcfg2);

    check("supports multi-Wi-Fi normalization, masking, rename safety, and strongest-RSSI ranking",
          multi_ok && rename_safe && cap_enforced && multi_masked_ok && rssi_ok && eq_ok && neq_ok,
          &passed, &failed);

    printf("Feature tests: %u passed, %u failed.\n", passed, failed);
    return failed == 0;
}

void on_sim_touch(watch::ui::TouchAction act, int32_t value) {
    const auto m = watch::ui::current_mode();
    switch (act) {
        case watch::ui::TouchAction::PrevStation:
            if (s_sim_cfg.station_count > 0U) {
                s_sim_cfg.active_station = static_cast<uint8_t>(
                    (s_sim_cfg.active_station + s_sim_cfg.station_count - 1U) %
                    s_sim_cfg.station_count);
                s_sim_browse = s_sim_cfg.active_station;
            }
            break;
        case watch::ui::TouchAction::Play:
            s_sim_radio_status = watch::RadioStatus::Playing;
            break;
        case watch::ui::TouchAction::Stop:
            s_sim_radio_status = watch::RadioStatus::Stopped;
            break;
        case watch::ui::TouchAction::NextStation:
            if (m == watch::ui::FaceMode::System) {
                s_sim_sys_subpage = static_cast<uint8_t>((s_sim_sys_subpage + 1U) % 3U);
            } else if (m == watch::ui::FaceMode::Presets) {
                s_sim_cfg.active_station = s_sim_browse;
                s_sim_radio_status = watch::RadioStatus::Playing;
                watch::ui::set_mode(watch::ui::FaceMode::Radio);
            } else if (s_sim_cfg.station_count > 0U) {
                s_sim_cfg.active_station = static_cast<uint8_t>(
                    (s_sim_cfg.active_station + 1U) % s_sim_cfg.station_count);
                s_sim_browse = s_sim_cfg.active_station;
            }
            break;
        case watch::ui::TouchAction::TogglePlaylist:
            if (m == watch::ui::FaceMode::Presets) {
                watch::ui::set_mode(watch::ui::FaceMode::Radio);
            } else {
                s_sim_browse = s_sim_cfg.active_station;
                watch::ui::set_mode(watch::ui::FaceMode::Presets);
            }
            break;
        case watch::ui::TouchAction::CycleEq:
            s_sim_cfg.eq_mode = watch::next_eq_mode(s_sim_cfg.eq_mode);
            break;
        case watch::ui::TouchAction::SelectStationOffset:
            if (s_sim_cfg.station_count > 0U) {
                const uint8_t cnt = s_sim_cfg.station_count;
                uint8_t start = 0U;
                if (cnt > 5U && s_sim_browse >= 2U) {
                    start = static_cast<uint8_t>(s_sim_browse - 2U);
                    if (start + 5U > cnt) start = static_cast<uint8_t>(cnt - 5U);
                }
                const uint8_t tgt = static_cast<uint8_t>(start + value);
                if (tgt < cnt) {
                    s_sim_cfg.active_station = tgt;
                    s_sim_browse = tgt;
                    s_sim_radio_status = watch::RadioStatus::Playing;
                    watch::ui::set_mode(watch::ui::FaceMode::Radio);
                }
            }
            break;
        case watch::ui::TouchAction::SetVolumePct:
            s_sim_cfg.volume = watch::clamp_volume_pct(value);
            break;
        case watch::ui::TouchAction::VolDown:
            s_sim_cfg.volume = watch::clamp_volume_pct(
                static_cast<int32_t>(s_sim_cfg.volume) - 5);
            break;
        case watch::ui::TouchAction::VolUp:
            s_sim_cfg.volume = watch::clamp_volume_pct(
                static_cast<int32_t>(s_sim_cfg.volume) + 5);
            break;
        case watch::ui::TouchAction::ToggleVolKeys:
            s_sim_vol_keys = !s_sim_vol_keys;
            break;
        case watch::ui::TouchAction::ToggleSystem:
            watch::ui::set_mode(m == watch::ui::FaceMode::System
                                    ? watch::ui::FaceMode::Radio
                                    : watch::ui::FaceMode::System);
            break;
        case watch::ui::TouchAction::None:
            s_sim_aod = false;
            break;
    }
    render_frame(true);
}

bool setup_display() {
    lv_init();
    s_display = lv_sdl_window_create(468, 468);
    if (s_display == nullptr) return false;
    lv_sdl_window_set_title(s_display, "AMP WATCH - 468x468");
    lv_sdl_mouse_create();
    SDL_AddEventWatch(observe_events, nullptr);
    watch::ui::set_touch_cb(on_sim_touch);
    watch::ui::create(lv_screen_active());
    return true;
}

}  // namespace

int main(int argc, char ** argv) {
    watch::sleep_timer_init(&s_sim_sleep, 0);
    s_last_sim_tick_ms = SDL_GetTicks();

    const char * screenshot_directory = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--qa-tests") == 0) {
            return run_tests() ? 0 : 1;
        }
        if (strcmp(argv[i], "--qa-shots") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "--qa-shots requires an output directory.\n");
                return 2;
            }
            screenshot_directory = argv[++i];
        }
    }

    if (!setup_display()) {
        fprintf(stderr, "Could not create the SDL/LVGL preview window.\n");
        return 1;
    }

    if (screenshot_directory != nullptr) {
        if (_mkdir(screenshot_directory) != 0 && errno != EEXIST) {
            fprintf(stderr, "Could not create screenshot directory %s.\n",
                    screenshot_directory);
            return 1;
        }
        bool ok = true;
        char path[512];
        const auto screenshot = [&path, screenshot_directory](const char * name) {
            lv_obj_invalidate(lv_screen_active());
            lv_refr_now(s_display);
            SDL_Delay(20);
            lv_timer_handler();
            const int written = snprintf(path, sizeof(path), "%s/%s",
                                         screenshot_directory, name);
            return written > 0 && static_cast<size_t>(written) < sizeof(path);
        };

        // 01: AMP Watch main Winamp 2.91 live face (Bass L / Treble R bezel + stepped marquee).
        watch::ui::set_mode(watch::ui::FaceMode::Radio);
        watch::ui::set_state(qa_connected_state());
        ok = screenshot("01_amp_live.bmp") && save_bmp(path) && ok;

        // 02: Full curved AMP Playlist screen (BtnA overlay, no outer enclosing rectangle).
        watch::ui::set_mode(watch::ui::FaceMode::Presets);
        watch::State presets_st = qa_connected_state();
        presets_st.active_station = 2;
        presets_st.browse_station = 2;
        watch::ui::set_state(presets_st);
        ok = screenshot("02_amp_playlist.bmp") && save_bmp(path) && ok;

        // 03: Buffering AAC stream.
        watch::ui::set_mode(watch::ui::FaceMode::Radio);
        watch::State buf_st = qa_connected_state();
        buf_st.battery_charging = true;
        buf_st.battery_percent = 78;
        buf_st.active_station = 4;
        buf_st.radio_status = watch::RadioStatus::Buffering;
        buf_st.radio_codec = watch::RadioCodec::Aac;
        buf_st.radio_bitrate_kbps = 64;
        buf_st.radio_sample_hz = 44100;
        buf_st.radio_buffer_pct = 64;
        buf_st.radio_bass_level = 12;
        buf_st.radio_treble_level = 8;
        buf_st.radio_title[0] = '\0';
        watch::ui::set_state(buf_st);
        ok = screenshot("03_amp_buffering.bmp") && save_bmp(path) && ok;

        // 04: System Diagnostics page 1/3.
        watch::ui::set_mode(watch::ui::FaceMode::System);
        watch::State sys_state = qa_connected_state();
        sys_state.battery_charging = true;
        sys_state.sys_subpage = 0;
        watch::ui::set_state(sys_state);
        ok = screenshot("04_amp_system_diag.bmp") && save_bmp(path) && ok;

        // 05: AMOLED Pure-Radio Always-On Display (AOD) dim CH + Bass/Treble + battery.
        watch::ui::set_mode(watch::ui::FaceMode::Radio);
        watch::State aod_state = qa_connected_state();
        aod_state.aod_active = true;
        watch::ui::set_state(aod_state);
        ok = screenshot("05_amp_aod_dim.bmp") && save_bmp(path) && ok;

        // 06: Offline paused baseline.
        watch::ui::set_mode(watch::ui::FaceMode::Radio);
        watch::State offline;
        offline.station_count = s_sim_cfg.station_count;
        for (uint8_t i = 0; i < s_sim_cfg.station_count && i < watch::kMaxStations; ++i) {
            snprintf(offline.station_names[i], sizeof(offline.station_names[i]), "%s",
                     s_sim_cfg.stations[i].name);
        }
        watch::ui::set_state(offline);
        ok = screenshot("06_amp_offline.bmp") && save_bmp(path) && ok;
        return ok ? 0 : 1;
    }

    printf("AMP Watch running. A=Playlist/Back, B=Next/Play, L=System, Click buttons/slider, O=AOD, P=Shot, Esc=Quit.\n");
    render_frame(true);
    while (!s_quit) {
        const uint32_t now_ms = SDL_GetTicks();
        const uint32_t dt_ms = now_ms - s_last_sim_tick_ms;
        s_last_sim_tick_ms = now_ms;
        if (watch::sleep_timer_tick(&s_sim_sleep, dt_ms)) {
            s_sim_radio_status = watch::RadioStatus::Stopped;
        }

        bool refresh = false;
        if (s_cycle_mode) {
            s_cycle_mode = false;
            watch::ui::cycle_mode();
            if (watch::ui::current_mode() == watch::ui::FaceMode::Presets) {
                s_sim_browse = s_sim_cfg.active_station;
            }
            refresh = true;
        }
        if (s_right_btn) {
            s_right_btn = false;
            const auto m = watch::ui::current_mode();
            if (m == watch::ui::FaceMode::Radio && s_sim_cfg.station_count > 0U) {
                s_sim_cfg.active_station = static_cast<uint8_t>(
                    (s_sim_cfg.active_station + 1U) % s_sim_cfg.station_count);
                s_sim_browse = s_sim_cfg.active_station;
                s_sim_radio_status = watch::RadioStatus::Playing;
            } else if (m == watch::ui::FaceMode::Presets) {
                s_sim_cfg.active_station = s_sim_browse;
                s_sim_radio_status = watch::RadioStatus::Playing;
                watch::ui::set_mode(watch::ui::FaceMode::Radio);
            } else if (m == watch::ui::FaceMode::System) {
                s_sim_sys_subpage = static_cast<uint8_t>((s_sim_sys_subpage + 1U) % 3U);
            }
            refresh = true;
        }
        if (s_next_btn) {
            s_next_btn = false;
            const auto m = watch::ui::current_mode();
            if (m == watch::ui::FaceMode::Presets && s_sim_cfg.station_count > 0U) {
                s_sim_browse = static_cast<uint8_t>(
                    (s_sim_browse + 1U) % s_sim_cfg.station_count);
            } else {
                s_sim_cfg.volume = watch::clamp_volume_pct(static_cast<int>(s_sim_cfg.volume) + 5);
            }
            refresh = true;
        }
        if (s_prev_btn) {
            s_prev_btn = false;
            const auto m = watch::ui::current_mode();
            if (m == watch::ui::FaceMode::Presets && s_sim_cfg.station_count > 0U) {
                s_sim_browse = static_cast<uint8_t>(
                    (s_sim_browse + s_sim_cfg.station_count - 1U) %
                    s_sim_cfg.station_count);
            } else {
                s_sim_cfg.volume = watch::clamp_volume_pct(static_cast<int>(s_sim_cfg.volume) - 5);
            }
            refresh = true;
        }
        if (s_sleep_btn) {
            s_sleep_btn = false;
            s_sim_cfg.eq_mode = watch::next_eq_mode(s_sim_cfg.eq_mode);
            refresh = true;
        }
        if (s_toggle_el) {
            s_toggle_el = false;
            const auto m = watch::ui::current_mode();
            watch::ui::set_mode(m == watch::ui::FaceMode::System
                                    ? watch::ui::FaceMode::Radio
                                    : watch::ui::FaceMode::System);
            refresh = true;
        }
        if (s_toggle_aod) {
            s_toggle_aod = false;
            s_sim_aod = !s_sim_aod;
            refresh = true;
        }
        render_frame(refresh);
        if (s_screenshot) {
            lv_obj_invalidate(lv_screen_active());
            lv_refr_now(s_display);
            save_bmp("watch_face.bmp");
            s_screenshot = false;
        }
        SDL_Delay(20);
    }
    return 0;
}

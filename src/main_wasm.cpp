#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#else
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif
#endif

#include "lvgl.h"
#include "ui/watch_face.h"
#include "watch/watch_state.h"

namespace {

constexpr int kPanelSize = 468;
constexpr int kDrawBufLines = 48;

uint8_t s_rgba[kPanelSize * kPanelSize * 4] = {};
uint8_t s_draw_buf[kPanelSize * kDrawBufLines * 4] = {};
lv_display_t * s_disp = nullptr;
lv_indev_t * s_pointer = nullptr;

int32_t s_ptr_x = kPanelSize / 2;
int32_t s_ptr_y = kPanelSize / 2;
bool s_ptr_pressed = false;

watch::State s_state;
watch::WatchConfig s_cfg;
watch::RadioSleepTimer s_sleep;
watch::RadioStatus s_radio_status = watch::RadioStatus::Playing;

bool s_initialized = false;
uint32_t s_now_ms = 0;
uint32_t s_last_elapsed_s = 0xFFFFFFFFu;
uint32_t s_last_marquee = 0xFFFFFFFFu;
uint32_t s_last_vu_tick = 0xFFFFFFFFu;
uint8_t s_browse = 0;
bool s_dirty = true;

void sync_models() {
    snprintf(s_state.city, sizeof(s_state.city), "%s",
             s_cfg.city[0] != '\0' ? s_cfg.city : "ZURICH");
    s_state.wifi_connected = true;
    s_state.wifi_rssi = -54;
    snprintf(s_state.wifi_ssid, sizeof(s_state.wifi_ssid), "%s", "DEMO-WIFI");
    s_state.battery_valid = true;
    s_state.battery_percent = 92;
    s_state.battery_mv = 4120;
    s_state.vbus_mv = 4980;
    s_state.imu_available = true;
    s_state.free_dram_kb = 238;
    s_state.free_psram_kb = 7960;
    s_state.stack_hwm_words = 2180;
    s_state.cpu_mhz = s_state.aod_active ? 80 : 240;

    s_state.sound_enabled = s_cfg.speaker_enabled;
    s_state.haptic_enabled = s_cfg.haptic_enabled;
    s_state.station_count = s_cfg.station_count;
    s_state.active_station = s_cfg.active_station;
    s_state.browse_station = s_browse;
    for (uint8_t i = 0; i < s_cfg.station_count && i < watch::kMaxStations; ++i) {
        snprintf(s_state.station_names[i], sizeof(s_state.station_names[i]), "%s",
                 s_cfg.stations[i].name);
    }

    s_state.radio_status = s_radio_status;
    s_state.radio_codec = watch::RadioCodec::Mp3;
    s_state.eq_mode = s_cfg.eq_mode;
    s_state.radio_bitrate_kbps = 128;
    s_state.radio_sample_hz = 48000;
    s_state.radio_volume = s_cfg.volume;
    s_state.sleep_timer_idx = s_sleep.preset_idx;
    s_state.sleep_remaining_s = static_cast<uint16_t>((s_sleep.remaining_ms + 999U) / 1000U);

    if (s_radio_status == watch::RadioStatus::Playing) {
        s_state.radio_buffer_pct = 94;
        s_state.stream_elapsed_s = 183U + (s_now_ms / 1000U);
        s_state.marquee_step = s_now_ms / 333U;
        s_state.radio_vu_level = static_cast<uint8_t>(10U + ((s_now_ms / 90U) % 11U));
        s_state.radio_bass_level = static_cast<uint8_t>(22U + ((s_now_ms / 70U) % 21U));
        s_state.radio_treble_level = static_cast<uint8_t>(16U + ((s_now_ms / 55U) % 24U));
        snprintf(s_state.radio_title, sizeof(s_state.radio_title), "%s",
                 "CHET BAKER - ALMOST BLUE (LIVE TOKYO) *** FIP JAZZ");
    } else {
        s_state.radio_buffer_pct = 0;
        s_state.radio_vu_level = 0;
        s_state.radio_bass_level = 0;
        s_state.radio_treble_level = 0;
        s_state.marquee_step = s_now_ms / 333U;
        snprintf(s_state.radio_title, sizeof(s_state.radio_title), "%s",
                 "PRESS PLAY OR [B] NEXT STATION");
    }

    watch::copy_recent_logs_to_state(&s_state);
}

void push_ui() {
    sync_models();
    watch::ui::set_state(s_state);
    s_dirty = false;
}

void pointer_read_cb(lv_indev_t *, lv_indev_data_t * data) {
    data->point.x = s_ptr_x;
    data->point.y = s_ptr_y;
    data->state = s_ptr_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void on_touch_cb(watch::ui::TouchAction act, int32_t value) {
    const auto m = watch::ui::current_mode();
    switch (act) {
        case watch::ui::TouchAction::PrevStation:
            if (s_cfg.station_count > 0U) {
                s_cfg.active_station = static_cast<uint8_t>(
                    (s_cfg.active_station + s_cfg.station_count - 1U) %
                    s_cfg.station_count);
                s_browse = s_cfg.active_station;
            }
            break;
        case watch::ui::TouchAction::Play:
            s_radio_status = watch::RadioStatus::Playing;
            break;
        case watch::ui::TouchAction::Stop:
            s_radio_status = watch::RadioStatus::Stopped;
            break;
        case watch::ui::TouchAction::NextStation:
            if (m == watch::ui::FaceMode::System) {
                s_state.sys_subpage = static_cast<uint8_t>((s_state.sys_subpage + 1U) % 3U);
            } else if (m == watch::ui::FaceMode::Presets) {
                s_cfg.active_station = s_browse;
                s_radio_status = watch::RadioStatus::Playing;
                watch::ui::set_mode(watch::ui::FaceMode::Radio);
            } else if (s_cfg.station_count > 0U) {
                s_cfg.active_station = static_cast<uint8_t>(
                    (s_cfg.active_station + 1U) % s_cfg.station_count);
                s_browse = s_cfg.active_station;
            }
            break;
        case watch::ui::TouchAction::TogglePlaylist:
            if (m == watch::ui::FaceMode::Presets) {
                watch::ui::set_mode(watch::ui::FaceMode::Radio);
            } else {
                s_browse = s_cfg.active_station;
                watch::ui::set_mode(watch::ui::FaceMode::Presets);
            }
            break;
        case watch::ui::TouchAction::CycleEq:
            s_cfg.eq_mode = watch::next_eq_mode(s_cfg.eq_mode);
            break;
        case watch::ui::TouchAction::SelectStationOffset:
            if (s_cfg.station_count > 0U) {
                const uint8_t cnt = s_cfg.station_count;
                uint8_t start = 0U;
                if (cnt > 5U && s_browse >= 2U) {
                    start = static_cast<uint8_t>(s_browse - 2U);
                    if (start + 5U > cnt) start = static_cast<uint8_t>(cnt - 5U);
                }
                const uint8_t tgt = static_cast<uint8_t>(start + value);
                if (tgt < cnt) {
                    s_cfg.active_station = tgt;
                    s_browse = tgt;
                    s_radio_status = watch::RadioStatus::Playing;
                    watch::ui::set_mode(watch::ui::FaceMode::Radio);
                }
            }
            break;
        case watch::ui::TouchAction::SetVolumePct:
            s_cfg.volume = watch::clamp_volume_pct(value);
            break;
        case watch::ui::TouchAction::VolDown:
            s_cfg.volume = watch::clamp_volume_pct(static_cast<int32_t>(s_cfg.volume) - 5);
            break;
        case watch::ui::TouchAction::VolUp:
            s_cfg.volume = watch::clamp_volume_pct(static_cast<int32_t>(s_cfg.volume) + 5);
            break;
        case watch::ui::TouchAction::ToggleVolKeys:
            s_state.vol_key_mode = !s_state.vol_key_mode;
            break;
        case watch::ui::TouchAction::ToggleSystem:
            watch::ui::set_mode(m == watch::ui::FaceMode::System
                                    ? watch::ui::FaceMode::Radio
                                    : watch::ui::FaceMode::System);
            break;
        case watch::ui::TouchAction::None:
            s_state.aod_active = false;
            break;
    }
    s_dirty = true;
}

void flush_cb(lv_display_t * disp, const lv_area_t * area, uint8_t * px_map) {
    const lv_color_format_t cf = lv_display_get_color_format(disp);
    const int32_t w = area->x2 - area->x1 + 1;
    const int32_t h = area->y2 - area->y1 + 1;
    const int32_t stride = static_cast<int32_t>(
        lv_draw_buf_width_to_stride(static_cast<uint32_t>(w), cf));

    for (int32_t y = 0; y < h; ++y) {
        const int32_t dst_y = area->y1 + y;
        if (dst_y < 0 || dst_y >= kPanelSize) continue;
        uint8_t * dst_row = s_rgba + (dst_y * kPanelSize + area->x1) * 4;
        const uint8_t * src_row = px_map + y * stride;
        for (int32_t x = 0; x < w; ++x) {
            const int32_t dst_x = area->x1 + x;
            if (dst_x < 0 || dst_x >= kPanelSize) continue;
            uint8_t r = 0, g = 0, b = 0;
            if (cf == LV_COLOR_FORMAT_RGB565) {
                const uint16_t p = static_cast<uint16_t>(src_row[x * 2]) |
                                   (static_cast<uint16_t>(src_row[x * 2 + 1]) << 8);
                r = static_cast<uint8_t>(((p >> 11) & 0x1FU) * 255U / 31U);
                g = static_cast<uint8_t>(((p >> 5) & 0x3FU) * 255U / 63U);
                b = static_cast<uint8_t>((p & 0x1FU) * 255U / 31U);
            } else {
                // LVGL XRGB8888 / ARGB8888 on little-endian stores B, G, R, A/X.
                b = src_row[x * 4];
                g = src_row[x * 4 + 1];
                r = src_row[x * 4 + 2];
            }
            dst_row[x * 4] = r;
            dst_row[x * 4 + 1] = g;
            dst_row[x * 4 + 2] = b;
            dst_row[x * 4 + 3] = 255;
        }
    }
    lv_display_flush_ready(disp);
}

void seed_demo_state() {
    s_state = watch::State{};
    s_cfg = watch::WatchConfig{};
    watch::sleep_timer_init(&s_sleep, 0);
    s_browse = s_cfg.active_station;
    s_radio_status = watch::RadioStatus::Playing;
    watch::log_clear();
    watch::log_push("WASM LVGL ready");
    watch::log_push("WiFi OK -54dBm");
    watch::log_push("Buf 256K 94%");
}

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE
int sim_init() {
    if (s_initialized) return 1;
    memset(s_rgba, 0, sizeof(s_rgba));
    seed_demo_state();
    lv_init();
    s_disp = lv_display_create(kPanelSize, kPanelSize);
    if (s_disp == nullptr) return 0;
    lv_display_set_flush_cb(s_disp, flush_cb);
    const lv_color_format_t cf = lv_display_get_color_format(s_disp);
    const uint32_t buf_bytes =
        lv_draw_buf_width_to_stride(kPanelSize, cf) * kDrawBufLines;
    const uint32_t use_bytes =
        buf_bytes <= sizeof(s_draw_buf) ? buf_bytes : static_cast<uint32_t>(sizeof(s_draw_buf));
    lv_display_set_buffers(s_disp, s_draw_buf, nullptr, use_bytes,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    s_pointer = lv_indev_create();
    lv_indev_set_type(s_pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_pointer, pointer_read_cb);

    watch::ui::set_touch_cb(on_touch_cb);
    watch::ui::create(lv_screen_active());
    push_ui();
    lv_timer_handler();
    s_initialized = true;
    return 1;
}

EMSCRIPTEN_KEEPALIVE
uint8_t * sim_fb_ptr() {
    return s_rgba;
}

EMSCRIPTEN_KEEPALIVE
int sim_fb_size() {
    return kPanelSize;
}

EMSCRIPTEN_KEEPALIVE
void sim_tick(uint32_t dt_ms) {
    if (!s_initialized) return;
    if (dt_ms > 1000U) dt_ms = 1000U;
    s_now_ms += dt_ms;
    lv_tick_inc(dt_ms);

    const uint32_t elapsed_s = s_now_ms / 1000U;
    const uint32_t marquee = s_now_ms / 333U;
    const uint32_t vu_tick = s_now_ms / 60U;
    const auto mode = watch::ui::current_mode();
    const bool vu_live = (s_radio_status == watch::RadioStatus::Playing) &&
                         (mode == watch::ui::FaceMode::Radio ||
                          mode == watch::ui::FaceMode::Presets);
    if (s_dirty || elapsed_s != s_last_elapsed_s || marquee != s_last_marquee ||
        (vu_live && vu_tick != s_last_vu_tick)) {
        s_last_elapsed_s = elapsed_s;
        s_last_marquee = marquee;
        s_last_vu_tick = vu_tick;
        push_ui();
    }
    lv_timer_handler();
}

EMSCRIPTEN_KEEPALIVE
void sim_btn_a() {
    if (!s_initialized) return;
    if (s_state.aod_active) {
        s_state.aod_active = false;
        s_dirty = true;
        return;
    }
    if (s_state.vol_key_mode) {
        s_cfg.volume = watch::clamp_volume_pct(static_cast<int32_t>(s_cfg.volume) - 5);
        s_dirty = true;
        return;
    }
    watch::ui::cycle_mode();
    if (watch::ui::current_mode() == watch::ui::FaceMode::Presets) {
        s_browse = s_cfg.active_station;
    }
    s_dirty = true;
}

EMSCRIPTEN_KEEPALIVE
void sim_btn_b_short() {
    if (!s_initialized) return;
    if (s_state.aod_active) {
        s_state.aod_active = false;
        s_dirty = true;
        return;
    }
    if (s_state.vol_key_mode) {
        s_cfg.volume = watch::clamp_volume_pct(static_cast<int32_t>(s_cfg.volume) + 5);
        s_dirty = true;
        return;
    }
    const auto mode = watch::ui::current_mode();
    if (mode == watch::ui::FaceMode::System) {
        s_state.sys_subpage = static_cast<uint8_t>((s_state.sys_subpage + 1U) % 3U);
    } else if (mode == watch::ui::FaceMode::Presets) {
        if (s_cfg.station_count > 0U) {
            s_browse = static_cast<uint8_t>((s_browse + 1U) % s_cfg.station_count);
        }
    } else if (s_cfg.station_count > 0U) {
        s_cfg.active_station = static_cast<uint8_t>(
            (s_cfg.active_station + 1U) % s_cfg.station_count);
        s_browse = s_cfg.active_station;
        s_radio_status = watch::RadioStatus::Playing;
    }
    s_dirty = true;
}

EMSCRIPTEN_KEEPALIVE
void sim_btn_b_hold() {
    if (!s_initialized) return;
    s_state.aod_active = false;
    const auto mode = watch::ui::current_mode();
    if (mode == watch::ui::FaceMode::Presets) {
        s_cfg.active_station = s_browse;
        s_radio_status = watch::RadioStatus::Playing;
        watch::ui::set_mode(watch::ui::FaceMode::Radio);
        watch::log_push("Tuned playlist item");
    } else if (mode == watch::ui::FaceMode::System) {
        if (s_state.sys_subpage == 0U) {
            s_cfg.speaker_enabled = !s_cfg.speaker_enabled;
            watch::log_push(s_cfg.speaker_enabled ? "Sound ON" : "Sound MUTED");
        } else if (s_state.sys_subpage == 1U) {
            watch::log_clear();
            watch::log_push("Logs cleared");
        } else {
            watch::log_push("Portal preview");
        }
    } else {
        s_radio_status = (s_radio_status == watch::RadioStatus::Playing)
                             ? watch::RadioStatus::Stopped
                             : watch::RadioStatus::Playing;
        watch::log_push(s_radio_status == watch::RadioStatus::Playing ? "Radio PLAYING" : "Radio STOPPED");
    }
    s_dirty = true;
}

EMSCRIPTEN_KEEPALIVE
void sim_toggle_play() {
    if (!s_initialized) return;
    s_state.aod_active = false;
    s_radio_status = (s_radio_status == watch::RadioStatus::Playing)
                         ? watch::RadioStatus::Stopped
                         : watch::RadioStatus::Playing;
    watch::log_push(s_radio_status == watch::RadioStatus::Playing ? "Radio PLAYING" : "Radio STOPPED");
    s_dirty = true;
}

EMSCRIPTEN_KEEPALIVE
void sim_prev_station() {
    if (!s_initialized || s_cfg.station_count == 0U) return;
    s_state.aod_active = false;
    s_cfg.active_station = static_cast<uint8_t>(
        (s_cfg.active_station + s_cfg.station_count - 1U) % s_cfg.station_count);
    s_browse = s_cfg.active_station;
    s_dirty = true;
}

EMSCRIPTEN_KEEPALIVE
void sim_vol_step(int delta) {
    if (!s_initialized) return;
    s_state.aod_active = false;
    s_cfg.volume = watch::clamp_volume_pct(static_cast<int32_t>(s_cfg.volume) + delta);
    s_dirty = true;
}

EMSCRIPTEN_KEEPALIVE
void sim_cycle_eq() {
    if (!s_initialized) return;
    s_state.aod_active = false;
    s_cfg.eq_mode = watch::next_eq_mode(s_cfg.eq_mode);
    watch::log_push_fmt("EQ: %s", watch::radio_eq_label(s_cfg.eq_mode));
    s_dirty = true;
}

EMSCRIPTEN_KEEPALIVE
void sim_toggle_aod() {
    if (!s_initialized) return;
    s_state.aod_active = !s_state.aod_active;
    s_dirty = true;
}

EMSCRIPTEN_KEEPALIVE
void sim_pointer(int x, int y, int pressed) {
    if (!s_initialized) return;
    s_ptr_x = x < 0 ? 0 : (x >= kPanelSize ? kPanelSize - 1 : x);
    s_ptr_y = y < 0 ? 0 : (y >= kPanelSize ? kPanelSize - 1 : y);
    s_ptr_pressed = (pressed != 0);
    lv_indev_read(s_pointer);
    if (s_dirty) push_ui();
    lv_timer_handler();
}

EMSCRIPTEN_KEEPALIVE
void sim_tap(int x, int y) {
    sim_pointer(x, y, 1);
    lv_tick_inc(25);
    sim_pointer(x, y, 0);
}

}  // extern "C"

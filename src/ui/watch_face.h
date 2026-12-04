#pragma once

#include "watch/watch_state.h"

#include <cstdint>

#include "lvgl.h"

namespace watch {
namespace ui {

enum class FaceMode : uint8_t {
    Radio = 0,    // AMP Watch main Winamp 2.91 face.
    Presets = 1,  // Full curved Winamp station playlist.
    System = 2,   // Diagnostics, 24-entry LogRing & SoftAP Hub.
};

enum class TouchAction : uint8_t {
    None = 0,
    PrevStation,
    Play,
    Stop,
    NextStation,
    TogglePlaylist,
    CycleEq,
    SelectStationOffset,  // value = visible list row 0..4.
    SetVolumePct,         // value = 0..100.
    VolDown,              // -5% volume touch key.
    VolUp,                // +5% volume touch key.
    ToggleVolKeys,        // Toggle temporary [A] Vol- / [B] Vol+ key mode.
    ToggleSystem,
};

struct RadioBayKey {
    bool valid = false;
    RadioStatus status = RadioStatus::Stopped;
    RadioCodec codec = RadioCodec::Unknown;
    uint16_t bitrate_kbps = 0;
    uint8_t buffer_pct = 0;
    uint8_t active_station = 0;
    bool wifi_connected = false;
    char error_msg[kRadioErrorBytes] = "";

    bool operator==(const RadioBayKey & o) const;
    bool operator!=(const RadioBayKey & o) const { return !(*this == o); }
};

RadioBayKey compute_radio_bay_key(const State & state);
uint32_t radio_bay_render_count();

void create(lv_obj_t * parent);
void set_state(const State & state);
void cycle_mode();
void set_mode(FaceMode mode);
FaceMode current_mode();
void set_el_backlight(bool on);
void toggle_el_backlight();
bool el_backlight_active();
void set_touch_cb(void (*cb)(TouchAction action, int32_t value));

}  // namespace ui
}  // namespace watch

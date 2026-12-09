#pragma once

#include <cstdint>

#include "watch/watch_state.h"

namespace watch {
namespace hw {

struct RadioSnapshot {
  RadioStatus status = RadioStatus::Stopped;
  RadioCodec codec = RadioCodec::Unknown;
  uint8_t active_station = 0;
  uint16_t bitrate_kbps = 0;
  uint16_t sample_hz = 44100;
  uint8_t buffer_pct = 0;
  uint8_t vu_level = 0;
  uint8_t bass_level = 0;
  uint8_t treble_level = 0;
  char station_name[kStationNameBytes] = "";
  char stream_title[kRadioTitleBytes] = "";
  char error_msg[kRadioErrorBytes] = "";
  bool want_playing = false;
};

// Registers AudioOutputM5Speaker's buffer-release callback before any speaker
// tone/raw request and starts the Core-0 Web Radio streaming & decoding task.
bool begin_radio();

// Request playback of a station (thread-safe, non-blocking).
void radio_request_play(uint8_t station_idx, const char* name, const char* url);

// Request clean stop of active playback (thread-safe, non-blocking).
void radio_request_stop();

// Request stop and block up to timeout_ms until Core-0 radio tasks finish teardown.
bool radio_wait_stopped(uint32_t timeout_ms);

// Apply 4-preset live tone EQ profile (thread-safe, non-blocking).
void radio_set_eq_mode(RadioEqMode mode);

// Thread-safe status snapshot for Core-1 UI & telemetry.
RadioSnapshot radio_get_snapshot();

// True while the radio engine needs Wi-Fi STA kept connected.
bool radio_wants_wifi();

// True while audio is streaming/decoding (prevents CPU 80MHz drop & light sleep).
bool radio_is_active();

// Active stream ring capacity in KiB (256 PSRAM, 24 internal fallback, or 0).
uint16_t radio_stream_buffer_kb();

}  // namespace hw
}  // namespace watch

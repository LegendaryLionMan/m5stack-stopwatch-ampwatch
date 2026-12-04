# Changelog

All notable changes to **AMP Watch for M5Stack StopWatch (`ESP32-S3`)** are documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Fixed
- Pass the real audio buffer capacity to the stream library. The 24 KiB fallback uses reachable watermarks and reports an error when no buffer can be allocated.

### Changed
- Record requirements, implementation, QA, debugging, owner setup and release evidence in the shared StopWatch project stages.

## [v1.0.0] - 2026-12-02

### Added
- **AMP Watch Pure-Radio Firmware (inspired by Winamp `base-2.91.wsz`, derived from `m5stack-stopwatch-casio`)**:
  - **Core-0 Wi-Fi Web Radio Engine (`src/hw/device_radio.*`)**: Streams HTTP & HTTPS MP3 and AAC/AAC+ stations (`ESP8266Audio`), follows redirects across HTTP/HTTPS, strips inline ICY `StreamTitle` metadata, buffers 256 KiB in OPI PSRAM with non-blocking TCP bursts, a `4×1024`-frame output queue returning clean flush boundaries, and `24×256` I2S DMA (`spk_underruns = 0`), applies 4 fixed-point DSP EQ profiles (`BASS+ / FLAT / VOCAL / LOUD`), computes independent Left-Bass and Right-Treble `0..46` PCM bezel visualizer levels, and drives the onboard `ES8311` + `AW8737A` speaker via `AudioOutputM5Speaker` (Channel 0).
  - **Channel-Isolated UI Feedback (`src/hw/device_feedback.*`)**: Keeps UI tactile chirps on Channel 1 (`kUiToneChannel`) so UI feedback never stalls or cancels Channel 0 radio buffers.
  - **Winamp `468×468` AMP Watch Dial (`src/ui/watch_face.*`)**: Pure `#000000` AMOLED backscreen, `=== AMP WATCH ===` gold titlebar, `46+46` green rounded micro bezel bars (Left = Bass, Right = Treble) rising from bottom center with `#D2D7E0` peak-hold caps, large station & stream telemetry LCD, `1/3 s` (`333 ms`) stepped `5×7` bitmap right-to-left scrolling marquee, `V-` / `V+` flank buttons on a `26 px` touch volume slider, 6-button 3D silver-grey transport (`|<`, `▶`, `■`, `>|`, `EQ`, `LIST`), tappable `VOL | EQ | KEYS` footer pill for 6 s `[A]/[B]` volume stepping, unboxed curved **AMP PLAYLIST** (`BtnA`), 3-page **AMP SYSTEM** (`BtnA` Hold), and partial-rect burn-in-safe `#000000` AOD — with zero clock, date, or alarm UI.
  - **NVS Stations & Dual Hub (`src/hw/device_storage.*`, `device_portal.*`, `quick-reference.html`)**: Persists up to 12 editable stations, EQ profile (`eq_m`), volume, autoplay, and shake-skip settings in NVS (`radio_cfg` / `radio_boot`), exposed via USB Web Serial (`4096 B` HWCDC buffers), WPA2 SoftAP REST API, and the wearer-friendly `quick-reference.html` QRC & Station Hub.
  - **Native QA Suite (`src/main_native.cpp`, `tools/qa_native.ps1`)**: Deterministic unit tests (`12/12`) covering station/URL validation, ICY parsing, codec detection, sleep timer, volume clamping, JSON/station round-trips, EQ profiles, and 6 deterministic `468×468` SDL2 reference screenshots (`01_amp_live.png`–`06_amp_offline.png`).

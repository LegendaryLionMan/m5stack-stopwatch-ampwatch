---
name: stopwatch-user-qrc
description: Author owner-friendly printable Quick Reference Cards and all-in-one Web Serial/Wi-Fi HTML hubs for M5Stack StopWatch apps without leaking developer jargon.
---

# StopWatch Owner QRC & All-in-One HTML Hub

Use this skill whenever creating or updating user-facing manuals, Quick Reference Cards (`quick-reference.html`), or browser companion hubs for an M5Stack StopWatch project.

## 1. Strict Audience Split (Dev vs Wearer)

- **`README.md` (Developer Guide)**: PlatformIO commands, partition tables, GPIO pin maps, native LVGL/SDL QA scripts, JSON/serial protocol docs, module architecture (`src/hw/`, `src/ui/`, `src/watch/`).
- **`quick-reference.html` (Wearer Hub — Strictly Non-Developer)**:
  - Zero mentions of `PlatformIO`, `COM ports`, `GPIO`, `ESP-IDF`, `lv_canvas`, `NVS`, `JSON schemas`, or file paths on the printable Quick Reference tab.
  - Written in plain, scannable language for someone strapping the watch on their wrist.

## 2. All-in-One 3-Tab Hub Structure

1. **Tab 1 — Quick Reference Card (`QRC`, Print-First Default)**:
   - Interactive / annotated bezel-free `468×468` dial diagram (`<svg viewBox="0 0 840 490">` framing `qa_screenshots/01_amp_live.png` cleanly between left/right callout columns, with leader lines pointing to `=== AMP WATCH ===` titlebar, Channel/Elapsed/Bitrate telemetry LCD, Left Bass & Right Treble `46`-brick bezel meters with silver peak caps, Station & Genre/Codec LCD, `1/3 s` stepped bitmap Track Marquee, `ON AIR`/`BUFF`/`PAUSED` pill, `EQ` & `PL` buttons, Transport bar `|< ▶ ■ >| LIST`, Volume slider, Wi-Fi/Buffer pill, and Footer readout).
   - Clear physical button & gesture cards matching the low-latency firmware: Left button (`BtnA` Tap: toggle Main <-> Curved Playlist; Hold: 3-page System Hub), Right button (`BtnB` Tap/Hold per Mode — never slow multi-click timeouts), Touchscreen transport/EQ/playlist/volume slider zones, Wrist Tilt-Wake, Shake-to-Skip, and battery-saving notes in plain language (no CPU/DMA/PSRAM jargon).
   - Clean `@media print` CSS that hides navigation/interactive buttons and lays out the QRC on a crisp single page!

2. **Tab 2 — Live Watch Setup Hub**:
   - Works over **Web Serial** (`navigator.serial` in Chrome/Edge over USB-C cable) **OR** the WPA2-protected **Watch Hotspot (`http://192.168.4.1`)** using the per-session Setup Key shown on System Page 3, **plus** a fallback button to generate a ready-to-paste `watch_config.h` snippet.
   - Lets the wearer customize up to 12 Web Radio stations (Station Name + HTTP/HTTPS MP3/AAC stream URL + Active channel), choose city timezone presets (Zurich, London, New York, Tokyo) or custom POSIX TZ, configure Wi-Fi credentials (including UTF-8 SSIDs and open networks), select DSP EQ (`BASS+ / FLAT / VOCAL / LOUD`), toggle Speaker/Haptics/Tilt-Wake/Autoplay/Shake Skip, and set default Volume & AOD timeouts.

3. **Tab 3 — Live Diagnostics & Event Log**:
   - Shows live watch telemetry pills (Battery %/mV/charging state, Radio status/codec/bitrate/buffer %, Wi-Fi RSSI/AP SSID, free DRAM/PSRAM, CPU clock, safe mode / core dump alert) and live 64-byte/line `LogRing` stream.
   - Includes one-click hardware test buttons (`Test Beep`, `Test Vibrate`, `Flash EL Light`, `Toggle Portal`, `Play / Stop Radio`, `Prev / Next Station`, `Vol - / +`).

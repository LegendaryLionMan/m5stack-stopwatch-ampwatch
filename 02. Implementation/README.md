# Implementation

- [`src/watch/watch_state.h`](../src/watch/watch_state.h), [`src/watch/watch_state.cpp`](../src/watch/watch_state.cpp), and [`src/watch/watch_json.h`](../src/watch/watch_json.h) contain the pure portable model: stream URL validation, station/title sanitization, ICY metadata parsing, codec detection, sleep timer, alarm math, strict exact-frame JSON object parsing, and bounded `LogRing`.
- [`src/ui/watch_face.cpp`](../src/ui/watch_face.cpp) renders the `468×468` Winamp `base-2.91.wsz` LVGL 9 face, `46+46` Bass/Treble bezel bars, `333 ms` stepped bitmap marquee, curved playlist, and 3-page System UI across both ESP32 (`CO5300`) and native (`SDL2`) builds.
- [`src/hw/device_radio.cpp`](../src/hw/device_radio.cpp) implements the Core-0 `radio_net` + `radio_dec` pipeline, lock-free `256 KiB` OPI PSRAM `PsramStreamRing` (with `24 KiB` fallback), HTTP/1.0 + streaming chunked/ICY parser, fixed-point EQ, and `AudioOutputM5Speaker` (Channel 0).
- [`src/hw/device_display.cpp`](../src/hw/device_display.cpp), [`device_feedback.cpp`](../src/hw/device_feedback.cpp), [`device_power.cpp`](../src/hw/device_power.cpp), [`device_storage.cpp`](../src/hw/device_storage.cpp), and [`device_portal.cpp`](../src/hw/device_portal.cpp) isolate C152 hardware rails (`M5IOE1`), Channel 1 UI chirps, `M5PM1` sleep, NVS persistence (`radio_cfg`/`radio_boot`), SoftAP REST API, and `6144 B` USB-CDC `@JSON` commands.
- [`src/main_esp32.cpp`](../src/main_esp32.cpp) and [`src/main_native.cpp`](../src/main_native.cpp) wire hardware orchestration vs native SDL simulator & QA regression runner.

See [the module inventory](MODULES.md) for per-module ownership and invariants.

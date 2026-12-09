# AMP Watch Architecture & Review Snapshot

**AMP Watch (`m5stack-stopwatch-ampwatch`)** evolved from the `m5stack-stopwatch-casio` C152 hardware starter into a standalone Winamp `base-2.91.wsz`-inspired Wi-Fi Web Radio wearable, aligned with `m5stack-stopwatch-template` v1.1.0 lifecycle, hygiene, and release conventions.

## Key Architectural Decisions

- **Pure-Radio Identity (`v1.0.0`)**: Removed clock/alarm/weather chrome in favor of 3 Winamp faces (`Radio`, `Presets`, `System`), `46+46` Left-Bass/Right-Treble green bezel bricks with `#D2D7E0` peak caps on `#000000` AMOLED, `1/3 s` stepped `5×7` bitmap track marquee, thick `V-`/`V+` slider + 6 s `[A]/[B]` volume keys, and 4 fixed-point DSP EQ profiles (`BASS+ / FLAT / VOCAL / LOUD`).
- **Channel-Isolated Speaker Output**: `AudioOutputM5Speaker` owns virtual Channel 0 (`kRadioSpeakerChannel`) with `M5.Speaker` DMA (`24×256`) and buffer release callbacks registered before any sound call; UI chirps stay strictly on Channel 1 (`kUiToneChannel`).
- **Dual-Task Core-0 Streaming Engine (`v1.1.0` / `AMP-BUG-011`)**: `radio_net` (`prio=1`) drains TCP sockets continuously into a lock-free `256 KiB` OPI PSRAM `PsramStreamRing` (or `24 KiB` internal fallback) with HTTP/1.0 default negotiation, streaming chunked decoding, persistent exact ICY metadata draining, and explicit `esp_wifi_set_ps(WIFI_PS_NONE)`, keeping `radio_dec` (`prio=2`) and `M5.Speaker` (`prio=3`) fed at `0` underruns.
- **Hardened Transport & Storage (`AMP-BUG-001..010`)**: Heap-allocated `WatchConfig` saves keep `hwm=3360` untouched on the 8 KiB Core-1 loop stack; `watch::deserialize_json_object_exact()` + `6144 B` USB-CDC RX/TX rings + HTTP `413` guards enforce strict frame boundaries; NVS open-network & empty-SSID persistence and `24 KiB`/`0 KiB` fallback behaviors are hardware-verified on physical C152 (`COM3`).

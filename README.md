<h1 align="center">AMP Watch — Pure Wi-Fi Web Radio for M5Stack StopWatch</h1>

<p align="center">
  A Pure-Radio firmware inspired by classic <strong>Winamp <code>base-2.91.wsz</code></strong> for the <strong>M5Stack StopWatch (ESP32-S3R8 · 468×468 AMOLED)</strong> — zero clock, zero alarm, `#000000` AMOLED backscreen, 46-brick Left Bass / Right Treble bezel visualizers with silver-grey peak caps, `1/3 s` stepped bitmap track marquee, 4 fixed-point DSP EQ profiles, and real-time MP3/AAC playback via the onboard <code>ES8311</code> + <code>AW8737A</code> speaker.
</p>

<p align="center">
  <img src="https://img.shields.io/badge/release-v1.0.0-00ff3b?style=for-the-badge&amp;labelColor=141724" alt="Release v1.0.0">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-2a78f4?style=for-the-badge" alt="MIT License"></a>
  <img src="https://img.shields.io/badge/hardware-M5Stack%20StopWatch%20(ESP32--S3)-0f1b2e?style=for-the-badge" alt="ESP32-S3">
  <img src="https://img.shields.io/badge/UI-LVGL%209.6%20%2B%20ESP8266Audio-137f8e?style=for-the-badge" alt="LVGL 9 + ESP8266Audio">
</p>

> **Hardware Note (Bluetooth Audio):** The M5Stack StopWatch uses an **ESP32-S3R8**, which supports Bluetooth Low Energy (BLE) only and does **not** contain Bluetooth Classic (BR/EDR / A2DP) hardware. Therefore, audio streams directly to the watch's built-in 1 W speaker (`ES8311` + `AW8737A`) rather than standard Bluetooth speakers or headsets.

---

## Watch Modes at a Glance

Press the **Left Button (`BtnA`)** to toggle between **AMP WATCH** and the full curved **AMP PLAYLIST**, or **Hold `BtnA` (~0.4s)** for **AMP SYSTEM** diagnostics & phone setup portal:

| AMP WATCH (Main + Bass/Treble Bezel) | AMP PLAYLIST (Curved Selector) | Buffering &amp; Charging |
| :---: | :---: | :---: |
| <img src="qa_screenshots/01_amp_live.png" width="220" alt="AMP Watch live face"> | <img src="qa_screenshots/02_amp_playlist.png" width="220" alt="AMP Watch curved playlist"> | <img src="qa_screenshots/03_amp_buffering.png" width="220" alt="AMP Watch buffering"> |
| **MAIN FACE**: `46+46` green bezel micro-bars (Left=Bass, Right=Treble) with silver peak caps, large `#000000` station &amp; `333 ms` stepped bitmap marquee LCD, thick `V-`/`V+` volume bar, `\|&lt;` `▶` `■` `&gt;\|` `EQ` `LIST` row, and `KEYS` toggle. | **AMP PLAYLIST**: Unboxed curved 5-row Winamp station browser (`&gt;` cursor, `*` playing) accessible with a single `BtnA` press. | **BUFFERING**: Live PSRAM buffer fill (`BUF %`), amber `BUFF` pill, stream codec/rate, and USB charging status. |

| AMP SYSTEM (3 Pages) | Always-On Display (AOD) | Offline / Ready Baseline |
| :---: | :---: | :---: |
| <img src="qa_screenshots/04_amp_system_diag.png" width="220" alt="AMP System diagnostics"> | <img src="qa_screenshots/05_amp_aod_dim.png" width="220" alt="AMOLED Dim AOD"> | <img src="qa_screenshots/06_amp_offline.png" width="220" alt="AMP Watch offline baseline"> |
| **SYSTEM**: Page 1 battery/stream/RAM health, Page 2 24-entry `LogRing`, Page 3 WPA2 Wi-Fi Hotspot &amp; Setup Key. | **AOD**: `#000000` burn-in-safe dim AMOLED view while audio keeps streaming uninterrupted. | **OFFLINE**: Clean stopped baseline when Wi-Fi is idle or unconfigured (`PAUSED`). |

---

## Everyday Controls

| Input | AMP WATCH (Main) | AMP PLAYLIST (Station List) | AMP SYSTEM (3 Pages) |
| :--- | :--- | :--- | :--- |
| **Left Button Tap (`BtnA`)** | Open **AMP PLAYLIST** (or `VOL -5%` in 6s `KEYS` mode) | Return to **AMP WATCH** | Return to **AMP WATCH** |
| **Left Button Hold (~0.4s)** | Open **AMP SYSTEM** | Open **AMP SYSTEM** | Return to **AMP WATCH** |
| **Right Button Tap (`BtnB`)** | Skip to **Next Station** (or `VOL +5%` in 6s `KEYS` mode) | Scroll cursor down station list | Next page (`1/3 → 2/3 → 3/3`) |
| **Right Button Hold (~0.4s)** | Toggle **Play / Stop** stream | Tune selected station &amp; return | Mute chirps (Pg1) / Clear logs (Pg2) / Toggle Hotspot (Pg3) |
| **Touchscreen Controls** | `V-`/`V+` + thick volume slider, `\|&lt;` `▶` `■` `&gt;\|` `EQ` `LIST`, and tappable `VOL \| KEYS` pill | Tap any visible station row to tune &amp; play, or `\|&lt;` `&gt;\|` `LIST` / slider | Tap `&gt;\|` for next page, `LIST` to return |
| **Wrist Motion (`BMI270`)** | Tilt to wake AOD (optional shake skip) | Tilt to wake AOD | Tilt to wake AOD |

---

## Quick Setup (No Coding Required)

Open **[`quick-reference.html`](quick-reference.html)** directly in Chrome or Edge to manage your watch:

1. **Quick Reference Card** (Tab 1) — printable Winamp-style dial layout map and wearer controls.
2. **Stations &amp; Setup** (Tab 2) — edit up to **12 HTTP/HTTPS MP3 or AAC stations**, set Wi-Fi credentials (including UTF-8 SSIDs &amp; open networks), volume, EQ profile (`BASS+ / FLAT / VOCAL / LOUD`), autoplay, and IMU toggles:
   - **USB Cable**: click **USB Link (Chrome/Edge)** (`115200 baud`).
   - **Phone Hotspot**: hold `BtnA` for System, tap `BtnB` to `3/3`, hold `BtnB` to launch WPA2-protected `RADIO-SW-XXXX`, connect to `http://192.168.4.1`, and unlock with the on-watch **Setup Key**.
3. **Live Radio &amp; Logs** (Tab 3) — monitor current station, ICY track title, codec/bitrate, battery, free DRAM/PSRAM, crash status, trigger remote radio/test commands, and inspect the 24-entry `LogRing`.

---

## Project workflow

Run `python tools/project.py status` for the active stage, `python tools/project.py check` for the layout, and `python tools/project.py verify` for configured checks.

- [Requirements](00.%20Requirements/REQUIREMENTS.md) and [plan](01.%20Planning/PLAN.md)
- [Implementation map](02.%20Implementation/MODULES.md), [test evidence](03.%20Testing/TESTING.md), and [bug report](03.%20Testing/BUG_REPORT.md)
- [Development and upstream references](04.%20Documentation/DEVELOPMENT.md) and [release checklist](05.%20Go-Live/RELEASE.md)

## Quick Start for Developers

### Prerequisites

- [PlatformIO Core](https://platformio.org/) (`pio`)
- For desktop simulator (`[env:native]`): MSYS2 UCRT64 **SDL2** at `C:/msys64/ucrt64` + Windows PowerShell (`powershell.exe`)

### Build &amp; Native QA

```powershell
# 1. Run deterministic unit tests + SDL screenshot regression checks
powershell -NoProfile -ExecutionPolicy Bypass -File tools\qa_native.ps1

# 2. Launch interactive 468x468 desktop simulator
pio run -e native
.\.pio\build\native\program.exe

# 3. Prepare local build defaults (gitignored) and compile ESP32-S3 firmware
if (-not (Test-Path include\watch_config.h)) {
    Copy-Item include\watch_config.h.example include\watch_config.h
}
pio run -e m5stack-stopwatch
```

### Flash &amp; Monitor

```powershell
pio device list
pio run -e m5stack-stopwatch -t upload --upload-port COM3
pio device monitor -p COM3 -b 115200
```

---

## Architecture Overview

| Layer | Files | Purpose |
| :--- | :--- | :--- |
| **Agent Guide** | [`AGENTS.md`](AGENTS.md) | Hardware invariants (`M5IOE1`, `qio_opi`, USB sleep guard, speaker channel isolation) |
| **Pure Model** | [`src/watch/watch_state.h`](src/watch/watch_state.h), [`watch_state.cpp`](src/watch/watch_state.cpp) | Station validation, ICY `StreamTitle` parser, codec detection, `RadioEqMode` profiles, sleep timer, JSON &amp; `LogRing` |
| **Core-0 Web Radio** | [`src/hw/device_radio.h`](src/hw/device_radio.h), [`device_radio.cpp`](src/hw/device_radio.cpp) | Dedicated Core-0 `radio_net` (`prio=1`) HTTP/1.0 + chunked/ICY producer feeding lock-free `256 KiB` OPI PSRAM `PsramStreamRing` (with `24 KiB` fallback), `radio_dec` (`prio=2`) MP3/AAC decoder, `esp_wifi_set_ps(WIFI_PS_NONE)`, 3-try reconnect, fixed-point EQ, Bass/Treble telemetry, `AudioOutputM5Speaker` (`4×1024`, Ch 0) |
| **Watch Face UI** | [`src/ui/watch_face.h`](src/ui/watch_face.h), [`watch_face.cpp`](src/ui/watch_face.cpp) | PSRAM-backed `468×468` LVGL 9 AMP Watch dial, `46+46` Bass/Treble bezel bricks, `5×7` bitmap `333 ms` marquee, curved Winamp playlist, thick `V-`/`V+` slider, `KEYS` hardware volume pill |
| **Display &amp; Touch** | [`src/hw/device_display.h`](src/hw/device_display.h), [`device_display.cpp`](src/hw/device_display.cpp) | `M5IOE1` power rails (`gpio4/5/8`), `CO5300` AMOLED QSPI flush, PSRAM LVGL buffers |
| **Audio, Haptics, IMU** | [`src/hw/device_feedback.h`](src/hw/device_feedback.h), [`device_feedback.cpp`](src/hw/device_feedback.cpp) | Channel-isolated UI tones (Ch 1), `24×256` I2S DMA `M5.Speaker`, volume control for Radio (Ch 0), vibration PWM, `BMI270` IMU |
| **Power &amp; Sleep** | [`src/hw/device_power.h`](src/hw/device_power.h), [`device_power.cpp`](src/hw/device_power.cpp) | `M5PM1` telemetry, adaptive `80/240 MHz` CPU scaling, USB-safe `GPIO 1/2` light sleep |
| **Storage &amp; Guard** | [`src/hw/device_storage.h`](src/hw/device_storage.h), [`device_storage.cpp`](src/hw/device_storage.cpp) | NVS `Preferences` persistence (`radio_cfg`, `radio_boot`, `eq_m`), 3-strike Safe Mode, `esp_core_dump` |
| **Portal &amp; Serial** | [`src/hw/device_portal.h`](src/hw/device_portal.h), [`device_portal.cpp`](src/hw/device_portal.cpp) | `115200 baud` `@JSON` CLI (4 KB HWCDC buffers) + SoftAP portal (`192.168.4.1`) |
| **Firmwares** | [`src/main_esp32.cpp`](src/main_esp32.cpp), [`src/main_native.cpp`](src/main_native.cpp) | ESP32-S3 runtime orchestrator vs native SDL2 simulator &amp; QA runner |

---

## Verification &amp; On-Device Status

- **Verified locally (host, flash &amp; live serial benchmark):**
  - Native unit tests (`12/12`) &amp; deterministic `468×468` SDL2 visual QA (`01_amp_live.png`–`06_amp_offline.png`) via `tools\qa_native.ps1`.
  - Clean ESP32-S3 production (`m5stack-stopwatch`) &amp; bench (`m5stack-stopwatch-bench`) builds and flash uploads on `COM3` (`Hash of data verified.`).
  - Live `COM3` multi-station C152 hardware audio suite (`m5stack-stopwatch-bench`): verified all 8 default stations (`0..7`), 60 s AOD endurance runs (`France Musique` `30–31%`, `BBC World Svc` `24–30%`), `AMP-BUG-004` stack safety (`hwm_before=3360, hwm_after=3360`), `AMP-BUG-006` portal handoff (`portal_on` → `radio_st=STOP, ap=True`), and post-portal `ps=0` recovery with **`spk_underruns = 0`**, **`playraw_drops = 0`**, **`rebuffer_count = 0`**, and **`pcm_rate_ratio = 0.999–1.001`**.
- **Pending physical user confirmation:**
  - Subjective stutter-free speaker listening check (`ES8311` + `AW8737A`), thick `V-`/`V+` slider &amp; 6s `[A]/[B]` volume keys feel on the wrist, and unplugged battery light sleep.

## License

Licensed under the [MIT License](LICENSE).

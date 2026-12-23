<p align="center">
  <img src="04.%20Documentation/header-banner.png" alt="AMP Watch — Pure Wi-Fi Web Radio Wearable for M5Stack StopWatch" width="100%">
</p>

<h1 align="center">AMP Watch — Pure Wi-Fi Web Radio for M5Stack StopWatch</h1>

<p align="center">
  A Pure-Radio firmware inspired by classic <strong>Winamp <code>base-2.91.wsz</code></strong> for the <strong>M5Stack StopWatch (ESP32-S3R8 · 468×468 AMOLED)</strong> — zero clock, zero alarm, <code>#000000</code> AMOLED backscreen, 46-brick Left Bass / Right Treble bezel visualizers with silver-grey peak caps, <code>1/3 s</code> stepped bitmap track marquee, 4 fixed-point DSP EQ profiles, and real-time MP3/AAC playback via the onboard <code>ES8311</code> + <code>AW8737A</code> speaker.
</p>

<p align="center">
  <a href="https://github.com/LegendaryLionMan/m5stack-stopwatch-ampwatch/releases/tag/v1.2.4"><img src="https://img.shields.io/badge/release-v1.2.4-f0c53c?style=for-the-badge" alt="Release v1.2.4"></a>
  <a href="https://github.com/LegendaryLionMan/m5stack-stopwatch-ampwatch/actions/workflows/verify.yml"><img src="https://img.shields.io/github/actions/workflow/status/LegendaryLionMan/m5stack-stopwatch-ampwatch/verify.yml?branch=main&amp;style=for-the-badge&amp;label=CI" alt="CI Status"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-38bdf8?style=for-the-badge" alt="MIT License"></a>
  <img src="https://img.shields.io/badge/hardware-M5Stack%20StopWatch%20(ESP32--S3)-0f1b2e?style=for-the-badge" alt="ESP32-S3">
  <img src="https://img.shields.io/badge/UI-LVGL%209.6%20%2B%20ESP8266Audio-137f8e?style=for-the-badge" alt="LVGL 9 + ESP8266Audio">
</p>

<p align="center">
  <a href="#watch-modes-at-a-glance">Watch Modes</a> ·
  <a href="#everyday-controls">Controls</a> ·
  <a href="#quick-setup-no-coding-required">Quick Setup</a> ·
  <a href="#quick-start-for-developers">Developers</a> ·
  <a href="#architecture-overview">Architecture</a> ·
  <a href="#versioning--releases">Releases</a>
</p>

> **Hardware Note (Bluetooth Audio):** The M5Stack StopWatch uses an **ESP32-S3R8**, which supports Bluetooth Low Energy (BLE) only and does **not** contain Bluetooth Classic (BR/EDR / A2DP) hardware. Audio streams directly to the watch's built-in 1 W speaker (`ES8311` + `AW8737A`).

---

<!-- screen-map:start -->
## Screen Elements Map

<p align="center">
  <img src="04.%20Documentation/screen-elements-map.png" width="100%" alt="AMP Watch · Live radio with numbered features listed below">
</p>

<details>
<summary>Read the numbered screen guide</summary>

1. **Current view** — The title identifies the player, playlist or system screen.
2. **Channel and play time** — Find the active preset and elapsed playback time.
3. **Bass meter** — The left rim follows low frequencies. The caps mark peaks.
4. **Station details** — Read the station, genre, location and audio format.
5. **Now playing** — The scrolling line shows the current track.
6. **Volume** — Use V− or V+ to adjust the level shown by the slider.
7. **Stream quality** — Read bitrate and sample rate beside the play time.
8. **Playback status** — ON AIR means live audio. BUFF means the stream is loading.
9. **Treble meter** — The right rim follows high frequencies.
10. **Player controls** — Change station, play or stop, adjust EQ or open LIST.
11. **Connection** — Check Wi-Fi signal and the percentage of buffer filled.
12. **Volume keys** — Tap KEYS to use A and B for volume for six seconds.

In the player, press A for the playlist. Hold B to play or stop. In the playlist, hold B to tune the selected station.

</details>
<!-- screen-map:end -->

## Watch Modes at a Glance

Press the **Left Button (`BtnA`)** to toggle between **AMP WATCH** and the curved **AMP PLAYLIST**, or **Hold `BtnA` (~0.4s)** for **AMP SYSTEM** diagnostics & phone setup portal:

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

## Project Workflow &amp; Governance

Run `python tools/project.py status` for the active stage, `python tools/project.py doctor` for layout/skills/security checks, and `python tools/project.py verify` for full host + firmware verification.

- [Requirements](00.%20Requirements/REQUIREMENTS.md), [plan](01.%20Planning/PLAN.md), and [review](01.%20Planning/PROJECT-REVIEW.md)
- [Implementation map](02.%20Implementation/MODULES.md), [test matrix](03.%20Testing/TESTING.md), and [bug report](03.%20Testing/BUG_REPORT.md) (**0 open items**)
- [User manual](04.%20Documentation/USER_MANUAL.md), [structure policy](04.%20Documentation/STRUCTURE-POLICY.md), [Git workflow](04.%20Documentation/GIT-WORKFLOW.md), and [security policy](SECURITY.md)
- [Release checklist](05.%20Go-Live/RELEASE.md) and [`CHANGELOG.md`](CHANGELOG.md)

---

## Quick Start for Developers

### Prerequisites

- [PlatformIO Core](https://platformio.org/) (`pio`) &amp; Python 3.12+
- For desktop simulator (`[env:native]`): MSYS2 UCRT64 **SDL2** at `C:/msys64/ucrt64` + Windows PowerShell (`powershell.exe`)

### Build &amp; Verification

```powershell
# 1. Copy local config defaults (gitignored) & enable PR guard
if (-not (Test-Path include\watch_config.h)) {
    Copy-Item include\watch_config.h.example include\watch_config.h
}
git config --local core.hooksPath .githooks

# 2. Run security audit, layout/skill parity doctor, native QA (13 tests + 6 shots), & both ESP32 builds
python tools/project.py verify

# 3. Launch interactive 468x468 desktop simulator
.\.pio\build\native\program.exe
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
| **Agent Guide** | [`AGENTS.md`](AGENTS.md), [`CLAUDE.md`](CLAUDE.md), [`GEMINI.md`](GEMINI.md) | Hardware invariants (`M5IOE1`, `qio_opi`, USB sleep guard, speaker channel isolation) |
| **Pure Model** | [`src/watch/watch_state.h`](src/watch/watch_state.h), [`watch_state.cpp`](src/watch/watch_state.cpp), [`watch_json.h`](src/watch/watch_json.h) | Station validation, ICY `StreamTitle` parser, codec detection, `RadioEqMode`, strict exact-frame JSON object parser, sleep timer, &amp; `LogRing` |
| **Core-0 Web Radio** | [`src/hw/device_radio.h`](src/hw/device_radio.h), [`device_radio.cpp`](src/hw/device_radio.cpp) | Dedicated Core-0 `radio_net` (`prio=1`) HTTP/1.0 + chunked/ICY producer feeding lock-free `256 KiB` OPI PSRAM `PsramStreamRing` (with `24 KiB` fallback), `radio_dec` (`prio=2`) MP3/AAC decoder, `esp_wifi_set_ps(WIFI_PS_NONE)`, 3-try reconnect, fixed-point EQ, Bass/Treble telemetry, `AudioOutputM5Speaker` (`4×1024`, Ch 0) |
| **Watch Face UI** | [`src/ui/watch_face.h`](src/ui/watch_face.h), [`watch_face.cpp`](src/ui/watch_face.cpp) | PSRAM-backed `468×468` LVGL 9 AMP Watch dial, `46+46` Bass/Treble bezel bricks, `5×7` bitmap `333 ms` marquee, curved Winamp playlist, thick `V-`/`V+` slider, `KEYS` hardware volume pill |
| **Display &amp; Touch** | [`src/hw/device_display.h`](src/hw/device_display.h), [`device_display.cpp`](src/hw/device_display.cpp) | `M5IOE1` power rails (`gpio4/5/8`), `CO5300` AMOLED QSPI flush, PSRAM LVGL buffers |
| **Audio, Haptics, IMU** | [`src/hw/device_feedback.h`](src/hw/device_feedback.h), [`device_feedback.cpp`](src/hw/device_feedback.cpp) | Channel-isolated UI tones (Ch 1), `24×256` I2S DMA `M5.Speaker`, volume control for Radio (Ch 0), vibration PWM, `BMI270` IMU |
| **Power &amp; Sleep** | [`src/hw/device_power.h`](src/hw/device_power.h), [`device_power.cpp`](src/hw/device_power.cpp) | `M5PM1` telemetry, adaptive `80/240 MHz` CPU scaling, USB-safe `GPIO 1/2` light sleep |
| **Storage &amp; Guard** | [`src/hw/device_storage.h`](src/hw/device_storage.h), [`device_storage.cpp`](src/hw/device_storage.cpp) | NVS `Preferences` persistence (`radio_cfg`, `radio_boot`, `eq_m`), 3-strike Safe Mode, `esp_core_dump` |
| **Portal &amp; Serial** | [`src/hw/device_portal.h`](src/hw/device_portal.h), [`device_portal.cpp`](src/hw/device_portal.cpp) | `115200 baud` `@JSON` CLI (`6144 B` HWCDC RX/TX rings) + SoftAP portal (`192.168.4.1`) |
| **Tooling &amp; Release** | [`tools/project.py`](tools/project.py), [`render_branding.py`](tools/render_branding.py), [`release_package.py`](tools/release_package.py), [`security_audit.py`](tools/security_audit.py) | Lifecycle status/doctor, hero banner rendering, factory binary packaging (`SHA256SUMS.txt`), secret/path audit |

---

## Verification &amp; On-Device Status

- **Verified locally (host, flash &amp; live C152 hardware):**
  - Native unit tests (`13/13`) &amp; deterministic `468×468` SDL2 visual QA (`01_amp_live.png`–`06_amp_offline.png`) via `tools\qa_native.ps1`.
  - Clean ESP32-S3 production (`m5stack-stopwatch`) &amp; bench (`m5stack-stopwatch-bench`) builds and flash uploads on `COM3`.
  - Live `COM3` hardware verification across all 8 default stations (`0..7`), 60 s AOD endurance runs (`France Musique` `30–31%`, `BBC World Svc` `24–30%`), `AMP-BUG-001` (`24 KiB` fallback &amp; `0 KiB` `ERR: BUF MEM`), `AMP-BUG-003` (strict USB framing &amp; `6144 B` RX/TX rings), `AMP-BUG-004` (`hwm_before=3360, hwm_after=3360`), `AMP-BUG-005` (open-network &amp; empty-SSID NVS reboot persistence), and `AMP-BUG-006` (`portal_on` → `STOP`, `ps=0` recovery with `spk_underruns=0`, `playraw_drops=0`, `rebuffer_count=0`, `pcm_rate_ratio=0.999–1.001`). **0 open findings** remain in [`03. Testing/BUG_REPORT.md`](03.%20Testing/BUG_REPORT.md).

---

## Versioning &amp; Releases

AMP Watch follows [Semantic Versioning](https://semver.org/) (`vMAJOR.MINOR.PATCH`) via annotated Git tags and [GitHub Releases](https://github.com/LegendaryLionMan/m5stack-stopwatch-ampwatch/releases):

- Current release: **[`v1.2.4`](https://github.com/LegendaryLionMan/m5stack-stopwatch-ampwatch/releases/tag/v1.2.4)** — attaches `ampwatch-v1.2.4-factory.bin` (`0x0` full flash), `ampwatch-v1.2.4-firmware.bin` (`0x10000` app update), `quick-reference.html`, and `SHA256SUMS.txt`.
- Packaging &amp; publishing guide: [`05. Go-Live/RELEASE.md`](05.%20Go-Live/RELEASE.md) &amp; [`.github/workflows/release.yml`](.github/workflows/release.yml).

## License

Licensed under the [MIT License](LICENSE).

## Optional project sharing

After the first public stable release, the owner can [prepare a review package](04.%20Documentation/PUBLICATION.md) for GitHub, M5Burner, M5Ware, Hackaday and LVGL.
Each run is optional and covers one release. No community posts or firmware uploads happen automatically.

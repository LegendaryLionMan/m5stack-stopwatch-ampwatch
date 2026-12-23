# AI Agent Guide — AMP Watch (`m5stack-stopwatch-ampwatch`)

Use [stopwatch-project-publisher](.agents/skills/stopwatch-project-publisher/SKILL.md) only for explicit post-release sharing requests.
Follow the [publication guide](04.%20Documentation/PUBLICATION.md). Never activate sharing from a merge, tag or release event.
Keep drafts local unless the owner requests a public artifact. Obtain separate approval for external submissions.

Built from the `m5stack-stopwatch-casio` hardware starter and aligned to `legendarylionman-m5stack-stopwatch-boilerplate` for the **M5Stack StopWatch (`ESP32-S3R8`)** as a Pure-Radio **Winamp `base-2.91.wsz`** wearable player (`FaceMode::{Radio, Presets, System}`, `#000000` backscreen, 46-brick Left Bass / Right Treble bezel visualizer with silver peak caps, `333 ms` stepped bitmap marquee, no clock/date/alarm UI). Keep display bring-up, USB serial debugging, battery sleep, NVS storage, speaker channel isolation, and visual QA (`qa_screenshots/01_amp_*.png`) intact.

## 1. Non-Negotiable Hardware Invariants

1. **No Bluetooth Classic / A2DP on `ESP32-S3R8`**:
   - `ESP32-S3R8` supports BLE only (no BR/EDR Classic hardware and no ESP-IDF LE Audio ISO). Do not enable Bluetooth/NimBLE; audio routes exclusively to the onboard `ES8311` codec + `AW8737A` speaker (`M5.Speaker`).
2. **PSRAM & Display Power Sequencing ([`src/hw/device_display.cpp`](src/hw/device_display.cpp))**:
   - Keep `board_build.arduino.memory_type = qio_opi` and `board_build.partitions = default_16MB.csv` in [`platformio.ini`](platformio.ini).
   - Initialize `m5::In_I2C.begin(I2C_NUM_0, 47, 48)` and probe `M5IOE1` (`0x4F` / `0x6F`) to drive `gpio4`, `gpio5`, and `gpio8` HIGH **before** calling `M5.begin()`.
   - Panel resolution is `468 × 468`. Allocate LVGL buffers (`kBufferLines = 48`) and canvases in OPI PSRAM (`MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT`).
3. **Speaker Channel & Callback Isolation ([`src/hw/device_feedback.cpp`](src/hw/device_feedback.cpp), [`src/hw/device_radio.cpp`](src/hw/device_radio.cpp))**:
   - Register `AudioOutputM5Speaker::setup()` (`M5.Speaker.setBufferReleaseCallback`) right after `begin_feedback()` and **strictly before** any `M5.Speaker.tone()` or `playRaw()` call.
   - Keep Web Radio PCM exclusively on virtual channel `0` (`kRadioSpeakerChannel`) and UI chirps/chimes/alarms on virtual channel `1` (`kUiToneChannel`).
   - **NEVER** call global `M5.Speaker.stop()` while Web Radio is active—stop only `M5.Speaker.stop(kUiToneChannel)` so queued Channel 0 buffers never drop without firing their release callbacks.
4. **Core-0 Web Radio & Wi-Fi Coordination ([`src/hw/device_radio.cpp`](src/hw/device_radio.cpp), [`src/main_esp32.cpp`](src/main_esp32.cpp))**:
   - Pin `radio_net` (`stack = 10240`, `core = 0`, `prio = 1`), `radio_dec` (`stack = 10240`, `core = 0`, `prio = 2`), and `M5.Speaker` task (`core = 0`, `prio = 3`) away from Core 1 (`loop()` + LVGL + buttons).
   - Keep the lock-free `256 KiB` `PsramStreamRing` (`24 KiB` fallback) and MP3 codec preallocation in OPI PSRAM, HTTP/1.0-first + streaming chunked decoder + persistent ICY state machine, explicit `esp_wifi_set_ps(WIFI_PS_NONE)` during active streaming/post-portal recovery, and `24×256` `M5.Speaker` DMA buffers.
   - Keep Wi-Fi connected while `radio_wants_wifi()` is true; return to the 5-minute SNTP burst + `WIFI_OFF` duty cycle once radio stops.
   - Suppress CPU `80 MHz` downclock and `esp_light_sleep_start()` while `radio_is_active()`, while still allowing `#000000` AMOLED AOD after `aod_timeout_s`.
5. **USB-Safe Battery Light Sleep ([`src/hw/device_power.cpp`](src/hw/device_power.cpp))**:
   - **NEVER** call `esp_light_sleep_start()` while USB VBUS is present (`vbus_mv >= 4000`).
   - Use `gpio_wakeup_enable(GPIO_NUM_1/2, GPIO_INTR_LOW_LEVEL)` + `esp_sleep_enable_gpio_wakeup()` on battery only when radio is stopped.
6. **SoftAP Captive Portal & Serial Safety ([`src/hw/device_portal.cpp`](src/hw/device_portal.cpp))**:
   - **NEVER** call `WiFi.scanNetworks()` while SoftAP is running. Await `radio_wait_stopped()` before starting SoftAP/scan, and re-assert `esp_wifi_set_ps(WIFI_PS_NONE)` on portal close if STA remains enabled.
   - Size `Serial.setRxBufferSize(6144)` / `Serial.setTxBufferSize(6144)` before `Serial.begin(115200)` and keep large `WatchConfig`/`RadioStation` buffers and `4608 B` JSON buffers off the 8 KiB Core-1 loop stack.
   - Keep `include/watch_config.h` gitignored and mask `wifi_password` via `wifi_set: true/false`.

## 2. Verification Loop

1. Run deterministic native tests and screenshot verification:
   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File tools\qa_native.ps1
   ```
2. Compile the ESP32-S3 hardware target:
   ```powershell
   pio run -e m5stack-stopwatch
   ```
3. Only flash or open serial ports (`COM*`) when explicitly confirmed with the user.
4. Follow `.github/skills/maintain-project-docs/SKILL.md` to keep `quick-reference.html`, `README.md`, `AGENTS.md`, and skills synced in the same change cycle.

## Project workflow

Start with `python tools/project.py status` and `python tools/project.py doctor` — both automatically check online `origin/main` freshness, upstream boilerplate releases, and GitHub `in-work` locks (`git config --local core.hooksPath .githooks` also blocks pushes behind online `origin/main`). Pull/rebase first if behind `origin/main`, use the [stopwatch-project skill](.agents/skills/stopwatch-project/SKILL.md), and rely on the [requirements](00.%20Requirements/REQUIREMENTS.md) and [test matrix](03.%20Testing/TESTING.md) for decisions and evidence. Keep [BUG_REPORT.md](03.%20Testing/BUG_REPORT.md) current during debug sessions.

## Boilerplate Documentation & Release Gates

- Follow [`04. Documentation/WRITING-GUIDE.md`](04.%20Documentation/WRITING-GUIDE.md), [`VISUAL-GUIDE.md`](04.%20Documentation/VISUAL-GUIDE.md), and [`GLOSSARY.md`](04.%20Documentation/GLOSSARY.md); run `python tools/check_documentation.py` (blocking) and `--advisory` before commits.
- Describe PR changes under `## [Unreleased]` in `CHANGELOG.md`; never manually bump versions or push tags in PRs (`auto-release.yml` publishes on merge and `verify.yml` enforces `auto_release.py guard`).

## Screen guide and artwork (VIS-001)

Use [stopwatch-screen-map](.agents/skills/stopwatch-screen-map/SKILL.md) and [stopwatch-visual-audit](.agents/skills/stopwatch-visual-audit/SKILL.md).
Follow the configured paths in project-status.json. The release hook uses `tools/check_visuals.py --render-banner` for this app.

**Warning.** Regeneration overwrites tracked assets. Use the six radio captures. Keep the visualizer and player states in their published order.

Run `python tools/check_visuals.py` and `python tools/check_owner_card.py --responsive` before handoff. Keep the README guide and QRC generated from one source.

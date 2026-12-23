# Changelog

All notable changes to **AMP Watch for M5Stack StopWatch (`ESP32-S3R8`)** are documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/).

## [Unreleased]

## [v1.2.7] - 2026-12-23

### Added
- **Setup Hardening & Firmware Version Telemetry (`BP-04` `v1.0`)**: Enabled managed `tools/fw_version_flags.py` (`WATCH_FW_VERSION` injected into `/api/status` and USB `get_status`, displayed in Tab 3 `#t-fw`), switched `cmd`/`action` comparisons in `src/hw/device_portal.cpp` to `JsonString` with single-trailing-`\r` serial framing, added strict single-object + `JsonString` unit test in `src/main_native.cpp`, added epoch-guarded SoftAP `401`/`403` recovery (`httpEpoch`, `clearHotspotSession`, `403 ap_only` Setup Key preservation) in `quick-reference.html`, and added Playwright `03. Testing/companion/hotspot.test.cjs` coverage.
- **QRC Keyboard Shortcuts (`BP-01` `v1.2`)**: Added `switchToTab()` and `keydown` shortcuts (`Ctrl/Cmd+S` save on Setup, `Alt+1..4` tab switching, `Esc` cancel Wi-Fi row edit, and Tab 4 simulator keys).
- **C++ LVGL 9.6 WASM Simulator & Tab 4 Interactive Preview (`BP-03` `v1.1`)**: Added `src/main_wasm.cpp` (LVGL pointer `lv_indev_t` wired to `watch::ui::set_touch_cb`), `tools/build_wasm_sim.py` (`--host-check` and Emscripten `-sSINGLE_FILE=1` builder), 100%-offline `tools/wasm_simulator_template.html`, `#ifndef LV_USE_SDL` guard in `include/native/lv_conf.h`, `-<main_wasm.cpp>` filter in `platformio.ini`, CI `--host-check` step in `.github/workflows/verify.yml`, and Tab 4 `Try Watch` preview in `quick-reference.html` with `http:`/`https:`-guarded `HEAD` probe for `simulator.html`.

### Changed
- **Boilerplate Upgrade (`v1.7.13` → `v1.7.14`)**: Synced 14 managed files including `bp-verify` enforcement in `tools/project.py`, `tools/fw_version_flags.py`, `03. Testing/host/test_wasm_sim.py`, `BP-01..04`, and mirrored skills. Marked and verified `BP-01` `1.2`, `BP-02` `1.1`, `BP-03` `1.1`, and `BP-04` `1.0` in `project-status.json`.

### Pull requests
- feat: boilerplate v1.7.14, BP-04 setup hardening, shortcuts & LVGL WASM simulator (#22)

## [v1.2.6] - 2026-12-23

### Added
- **World City / Timezone Dropdown, Browser TZ Detection & Auto-Refresh (`BP-01` `v1.1`)**: Replaced the 4-button timezone row in `quick-reference.html` with a grouped 34-city `<optgroup>` dropdown (`Europe`, `Americas`, `Asia & Pacific`, `Middle East & Africa`) plus offline `Use Browser Timezone` (`IANA_TO_POSIX_TZ`) detection, added a compact 14-city `#city_preset` dropdown in the embedded SoftAP portal (`src/hw/device_portal.cpp`), and added the Tab 3 `Auto-Refresh: OFF / ON (2s)` toggle (with overlap guard and disconnect cleanup).

### Changed
- **Boilerplate Upgrade (`v1.7.11` → `v1.7.13`)**: Synced updated `BP-01` (`1.0` → `1.1`) and marked `BP-01` `1.1` applied in `project-status.json`.

### Pull requests
- feat: BP-01 v1.1 world timezone dropdown, browser TZ detection & auto-refresh (#20)

## [v1.2.5] - 2026-12-23

### Added
- **Multi-Wi-Fi Storage & Strongest-RSSI Roaming (`BP-02`)**: Store up to 5 Wi-Fi networks in NVS (`wifi_n`, `w_s0..4`, `w_p0..4` with automatic legacy single-SSID migration and `WATCH_WIFI_SSID_2..5` compile defaults), rename-safe password isolation, masked `has_pass` exports, non-blocking async `WiFi.scanNetworks(true)` RSSI ranking with SoftAP mutual exclusion, `WIFI_PS_NONE` preservation for streaming, and failover roaming.
- **QRC Light/Dark SVG Theme Toggle & Offline UX Pack (`BP-01`)**: Upgraded `quick-reference.html` with accessible `44×44 px` sun/moon SVG light/dark toggle (`prefers-color-scheme` + explicit `[data-theme]` + `.llm-map` overrides outside managed markers + forced light print CSS), editable 1–5 Wi-Fi list with clickable scan chips, password show/hide toggles, unsaved-changes dirty badge, password-free JSON backup/restore (stations, EQ, settings, SSIDs), `.txt` log export, multi-Wi-Fi `watch_config.h` snippet copy, and USB-only SoftAP QR SVG card.

### Changed
- **Boilerplate Upgrade (`v1.7.10` → `v1.7.11`)**: Synced 16 managed files including `04. Documentation/BLUEPRINTS/**`, `tools/project.py blueprints`, `tools/boilerplate-manifest.json`, and mirrored skills. Recorded `BP-01` and `BP-02` adoption in `project-status.json`.
- **Test Compatibility**: Guarded starter-only QRC/companion theme assertion in `03. Testing/host/test_blueprints.py` with `kind != "template"` for companionless derived apps.

### Pull requests
- feat: boilerplate v1.7.11 blueprints, BP-01 QRC theme/UX pack, and BP-02 multi-Wi-Fi roaming (#18)

## [v1.2.4] - 2026-12-23

- Add optional, release-verified sharing drafts for GitHub, M5Burner, M5Ware, Hackaday and LVGL. Keep distribution manual.
- Fix Windows PowerShell 5.1 argument quoting in `tools/qa_native.ps1` by running the Python BMP/PNG helper and expected shot list from temp files inside `$scratchRoot`.

### Pull requests
- AMP Watch • Prepare optional sharing packages after a public release (#13)

## [v1.2.3] - 2026-12-23

### Added
- Generate the numbered README and offline card from one dial capture. Check visual drift, printed output and accessible tap targets in CI.
- Keep the live radio dial and show the player guide before the gallery.

### Pull requests
- AMP Watch • Add a numbered screen guide and check release artwork (#12)

## [v1.2.2] - 2026-12-23

### Changed
- **Boilerplate Upgrade (`v1.7.8` → `v1.7.10`)**: Synced 13 managed boilerplate files with zero conflicts — optional WASM simulator Pages hook (`tools/build_pages_hub.py`, `.github/workflows/pages.yml`), documentation checker & QA capture updates (`tools/check_documentation.py`, `tools/qa_capture.py`), `04. Documentation/{HARDWARE-PLAYBOOK,STRUCTURE-POLICY,VISUAL-GUIDE}.md`, host tests (`test_documentation.py`, `test_pages_hub.py`), and mirrored `stopwatch-quick-reference` / `stopwatch-storage-safemode` skills. Skipped starter-only `firmware-selector.html` merge diffs (`USER_MANUAL.md`, `AGENTS.md`, `README.md`).

### Pull requests
- chore(boilerplate): upgrade to stopwatch boilerplate v1.7.10 (#14)

## [v1.2.1] - 2026-12-17

### Changed
- **Boilerplate Upgrade (`v1.7.2` → `v1.7.8`)**: Synced managed tooling, host tests, workflows (`auto-release.yml`, `deps-check.yml`, `pages.yml`, `security-scan.yml`), skills, `WRITING-GUIDE.md`, `VISUAL-GUIDE.md`, `GLOSSARY.md`, and `tools/check_documentation.py` (wired into `.github/workflows/verify.yml`), added tag-SHA binding to `.github/workflows/release.yml`, and synced `05. Go-Live/RELEASE.md`.

### Pull requests
- chore(boilerplate): upgrade to v1.7.8 (#10)

## [v1.2.0] - 2026-12-16

### Changed
- Synced StopWatch boilerplate `v1.7.2`: added blocking release security gate (`tools/security_gate.py`, credentials + `.gitignore` verification, CycloneDX SBOM, SLSA build provenance), opt-in dependency health & update checks (`tools/deps_check.py`, `tools/deps-policy.json`, Dependabot), ESP32-S3 Flash/DRAM budget scorecard (`tools/firmware_budget.py`), `security-and-deps` skill parity, hardened `.gitignore`, and unified `auto-release.yml` on-merge automation.
- Synced boilerplate `v1.7.1` (`04. Documentation/STACK-REFERENCE.md`, `lvgl.io/docs/open` & C152 full-stack docs/skills, `tools/bench_hw.py` `esptool v5` reset handling, `tools/check_owner_card.py` Playwright fallback, and `tools/build_pages_hub.py` + `pages.yml` ESP Web Tools hub).
- Upgraded managed boilerplate tools, host tests, skills, and `.githooks/pre-push` to [`v1.6.0`](https://github.com/LegendaryLionMan/legendarylionman-m5stack-stopwatch-boilerplate/releases/tag/v1.6.0), pinned `platformio.ini` dependencies (`@0.3.0` / `@9.6.0` / `@7.4.3`) with `tools/lvgl_sdl_flags.py`, fixed `.github/workflows/release.yml` + cross-platform SDL2 `verify.yml` / `tools/qa_native.ps1`, removed duplicate `project-layout.yml` and superseded duplicate skills, and synced GitHub CodeQL & branch cleanup settings.

### Pull requests
- ci: deploy Owner Hub to GitHub Pages (#1)
- chore: sync boilerplate v1.4.1 tooling, skills, multi-LLM lock & verify CI (#2)
- chore(boilerplate): upgrade to v1.5.0 (bidirectional online freshness) (#4)
- chore(boilerplate): upgrade to v1.6.0 (fleet hardening, pinned deps & SDL2 CI) (#5)
- chore: sync boilerplate v1.7.1 full-stack docs, esptool v5 bench & ESP Web Tools hub (#6)
- chore(security): sync StopWatch boilerplate v1.7.2 security gate & auto-release (#7)

## [v1.1.0] - 2026-12-09

### Added
- **Repository Alignment & Release Automation**: Renamed project to `m5stack-stopwatch-ampwatch`, adopted the `m5stack-stopwatch-template` v1.1.0 lifecycle/governance structure (`.editorconfig`, `.gitattributes`, `.githooks/pre-push`, `CLAUDE.md`, `GEMINI.md`, `SECURITY.md`, `.github/` templates, `04. Documentation/*`), mirrored all 13 skills byte-for-byte between `.agents/skills/` and `.github/skills/`, added `tools/security_audit.py`, `tools/project.py doctor`, `tools/branding.json`, `tools/render_branding.py` (`2240×720` `04. Documentation/header-banner.png`), `tools/release_package.py`, `.github/workflows/verify.yml`, and `.github/workflows/release.yml`.
- **Stream Allocation Telemetry & Bench Overrides (`AMP-BUG-001`)**: Exported `radio_stream_buffer_kb()` / `radio_buf_kb` status telemetry, `"radio: no stream buffer (BUF MEM)"` logging, and `STOPWATCH_BENCH_FORCE_BUF_MODE=1/2` verification hooks under `STOPWATCH_BENCH`.

### Fixed
- **Core-0 Dual-Task Streaming Overhaul (`AMP-BUG-011`)**: Replaced `AudioFileSourceBuffer` with a lock-free SPSC PSRAM ring buffer (`PsramStreamRing`, `256 KiB` OPI PSRAM / `24 KiB` fallback) fed asynchronously by `radio_net` (`prio=1`) below `radio_dec` (`prio=2`) and `M5.Speaker` (`prio=3`), preventing TCP window stalls against ESP32-S3's LWIP receive window.
- **HTTP/1.0, Chunked Streams & Exact ICY Parser (`AMP-BUG-002 #5`)**: Added HTTP/1.0 default negotiation (with HTTP/1.1 fallback), streaming `Transfer-Encoding: chunked` decoding, persistent exact ICY metadata draining, 3-attempt auto-reconnect, bitrate-adaptive prebuffering (`3.0 s` start / `2.0 s` rebuffer / `0.5 s` low), and `4.0 s` first-byte fast reconnect.
- **Post-Portal Modem Sleep & Teardown Synchronization (`AMP-BUG-006`)**: Enforced explicit `esp_wifi_set_ps(WIFI_PS_NONE)` on connect and SoftAP portal exit plus synchronous `radio_wait_stopped()` before `start_portal(true)`.
- **Strict JSON Framing & USB-CDC Buffer Sizing (`AMP-BUG-003`)**: Added `watch::deserialize_json_object_exact()` (`src/watch/watch_json.h`), HTTP `413 payload_too_large` guards, strict `"config"` object / `"name"` string checks, `@JSON:{"ok":false,"error":"frame_too_large"}` overflow reporting, legacy flat `set_config` test coverage, and `Serial.setRx/TxBufferSize(6144)` above `kSerialLineCap` (`4608 B`).
- **Loop-Task Stack, NVS Credentials & Reliability (`AMP-BUG-002`, `004`, `005`, `007`, `008`, `009`)**: Moved `WatchConfig`/`RadioStation` buffers to heap/static storage (`hwm=3360`), fixed persistent empty SSID and open-network password restoration across reboots, bounded speaker callback waits to `250 ms`, discarded stop-path tail audio cleanly, prioritized marquee errors, armed USB idle sleep backoff, added canvas allocation failure logging, and removed clobbering/unused alarm fields from both hubs.

## [v1.0.0] - 2026-12-02

### Added
- **AMP Watch Pure-Radio Firmware (inspired by Winamp `base-2.91.wsz`, derived from `m5stack-stopwatch-casio`)**:
  - **Core-0 Wi-Fi Web Radio Engine (`src/hw/device_radio.*`)**: Streams HTTP & HTTPS MP3 and AAC/AAC+ stations (`ESP8266Audio`), follows redirects, parses inline ICY `StreamTitle` metadata, applies 4 fixed-point DSP EQ profiles (`BASS+ / FLAT / VOCAL / LOUD`), computes independent Left-Bass and Right-Treble `0..46` PCM bezel levels, and drives `ES8311` + `AW8737A` via `AudioOutputM5Speaker` (Channel 0).
  - **Channel-Isolated UI Feedback (`src/hw/device_feedback.*`)**: Keeps UI tactile chirps on Channel 1 (`kUiToneChannel`) with `24×256` I2S DMA `M5.Speaker`.
  - **Winamp `468×468` AMP Watch Dial (`src/ui/watch_face.*`)**: Pure `#000000` AMOLED backscreen, `=== AMP WATCH ===` gold titlebar, `46+46` green rounded micro bezel bars with `#D2D7E0` peak-hold caps, large station & stream telemetry LCD, `333 ms` stepped `5×7` bitmap right-to-left scrolling marquee, `V-`/`V+` flank buttons on a `26 px` touch slider, 6-button 3D silver-grey transport, `KEYS` footer pill, curved **AMP PLAYLIST** (`BtnA`), 3-page **AMP SYSTEM** (`BtnA` Hold), and partial-rect burn-in-safe `#000000` AOD.
  - **NVS Stations & Dual Hub (`src/hw/device_storage.*`, `device_portal.*`, `quick-reference.html`)**: Persists up to 12 editable stations, EQ profile (`eq_m`), volume, autoplay, and shake-skip settings in NVS (`radio_cfg` / `radio_boot`), exposed via USB Web Serial, WPA2 SoftAP REST API, and `quick-reference.html`.
  - **Native QA Suite (`src/main_native.cpp`, `tools/qa_native.ps1`)**: Deterministic unit tests (`12/12`) and 6 `468×468` SDL2 reference screenshots (`01_amp_live.png`–`06_amp_offline.png`).

# AMP Watch testing

## PUB-001 · Publication checks

Run `python -B -m unittest discover -s "03. Testing/host" -p test_publication.py`.
Cover eligibility, release identity, asset integrity, wrong profiles, listing ownership, update scope and the manual workflow.
If preparing a real package, follow [the review checklist](../04.%20Documentation/PUBLICATION.md).
Record hardware installation separately. No automatic test publishes firmware.

Run `python tools/project.py verify` for native QA and the production and bench ESP32 profiles. Use `--native-only` for the SDL self-tests and screenshot comparisons.

| Requirements | Check | Required setup |
|---|---|---|
| AMP-001, AMP-002 | Play real MP3 and AAC, change preset/EQ, interrupt a stream, and stop. Verify that UI feedback leaves the radio channel intact. | C152, USB log, known live stations. |
| AMP-003, AMP-006 | Save over Web Serial and a separate SoftAP browser, reboot, confirm station data, reject an expired setup code, then reconnect. | C152, desktop Chromium and a second Wi-Fi client. |
| AMP-004 | Confirm panel bring-up and USB VBUS, then repeat idle/wake on battery with the radio off and on. | C152 with data USB and battery. |
| AMP-005 | Exercise default 256 KiB, forced 24 KiB fallback, and no-allocation paths. Record reported buffer capacity, fill, playback or error, and stable controls. | Controlled C152 test build and serial evidence. |

See [the official and community references](../04.%20Documentation/M5STACK-ECOSYSTEM.md) for PMIC and audio dependencies. Track unresolved evidence in [BUG_REPORT.md](BUG_REPORT.md).

## Migration evidence

| Date | Target | Result |
|---|---|---|
| 2026-12-04 | Windows SDL native, migration changes | `powershell -NoProfile -ExecutionPolicy Bypass -File tools/qa_native.ps1` passed 12 feature tests and six deterministic screenshot comparisons. |
| 2026-12-04 | ESP32 production and bench, migration changes | Both targets passed. The fallback watermark assertions compiled in both builds. The C152 low-memory streaming retest remains open. |
| 2026-12-09 | Physical C152 (`COM3`), `m5stack-stopwatch-bench` & `m5stack-stopwatch` | All 8 default stations (`0..7`), 60 s AOD endurance (`France Musique` 30–31%, `BBC World Svc` 24–30%), `AMP-BUG-004` (`hwm_before=3360, hwm_after=3360`), `AMP-BUG-006` portal handoff (`portal_on` -> `radio_st=STOP, ap=True`), and post-portal `ps=0` recovery verified (`spk_underruns=0`, `playraw_drops=0`, `rebuffer_count=0`, `pcm_rate_ratio=0.999–1.001`). Production firmware restored and live-verified on `COM3`. |
| 2026-12-09 | Physical C152 (`COM3`), `m5stack-stopwatch-bench` & `m5stack-stopwatch` | Closed `AMP-BUG-001`, `AMP-BUG-003`, and `AMP-BUG-005` (`0` open findings): `13/13` native QA + 6 screenshots; forced `24 KiB` fallback (`radio_buf_kb=24`, `buf_fill_max=24576`, Station 0 & 3 playback) and `0 KiB` failure (`ERR: BUF MEM`); live USB framing tests (trailing garbage, concatenated JSON, bad wrapper, legacy flat config, unpaced `4729 B` burst `frame_too_large`, portal on/off); hardware-reboot NVS persistence for open default SSID (`wifi_set=false`) and cleared SSID (`ssid=""`) plus `reset_config` live `France Musique` playback (`256 KiB`, `buf%=29..31`, `boot_strikes=0`). |
| 2026-12-23 | Windows SDL native, ESP32 production/bench & Physical C152 (`COM3`) | Boilerplate `v1.7.11` upgrade + `BP-01` (QRC light/dark SVG toggle & UX pack) + `BP-02` (multi-Wi-Fi roaming): `tools/qa_native.ps1` passed `14/14` feature tests and 6 deterministic screenshots; `pio run -e m5stack-stopwatch -e m5stack-stopwatch-bench` succeeded (`RAM 30.0%`, `Flash 27.0%`); `doctor`, `check`, `security_audit.py`, `check_documentation.py`, `check_visuals.py`, and `unittest` (`108` tests OK, `4` skipped) passed; flashed `m5stack-stopwatch` to `COM3` and verified `ping`, legacy NVS migration to masked `wifi_networks[]` (`has_pass: true`, 8 stations), `radio_buf_kb=256`, `boot_strikes=0`, `dram_kb=153`, `psram_kb=6507`, `hwm=2180` (unchanged after `get_config`). |
| 2026-12-23 | Windows SDL native, ESP32 production/bench & Physical C152 (`COM3`) | Boilerplate `v1.7.13` upgrade + `BP-01` `v1.1` (34-city world timezone `<optgroup>` dropdown + offline `Use Browser Timezone`, 14-city embedded SoftAP portal dropdown, Tab 3 `Auto-Refresh` toggle): `14/14` native QA tests + 6 screenshots, `2/2` ESP32 builds (`RAM 30.0%`, `Flash 27.0%`/`27.1%`), `doctor`, `check`, `security_audit.py`, `check_documentation.py`, `check_visuals.py`, `unittest` (`108` OK, `4` skipped), and `COM3` flash + smoke check (`radio_buf_kb=256`, `boot_strikes=0`, `hwm=2180`, `dram_kb=153`, `psram_kb=6507`) all passed. |
| 2026-12-23 | Windows SDL native, Playwright, WASM host-check, ESP32 production/bench & Physical C152 (`COM3`) | Boilerplate `v1.7.14` upgrade (`bp-verify` gates, `tools/fw_version_flags.py`, `test_wasm_sim.py`) + `BP-01 1.2`, `BP-02 1.1`, `BP-03 1.1` (C++ LVGL 9.6 WASM simulator + Tab 4 preview), `BP-04 1.0` (`JsonString`, `WATCH_FW_VERSION`, epoch-guarded `401`/`403` recovery): `bp-verify` OK on all 4 blueprints, `15/15` native QA + 6 screenshots, `hotspot.test.cjs` `2/2`, `--host-check` (`468×468`, `non_black_px=94724`), responsive `390px`/`1120px` Tab 4 check (`overflow: false`, `badBtns: []`), `2/2` ESP32 builds (`RAM 30.0%`, `Flash 27.0%`), `doctor`/`check`/`security_audit`/`check_documentation`/`check_visuals`/`unittest` all OK, and `COM3` flash + smoke test (`ping` OK, `fw_version=1.2.6`, `wifi_count=1`, `radio_buf_kb=256`, `boot_strikes=0`, `dram_kb=153`, `psram_kb=6507`, `hwm=2180`). |

## VIS-001 · Visual regression checks

Run `python tools/check_visuals.py` and `python tools/check_owner_card.py --responsive`.
Inspect the README at normal display size. Verify all controls against firmware before claiming hardware acceptance.

2026-12-17 · VIS-001 on db6755f with the proposed guide changes. Windows and Chromium passed six viewport checks from 360 to 1440 px, keyboard printing and one A4 page. The visual audit and documentation check passed. Device behavior remains unverified.

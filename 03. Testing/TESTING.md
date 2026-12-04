# AMP Watch testing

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

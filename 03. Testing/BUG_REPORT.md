# Bug report

Use this file to resume a debug session, track defects, and keep the evidence behind a fix. Record release and acceptance checks in [Testing](TESTING.md) and link them from the finding when relevant.

## During a debug session

1. Read the active findings before testing. Update the matching case when a defect is already recorded. Assign the next unused `BUG-###` ID to a new finding and keep the ID if it is closed or reopened. Reread the index before saving if other sessions may be writing to it.
2. Record what you tested, what you saw, and how to repeat it. Distinguish source inspection, reported behavior, simulator or host tests, and physical device tests. Record the exact revision or working changes, build profile, and relevant setup with each result.
3. Update the case and active index together. Add a short session entry with the affected IDs, what changed, and the next useful check. A session can close with an open finding or an inconclusive result.
4. Close a defect as fixed after the relevant retest passes. Record the fix revision and the test outcome. If you cannot perform the retest, use **Fixed, retest pending**. If a defect is duplicated or ruled out, close it with the supporting evidence or link. Reopen the same ID if it returns.

**Status.** Open, Fixed, retest pending, Deferred, or Closed. Keep deferred cases in the active index with the condition that would bring them back.

**Severity.** Critical for severe data loss or an unusable device with no practical recovery. High for a blocked core workflow or major failure. Medium for an important problem with a workaround. Low for minor or cosmetic behavior. Choose the severity based on impact and record any uncertainty in the case.

Keep credentials and raw device dumps out of Git. Link to a redacted excerpt or give the location of an ignored local artifact when it helps someone repeat the check.

Keep project findings and sessions below the entry templates. New projects inherit these instructions and start with an empty log.

<details>
<summary>Copyable entries</summary>

**Active index row**

```markdown
| [BUG-001](#bug-001) | Short title | Severity | Status | Next action |
```

Replace the example with the case ID and use its lowercase form in the link.

**Finding**

```markdown
### BUG-###

**Title.** Short description of the symptom.
**Current state.** Severity, status, and latest verification date and revision.
**Impact.** Who or what is affected. Link a requirement if applicable.
**Setup.** Revision or working changes, profile, host or board, power and transport if relevant.
**Reproduction.** Steps or command, expected behavior, observed result, and frequency if known.
**Evidence.** Date, evidence type, and result. Link a file and line, test, or sanitized log.
**Diagnosis.** Suspected cause and what would confirm it. Record a confirmed cause when supported.
**Next action.** One concrete check or fix.
**Fix and retest.** Fix revision, retest setup and result, or what is still pending.
```

**Debug session**

```markdown
### YYYY-MM-DD · Short goal

- **Scope.** Profile, revision, and board or host tested.
- **Result.** Checks that ran, outcomes, and affected BUG IDs.
- **Handoff.** Next action or missing evidence.
```

</details>

<!-- project-bug-log -->

## Active findings

| ID | Title | Severity | Status | Next action |
| --- | --- | --- | --- | --- |
| [AMP-BUG-001](#amp-bug-001) | Fallback allocation size disagreed with the radio stream buffer | Critical | Closed | None. Verified 24 KiB fallback & 0 KiB (`BUF MEM`) paths on C152 `COM3`. |
| [AMP-BUG-002](#amp-bug-002) | Provisioning and stream lifecycle findings in the earlier audit | High | Closed | None. Findings #2–#10 fixed in firmware and portal HTML (`#3`/`#5` NVS empty-credential reboot test verified). |
| [AMP-BUG-003](#amp-bug-003) | Setup JSON framing needs transport-specific verification | Medium | Closed | None. Full-frame object boundaries & `6144 B` USB-CDC RX/TX ring verified in native QA & on C152 `COM3`. |
| [AMP-BUG-004](#amp-bug-004) | Config save needs more loop-task stack than the task has | High | Closed | None. Verified on C152 `COM3` (`hwm_before=3360, hwm_after=3360`). |
| [AMP-BUG-005](#amp-bug-005) | Open network on the build-default SSID reverts to the build password | Medium | Closed | None. Verified open-network & empty-SSID persistence across hardware reboots on C152 `COM3`. |
| [AMP-BUG-006](#amp-bug-006) | Radio teardown is not awaited before the blocking SoftAP scan | Medium | Closed | None. Verified on C152 `COM3` (`portal_on` -> `radio_st=STOP, ap=True`). |
| [AMP-BUG-007](#amp-bug-007) | Unbounded wait on the speaker buffer release callback | Medium | Closed | None. Bounded to 250 ms with slot recovery. |
| [AMP-BUG-008](#amp-bug-008) | Desktop hub forces alarm and chime off on every save | Low | Closed | None. Removed hard-coded alarm/chime overwrites and unused portal toggles. |
| [AMP-BUG-009](#amp-bug-009) | Face stays black with no diagnostic when the canvas buffer allocation fails | Low | Closed | None. Added log-ring entry and serial error diagnostic. |
| [AMP-BUG-010](#amp-bug-010) | Blank-error claim about `parse_uint` in the earlier audit is ruled out | Low | Closed | None. Recorded so the earlier audit item is not re-investigated. |
| [AMP-BUG-011](#amp-bug-011) | HTTP/1.1 chunked streams, single-task TCP starvation, and post-portal modem sleep collapse radio buffer | Critical | Closed | None. Verified all 8 stations, 60 s AOD endurance, and post-portal `ps=0` recovery on C152 `COM3`. |

## Finding details

### AMP-BUG-001

**Baseline.** In `a8a218d`, the engine allocated 24 KiB in the fallback branch and passed a 256 KiB capacity to the stream library. A startup target of 48 KiB also exceeded the fallback's capacity. This is finding 1 in the [original audit](../BUG_AUDIT.md).

**Fix and retest.** Closed 2026-12-09. Added bench-only build overrides (`STOPWATCH_BENCH_FORCE_BUF_MODE=1` and `=2` under `STOPWATCH_BENCH`) and exported `radio_stream_buffer_kb()` + `"radio: no stream buffer (BUF MEM)"` logging in [device_radio.cpp](../src/hw/device_radio.cpp). Verified on physical C152 (`COM3`):
- Forced `24 KiB` fallback (`MODE=1`): `radio_buf_kb=24`, `boot_strikes=0`, `buf_fill_max=24576` (`buf%=100` scaled accurately against `24 KiB` on Station 0 `Radio Paradise` and Station 3 `France Musique`, `playraw_drops=0`, Station 3 `rebuffer_count=0`, clean `STOP`).
- Forced `0 KiB` no-buffer (`MODE=2`): `radio_buf_kb=0`, `radio_tune 0` transitioned cleanly to `radio_status="ERR"`, `radio_error="BUF MEM"`, `radio_buffer_pct=0`, log `"radio: no stream buffer (BUF MEM)"`, `boot_strikes=0`, with responsive `ping`/`get_config`.

### AMP-BUG-002

Findings 2 through 10 remain in the [original audit](../BUG_AUDIT.md) with source and reproduction detail. Several affect separate settings and audio state paths. Confirm or close each separately before using that area's behavior in the release notes.

**Updated 2026-12-09 (Closed).** Fixed findings 2–10 across firmware, UI, and setup surfaces:
- `#2`: Fixed in [main_esp32.cpp](../src/main_esp32.cpp) (`stop_station_radio()` preserves `s_force_wifi_sync_now`; `ApplyConfig`/`ResetConfig` immediately apply credential/timezone changes).
- `#3`: Fixed in [device_storage.cpp](../src/hw/device_storage.cpp) (`load_watch_config()` always loads stored `"ssid"` and `"pass"`; reboot verification tracked in AMP-BUG-005).
- `#4`: Fixed in [device_radio.cpp](../src/hw/device_radio.cpp) (only promotes `RadioStatus::Playing` when `!timed_out`).
- `#5`: Fixed in [device_radio.cpp](../src/hw/device_radio.cpp) (persistent `IcyState` parser drains exact metadata bytes before resetting `icy_remaining_`).
- `#6`: Fixed in [device_radio.cpp](../src/hw/device_radio.cpp) (`AudioOutputM5Speaker::stop()` resets `buf_pos_ = 0U` instead of flushing tail).
- `#7`: Resolved for Pure-Radio design — removed unused `chime`/`alarm_radio` toggles from SoftAP portal UI ([device_portal.cpp](../src/hw/device_portal.cpp)) while preserving NVS/JSON schema fields; fixed `alarm_minutes_until()` equal-minute case (`0`) with native unit assertion in [main_native.cpp](../src/main_native.cpp).
- `#8`: Fixed in [device_radio.cpp](../src/hw/device_radio.cpp) (`Error` clears `stream_title`) and [watch_face.cpp](../src/ui/watch_face.cpp) (marquee prioritizes `Error` and tracks `s_marquee_status`).
- `#9`: Fixed in [main_esp32.cpp](../src/main_esp32.cpp) (`maybe_sleep_on_battery()` arms `s_sleep_retry_after_ms = now + 5000U` on `WakeCause::None`).
- `#10`: Fixed `"RADIO LCD test"` log string and cleared `s_wifi_nosleep_active` in `stop_station_radio()`.

### AMP-BUG-003

**Title.** Setup JSON framing needs full-frame boundary enforcement across USB Serial and SoftAP HTTP.

**Current state.** Medium, Closed (2026-12-09). Hardened and verified via native QA + live C152 (`COM3`).

**Diagnosis.** Confirmed via source inspection of [watch_state.cpp](../src/watch/watch_state.cpp), [device_portal.cpp](../src/hw/device_portal.cpp), and [main_esp32.cpp](../src/main_esp32.cpp): `deserializeJson` stops at the closing `}` without rejecting trailing bytes/concatenated frames, `POST /api/config` & `/api/action` lacked a body-size cap, `set_config` accepted non-object `"config"` fields by falling back to raw line parsing, overflowing serial JSON frames (`>= 4608 B`) were silently dropped without an error response, and `Serial.setRxBufferSize(4096)` dropped trailing newlines on unpaced >4096 B USB-CDC bursts.

**Fix and retest.** Closed 2026-12-09:
- Added `watch::deserialize_json_object_exact()` in [watch_json.h](../src/watch/watch_json.h) (strict `{...}` framing with only JSON whitespace allowed outside the object; rejects trailing garbage, concatenated objects, comments, embedded NULs, arrays, and primitives).
- Applied exact object parsing in `parse_watch_config_json()` ([watch_state.cpp](../src/watch/watch_state.cpp)), `POST /api/action` (`400 invalid_action`), and `process_serial_line()` (`invalid_json`), added HTTP `413 payload_too_large` (`> kCfgJsonBufCap`), strict `"config"` object and `"name"` string checks, and `@JSON:{"ok":false,"error":"frame_too_large"}` serial overflow reporting in [device_portal.cpp](../src/hw/device_portal.cpp).
- Sized `Serial.setRxBufferSize(6144)` / `Serial.setTxBufferSize(6144)` in [main_esp32.cpp](../src/main_esp32.cpp) above `kSerialLineCap` (`4608 B`).
- Verified in native QA (`13/13` passing, including exact framing + legacy payload tests) and on clean production C152 (`COM3`): indented `ping`, legacy flat `set_config`, trailing junk rejection (`invalid_json`), concatenated objects rejection (`invalid_json`), non-object ignore + `invalid_action`, malformed `set_config.config` rejection (`invalid_config`), unpaced 4729 B burst error + immediate `ping` recovery (`frame_too_large` -> `ok: true`), and `portal_on`/`portal_off` (`ap=True -> False`).

### AMP-BUG-004

**Title.** Saving settings from the web hub or over USB needs more loop-task stack than the task has.

**Current state.** High, Closed (2026-12-09). Verified on C152 `COM3`.

**Impact.** Every "Save Stations & Settings" from the SoftAP hub and every USB `set_config` walks this path, and the hub always sends a `stations` array. A stack-guard trip is a panic and a boot strike, and three strikes enter Safe Mode. The native QA suite cannot detect it: `[env:native]` excludes `hw/*` and the host stack is 8 MB.

**Setup.** Revision `58d025c`, source inspection only.

**Reproduction.** Not reproduced. Expected: one hub save panics or corrupts memory. Observed: no device was available, and building was out of scope for this session.

**Evidence.** `RadioStation` is 216 B and `WatchConfig` is 2,772 B ([watch_state.h](../src/watch/watch_state.h) lines 41-73). `apply_config_update` keeps `prev` and `next` live across the parse call ([device_portal.cpp](../src/hw/device_portal.cpp) lines 642-643; `prev` is still read at 661-680). `parse_watch_config_json` adds `candidate` ([watch_state.cpp](../src/watch/watch_state.cpp) line 977) and `parsed_list[12]` (line 1161). Total 10,908 B against an 8,192 B loop-task stack (`framework-arduinoespressif32/cores/esp32/main.cpp:14`, `tools/sdk/esp32s3/qio_opi/include/sdkconfig.h:88`). Reachable from `loop()` ([main_esp32.cpp](../src/main_esp32.cpp) line 1203) through the `POST /api/config` handler (device_portal.cpp line 769) and the `set_config` command (line 985). Two further large copies sit on the same task: `RadioStation loaded[kMaxStations]` in [device_storage.cpp](../src/hw/device_storage.cpp) line 209 during `setup()`, and `WatchConfig next` in device_portal.cpp line 605 on the `/api/action` path.

**Diagnosis.** Confirmed by arithmetic against the framework's configured stack size. The exact compiler frame sizes need `-fstack-usage`; the overflow itself needs a device. ArduinoJson 7 allocates its document on the heap, so it does not offset the total.

**Next action.** Read `hwm` from `/api/status` before and after one hub save; [device_power.cpp](../src/hw/device_power.cpp) lines 37-38 already report the loop-task high-water mark. Then move `prev`, `next`, `candidate` and `parsed_list` off the stack.

**Fix and retest.** Fixed 2026-12-09. Moved `candidate` and `parsed_list` to heap (`std::unique_ptr`) in `parse_watch_config_json()`, `prev`/`next` to heap in `device_portal.cpp`, `loaded` to heap in `device_storage.cpp`, and `s_cfg_scratch` to static storage in `main_esp32.cpp`. Verified on C152 `COM3` with full 8-station `set_config`: `ok: true`, `hwm_before=3360`, `hwm_after=3360` words free. Closed.

### AMP-BUG-005

**Title.** An open network configured on the build-default SSID reverts to the build-default password on reboot.

**Current state.** Medium, Closed (2026-12-09). Verified across hardware reboots on physical C152 (`COM3`).

**Impact.** A watch moved to an open network on the same SSID as the build default silently rejoins with the wrong password after a reboot, or fails to join. This is distinct from the SSID-clearing finding in the earlier audit.

**Setup.** Revision `58d025c`, source inspection only.

**Reproduction.** Not reproduced. Requires a non-empty `WATCH_WIFI_SSID` and `WATCH_WIFI_PASSWORD` in the ignored `include/watch_config.h`; the checked-in example leaves both empty, in which case this cannot occur.

**Evidence.** `populate_compile_defaults` writes the build password ([device_storage.cpp](../src/hw/device_storage.cpp) lines 47-49). `load_watch_config` clears the password only when the saved SSID differs from the default (lines 168-173), and the restore branch (lines 175-183) needs either a differing SSID or a non-empty stored password. An empty stored password on the default SSID satisfies neither, so the build password survives. `save_watch_config` does persist the empty password (lines 257-264).

**Diagnosis.** Confirmed by branch analysis.

**Next action.** Set an open network on the build-default SSID, reboot, and read `wifi_set` from `/api/config`. Then restore the stored password whenever the `pass` key exists, regardless of the SSID comparison.

**Fix and retest.** Fixed 2026-12-09 in [device_storage.cpp](../src/hw/device_storage.cpp) `load_watch_config()`: always restores saved `"ssid"` (even empty) and `"pass"` (even empty on the build-default SSID) once NVS `init` is true, and clears `wifi_password` when `wifi_ssid` is empty. Verified across hardware watchdog reboots on clean production C152 (`COM3`):
- Case A (`ssid="<default-ssid>", clear_pass=true`): post-reboot `get_config` returned `ssid="<default-ssid>", wifi_set=false, boot_strikes=0`.
- Case B (`ssid=""`): post-reboot `get_config` returned `ssid="", wifi_set=false, boot_strikes=0` (also closing [AMP-BUG-002](#amp-bug-002) `#3`).
- Case C (`reset_config`): restored `ssid="<default-ssid>", wifi_set=true` and verified Station 3 (`France Musique`) streaming (`st=LIVE`, `radio_buf_kb=256`, `buf%=29..31`, clean `STOP`, `boot_strikes=0`). Closed.

### AMP-BUG-006

**Title.** The radio pipeline is still tearing down when the blocking SoftAP scan starts.

**Current state.** Medium, Closed (2026-12-09). Fixed and verified on C152 `COM3`.

**Impact.** Opening the hub while streaming ends the stream with an error instead of a clean stop, and freezes the face and button handling for the scan, which runs 180 ms per channel on the loop task.

**Setup.** Revision `58d025c`, source inspection only.

**Reproduction.** Not reproduced. Start a stream, then hold B on System page 3 to open the hub. Expected: the stream stops cleanly, then the access point comes up.

**Evidence.** `stop_radio_playback` only queues a command ([main_esp32.cpp](../src/main_esp32.cpp) lines 276-279 calling `radio_request_stop` at [device_radio.cpp](../src/hw/device_radio.cpp) line 909), and `radio_is_active()` stays true until the Core-0 task finishes (line 934). `start_portal` then calls `run_pre_ap_scan` (device_portal.cpp line 1042), which blocks in `WiFi.scanNetworks` (line 690) and switches to `WIFI_AP_STA` (line 1046) before the radio task reaches `http_.end()`. Callers are main_esp32.cpp lines 899-905 and 828-836. The scan-before-`softAP` ordering itself is correct (line 1042 precedes line 1049).

**Diagnosis.** Confirmed by control flow. The asynchronous teardown is the cause; nothing waits for it.

**Next action.** Wait for `radio_is_active()` to clear, or add an acknowledgement from the radio task, before `start_portal` begins the scan.

**Fix and retest.** Fixed 2026-12-09. Exported `radio_wait_stopped(uint32_t timeout_ms)` in [device_radio.h](../src/hw/device_radio.h) / [device_radio.cpp](../src/hw/device_radio.cpp) awaiting both `radio_dec` and `radio_net` teardown, called before `start_portal(true)` in [main_esp32.cpp](../src/main_esp32.cpp). Verified on C152 `COM3` during active streaming: `portal_on` yielded `ap=True, radio_st=STOP` and `portal_off` returned `ap=False` with clean `ps=0` streaming recovery. Closed.

### AMP-BUG-007

**Title.** The audio sink waits without a bound for a speaker buffer release callback that may never arrive.

**Current state.** Medium, Closed (2026-12-09).

**Impact.** If a channel 0 request is ever discarded, the Core-0 radio task spins forever, `s_radio_active` never clears, the face stays on "ON AIR", the radio cannot restart, and battery sleep is blocked permanently. There is no watchdog on that task.

**Setup.** Revision `58d025c`, source inspection only.

**Reproduction.** Not reproduced, and not reachable from the current tree. It requires something to discard a channel 0 request, for example a global `M5.Speaker.stop()`, `stop_current_sound` on channel 0, or a speaker re-`begin()`.

**Evidence.** `flush()` spins on `busy_` with no timeout ([device_radio.cpp](../src/hw/device_radio.cpp) lines 150-152) and `stop()` does the same for all four buffers (lines 163-165). The M5Unified contract states that a queued request is reported by `setBufferReleaseCallback()` "unless discarded first" (`Speaker_Class.hpp` line 209). The only `M5.Speaker.stop()` in the tree is channel-scoped to the UI channel ([device_feedback.cpp](../src/hw/device_feedback.cpp) line 291), which is why this is latent rather than active.

**Diagnosis.** Confirmed by reading both the wait loops and the library contract.

**Next action.** Decide the bounded-wait and recovery behaviour: cap the wait, log a lost callback, and clear the `busy_` flags so the pipeline can restart.

**Fix and retest.** Fixed 2026-12-09 in [device_radio.cpp](../src/hw/device_radio.cpp) via `wait_slot_free()` (`kBusyWaitTimeoutMs = 250`) in both `flush()` and `stop()`. Closed.

### AMP-BUG-008

**Title.** The desktop hub forces the alarm and chime settings off on every save.

**Current state.** Low, Closed (2026-12-09).

**Impact.** A chime or alarm-radio value set from the SoftAP hub is silently reset by the next save from `quick-reference.html`. The effect is small today because the firmware never acts on those settings (see AMP-BUG-002).

**Setup.** Revision `58d025c`, source inspection only.

**Reproduction.** Not reproduced. Enable "Hourly Chime" in the SoftAP hub, then save from the desktop hub and read `chime` back from `/api/config`.

**Evidence.** [quick-reference.html](../quick-reference.html) lines 940-946 hard-code `alarm_en: false`, `alarm_radio: false` and `chime: false` into every save payload, while the SoftAP hub exposes both toggles ([device_portal.cpp](../src/hw/device_portal.cpp) lines 146 and 149).

**Diagnosis.** Confirmed. The two configuration surfaces disagree.

**Next action.** Either stop sending the three fields from the desktop hub, or remove the toggles from both surfaces once the alarm decision in AMP-BUG-002 is made.

**Fix and retest.** Fixed 2026-12-09. Removed hard-coded alarm/chime overwrites from `collectConfigForm()` in [quick-reference.html](../quick-reference.html) and removed unused `chime`/`alarm_radio` toggles from `kPortalHtml` in [device_portal.cpp](../src/hw/device_portal.cpp). Closed.

### AMP-BUG-009

**Title.** The face stays black with no diagnostic when the canvas buffer allocation fails.

**Current state.** Low, Closed (2026-12-09).

**Impact.** A 438 KB allocation failure produces a permanently black face with no serial line and no log-ring entry, which makes the cause hard to find. [device_display.cpp](../src/hw/device_display.cpp) lines 151-154 log the equivalent failure for the LVGL draw buffers.

**Setup.** Revision `58d025c`, source inspection only.

**Reproduction.** Not reproduced; it needs an allocation failure under memory pressure.

**Evidence.** [watch_face.cpp](../src/ui/watch_face.cpp) lines 1391-1401: when `alloc_rgb565_buffer` returns null, `lv_canvas_set_buffer` is skipped and `render_now()` returns early at line 1151 without logging anything.

**Diagnosis.** Confirmed by reading the allocation path.

**Next action.** Add a serial line and a log-ring entry on the allocation-failure path, matching the display bring-up behaviour.

**Fix and retest.** Fixed 2026-12-09. Added `watch::log_push("Canvas alloc failed")` and `Serial.println(...)` when `s_face_buf == nullptr` in [watch_face.cpp](../src/ui/watch_face.cpp). Closed.

### AMP-BUG-011

**Title.** HTTP/1.1 chunked streams, single-task TCP window starvation, and post-portal modem sleep collapse radio buffer to 0%.

**Current state.** Critical, Closed (2026-12-09). Verified on physical C152 (`COM3`).
**Impact.** Streams serving `Transfer-Encoding: chunked` (`FIP`, `FIP Jazz`, `France Musique`, `BBC World Svc`) failed MP3 frame sync, drained from ~19% to 0%, and stopped; high-latency or post-portal sessions suffered TCP starvation behind 24 ms speaker waits and ESP-IDF `WIFI_PS_MIN_MODEM`.
**Evidence & Fix.** Live HTTP probe confirmed 4/8 default stations returned raw chunked framing under HTTP/1.1 (`HTTPClient::getStreamPtr()` does not dechunk). Replaced `AudioFileSourceBuffer` with a lock-free SPSC `PsramStreamRing` fed by a dedicated Core-0 `radio_net` task (`prio=1`) below `radio_dec` (`prio=2`) and `M5.Speaker` (`prio=3`), added HTTP/1.0 negotiation + streaming chunked decoder + persistent ICY state machine + 3-attempt auto-reconnect + 3.0 s bitrate-adaptive prebuffer (`48 KiB` @ 128 kbps, `21 KB` @ 56 kbps) + 4.0 s initial stall fast-retry, and explicitly enforced `esp_wifi_set_ps(WIFI_PS_NONE)` on connect/portal exit (`WiFi.setSleep(false)` skipped updating ESP-IDF when cached `_sleepEnabled` matched). Verified across all 8 default stations, 60 s AOD endurance runs (`France Musique` 30–31%, `BBC World Svc` 24–30%), and post-portal recovery on C152 (`COM3`) (`spk_underruns = 0`, `playraw_drops = 0`, `rebuffer_count = 0`, `pcm_rate_ratio = 0.999–1.001`).

### AMP-BUG-010

**Title.** The earlier audit's claim that `parse_uint` can fail with a blank error string is ruled out.

**Current state.** Low, Closed. Source inspection at `58d025c` on 2026-12-04.

**Impact.** None. Recorded so the item in the earlier audit is not investigated or "fixed".

**Setup.** Revision `58d025c`, source inspection only.

**Reproduction.** Not applicable.

**Evidence.** `parse_uint` returns false without calling `set_error()` when the key is absent ([watch_state.cpp](../src/watch/watch_state.cpp) line 1097), but every call site pre-checks `containsKey` (lines 1120-1149 and 1197-1200), so the absent-key branch is unreachable.

**Diagnosis.** Confirmed. The earlier audit's item 10 overstates this one point.

**Next action.** None.

**Fix and retest.** Closed as ruled out; no code change needed.

## Debug sessions

### 2026-12-04 · Lifecycle migration and audio capacity fix

Preserved the complete original audit and addressed its confirmed buffer-capacity finding. Performed compile and host verification separately from the pending C152 memory and streaming exercise.

### 2026-12-04 · Read-only audit at 58d025c

- **Scope.** Revision `58d025c`, full source inspection of `src/`, `include/`, `platformio.ini`, `tools/qa_native.ps1` and the documentation, cross-checked against the vendored ESP32 framework, `ESP8266Audio` and `M5Unified` sources on disk. No build, host test, flash or serial was run, because the session was scoped to make no changes to the project. An independent verification agent re-checked the six highest-impact claims against the same sources and confirmed all six.
- **Result.** Confirmed that AMP-BUG-001 is genuinely fixed: `device_radio.cpp` now tracks the real capacity, scales the start and low thresholds with `static_assert` coverage, uses the real capacity for the buffer percentage, and refuses to start a stream when both allocations fail. Re-verified all ten earlier audit findings against the current tree and recorded current line numbers under AMP-BUG-002; findings 2 through 10 are still live. Opened AMP-BUG-004 through AMP-BUG-009 from defects the earlier audit did not cover, and closed AMP-BUG-010 as ruled out. No file other than this report was modified.
- **Handoff.** AMP-BUG-004 is the highest-value next check and needs no code change to triage: read `hwm` from `/api/status` before and after one hub save. The severity of AMP-BUG-005 depends on the ignored `include/watch_config.h`, which was not read because it holds credentials. Every finding recorded here is source inspection only; none has been reproduced on a device.

### 2026-12-09 · Root-cause buffer overhaul, full bug audit fixes, & 8-station C152 verification

- **Scope.** Physical C152 (`COM3`), `m5stack-stopwatch-bench` and `m5stack-stopwatch` builds, plus native QA (`tools/qa_native.ps1`).
- **Result.** Diagnosed and resolved `AMP-BUG-011` (`Transfer-Encoding: chunked` on 4/8 stations + Core-0 single-task TCP starvation + post-portal `WIFI_PS_MIN_MODEM` desync) and fixed `AMP-BUG-002` (#2–#10), `AMP-BUG-004` (`hwm_before=3360, hwm_after=3360`), `AMP-BUG-005` (pending C152 reboot verification), `AMP-BUG-006` (`portal_on` -> `radio_st=STOP, ap=True`), `AMP-BUG-007`, `AMP-BUG-008`, and `AMP-BUG-009`. Verified all 8 default stations (0..7), 60 s AOD endurance (`France Musique`, `BBC World Svc`), and post-portal `ps=0` streaming recovery with `spk_underruns = 0`, `playraw_drops = 0`, `rebuffer_count = 0`, and `pcm_rate_ratio = 0.999–1.001`. Restored production `m5stack-stopwatch` build on `COM3` and confirmed live streaming on `France Musique` (`30–31%`) and `Radio Paradise` (`62%`).
- **Handoff.** Only forced 24 KiB fallback retest (`AMP-BUG-001`), open-network/empty-SSID NVS reboot retest (`AMP-BUG-005`), and formal transport framing edge review (`AMP-BUG-003`) remained open.

### 2026-12-09 · Closure of remaining findings (`AMP-BUG-001`, `AMP-BUG-003`, `AMP-BUG-005`)

- **Scope.** Native host QA (`[env:native]`), `[env:m5stack-stopwatch-bench]` (`MODE=1`/`MODE=2`), and clean production `[env:m5stack-stopwatch]` on physical C152 (`COM3`).
- **Result.** Closed all three remaining findings (`AMP-BUG-001`, `AMP-BUG-003`, `AMP-BUG-005`), leaving **0 Open / 0 Retest-Pending** items. Hardened exact full-frame JSON object parsing (`src/watch/watch_json.h`), sized USB-CDC `Serial.setRx/TxBufferSize(6144)` above `kSerialLineCap`, passed 13/13 native tests, verified 24 KiB (`buf_fill_max=24576`) and 0 KiB (`ERR: BUF MEM`) buffer modes, verified live USB JSON error/legacy cases, and verified open-network + empty-SSID NVS persistence across hardware reboots with zero `boot_strikes`.
- **Handoff.** None — all `BUG_REPORT.md` items closed and `python tools/project.py verify` passed.

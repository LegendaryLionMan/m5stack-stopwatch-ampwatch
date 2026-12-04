# Bug Audit — AMP Watch (`m5stack-stopwatch-radiowatch`)

**Project:** AMP Watch — Pure Wi‑Fi Web Radio firmware for the M5Stack StopWatch (`ESP32-S3R8`, 468×468 AMOLED)
**Stack:** PlatformIO · Arduino framework · `espressif32 @ 6.12.0` · LVGL 9.2 · ArduinoJson 7 · `m5stack/M5Unified` · `earlephilhower/ESP8266Audio ^1.9.9`
**Audit date:** 2026-12-02
**Scope:** Full source review of `src/`, `include/`, `platformio.ini`, `tools/qa_native.ps1`, cross-checked against vendored library semantics in `.pio/libdeps/`.
**Changes made:** None. This is a report-only audit.

---

## 0. Context for the reader

This firmware is a single-purpose "Pure Radio" watch: it streams MP3/AAC internet radio to the onboard `ES8311` + `AW8737A` speaker over the `M5.Speaker` API, renders a Winamp 2.91-inspired LVGL face on a 468×468 AMOLED panel, and exposes a SoftAP captive-portal + USB-serial `@JSON` configuration surface.

Two cores are used:
- **Core 1** — `loop()`: LVGL, buttons, touch, power management, portal/serial polling.
- **Core 0** — the `radio_dec` FreeRTOS task: HTTP/ICY fetch, MP3/AAC decode, PCM playback, VU/Bass/Treble analysis.

`src/hw/device_radio.cpp` owns the Core-0 pipeline; `src/main_esp32.cpp` is the Core-1 orchestrator; `src/hw/device_portal.cpp` owns the SoftAP web UI and the USB-serial `@JSON` CLI; `src/hw/device_storage.cpp` owns NVS persistence; `src/watch/watch_state.cpp` is the shared pure-model layer (TZ math, JSON schema, ICY parsing, log ring); `src/ui/watch_face.cpp` renders the face.

### Invariants the code is supposed to uphold (from `AGENTS.md`)

1. No Bluetooth Classic / A2DP (`ESP32-S3R8` is BLE-only). Audio routes only via `M5.Speaker`.
2. PSRAM + display power sequencing: `board_build.arduino.memory_type = qio_opi`, `default_16MB.csv`, probe `M5IOE1` on `0x4F`/`0x6F` and drive `gpio4/5/8` HIGH **before** `M5.begin()`. 468×468 panel, LVGL buffers + canvases in OPI PSRAM.
3. Speaker channel isolation: release callback registered before any `tone()`/`playRaw()`; Web Radio PCM on virtual channel `0`, UI tones on channel `1`; **never** call global `M5.Speaker.stop()` while radio is active — only `M5.Speaker.stop(kUiToneChannel)`.
4. Core-0 radio + Wi‑Fi coordination: `radio_dec` task (`stack=10240`, `core=0`), speaker task on core 0 prio 3, 256 KiB `AudioFileSourceBuffer` in PSRAM, `WiFi.setSleep(false)` while streaming, 24×256 DMA buffers, keep Wi‑Fi up while `radio_wants_wifi()`, 5-minute SNTP burst + `WIFI_OFF` duty cycle otherwise, no 80 MHz downclock / light sleep while `radio_is_active()`.
5. USB-safe light sleep: never `esp_light_sleep_start()` while `vbus_mv >= 4000`; GPIO 1/2 wake only on battery with radio stopped.
6. SoftAP + serial safety: never `WiFi.scanNetworks()` while SoftAP is running; stop radio before starting SoftAP; `Serial.setRx/TxBufferSize(4096)` before `Serial.begin()`; static JSON buffers off the loop stack; `include/watch_config.h` gitignored; mask `wifi_password`.

### Please preserve

If you act on this report, do not regress the invariants above. In particular: keep radio PCM on channel 0 and UI tones on channel 1; keep the release callback registered before the first `playRaw()`; keep `M5.Speaker.stop()` global calls out of the radio path; keep the VBUS guard before light sleep; keep `scanNetworks()` out of the SoftAP-up window.

### How to verify

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\qa_native.ps1   # native unit tests + deterministic screenshot diff
pio run -e m5stack-stopwatch                                             # ESP32-S3 production build
pio run -e m5stack-stopwatch-bench                                        # bench build (-D STOPWATCH_BENCH=1)
```

Do not flash or open `COM*` ports without explicit user confirmation.

---

## 1. Findings at a glance

| # | Severity | File | Issue |
|---|----------|------|-------|
| 1 | **Critical** | `src/hw/device_radio.cpp` | 24 KiB fallback buffer is passed to `AudioFileSourceBuffer` as 256 KiB → heap overflow |
| 2 | **High** | `src/main_esp32.cpp` | Portal/USB Wi‑Fi change never applies; the "force sync" flag is destroyed before it can be consumed |
| 3 | **High** | `src/hw/device_storage.cpp` | Clearing the Wi‑Fi SSID silently reverts to the compiled-in default on reboot |
| 4 | **Medium** | `src/hw/device_radio.cpp` | A starved stream is still reported as `Playing` / "ON AIR" |
| 5 | **Medium** | `src/hw/device_radio.cpp` | ICY metadata block can be partially drained → metadata bytes later decoded as audio |
| 6 | **Medium** | `src/hw/device_radio.cpp` | The stop path queues *new* audio to the speaker after the stop request |
| 7 | **Medium** | `src/main_esp32.cpp` | Alarm + hourly chime are persisted and exposed via the API but never fire |
| 8 | **Low‑Med** | `src/hw/device_radio.cpp` | A stream error leaves the stale track title in the marquee |
| 9 | **Low** | `src/hw/device_power.cpp` | USB attached → PMIC I²C read on every loop iteration once idle |
| 10 | **Low** | various | Typos, dead code, stale state flags, missing error text |

---

## 2. Detailed findings

### 1. Critical — heap overflow when the 256 KiB PSRAM buffer allocation fails

**Locations:** `src/hw/device_radio.cpp:34`, `:846-851`, `:720-722`

`begin_radio()` allocates the stream buffer with a 24 KiB fallback but keeps the same pointer:

```cpp
// device_radio.cpp:846-851
s_stream_buf = static_cast<uint8_t*>(
    heap_caps_malloc(kStreamBufBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
if (s_stream_buf == nullptr) {
    s_stream_buf = static_cast<uint8_t*>(
        heap_caps_malloc(24U * 1024U, MALLOC_CAP_8BIT));   // <-- only 24 KiB
}
```

`radio_task_entry()` then always declares the buffer to the wrapper as 256 KiB:

```cpp
// device_radio.cpp:720-722
buff = (s_stream_buf != nullptr)
           ? new AudioFileSourceBuffer(source, s_stream_buf, kStreamBufBytes)  // 256 KiB claimed
           : new AudioFileSourceBuffer(source, 24U * 1024U);
```

`AudioFileSourceBuffer::fill()` (`.pio/libdeps/m5stack-stopwatch/ESP8266Audio/src/AudioFileSourceBuffer.cpp:159-175`) writes up to `buffSize` bytes into that pointer:

```cpp
int cnt = src->readNonBlock(&buffer[writePtr], bytesAvailEnd);
```

So in the fallback path the wrapper will write up to **~232 KiB past a 24 KiB allocation**, corrupting the heap. The `24U * 1024U` branch of the ternary is only reachable when `s_stream_buf == nullptr` (i.e. never in the fallback case), so it does not compensate.

The same hard-coded `kStreamBufBytes` is used as the `buffer_pct` denominator at `device_radio.cpp:583` and `device_radio.cpp:773`, so in fallback mode the UI reports a maximum of ~9 % buffer fill and is simply wrong.

**Impact:** Heap corruption / crash / hard reset during radio playback whenever the 256 KiB PSRAM allocation fails (memory pressure, fragmentation, or a board without OPI PSRAM). Also wrong `BUF %` readout.

**Direction of fix:** Track the *actual* allocated size alongside the pointer (e.g. a `s_stream_buf_bytes` member) and pass that to `AudioFileSourceBuffer`; use the same value for the `buffer_pct` denominator. The README documents the intent as "`256 KiB` PSRAM `AudioFileSourceBuffer`", so the 256 KiB path is the design target — the fallback must simply not lie about the size.

---

### 2. High — portal / USB Wi‑Fi changes are silently dropped (up to 5 minutes)

**Locations:** `src/main_esp32.cpp:373-387`, `:389-398`, `:400-422`, `:426-493`, `:884-886`

`WiFi.begin()` is called in exactly one place, `start_wifi_sync()` (`main_esp32.cpp:419`), and `start_wifi_sync()` is only reachable from the `s_wifi_sync == Off` branch of `update_network()`:

```cpp
// main_esp32.cpp:441-448
const bool radio_needs_wifi = watch::hw::radio_wants_wifi();
if (s_wifi_sync == WifiSyncState::Off) {
    if (radio_needs_wifi || s_force_wifi_sync_now ||
        (now - s_last_wifi_sync_ms >= kWifiSyncIntervalMs)) {
        start_wifi_sync(now);
    }
    return;
}
```

When the portal applies new credentials, the app only raises a flag:

```cpp
// main_esp32.cpp:881-886
if (ev.ssid_cleared || s_config.wifi_ssid[0] == '\0') {
    stop_radio_playback();
    stop_station_radio();
} else if (ev.network_changed) {
    s_force_wifi_sync_now = true;
}
```

Two distinct defects:

**(a) The flag is unreachable while streaming.** With the radio playing, `s_wifi_sync` is `Syncing`, so the `Off` branch above is never entered and the new SSID/password are never applied.

**(b) The flag is destroyed before it can ever be consumed.** When the radio later stops, `update_network()` reaches the NTP-complete branch and calls `stop_station_radio()`, which clears the flag:

```cpp
// main_esp32.cpp:373-387
void stop_station_radio() {
    if (sntp_enabled()) sntp_stop();
    WiFi.disconnect(true, true);
    if (!watch::hw::portal_softap_active()) {
        WiFi.mode(WIFI_OFF);
    }
    set_wifi_sync_state(WifiSyncState::Off);
    s_ntp_requested = false;
    s_sntp_packet_received = false;
    s_force_wifi_sync_now = false;      // <-- kills the pending request
    s_state.wifi_connected = false;
    s_state.wifi_rssi = 0;
}
```

The author's intent is visible in `reconcile_wifi_after_portal_close()`, which correctly guards on the flag:

```cpp
// main_esp32.cpp:394-397
if (!watch::hw::radio_wants_wifi() && s_wifi_sync == WifiSyncState::Off &&
    !s_force_wifi_sync_now && (now - s_last_wifi_sync_ms < kWifiSyncIntervalMs)) {
    stop_station_radio();
}
```

…but every other path that calls `stop_station_radio()` wipes it first.

**Impact:** A Wi‑Fi SSID/password change made from the SoftAP portal or the USB `@JSON` CLI is written to NVS but the radio keeps streaming on the *old* network until the next periodic 5-minute sync window elapses. `PortalAction::ResetConfig` (`main_esp32.cpp:869`) has the identical fate.

**Reproduction sketch:** portal → unlock → `radio_toggle` (start streaming) → change SSID → save → observe the radio stays on the old AP; the new SSID only takes effect up to 5 minutes later.

**Direction of fix:** `stop_station_radio()` should not clear `s_force_wifi_sync_now`, or the flag should be latched in a separate variable that only `start_wifi_sync()` clears. Additionally, a credential change should force a reconnect even while `s_wifi_sync != Off` (stop the radio / tear down the STA association, then re-`WiFi.begin()` with the new credentials).

---

### 3. High — clearing the Wi‑Fi SSID does not persist

**Location:** `src/hw/device_storage.cpp:160-183`

```cpp
// device_storage.cpp:163-174
char default_ssid[sizeof(out->wifi_ssid)] = {};
snprintf(default_ssid, sizeof(default_ssid), "%s", out->wifi_ssid);
if (prefs.isKey("ssid")) {
    char saved_ssid[sizeof(out->wifi_ssid)] = {};
    copy_trimmed(saved_ssid, sizeof(saved_ssid), prefs.getString("ssid"));
    if (saved_ssid[0] != '\0') {
        snprintf(out->wifi_ssid, sizeof(out->wifi_ssid), "%s", saved_ssid);
        if (strcmp(default_ssid, out->wifi_ssid) != 0) {
            out->wifi_password[0] = '\0';
        }
    }
}
```

If the stored SSID is the empty string, the guard `saved_ssid[0] != '\0'` skips the copy, so `out->wifi_ssid` retains the **compile-time default** installed by `populate_compile_defaults()` (`device_storage.cpp:42-52`, from `WATCH_WIFI_SSID`).

`save_watch_config()` *does* persist the empty SSID (`device_storage.cpp:257-264`), and `apply_config_update()` correctly raises `ev.ssid_cleared` for the live session (`device_portal.cpp:666-668`), so the running session and the persisted state disagree.

**Impact:** A user who deliberately clears the SSID (or an open-network setup that stores an empty SSID) gets the compiled-in `WATCH_WIFI_SSID` back on the next boot and the radio silently rejoins the old network.

**Related dead logic:** lines 175-183 wipe `wifi_password` when the saved SSID differs from the compile default and then immediately restore it from the `"pass"` key:

```cpp
if (out->wifi_ssid[0] == '\0') {
    out->wifi_password[0] = '\0';
} else if (strcmp(default_ssid, out->wifi_ssid) != 0 ||
           (prefs.isKey("pass") && prefs.getString("pass").length() > 0U)) {
    if (prefs.isKey("pass")) {
        copy_trimmed(out->wifi_password, sizeof(out->wifi_password), prefs.getString("pass"));
    }
}
```

The wipe is immediately undone, so it is confusing rather than harmful — but worth simplifying while fixing #3.

---

### 4. Medium — a starved stream is still reported as `Playing` / "ON AIR"

**Location:** `src/hw/device_radio.cpp:770-795`

```cpp
} else if (fill < kBufferLowBytes && buff->isOpen()) {
    set_snapshot_status(RadioStatus::Buffering);
    bool timed_out = false;
    if (!wait_for_buffer(buff, kBufferStartBytes, active_seq, &timed_out)) {
        continue;
    }
    starved = timed_out;
    set_snapshot_status(RadioStatus::Playing);   // <-- unconditional, even when starved
}
```

`wait_for_buffer()` returns `timed_out == true` when it could not reach `kBufferStartBytes` (48 KiB) within `kBufferWaitMs` (4 s). The status is nevertheless overwritten back to `Playing`.

On the next iteration the `starved` branch only re-promotes to `Playing` when the buffer refills:

```cpp
if (starved) {
    if (fill >= kBufferStartBytes) {
        starved = false;
        set_snapshot_status(RadioStatus::Playing);
    }
}
```

so the status stays `Playing` for the whole starvation window.

**Impact:** The status pill reads "ON AIR" (`watch_face.cpp:764-769`) and the marquee reads as live while the audio is actually underflowing. The UI cannot distinguish "playing" from "starved".

**Direction of fix:** Only call `set_snapshot_status(RadioStatus::Playing)` when `!timed_out`; keep `Buffering` while starved.

---

### 5. Medium — ICY metadata can be partially drained and then decoded as audio

**Location:** `src/hw/device_radio.cpp:472-509`

```cpp
if (icy_metaint_ > 0U && icy_remaining_ == 0U) {
    if (!block && avail < 1) break;
    const int len_byte = stream_->read();
    if (len_byte < 0) break;
    const size_t meta_bytes = static_cast<size_t>(len_byte) * 16U;   // up to 4080
    if (meta_bytes > 0U) {
        char meta_buf[512] = {};
        size_t got = 0U;
        const uint32_t meta_t0 = millis();
        while (got < meta_bytes && !aborted() && (millis() - meta_t0 < 600U)) {
            if (stream_->available() > 0) {
                const int ch = stream_->read();
                if (ch < 0) break;
                if (got + 1U < sizeof(meta_buf)) {
                    meta_buf[got] = static_cast<char>(ch);
                }
                ++got;
            } else if (!stream_->connected()) {
                open_ = false;
                break;
            } else {
                vTaskDelay(1);
            }
        }
        ...
    }
    icy_remaining_ = icy_metaint_;
    continue;
}
```

If the drain loop exits early — 600 ms timeout, `!stream_->connected()`, or `aborted()` — the remaining metadata bytes stay in the TCP stream. `icy_remaining_` is then reset to `icy_metaint_`, so the next `read()` returns those leftover metadata bytes **as if they were audio**, and the MP3/AAC decoder receives garbage interleaved into the frame stream.

The `meta_buf` size is not the problem — the loop *does* read up to `meta_bytes` (4080) bytes, it only *stores* the first 511. The problem is that an early exit leaves the block partially consumed.

**Impact:** Intermittent decoder errors, audible corruption/stutter, or a spurious "stream stopped" error when the link is slow (>600 ms to deliver 4 KB) or drops mid-block.

**Direction of fix:** Either drain exactly `meta_bytes` (blocking, with a hard cap and a discard-on-failure path) or explicitly discard the remainder of the block before resuming audio reads.

---

### 6. Medium — the stop path queues *new* audio to the speaker

**Locations:** `src/hw/device_radio.cpp:106-155`, `:609-626`; `.pio/libdeps/m5stack-stopwatch/ESP8266Audio/src/AudioGeneratorMP3.cpp:91`

`AudioGeneratorMP3::stop()` ends with `output->stop();`:

```cpp
// ESP8266Audio/src/AudioGeneratorMP3.cpp:69-93
bool AudioGeneratorMP3::stop() {
  ...
  running = false;
  output->stop();     // <-- calls into AudioOutputM5Speaker::stop()
  return file->close();
}
```

`output` is `AudioOutputM5Speaker`, whose `stop()` override *flushes* rather than discards:

```cpp
// device_radio.cpp:144-155
bool stop() override {
    flush();                       // <-- queues one more PCM buffer via playRaw()
    for (size_t i = 0; i < kBufCount; ++i) {
        while (busy_[i].load(std::memory_order_acquire)) {
            vTaskDelay(1);
        }
    }
    if (monitor_ != nullptr) {
        monitor_(monitor_arg_, nullptr, 0U);
    }
    return true;
}
```

`cleanup_pipeline()` calls `decoder->stop()` (which triggers the above) and then `s_audio_out.stop()` again:

```cpp
// device_radio.cpp:609-626
auto cleanup_pipeline = [&]() {
    if (decoder != nullptr) { decoder->stop(); delete decoder; decoder = nullptr; }
    if (buff != nullptr)    { buff->close(); delete buff; buff = nullptr; }
    if (source != nullptr)  { source->close(); delete source; source = nullptr; }
    s_audio_out.stop();
};
```

**Impact:** Up to one extra ~23 ms PCM buffer (`kBufSamples = 2048` int16 = 1024 stereo frames) is queued to the speaker *after* the stop request and is audibly played — a small "blip" of the old station when stopping or switching stations. `stop()` should discard the pending buffer instead of flushing it.

**Invariant note:** this does *not* violate the "never call global `M5.Speaker.stop()`" rule — the code correctly uses the per-channel API. The defect is the flush-vs-discard semantics, not the channel usage.

---

### 7. Medium — the alarm and hourly chime are configurable but never fire

**Locations:** `src/main_esp32.cpp:77-80`, `:231-238`, `:1014`, `:1295`; `src/hw/device_feedback.cpp:263-283`; `src/watch/watch_state.cpp:844-857`, `:1261-1274`

Grep across `src/` shows that these are **never called from the firmware**:

- `watch::hw::play_hourly_chime()` (`device_feedback.cpp:263-268`)
- `watch::hw::play_alarm_burst()` (`device_feedback.cpp:270-283`)
- `watch::should_chime_at_hour()` (`watch_state.cpp:1276-1280`)
- `watch::evaluate_awake_alarm()` (`watch_state.cpp:844-857`)
- `watch::alarm_matches()` (`watch_state.cpp:1271-1274`)
- `watch::alarm_minutes_until()` (`watch_state.cpp:1261-1269`)
- `dismiss_ringing()` (`main_esp32.cpp:231-238`)

`s_state.alarm_ringing` is only ever *read* (`main_esp32.cpp:232`, `:1014`, `:1295`; `device_portal.cpp:504`) and is never set to `true`. The variables `s_last_chime_hour`, `s_alarm_latch`, `s_pending_sleep_alarm` and `s_last_utc_epoch` (`main_esp32.cpp:77-80`) are declared and never used.

**Impact:** `hourly_chime`, `alarm_enabled`, `alarm_hour`, `alarm_minute`, `quiet_hours` and `retro_melody` are persisted to NVS (`device_storage.cpp:188-201`), exposed via `/api/config` and the serial `set_config` command, and reported in `/api/status` as `alarm_ring` / `alarm_en` — but have **no effect whatsoever**. The portal's serial API even exposes `alarm_toggle`, `alarm_hour`, `alarm_min`, `alarm_radio_toggle` actions (`device_portal.cpp:602-629`).

**Context / partial mitigation:** the README advertises "zero clock, zero alarm" for this Pure-Radio build, and `quick-reference.html` hard-codes `alarm_en: false, alarm_radio: false, chime: false` in its save payload. So removing the alarm *UI* was intentional. What is not intentional-looking is that the *schema, NVS keys, and API surface* still carry a fully-plumbed alarm subsystem that silently does nothing — and the DST-aware alarm machinery in `watch_state.cpp` (`next_alarm_occurrence`, `resolve_local_alarm_epoch`, `alarm_sleep_seconds`, `complete_timer_wake_alarm`) is fully implemented and unit-tested (`main_native.cpp:392-425`) yet unreachable from the firmware.

**Direction of fix (pick one):**
- (a) Wire it up: call `evaluate_awake_alarm()` each loop against `s_last_utc_epoch`, set `s_state.alarm_ringing`, call `play_alarm_burst()`, and call `play_hourly_chime()` when `should_chime_at_hour()` says so. Or
- (b) Remove the dead settings from the JSON schema / NVS keys / portal and the unreachable helpers, so the firmware stops advertising behaviour it does not implement.

---

### 8. Low-Medium — a stream error leaves the stale track title in the marquee

**Locations:** `src/hw/device_radio.cpp:270-285`, `:817-831`; `src/ui/watch_face.cpp:786-817`

`set_snapshot_status()` updates `error_msg` but never clears `stream_title`:

```cpp
// device_radio.cpp:270-285
void set_snapshot_status(RadioStatus status, const char* error_msg = nullptr) {
    portENTER_CRITICAL(&s_radio_mux);
    s_snap.status = status;
    if (error_msg != nullptr) {
        snprintf(s_snap.error_msg, sizeof(s_snap.error_msg), "%s", error_msg);
    } else if (status != RadioStatus::Error) {
        s_snap.error_msg[0] = '\0';
    }
    ...
}
```

The mid-stream failure path sets the error but leaves the last ICY title in place:

```cpp
// device_radio.cpp:817-830
const char* err = (source != nullptr) ? source->last_error() : "STREAM END";
log_push_fmt("radio: stream stopped (%s)", err);
char err_copy[kRadioErrorBytes] = {};
snprintf(err_copy, sizeof(err_copy), "%s", err);
cleanup_pipeline();
if (!has_pending_cmd(active_seq)) {
    ...
    set_snapshot_status(RadioStatus::Error, err_copy);
}
```

And the marquee only shows the error when the title is empty:

```cpp
// watch_face.cpp:790-803
if (st.radio_title[0] != '\0') {
    snprintf(raw, sizeof(raw), "%s   ***   ", st.radio_title);
} else if (st.radio_status == RadioStatus::Error && st.radio_error[0] != '\0') {
    snprintf(raw, sizeof(raw), "STREAM ERROR: %s   ***   ", st.radio_error);
}
```

**Impact:** After a stream failure the marquee keeps scrolling the previous station's track title and the error is never visible to the user. (A *new* station start does clear the title — `device_radio.cpp:644` — so this only affects mid-stream errors.)

**Direction of fix:** clear `s_snap.stream_title` when transitioning to `RadioStatus::Error`, or make the marquee prefer the error over a stale title.

---

### 9. Low — USB attached → PMIC I²C read on every loop iteration once idle

**Locations:** `src/hw/device_power.cpp:49-54`; `src/main_esp32.cpp:1011-1029`

`enter_battery_light_sleep()` correctly refuses to sleep while USB is present:

```cpp
// device_power.cpp:51-54
// Never suspend USB-Serial/JTAG while USB VBUS is attached.
if (M5.Power.getVBUSVoltage() >= 4000 || M5.Power.isCharging()) {
    return WakeCause::None;
}
```

But `maybe_sleep_on_battery()` returns on `WakeCause::None` **without** arming a retry backoff:

```cpp
// main_esp32.cpp:1011-1029
void maybe_sleep_on_battery(uint32_t now) {
    if (s_config.sleep_timeout_s == 0U) return;
    if (static_cast<int32_t>(now - s_sleep_retry_after_ms) < 0) return;
    ...
    const auto wake = watch::hw::enter_battery_light_sleep(restore_brightness, wake_s);
    if (wake == watch::hw::WakeCause::None) return;   // <-- no backoff set
    ...
}
```

**Impact:** Once `sleep_timeout_s` has elapsed, every subsequent `loop()` iteration re-runs `M5.Power.getVBUSVoltage()` and `M5.Power.isCharging()` — two M5PM1 I²C transactions each, at roughly 100 Hz, indefinitely, for as long as the watch sits idle on USB. That is needless bus traffic and avoidable power draw, and it is the normal state for a USB-connected watch.

**Direction of fix:** set `s_sleep_retry_after_ms = now + <backoff>` on the `WakeCause::None` path (e.g. 5 s), matching the existing `WakeCause::Rejected` handling at `main_esp32.cpp:1042-1044`.

---

### 10. Low — assorted defects

| Location | Issue |
|---|---|
| `src/main_esp32.cpp:336` | Log typo: `watch::log_push("RAdIo LCD test")` → should be `"RADIO LCD test"`. |
| `src/ui/watch_face.cpp:1273-1277` | `emit_touch()` filters out `TouchAction::None` (`act != TouchAction::None`), so the `case watch::ui::TouchAction::None:` branch in `on_watch_touch()` (`main_esp32.cpp:599-603`) is unreachable dead code. Note: AOD wake-on-touch still works — it goes through `handle_buttons()`'s `M5.Touch.getDetail().wasPressed()` edge (`main_esp32.cpp:704-711`), which calls `mark_user_activity()`. Only the "tap chirp" feedback and the explicit AOD branch are dead. |
| `src/watch/watch_state.cpp:1261-1269` | `alarm_minutes_until()` returns `1440` when the alarm time equals the current minute; it should return `0` (the alarm is due now). Currently unreachable from the firmware (see #7). |
| `src/watch/watch_state.cpp:1095-1117` | `parse_uint()` returns `false` **without** calling `set_error()`, so `parse_watch_config_json()` can fail with a stale or empty error string, which the portal surfaces as a blank `"error"` field. |
| `src/main_esp32.cpp:373-387` | `stop_station_radio()` leaves `s_wifi_nosleep_active == true`. Benign today (the Wi‑Fi radio is fully powered down by `WiFi.mode(WIFI_OFF)`), but the flag is then stale across the next Wi‑Fi cycle. `start_wifi_sync()` re-asserts it at `main_esp32.cpp:417-418`. |
| `src/hw/device_radio.cpp:328-329` | `tls_client_->setInsecure()` disables certificate validation for HTTPS streams, so station traffic is open to MITM. It is commented as deliberate ("Internet radio endpoints use arbitrary public CAs; skip fixed-CA pinning") — worth an explicit recorded decision. |
| `src/hw/device_storage.cpp:212-215`, `:288-291` | `char k_name[12]` / `char k_url[12]` are sized for `"st0_n"`. NVS keys are limited to 15 chars, so this still fits, but the margin is accidental rather than asserted. |

---

## 3. Verified-correct areas (do not "fix" these)

These were checked in detail and are sound. Re-auditing them wastes effort, and changing them risks regressions.

- **Speaker channel isolation** (`AGENTS.md` §3). `setup()` ordering is correct: `begin_feedback(fb)` (`main_esp32.cpp:1117`) → `begin_radio()` (`main_esp32.cpp:1118`) → `s_audio_out.setup()` registers the release callback (`device_radio.cpp:840-844`) before any `tone()`/`playRaw()`. `stop_ui_feedback()` only calls `M5.Speaker.stop(kUiToneChannel)` (`device_feedback.cpp:285-293`); `stop_all_feedback()` likewise. The global `M5.Speaker.stop()` is never called anywhere.
- **`playRaw` argument order** — `playRaw(data, len, hertz, /*stereo=*/true, /*repeat=*/1, virtual_ch)` matches `Speaker_Class.hpp:253` (`playRaw(const int16_t*, size_t, uint32_t sample_rate, bool stereo, uint32_t repeat, int channel, bool stop_current_sound)`). Stereo framing and virtual-channel selection are correct. The 4-buffer ring with per-buffer release flags satisfies the library's documented "three buffers needed without the callback" requirement.
- **PSRAM / display bring-up** (`AGENTS.md` §2) — `m5::In_I2C.begin(I2C_NUM_0, 47, 48)`, `M5IOE1` probe on `0x4F`/`0x6F` with 20 retries before `M5.begin()` (`device_display.cpp:86-122`), `qio_opi` + `default_16MB.csv` in `platformio.ini`, 468×468, `kBufferLines = 48`, PSRAM-first LVGL buffer allocation with an internal-RAM fallback.
- **USB-safe light sleep** (`AGENTS.md` §5) — VBUS guard present and correct; `gpio_wakeup_enable(GPIO_NUM_1/2, GPIO_INTR_LOW_LEVEL)` + `esp_sleep_enable_gpio_wakeup()` match the spec; `cleanup_wake_sources()` correctly unwinds any partially-armed source.
- **SoftAP scan ordering** (`AGENTS.md` §6) — `run_pre_ap_scan()` runs *before* `WiFi.softAP()`, so `WiFi.scanNetworks()` is never called with the AP live. Serial buffers are correctly sized: `kSerialLineCap = 4608` with the overflow guard allowing a max store index of 4606 and the NUL at 4607 (`device_portal.cpp:1136-1155`).
- **The radio command-sequence protocol** (`device_radio.cpp:571-573`, `:628-654`, `:868-887`) — race-free. `s_cmd_seq` is incremented *before* `s_cmd.pending` is set under the critical section; the running source's `aborted()` check compares against the same counter; every abort path re-checks `has_pending_cmd(active_seq)` before acting; the pending-command handoff cannot lose a cancellation.
- **Date/time maths** (`watch_state.cpp`) — `days_from_civil()` / `civil_from_days()` (including the deliberate unsigned `-3`/`-9` wraparound trick), `weekday_for_date()`, `leap_year()`, `valid_date()`, `valid_time()` and the POSIX TZ parser (`parse_posix_tz_internal`, `rule_utc_epoch`, `is_dst_at_utc`, `resolve_local_datetime_epoch`) all produce correct results, verified against `CET-1CEST` DST boundaries.
- **JSON config validation** (`watch_state.cpp:963-1210`) — UTF-8 SSID validation (multi-byte sequences are rejected rather than split at the 32-byte boundary), password charset limits, station-URL validation, station-count clamping, and the `allow_credentials` split (non-credential parses keep the stored SSID/password) all behave as the native test suite asserts.
- **ICY title parsing / sanitisation** — `parse_icy_stream_title()` and `sanitize_ascii_text()` handle quoting, `&amp;` decoding, whitespace collapsing and truncation correctly.
- **Log ring** — bounded 24-entry ring with correct oldest-first and newest-offset indexing under a FreeRTOS critical section (`watch_state.cpp:872-961`).

---

## 4. Suggested priority

1. **#1** — buffer-size mismatch. Memory-corruption class; must be fixed.
2. **#2** — `s_force_wifi_sync_now` lifetime + forced reconnect on credential change. Directly user-visible ("I changed the Wi‑Fi and nothing happened").
3. **#3** — SSID persistence. Directly user-visible.
4. **#4**, **#6** — status accuracy and the stop-path flush. Small, self-contained.
5. **#5** — ICY metadata drain. Needs a careful fix (blocking drain vs. discard) to avoid regressing the non-blocking read path.
6. **#7** — decide: wire the alarm/chime up, or strip it from the schema, NVS and API. Leaving it as-is means the firmware advertises settings it ignores.
7. **#8**, **#9**, **#10** — polish.

## 5. Regression checklist for any fix

- [ ] `AGENTS.md` §3 — radio PCM stays on channel 0, UI tones on channel 1; no global `M5.Speaker.stop()`.
- [ ] `AGENTS.md` §4 — `radio_dec` stays on core 0; PSRAM buffer + MP3 preallocation stay in PSRAM; `WiFi.setSleep(false)` still asserted while streaming.
- [ ] `AGENTS.md` §5 — VBUS guard still precedes `esp_light_sleep_start()`.
- [ ] `AGENTS.md` §6 — `scanNetworks()` still never runs with the SoftAP live.
- [ ] `tools\qa_native.ps1` passes (12 native feature tests + 6 deterministic screenshot hashes).
- [ ] `pio run -e m5stack-stopwatch` and `pio run -e m5stack-stopwatch-bench` both build clean.
- [ ] On-device: station switch plays no residual blip; buffer % reads 0–100 % at both 256 KiB and fallback buffer sizes; portal SSID change takes effect promptly; stopping and restarting the radio leaves the AOD/EL/wifi behaviour unchanged.

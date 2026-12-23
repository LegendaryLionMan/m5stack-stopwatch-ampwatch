# BP-04: Setup Hardening & Firmware Version Telemetry

- **Blueprint-ID:** `BP-04`
- **Blueprint-Version:** `1.0`
- **Applies-To:** StopWatch apps exposing USB Serial `@JSON` and SoftAP HTTP setup portals

This blueprint hardens the watch setup boundary against truncated/trailing JSON frames, embedded-NUL command spoofing, stale SoftAP HTTP `401`/`403` sessions, and missing firmware version telemetry in the owner hub.

---

## 1. Strict Single-JSON-Object Parsing

Parse every setup payload (`parse_watch_config_json`, HTTP `/api/action`, and USB `@JSON`) using a bounded reader that enforces **one** JSON object with only standard whitespace (` `, `\t`, `\r`, `\n`) after the closing `}` (e.g., `deserialize_json_object_exact()` or `watch::parse_setup_json()`). Reject arrays, primitives, and trailing garbage bytes.

---

## 2. `JsonString` Command Comparisons & Line Framing (`device_portal.cpp`)

- Extract `cmd` and action `name` with `ArduinoJson`'s `JsonString` (`doc["cmd"].as<JsonString>()`, `doc["name"].as<JsonString>()`) and compare with `==` instead of `strcmp()` on `const char*`. This prevents embedded-NUL truncation from matching a shorter command/action name.
- On `unknown_cmd` replies, echo `cmd.isNull() ? JsonString("") : cmd`.
- In `poll_portal_and_serial()`, do **not** drop `\r` characters mid-line. Instead, when `\n` arrives, strip at most a single trailing `\r` (`if (s_serial_len > 0 && s_serial_buf[s_serial_len - 1] == '\r') --s_serial_len;`).

---

## 3. Epoch-Guarded Hotspot `401`/`403` Recovery (`quick-reference.html`)

- Track an incrementing `let httpEpoch = 0;` counter for the active SoftAP HTTP session.
- Add `clearHotspotSession(message, clearKey = true)`:
  - Increment `httpEpoch`, clear `httpBase` and `httpToken`, and clear `#http-token` when `clearKey === true`.
  - Update `#setup-msg`. If USB Serial is not connected, reset the connection badge, call `stopAutoRefresh()`, reset telemetry cards, hide `#btn-erase-core`, clear scan chips, and update `#live-logs`.
- Pass explicit `token = httpToken` into `httpFetchJson(url, opts, token = httpToken)`:
  - Capture `const epoch = httpEpoch;` before `fetch()`.
  - After parsing the response, abort if `epoch !== httpEpoch` so a slow rejected request from an older session never clobbers a newer connection.
  - On `403` with `data.error === 'ap_only'`, throw a clear SoftAP-only message **without** clearing the owner's Setup Key.
  - On any other `401`/`403`, call `clearHotspotSession(...)` before throwing.
- Guard `connectHttp()`, `readWatchConfig()`, and `refreshTelemetry()` with the captured `epoch`.
- Optionally add Playwright coverage in `03. Testing/companion/hotspot.test.cjs` verifying key rejection, `ap_only` key preservation, reconnect, and stale-response isolation.

---

## 4. Compile-Time `WATCH_FW_VERSION` Injection & Telemetry Card

- Enable the managed PlatformIO pre-script in `platformio.ini` under your ESP32 environment:
  ```ini
  extra_scripts = pre:tools/fw_version_flags.py
  ```
- In `device_portal.cpp`, add a fallback and include `"fw_version"` in status JSON (both HTTP `/api/status` and USB `get_status`):
  ```cpp
  #ifndef WATCH_FW_VERSION
  #define WATCH_FW_VERSION "dev"
  #endif
  (*doc)["fw_version"] = WATCH_FW_VERSION;
  ```
- Display `st.fw_version` in Tab 3 Live Telemetry (e.g., `<div id="t-fw" class="v">--</div>` showing `'v' + st.fw_version`).

---

## 5. Verification Checklist

- [ ] Native unit tests verify strict single-object JSON parsing, trailing-garbage rejection, and `JsonString` comparison.
- [ ] `pio run` compiles with `extra_scripts = pre:tools/fw_version_flags.py`.
- [ ] Optional Playwright `hotspot.test.cjs` passes (`401`/`403`/`ap_only`/stale-epoch recovery).
- [ ] Record adoption: `python tools/project.py blueprints --mark BP-04`.

---

## 6. Machine-Verifiable Requirements

```json bp-verify
{
  "checks": [
    {
      "label": "device_portal.cpp hardens commands, framing, and fw_version",
      "paths": [
        "src/hw/device_portal.cpp",
        "02. Implementation/firmware/src/hw/device_portal.cpp"
      ],
      "patterns": [
        "JsonString",
        "WATCH_FW_VERSION",
        "\"fw_version\"",
        "deserialize_json_object_exact|parse_setup_json"
      ]
    },
    {
      "label": "platformio.ini enables fw_version_flags.py",
      "paths": ["platformio.ini"],
      "patterns": ["pre:tools/fw_version_flags\\.py"]
    },
    {
      "label": "quick-reference.html implements epoch-guarded 401/403 recovery and fw_version telemetry",
      "paths": ["quick-reference.html"],
      "patterns": [
        "httpEpoch",
        "clearHotspotSession",
        "ap_only",
        "fw_version"
      ]
    }
  ]
}
```

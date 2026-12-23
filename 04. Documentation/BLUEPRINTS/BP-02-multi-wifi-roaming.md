# BP-02: Multi-Wi-Fi Storage (up to 5 SSIDs) & Strongest-RSSI Roaming

- **Blueprint-ID:** `BP-02`
- **Blueprint-Version:** `1.1`
- **Applies-To:** Wi-Fi-enabled M5Stack StopWatch C152 firmware

This blueprint lets owners store up to **5 Wi-Fi networks** (e.g., home, office, phone hotspot) with automatic legacy single-SSID migration, rename-safe password isolation, non-blocking strongest-RSSI scanning, and failover roaming.

---

## 1. Data Model (`watch_state.h`)

```cpp
static constexpr size_t kMaxWifiNetworks = 5;

struct WifiCredential {
    char ssid[33] = "";
    char password[65] = "";
};

struct ScannedNetwork {
    char ssid[33] = "";
    int32_t rssi = -127;
};
```

Add to `WatchConfig`:
- `WifiCredential wifi_networks[kMaxWifiNetworks] = {};`
- `uint8_t wifi_network_count = 0;`
- Keep legacy `wifi_ssid[33]` / `wifi_password[65]` mirrored to `wifi_networks[0]` via `normalize_wifi_networks()`.

Add to `State`:
- `char wifi_ssid[33] = "";` (currently associated SSID for telemetry/UI).

---

## 2. Portable Helpers & Stack-Safety Rule (`watch_state.cpp`)

Implement four pure-C++ helpers (testable in native unit tests):
- `normalize_wifi_networks(WatchConfig * cfg)` — promotes legacy `wifi_ssid`/`wifi_password` when `wifi_network_count == 0`, removes empty/duplicate SSIDs, compacts slots `0..N-1`, zeroes unused slots, and mirrors slot 0 back to `wifi_ssid`/`wifi_password`.
- `has_saved_wifi(const WatchConfig & cfg)` — returns `true` when at least one non-empty SSID is configured.
- `wifi_networks_equal(const WatchConfig & a, const WatchConfig & b)` — compares normalized lists (SSID + password).
- `rank_matching_wifi_networks(const WatchConfig & cfg, const ScannedNetwork * scanned, size_t scanned_count, uint8_t * out_indices, int8_t * out_rssi, size_t max_out)` — matches saved SSIDs against scan results (keeping the strongest RSSI per SSID across multiple BSSIDs) and sorts descending by RSSI.

> **Core-1 Stack-Safety Rule:** In apps where `WatchConfig` holds preset/station arrays (`> 2 KiB`), **never** copy a full `WatchConfig` onto the 8 KiB Arduino `loop()` stack inside helper functions or `save_watch_config()`. Copy only `WifiCredential[kMaxWifiNetworks]` (`~490 B`) on the stack, or allocate temporary `WatchConfig` via `std::unique_ptr<WatchConfig>(new (std::nothrow) WatchConfig(cfg))`.

---

## 3. JSON Wire Contract (`parse_watch_config_json` / `format_watch_config_json`)

- **GET (`mask_password = true`)**: Emit legacy `ssid` + `wifi_set` alongside:
  ```json
  "wifi_networks": [
    { "ssid": "HomeWiFi", "has_pass": true },
    { "ssid": "CafeGuest", "has_pass": false }
  ]
  ```
- **SET (`allow_credentials = true`)**:
  - Accept `"wifi_networks"` array (max `5` entries, each `{ "ssid": "...", "pass"?: "...", "clear_pass"?: bool }`). Reject non-arrays, `> 5` entries, empty/invalid SSIDs, or invalid passwords.
  - Preserve an existing saved password **only** when the exact same SSID existed previously AND `clear_pass` is `false` AND `pass` is omitted/empty. **Never** carry a password across an SSID rename.
  - Retain backward compatibility for payloads containing only legacy `"ssid"` / `"pass"` / `"clear_pass"`.
- **Status (`get_status`)**: Include `"wifi_ssid"` (active SSID when connected, else `""`) and `"wifi_count"`.
- **USB-only SoftAP fields**: Include `"ap_pass"` and `"setup_key"` **exclusively** in USB Serial `get_status` while the AP is running. Never return them from HTTP `/api/status`.

---

## 4. NVS Storage Layout (`device_storage.cpp`)

- Compile-time defaults: populate `wifi_networks` from `WATCH_WIFI_SSID` / `WATCH_WIFI_PASSWORD` plus optional `#ifdef WATCH_WIFI_SSID_2..5` / `WATCH_WIFI_PASSWORD_2..5` (document commented placeholders in `include/watch_config.h.example`; keep `include/watch_config.h` gitignored).
- NVS keys: `wifi_n` (`uint8_t`), `w_s0`..`w_s4`, `w_p0`..`w_p4`. Remove stale keys for slots `>= wifi_network_count` on save.
- Legacy migration: if `wifi_n` is absent, read legacy `ssid`/`pass`, clear default password if the stored SSID differs from the compile default, and normalize into `wifi_networks[0]`.

---

## 5. ESP32-S3 Async Roaming & SoftAP Mutual Exclusion (`main_esp32.cpp`)

1. Add `WifiSyncState::Scanning` to your Wi-Fi state machine.
2. When `wifi_network_count > 1` and `!portal_softap_active()`, call:
   ```cpp
   WiFi.mode(WIFI_STA);
   WiFi.disconnect(false, false);
   WiFi.scanNetworks(/*async=*/true, /*show_hidden=*/false, /*passive=*/false, /*max_ms_per_chan=*/120);
   ```
3. **Mutual exclusion**: Always cancel any active async scan (`WiFi.scanDelete()`) **before** starting SoftAP (`start_portal(true)`). Never call `WiFi.scanNetworks()` while SoftAP is running.
4. Poll `WiFi.scanComplete()` each loop. Deduplicate APs (keeping max RSSI per SSID), call `WiFi.scanDelete()`, rank candidates via `rank_matching_wifi_networks()`, and connect starting at index `0`.
5. On per-candidate timeout (e.g., `9 s` when `candidate_count > 1`, `14 s` for single SSID), advance to the next ranked candidate before sleeping (`WIFI_OFF`).
6. Streaming audio apps MUST re-assert `esp_wifi_set_ps(WIFI_PS_NONE)` after `WiFi.begin()` and upon exiting SoftAP when STA remains active.
7. Size HWCDC serial buffers (`Serial.setRxBufferSize` / `Serial.setTxBufferSize`) to `>= 2048 B` (`6144 B` for apps with large station/preset JSON) before `Serial.begin(115200)`.

---

## 6. Verification Checklist

- [ ] Native unit tests cover normalization, dedup, RSSI ranking (with duplicate BSSIDs), rename-safe password clearing, open networks (`clear_pass: true`), legacy `ssid`/`pass`, and `> 5` rejection.
- [ ] `pio run` builds cleanly with zero stack warnings.
- [ ] Physical C152 check: `get_config` returns masked `wifi_networks[]` (`has_pass` only, no plaintext password), `get_status` returns `wifi_count` / `wifi_ssid`, and Core-1 loop `hwm` stays healthy (`>= 1500` words).
- [ ] Record adoption: `python tools/project.py blueprints --mark BP-02`.

---

## 7. Machine-Verifiable Requirements

```json bp-verify
{
  "checks": [
    {
      "label": "watch_state.h defines multi-Wi-Fi credential storage",
      "paths": [
        "src/watch/watch_state.h",
        "02. Implementation/firmware/src/watch/watch_state.h"
      ],
      "patterns": ["kMaxWifiNetworks", "WifiCredential"]
    },
    {
      "label": "watch_state.cpp implements masked multi-Wi-Fi JSON and RSSI ranking",
      "paths": [
        "src/watch/watch_state.cpp",
        "02. Implementation/firmware/src/watch/watch_state.cpp"
      ],
      "patterns": ["wifi_networks", "has_pass", "rank_matching_wifi_networks"]
    },
    {
      "label": "main_esp32.cpp uses async scan and scanDelete cleanup",
      "paths": [
        "src/main_esp32.cpp",
        "02. Implementation/firmware/src/main_esp32.cpp"
      ],
      "patterns": ["WiFi\\.scanNetworks\\(\\s*(?:/\\*[^*]*\\*/\\s*)?true", "WiFi\\.scanDelete"]
    },
    {
      "label": "watch_config.h.example documents optional secondary Wi-Fi macros",
      "paths": [
        "include/watch_config.h.example",
        "02. Implementation/firmware/include/watch_config.h.example"
      ],
      "patterns": ["WATCH_WIFI_SSID_2"]
    }
  ]
}
```

# Security Policy

## Reporting a Vulnerability

If you discover a security or privacy issue in **AMP Watch (`m5stack-stopwatch-ampwatch`)**, please contact the maintainer directly rather than filing a public GitHub issue with secrets or exploit payloads.

## Threat Model

This repository builds **AMP Watch** ESP32-S3R8 firmware (`m5stack-stopwatch`), native LVGL/SDL previews, and an offline HTML owner quick-reference & Web Serial / SoftAP setup portal (`quick-reference.html` + `192.168.4.1`).

| In scope | Out of scope |
| :--- | :--- |
| Wi-Fi SSID/password, API key, token, or private-key leakage in tracked files (`include/watch_config.h`, `*.local.h`, `*.local.json`, `.env*`, `*.key`, `*.pem`) | Physical extraction from an unlocked device in possession of an attacker |
| Hardcoded personal filesystem or local checkout paths (`C:\Users\<user>`, `/Users/<user>`, `/home/<user>`, `C:\dev\...`) | Third-party browser extensions or upstream radio stream operators |
| Ephemeral SoftAP WPA2 passphrase & session setup-key handling (generated with `esp_random()`, kept in RAM only, validated with constant-time compare) | Public Internet hosting (hotspot runs locally on `192.168.4.1`) |
| Zero external CDN, tracker, or analytics requests from `quick-reference.html` and device portal HTML | Compromised host OS or malicious USB hardware |

## Secret-Handling & Provisioning Rules

1. **Keep local credentials out of Git.** Place build Wi-Fi defaults in gitignored `include/watch_config.h` (copied from `include/watch_config.h.example`) and keep NVS passwords masked via `wifi_set: true/false`.
2. **Protect setup portal boundaries.** SoftAP REST API requests require an AP interface match (`require_softap_client`) and per-session `X-Setup-Token` (`require_session_auth`), enforce body size limits (`413 payload_too_large`), and validate strict JSON object framing.
3. **Verify before every commit.** Run the automated secret & path hygiene scanner:

```powershell
python tools/security_audit.py
```

# User Manual — AMP Watch (`m5stack-stopwatch-ampwatch`)

**AMP Watch** turns the **M5Stack StopWatch (`C152 · ESP32-S3R8 · 468×468 AMOLED`)** into a standalone Pure-Radio **Winamp `base-2.91.wsz`** player with `46+46` Left-Bass/Right-Treble green bezel visualizers, a `1/3 s` stepped bitmap track marquee, 4 DSP EQ presets, and zero clock/alarm clutter.

---

## 1. On-Watch Controls

| Input | AMP WATCH (Main) | AMP PLAYLIST (Station List) | AMP SYSTEM (3 Pages) |
| :--- | :--- | :--- | :--- |
| **Left Button Tap (`BtnA`)** | Open **AMP PLAYLIST** (or `VOL -5%` in 6 s `KEYS` mode) | Return to **AMP WATCH** | Return to **AMP WATCH** |
| **Left Button Hold (~0.4s)** | Open **AMP SYSTEM** | Open **AMP SYSTEM** | Return to **AMP WATCH** |
| **Right Button Tap (`BtnB`)** | Skip to **Next Station** (or `VOL +5%` in 6 s `KEYS` mode) | Scroll cursor down station list | Next page (`1/3 → 2/3 → 3/3`) |
| **Right Button Hold (~0.4s)** | Toggle **Play / Stop** stream | Tune selected station & return | Mute chirps (Pg1) / Clear logs (Pg2) / Toggle Hotspot (Pg3) |
| **Touchscreen** | `V-`/`V+` + thick volume slider, `\|<` `▶` `■` `>\|` `EQ` `LIST`, and `VOL \| KEYS` pill | Tap station row to tune & play, or transport bar | Tap `>\|` for next page, `LIST` to return |
| **Wrist (`BMI270`)** | Tilt to wake dimmed AOD (optional shake skip) | Tilt to wake dimmed AOD | Tilt to wake dimmed AOD |

> **Speaker-First Hardware Design:** ESP32-S3R8 has BLE only (no Bluetooth Classic A2DP), so AMP Watch routes 100% of audio directly to its built-in 1 W `ES8311` + `AW8737A` speaker.

---

## 2. Managing Stations & Wi-Fi (`quick-reference.html` or SoftAP)

1. Open **[`quick-reference.html`](../quick-reference.html)** locally in Chrome or Edge (zero external scripts or cloud servers).
2. Connect via **USB Link (`115200 baud`)** or hold `BtnA` → tap `BtnB` to `3/3` → hold `BtnB` to launch WPA2 hotspot `RADIO-SW-XXXX` (`http://192.168.4.1`) unlocked with the on-screen **Setup Key**.
3. Edit up to **12 HTTP/HTTPS MP3 or AAC stations**, Wi-Fi SSID/password (supports UTF-8 SSIDs and open networks), volume, EQ preset (`BASS+ / FLAT / VOCAL / LOUD`), autoplay, and IMU toggles, then save to NVS flash.

---

## 3. Flashing Prebuilt Releases or Building From Source

- **Flash a Release Binary (`ampwatch-vX.Y.Z-factory.bin`)** via `esptool`:
  ```powershell
  esptool.py --chip esp32s3 --port COM3 --baud 921600 write_flash 0x0 ampwatch-v1.1.0-factory.bin
  ```
- **Build From Source (`PlatformIO`)**:
  ```powershell
  if (-not (Test-Path include\watch_config.h)) {
      Copy-Item include\watch_config.h.example include\watch_config.h
  }
  python tools/project.py doctor
  python tools/project.py verify
  pio run -e m5stack-stopwatch -t upload --upload-port COM3
  ```

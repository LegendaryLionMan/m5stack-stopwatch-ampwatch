---
name: stopwatch-sensors-haptics
description: Integrate M5Stack StopWatch non-blocking ES8311 speaker chimes, M5IOE1 vibration haptics, and BMI270 IMU tilt-wake, shake-split, and step counting.
---

# StopWatch Sensors, Audio & Haptics

Use this skill when adding speaker audio, vibration feedback, or motion gestures to an M5Stack StopWatch firmware project. Keep `loop()` and LVGL responsive at `>= 20 FPS` by avoiding blocking `delay()` during tones or vibration pulses.

## 1. Non-Blocking Vibration Motor (`M5IOE1` IO9 / PWM1)

- Hardware: `M5.Power.setVibration(uint8_t level)` (`0` = off, `80..255` = active PWM drive).
- Never use `delay(50)` for a click pulse; store a deadline (`s_vib_end_ms = millis() + duration_ms`) and turn it off (`M5.Power.setVibration(0)`) inside `poll_feedback(now_ms)`.
- Always call `stop_all_feedback()` before entering light sleep or muting haptics.

## 2. Non-Blocking `ES8311` + `AW8737A` Speaker Audio

- `M5Unified` configures StopWatch speaker on I2S0 (`MCK=18, BCK=17, WS=15, DO=21`, configured to `48000 Hz` on Core 0 `prio=3` for MP3/AAC streams, codec/PA controlled via `M5IOE1 G3/G10`).
- During `begin_feedback()` + `begin_radio()`:
  - Check `M5.Speaker.isEnabled()`, configure `spk_cfg`, call `M5.Speaker.begin()`, set master volume (`220`), reserve virtual Channel `0` (`kRadioSpeakerChannel`) for `AudioOutputM5Speaker`, and register `setBufferReleaseCallback` BEFORE any `tone()` or `playRaw()` request.
  - Keep UI chirps, hourly chimes, and alarm tones exclusively on Channel `1` (`kUiToneChannel`) and call `M5.Speaker.stop(kUiToneChannel)` (never global `M5.Speaker.stop()`) so Channel `0` radio buffer callbacks never drop.
- Classic Casio piezo frequencies (`3650–4400 Hz`):
  - **Key chirp**: `3650 Hz`, `22 ms` + subtle `22 ms` haptic tick.
  - **Station switch chirp**: `3950 Hz (32 ms) -> 4400 Hz (42 ms)` + `40 ms` haptic.
  - **Hourly chime (`minute == 0 && second <= 1`)**: two-tone `3750 Hz (55 ms) -> gap 75 ms -> 3750 Hz (70 ms)`. Guard with `s_last_chime_hour` so it fires once per hour.
  - **Alarm burst**: non-blocking 4-note rising cadence queued into a tiny ring/FIFO array (`ToneStep`), drained by `poll_feedback(now_ms)`.
- Provide clean `speaker_enabled` / `hourly_chime` / `haptic_enabled` / `volume` settings persisted in NVS.

## 3. `BMI270` IMU (`M5.Imu`) Motion Pipeline

- Poll `M5.Imu.update()` at ~20–25 Hz (`45 ms` interval) when `M5.Imu.isEnabled()`.
- Read `const auto data = M5.Imu.getImuData();` (`data.accel.x/y/z` in g).
- Maintain a simple low-pass gravity estimate (`s_lp_mag = 0.84f * s_lp_mag + 0.16f * mag`) and dynamic linear acceleration `hp = mag - s_lp_mag`:
  - **Step counter**: Hysteresis trigger (`hp > 0.30f` armed -> `hp < 0.08f` step), cadence gate `[260 ms .. 1400 ms]`, requiring 2 consecutive rhythmic steps before counting so picking up the watch from a desk yields `0` false steps.
  - **Wrist Shake Gesture** (e.g. hands-free Next Station skip): Detect 2 sharp peaks (`fabsf(hp) > 1.30f`) spaced `90–480 ms` apart with a `1800 ms` cooldown so normal walking never misfires.
  - **Wrist Tilt-to-Wake**: Track orientation transitioning from lowered/tilted-away (`az < 0.45f` held `>= 350 ms`) to face-up viewing (`az > 0.72f` and `hypot(ax, ay) < 0.70f`) with a `2200 ms` cooldown.

## 4. Low-Latency Physical Buttons & Touchscreen Zones

- Tune `M5.BtnA` / `M5.BtnB` in `setup()`: `setDebounceThresh(8)` and `setHoldThresh(380)`.
- **Avoid `wasSingleClicked()` / `wasDoubleClicked()` for primary UI actions**: `M5Unified` click detection waits `_msecHold` (`380–500 ms`) after release before reporting a single click, making buttons feel sluggish.
- Call `mark_user_activity(now)` -> `set_cpu_mhz(240)` **first** inside `handle_buttons()` before rendering the new screen/mode.
- Use `wasPressed()` (`0 ms` lag) for Mode cycles, Radio Play/Stop, Presets Tune, and alarm silence (wait for release when sharing with `wasHold()`).
- When a short tap shares a button with `wasHold()`, use `M5.BtnB.wasReleased() && !M5.BtnB.wasReleasedAfterHold()` instead of `wasSingleClicked()`, and track a press-consumed flag (`s_btnb_consumed_on_press`) when `wasPressed()` wakes AOD or silences an alert so neither `wasHold()` nor tap release fires until a fresh press.
- Map secondary shortcuts directly onto intuitive **touchscreen zones** (for AMP Watch: transport buttons `|< ▶ ■ >| LIST`, `EQ`, `PL`, `0–100%` volume slider, and playlist row hitboxes) rather than multi-click button timeouts.

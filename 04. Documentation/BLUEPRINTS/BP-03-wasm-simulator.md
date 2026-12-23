# BP-03: Emscripten WASM Browser Simulator

- **Blueprint-ID:** `BP-03`
- **Blueprint-Version:** `1.1`
- **Applies-To:** LVGL 9.6 StopWatch apps publishing to GitHub Pages

The boilerplate's `.github/workflows/pages.yml` and `tools/build_pages_hub.py` already include an **opt-in** hook that builds and stages a single-file offline `simulator.html` whenever `tools/build_wasm_sim.py` is present in a derived repository.

---

## 1. Required Files in the Sibling App

| Path | Purpose |
| :--- | :--- |
| `src/main_wasm.cpp` | Emscripten entry point driving the portable LVGL 9.6 watch face (`468×468` RGBA canvas + simulated buttons/touch/ticks) |
| `tools/wasm_simulator_template.html` | Single-file offline shell hosting the canvas, touch/button controls, and FPS/mode indicators |
| `tools/build_wasm_sim.py` | Invokes `emcc` to compile portable watch logic + LVGL 9.6 into a self-contained `simulator.html` (inlining `.wasm` + JS) |
| `03. Testing/host/test_wasm_sim.py` | Host sanity checks verifying template markers, offline CSP, and CLI flags without requiring `emcc` locally |

---

## 2. How Pages Integration Works

1. `.github/workflows/pages.yml` checks for `tools/build_wasm_sim.py`.
2. When present, CI installs Emscripten (`emsdk`), runs:
   ```bash
   python tools/build_wasm_sim.py --out .tmp/pages-sim/simulator.html
   ```
3. `tools/build_pages_hub.py --simulator .tmp/pages-sim/simulator.html` copies it into the published Owner Hub and adds a direct card/link alongside the Quick Reference Card and Web Flasher.

---

## 3. Portable Guardrails

- Keep hardware headers (`M5Unified.h`, `WiFi.h`, `Preferences.h`) out of `src/watch/` and `src/ui/` so `main_wasm.cpp` compiles cleanly alongside `main_native.cpp`.
- Ensure `include/native/lv_conf.h` guards `#define LV_USE_SDL 1` with `#ifndef LV_USE_SDL` ... `#endif` so native SDL2 builds and Emscripten/headless `--host-check` (`-DLV_USE_SDL=0`) both compile cleanly.
- Filter out `-<main_wasm.cpp>` in `platformio.ini` under both native and ESP32 environments.
- Support `--host-check` in `tools/build_wasm_sim.py` to compile and run a headless C++ smoke binary locally even when `emcc` is not installed.
- In QRC Tab 4 (`quick-reference.html`), only run the `HEAD` probe for `simulator.html` when `location.protocol === 'http:' || location.protocol === 'https:'` (never fetch on `file:///`).
- Keep `simulator.html` 100% offline (zero external CDN requests; inline fonts, CSS, JS, and base64 WASM).
- Do not commit generated multi-MB `.wasm` or `simulator.html` artifacts to Git — let CI build and publish them to GitHub Pages.

---

## 4. Verification Checklist

- [ ] `python -B -m unittest discover -s "03. Testing/host"` passes (including `test_wasm_sim.py`).
- [ ] `python tools/build_wasm_sim.py --host-check` passes locally (and in `verify.yml`).
- [ ] CI `pages.yml` builds `simulator.html` and stages it cleanly in the Pages hub.
- [ ] Record adoption: `python tools/project.py blueprints --mark BP-03`.

---

## 5. Machine-Verifiable Requirements

```json bp-verify
{
  "checks": [
    {
      "label": "build_wasm_sim.py supports single-file WASM and host-check",
      "paths": ["tools/build_wasm_sim.py"],
      "patterns": ["--host-check", "-sSINGLE_FILE=1"]
    },
    {
      "label": "wasm_simulator_template.html has JS placeholder and accessible canvas",
      "paths": ["tools/wasm_simulator_template.html"],
      "patterns": ["/\\*__WASM_SIM_JS__\\*/", "role=\"img\""]
    },
    {
      "label": "main_wasm.cpp exports core simulator entry points",
      "paths": [
        "src/main_wasm.cpp",
        "02. Implementation/firmware/src/main_wasm.cpp"
      ],
      "patterns": ["sim_init", "sim_fb_ptr", "sim_tick"]
    },
    {
      "label": "lv_conf.h guards LV_USE_SDL for headless/WASM builds",
      "paths": [
        "include/native/lv_conf.h",
        "02. Implementation/firmware/include/lv_conf.h"
      ],
      "patterns": ["#ifndef\\s+LV_USE_SDL"]
    },
    {
      "label": "platformio.ini excludes main_wasm.cpp from firmware and native targets",
      "paths": ["platformio.ini"],
      "patterns": ["-<main_wasm\\.cpp>"]
    },
    {
      "label": "host test_wasm_sim.py verifies offline simulator template",
      "paths": ["03. Testing/host/test_wasm_sim.py"],
      "patterns": ["test_template_is_offline_and_has_placeholder"]
    }
  ]
}
```

# BP-03: Emscripten WASM Browser Simulator

- **Blueprint-ID:** `BP-03`
- **Blueprint-Version:** `1.0`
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
- Ensure `include/native/lv_conf.h` compiles under both native SDL2 and Emscripten (`__EMSCRIPTEN__`).
- Keep `simulator.html` 100% offline (zero external CDN requests; inline fonts, CSS, JS, and base64 WASM).
- Do not commit generated multi-MB `.wasm` or `simulator.html` artifacts to Git — let CI build and publish them to GitHub Pages.

---

## 4. Verification Checklist

- [ ] `python -B -m unittest discover -s "03. Testing/host"` passes (including `test_wasm_sim.py`).
- [ ] CI `pages.yml` builds `simulator.html` and stages it cleanly in the Pages hub.
- [ ] Record adoption: `python tools/project.py blueprints --mark BP-03`.

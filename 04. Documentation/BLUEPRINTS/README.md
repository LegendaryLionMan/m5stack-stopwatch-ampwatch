# Feature Blueprints for Derived StopWatch Apps

`project.py upgrade --apply` updates `managed` tooling automatically, but it cannot safely overwrite customized `merge` files (`quick-reference.html`, `companion/index.html`) or `project_owned` firmware (`src/`, `include/`, `02. Implementation/firmware/`).

**Feature Blueprints** bridge that gap. Every blueprint in this directory is `managed` by `tools/boilerplate-manifest.json`, so every existing sibling repository receives versioned, copy-ready, verifiable recipes whenever it upgrades from the boilerplate.

## Available Blueprints

| ID | Version | Title | Applies To | Target Files | Verification |
| :--- | :--- | :--- | :--- | :--- | :--- |
| [BP-01](BP-01-qrc-theme-ux.md) | `1.2` | QRC Light/Dark SVG Theme Toggle & Offline UX Pack | All apps with `quick-reference.html` / `companion/` | `quick-reference.html`, `companion/index.html`, `device_portal.cpp` | `bp-verify`, `check_documentation.py`, `check_owner_card.py`, `security_audit.py` |
| [BP-02](BP-02-multi-wifi-roaming.md) | `1.1` | Multi-Wi-Fi Storage (up to 5 SSIDs) & Strongest-RSSI Roaming | Wi-Fi-enabled C152 firmware | `watch_state.{h,cpp}`, `device_storage.cpp`, `device_portal.cpp`, `main_esp32.cpp`, `watch_config.h.example` | `bp-verify`, native unit tests, `pio run`, USB `get_config`/`get_status` |
| [BP-03](BP-03-wasm-simulator.md) | `1.1` | Emscripten WASM Browser Simulator | LVGL 9.6 apps targeting GitHub Pages | `src/main_wasm.cpp`, `tools/build_wasm_sim.py`, `tools/wasm_simulator_template.html`, `lv_conf.h`, `platformio.ini` | `bp-verify`, `test_wasm_sim.py`, `--host-check`, Pages workflow |
| [BP-04](BP-04-setup-hardening.md) | `1.0` | Setup Hardening & Firmware Version Telemetry | Apps with USB `@JSON` & SoftAP HTTP portals | `device_portal.cpp`, `platformio.ini`, `quick-reference.html`, `03. Testing/companion/hotspot.test.cjs` | `bp-verify`, native tests, `pio run`, Playwright `hotspot.test.cjs` |

## Workflow

1. Upgrade your sibling repo to the latest boilerplate release:
   ```powershell
   python tools/project.py upgrade --apply
   ```
2. Inspect available blueprints and which versions are recorded as adopted:
   ```powershell
   python tools/project.py blueprints
   ```
3. Apply any relevant blueprint manually (or with an AI coding agent) to your customized files, preserving your app's own invariants, layout, and tests.
4. Record adoption in `project-status.json` (runs the blueprint's machine-verifiable `bp-verify` checks automatically and refuses to mark incomplete implementations):
   ```powershell
   python tools/project.py blueprints --mark BP-01
   ```
5. Re-verify adopted blueprints at any time (also enforced automatically by `python tools/project.py check`):
   ```powershell
   python tools/project.py blueprints --verify
   ```
6. Verify with your project checks, commit on a feature branch, and open a PR into `main`.

> **Note:** Recording a blueprint version in `project-status.json` (`"blueprints": { "BP-01": "1.0" }`) lets future upgrades surface newly bumped blueprints automatically.

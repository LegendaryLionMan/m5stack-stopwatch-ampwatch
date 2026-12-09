# GitHub and release checklist — AMP Watch (`m5stack-stopwatch-ampwatch`)

## Repository setup

- [x] Confirm repository name (`m5stack-stopwatch-ampwatch`), owner (`LegendaryLionMan`), default branch (`main`), and visibility (`PUBLIC`).
- [x] Review tracked files, gitignored `include/watch_config.h`, `python tools/security_audit.py` (`0` findings), and `.agents/skills/` ↔ `.github/skills/` parity.
- [x] Confirm MIT [LICENSE](../LICENSE) and keep [SECURITY.md](../SECURITY.md), `CLAUDE.md`, `GEMINI.md`, and `.github/copilot-instructions.md` synced.
- [ ] Enable `.githooks/pre-push` locally (`git config --local core.hooksPath .githooks`) and follow [04. Documentation/GIT-WORKFLOW.md](../04.%20Documentation/GIT-WORKFLOW.md).

## Release process (SemVer tags + packaged firmware)

1. Choose and record the SemVer version (`vX.Y.Z`, defaulting to `+1` patch unless adding features or breaking changes).
2. Sync the version across:
   - `tools/branding.json` (`"version"` + gold pill `"vX.Y.Z · MIT"`)
   - `04. Documentation/header-banner.png` (`python tools/render_branding.py`)
   - `README.md` (release badge `release-vX.Y.Z-` and tag link `/releases/tag/vX.Y.Z`)
   - `CHANGELOG.md` (dated `## [vX.Y.Z] - YYYY-MM-DD` section)
   - `03. Testing/TESTING.md` & `03. Testing/BUG_REPORT.md` (confirm `0` open findings)
3. Verify locally before tagging:
   ```powershell
   python tools/security_audit.py
   python tools/project.py doctor
   python tools/project.py verify
   ```
4. Package firmware artifacts (`bootloader.bin` @ `0x0`, `partitions.bin` @ `0x8000`, `boot_app0.bin` @ `0xe000`, `firmware.bin` @ `0x10000` -> `ampwatch-vX.Y.Z-factory.bin` + `ampwatch-vX.Y.Z-firmware.bin` + `quick-reference.html` + `SHA256SUMS.txt`):
   ```powershell
   python tools/release_package.py --version vX.Y.Z
   ```
5. Commit and push `main`, then create and push an annotated SemVer tag:
   ```powershell
   git tag -a vX.Y.Z -m "AMP Watch vX.Y.Z"
   git push origin vX.Y.Z
   ```
   Pushing `v*.*.*` triggers `.github/workflows/release.yml`, or publish manually with `gh release create vX.Y.Z ...`.

## Flash & rollback

- **Fresh or full factory flash (`16 MB`, `QIO @ 80 MHz`)**:
  ```powershell
  esptool.py --chip esp32s3 --port COM3 --baud 921600 write_flash 0x0 ampwatch-vX.Y.Z-factory.bin
  ```
- **App-only update (`0x10000`, preserves NVS `radio_cfg` / `radio_boot`)**:
  ```powershell
  esptool.py --chip esp32s3 --port COM3 --baud 921600 write_flash 0x10000 ampwatch-vX.Y.Z-firmware.bin
  ```
- **Rollback**: Re-flash the previous release's `*-firmware.bin` at `0x10000` (or `*-factory.bin` at `0x0`); `load_watch_config()` handles backward-compatible `radio_cfg` keys without erasing user stations.

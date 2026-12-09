# Contributing to AMP Watch (`m5stack-stopwatch-ampwatch`)

Thanks for contributing! Follow [`AGENTS.md`](../AGENTS.md) and [`04. Documentation/STRUCTURE-POLICY.md`](../04.%20Documentation/STRUCTURE-POLICY.md) so the repository stays consistent across local machines, multiple AI harnesses, and CI.

## Local Setup

```powershell
git config --local core.hooksPath .githooks
if (-not (Test-Path include\watch_config.h)) {
    Copy-Item include\watch_config.h.example include\watch_config.h
}
python tools/project.py status
python tools/project.py doctor
```

## Mandatory Checks Before Opening a PR

1. Work on a branch from `origin/main` (never commit directly to `main`).
2. Run `python tools/project.py check` and `python tools/security_audit.py`.
3. Run `powershell -NoProfile -ExecutionPolicy Bypass -File tools\qa_native.ps1` (or `python tools/project.py verify --native-only`) for UI/shared logic changes, and `python tools/project.py verify` for full host + ESP32 firmware verification.
4. Keep `.agents/skills/` and `.github/skills/` byte-for-byte identical, and update `README.md`, `CHANGELOG.md`, `03. Testing/TESTING.md`, and stage docs in the same commit cycle.

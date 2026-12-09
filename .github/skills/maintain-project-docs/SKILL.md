---
name: maintain-project-docs
description: >-
  Enforce the StopWatch documentation sync gate (README.md, AGENTS.md,
  CHANGELOG.md, 04. Documentation/, header-banner.png, qa_screenshots/, and
  byte-identical .agents/skills/ & .github/skills/), multi-agent tidy handoff,
  and the SemVer Git tag + GitHub Release gate before pushing.
---

# Automatic Documentation Sync, Tidy Handoff & Release Gate

Apply this skill automatically on every code, UI, firmware, tool, or release change.

## 1. StopWatch Change-to-Documentation Trigger Matrix

| What Changed | Required Updates (Same Commit Cycle) |
| :--- | :--- |
| **Display UI, LVGL dial, or quick reference** (`src/ui/watch_face.cpp`, `quick-reference.html`) | 1. Run `powershell -NoProfile -ExecutionPolicy Bypass -File tools\qa_native.ps1` and inspect `qa_screenshots/01_amp_*.png`.<br>2. Regenerate `04. Documentation/header-banner.png` (`python tools/render_branding.py`) if `01_amp_live.png` changed, and update `README.md` / `04. Documentation/USER_MANUAL.md`. |
| **Firmware, radio pipeline, or build envs** (`src/`, `include/`, `platformio.ini`) | Update `README.md`, `02. Implementation/MODULES.md`, `03. Testing/TESTING.md`, and `04. Documentation/DEVELOPMENT.md`. |
| **CLI tools, branding, lineage manifest, or governance** (`tools/`, `AGENTS.md`, `04. Documentation/`) | 1. Update `README.md`, `AGENTS.md`, `04. Documentation/STRUCTURE-POLICY.md`, and `04. Documentation/USER_MANUAL.md`.<br>2. Re-run `python tools/render_branding.py` if `tools/branding.json` changed. |
| **Any skill edit** | Keep `.agents/skills/<name>/SKILL.md` and `.github/skills/<name>/SKILL.md` **byte-for-byte identical** (`python tools/project.py check` and `doctor` enforce parity). |
| **Git push / release** | Follow Section 3 (SemVer Version Bump & GitHub Release Gate). |

## 2. Multi-Agent Tidy Handoff Checklist

Before finishing a session or handing off:
1. Delete any temporary scratch scripts, debug HTML, `.log`, `.bak`, raw `.rgb565` dumps, or ad-hoc PNGs — keep the repo root spotless (`04. Documentation/STRUCTURE-POLICY.md`).
2. Keep `CLAUDE.md`, `GEMINI.md`, and `.github/copilot-instructions.md` as thin pointers to `AGENTS.md`, and keep `project-status.json` current.
3. Run `python tools/security_audit.py`, `python tools/project.py doctor`, and `python tools/project.py verify`.

## 3. Mandatory SemVer Version Bump & GitHub Release Gate

Before pushing a release to `origin`:
1. Confirm the SemVer bump (`vX.Y.Z`, defaulting to `+1` patch or `+1` minor for new features).
2. Sync the exact version across:
   - `tools/branding.json` (`"version"` + gold pill `"vX.Y.Z · MIT"`)
   - `04. Documentation/header-banner.png` (regenerate via `python tools/render_branding.py`)
   - `README.md` (release badge `release-vX.Y.Z-` and tag link `/releases/tag/vX.Y.Z`)
   - `CHANGELOG.md` (dated `## [vX.Y.Z] - YYYY-MM-DD` section)
3. Verify `python tools/security_audit.py`, `python tools/project.py doctor`, and `python tools/project.py verify` pass, package firmware via `python tools/release_package.py --version vX.Y.Z`, push `main` + annotated tag `vX.Y.Z`, and publish via `gh release create vX.Y.Z` (or `.github/workflows/release.yml`).

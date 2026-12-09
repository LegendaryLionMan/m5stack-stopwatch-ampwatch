---
name: boilerplate-upgrade
description: >-
  Check AMP Watch's recorded boilerplate lineage against upstream
  m5stack-stopwatch-template, review CHANGELOG upgrade notes, and keep
  managed vs project-owned paths cleanly separated.
---

# Boilerplate Lineage & Upgrade Workflow

Follow `04. Documentation/BOILERPLATE-UPGRADES.md` and `tools/boilerplate-manifest.json`.

## Checking Recorded Boilerplate Lineage

1. Inspect `project-status.json` (`boilerplate` block) for the recorded upstream repository, SemVer version, commit SHA, and `synced_at` date.
2. Compare against `https://github.com/LegendaryLionMan/m5stack-stopwatch-template/releases` (`CHANGELOG.md` -> `### Upgrade notes for derived projects`).
3. Verify before and after any template sync:
   ```powershell
   python tools/security_audit.py
   python tools/project.py doctor
   python tools/project.py verify
   ```
4. Never overwrite `project_owned` paths (`src/`, `include/`, `qa_screenshots/`, `tools/branding.json`, `00. Requirements/`, `01. Planning/`, `03. Testing/TESTING.md`, `03. Testing/BUG_REPORT.md`, `04. Documentation/header-banner.png`).

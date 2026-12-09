# Boilerplate Lineage & Upgrade Specification

This specification records how **AMP Watch (`m5stack-stopwatch-ampwatch`)** tracks alignment with `LegendaryLionMan/m5stack-stopwatch-template` (`v1.1.0`).

---

## 1. Lineage Block in `project-status.json`

`project-status.json` tracks both lifecycle stage (`00`–`05`) and upstream boilerplate lineage:

```json
{
  "name": "AMP Watch",
  "kind": "project",
  "stage": "05",
  "focus": "...",
  "template_revision": "74df2e89407c33fb1d038782f186cfbedc746342",
  "boilerplate": {
    "repo": "LegendaryLionMan/m5stack-stopwatch-template",
    "version": "1.1.0",
    "revision": "74df2e89407c33fb1d038782f186cfbedc746342",
    "synced_at": "2026-12-09"
  }
}
```

| Field | Meaning |
| :--- | :--- |
| `repo` | Canonical `<owner>/<name>` GitHub repository of the upstream boilerplate |
| `version` | Normalized SemVer (`MAJOR.MINOR.PATCH`) of the boilerplate release currently synced |
| `revision` | Full 40-char Git commit SHA of that boilerplate release |
| `synced_at` | ISO-8601 date (`YYYY-MM-DD`) when the project was synced |

---

## 2. Manifest Classification (`tools/boilerplate-manifest.json`)

- **`project_owned`** (`project-status.json`, `CHANGELOG.md`, `tools/branding.json`, `00. Requirements/`, `01. Planning/`, `02. Implementation/`, `03. Testing/TESTING.md`, `03. Testing/BUG_REPORT.md`, `03. Testing/BUG_AUDIT.md`, `src/`, `include/`, `qa_screenshots/`, `04. Documentation/header-banner.png`): never overwritten automatically during boilerplate syncs.
- **`managed`** (`tools/security_audit.py`, `tools/render_branding.py`, `tools/release_package.py`, `.githooks/`, `.github/ISSUE_TEMPLATE/`, `.editorconfig`, `.gitattributes`, `CLAUDE.md`, `GEMINI.md`, `.github/copilot-instructions.md`, shared docs & skills): shared governance, audit, and release infrastructure.
- **`merge`** (`README.md`, `AGENTS.md`, `platformio.ini`, `quick-reference.html`, `04. Documentation/DEVELOPMENT.md`, `04. Documentation/USER_MANUAL.md`, `05. Go-Live/RELEASE.md`, `.gitignore`, `.github/workflows/`): customized for AMP Watch and merged carefully when upstream evolves.

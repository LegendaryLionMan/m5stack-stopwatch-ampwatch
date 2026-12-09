# Repository Structure & Multi-Agent Tidiness Policy

This policy keeps **AMP Watch (`m5stack-stopwatch-ampwatch`)** organized when multiple humans, AI coding harnesses (Gemini/Antigravity, Claude Code, Codex, GitHub Copilot, OpenCode, Kilo Code), and CI runners collaborate over time.

---

## 1. Canonical Directory Ownership

```text
<repo-root>/
├── project-status.json                 # Active lifecycle stage (00-05) & boilerplate lineage manifest
├── AGENTS.md                           # Single canonical agent guide & hardware invariants
├── CLAUDE.md                           # Thin pointer -> AGENTS.md (Claude Code)
├── GEMINI.md                           # Thin pointer -> AGENTS.md (Gemini / Antigravity)
├── README.md                           # Project overview, banner, QA gallery & build/release docs
├── CHANGELOG.md                        # Keep a Changelog (SemVer release history)
├── SECURITY.md                         # AMP Watch threat model & secret-handling rules
├── LICENSE                             # MIT License
├── platformio.ini                      # Root PlatformIO environments (native & ESP32-S3 C152)
├── quick-reference.html                # Printable offline owner card & Web Serial / Hotspot Hub
├── qa_screenshots/                     # 6-shot deterministic visual QA gallery (01_amp_*.png)
├── .editorconfig                       # Cross-OS encoding & indentation rules
├── .gitignore                          # Excludes .pio/, credentials, logs & .tmp/
├── .gitattributes                      # Line-ending rules for scripts & hooks
│
├── 00. Requirements/                   # REQUIREMENTS.md (product brief & stable requirement IDs)
├── 01. Planning/                       # PLAN.md, IDEAS.md & PROJECT-REVIEW.md
├── 02. Implementation/                 # README.md & MODULES.md
├── 03. Testing/                        # TESTING.md, BUG_REPORT.md & BUG_AUDIT.md
├── 04. Documentation/                  # header-banner.png, USER_MANUAL.md, BOILERPLATE-UPGRADES.md, DEVELOPMENT.md, GIT-WORKFLOW.md, M5STACK-ECOSYSTEM.md, SKILLS.md, STRUCTURE-POLICY.md
├── 05. Go-Live/                        # RELEASE.md (firmware packaging, SemVer & GitHub Release checklist)
│
├── src/                                # C++ firmware & native preview (watch/, ui/, hw/, app/, main_*.cpp)
├── include/                            # Build headers & gitignored watch_config.h (+ watch_config.h.example)
├── tools/                              # project.py, render_branding.py, branding.json, release_package.py, security_audit.py, boilerplate-manifest.json, qa_native.ps1, bench_hw.py
├── .agents/skills/<name>/SKILL.md      # Agent skills (Antigravity / Codex / generic agents)
├── .github/
│   ├── copilot-instructions.md         # Thin pointer -> AGENTS.md (GitHub Copilot)
│   ├── skills/<name>/SKILL.md          # Byte-identical mirror of .agents/skills/
│   ├── workflows/                      # verify.yml (CI) & release.yml (tag/manual GitHub Releases)
│   ├── CONTRIBUTING.md                 # Contributor setup & PR workflow
│   ├── pull_request_template.md        # PR verification checklist
│   └── ISSUE_TEMPLATE/                 # Structured bug & feature templates
└── .githooks/                          # Local pre-push guard preventing direct pushes to main
```

---

## 2. Mandatory Organization Rules

1. **One Canonical Source of Truth Per Document Class**:
   - Update `README.md`, `AGENTS.md`, `CHANGELOG.md`, `00. Requirements/REQUIREMENTS.md`, `01. Planning/PLAN.md`, `03. Testing/TESTING.md`, and `03. Testing/BUG_REPORT.md` in place.
   - Keep `CLAUDE.md`, `GEMINI.md`, and `.github/copilot-instructions.md` as thin pointers to `AGENTS.md`. Never duplicate rule text there.
2. **Strict Repo-Root Tidiness**:
   - Never leave stray `REPORT-*.md`, `PLAN-*.md`, temporary scripts, `.log`, `.bak`, raw `.rgb565` dumps, or ad-hoc screenshots at the repository root.
3. **Ephemeral Scratch Goes Outside Tracked Folders**:
   - Place temporary scripts, release staging files, or logs in the OS temp folder (`tempfile.gettempdir()`) or gitignored `.tmp/`. Clean scratch artifacts before handoff.
4. **Synced Skills Parity**:
   - Keep `.agents/skills/<name>/SKILL.md` and `.github/skills/<name>/SKILL.md` **byte-for-byte identical**. Checked automatically by `python tools/project.py check` and `python tools/project.py doctor`.
5. **Mandatory README Header Banner & QA Gallery**:
   - Open `README.md` with `04. Documentation/header-banner.png` (`2240×720`, rendered from `tools/branding.json` via `python tools/render_branding.py`) and maintain `qa_screenshots/01_amp_*.png` via `tools/qa_native.ps1`.
6. **Clean Security Audit**:
   - Keep `include/watch_config.h` untracked and run `python tools/security_audit.py` before every commit (`0` findings).

"""Show, check, doctor, and verify the lifecycle of the AMP Watch project."""

import argparse
import importlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
TOOLS_DIR = Path(__file__).resolve().parent
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

STAGES = {
    "00": "00. Requirements/REQUIREMENTS.md",
    "01": "01. Planning/PLAN.md",
    "02": "02. Implementation/MODULES.md",
    "03": "03. Testing/TESTING.md",
    "04": "04. Documentation/DEVELOPMENT.md",
    "05": "05. Go-Live/RELEASE.md",
}
DOCUMENTS = (
    *STAGES.values(),
    "01. Planning/IDEAS.md",
    "01. Planning/PROJECT-REVIEW.md",
    "02. Implementation/README.md",
    "03. Testing/BUG_REPORT.md",
    "03. Testing/BUG_AUDIT.md",
    "04. Documentation/SKILLS.md",
    "04. Documentation/M5STACK-ECOSYSTEM.md",
    "04. Documentation/STRUCTURE-POLICY.md",
    "04. Documentation/GIT-WORKFLOW.md",
    "04. Documentation/BOILERPLATE-UPGRADES.md",
    "04. Documentation/USER_MANUAL.md",
    "04. Documentation/header-banner.png",
    ".agents/skills/stopwatch-project/SKILL.md",
    ".github/skills/stopwatch-project/SKILL.md",
    ".agents/skills/maintain-project-docs/SKILL.md",
    ".github/skills/maintain-project-docs/SKILL.md",
    ".agents/skills/boilerplate-upgrade/SKILL.md",
    ".github/skills/boilerplate-upgrade/SKILL.md",
    "AGENTS.md",
    "CLAUDE.md",
    "GEMINI.md",
    "SECURITY.md",
    ".github/copilot-instructions.md",
    ".github/CONTRIBUTING.md",
    ".github/pull_request_template.md",
    ".github/workflows/verify.yml",
    ".github/workflows/release.yml",
    "README.md",
    "CHANGELOG.md",
    "tools/branding.json",
    "tools/render_branding.py",
    "tools/release_package.py",
    "tools/security_audit.py",
    "tools/boilerplate-manifest.json",
)


def project_status():
    state = json.loads((ROOT / "project-status.json").read_text(encoding="utf-8"))
    if not isinstance(state, dict) or state.get("stage") not in STAGES:
        raise ValueError("project-status.json must name a stage from 00 to 05.")
    for key in ("name", "focus", "template_revision"):
        if not isinstance(state.get(key), str) or not state[key].strip():
            raise ValueError(f"project-status.json must give {key}.")
    return state


def checks_for(state):
    checks = state.get("verification")
    if not isinstance(checks, list):
        raise ValueError("project-status.json must list verification commands.")
    for check in checks:
        if not isinstance(check, dict) or check.get("scope") not in ("host", "build"):
            raise ValueError("Each verification entry needs a host or build scope.")
        name = check.get("name")
        argv = check.get("command")
        if not isinstance(name, str) or not name or not isinstance(argv, list) or not argv:
            raise ValueError("Each verification entry needs a name and command.")
        if not all(isinstance(arg, str) and arg for arg in argv):
            raise ValueError(f"Verification arguments for {name} must be non-empty strings.")
    return checks


def check_skills_parity(root):
    agents_dir = root / ".agents/skills"
    github_dir = root / ".github/skills"
    if not agents_dir.is_dir() or not github_dir.is_dir():
        raise ValueError("Both .agents/skills and .github/skills directories are required.")
    agent_skills = sorted(p.name for p in agents_dir.iterdir() if p.is_dir())
    github_skills = sorted(p.name for p in github_dir.iterdir() if p.is_dir())
    if not agent_skills:
        raise ValueError("No skills found under .agents/skills.")
    if agent_skills != github_skills:
        raise ValueError(
            f"Skill directory mismatch between .agents/skills ({agent_skills}) and .github/skills ({github_skills})."
        )
    for skill in agent_skills:
        a_file = agents_dir / skill / "SKILL.md"
        g_file = github_dir / skill / "SKILL.md"
        if not a_file.is_file() or not g_file.is_file() or a_file.read_bytes() != g_file.read_bytes():
            raise ValueError(f"Skill drift detected between .agents/skills and .github/skills for '{skill}'.")


def check_layout(state):
    documents = list(DOCUMENTS)
    if reference := state.get("quick_reference"):
        if not isinstance(reference, str) or not reference.endswith(".html"):
            raise ValueError("quick_reference must name a project HTML file.")
        documents.append(reference)
    missing = [path for path in documents if not (ROOT / path).is_file()]
    if missing:
        raise ValueError("Missing project files: " + ", ".join(missing))
    check_skills_parity(ROOT)
    checks = checks_for(state)
    if not checks and state["stage"] not in ("00", "01"):
        raise ValueError("Add verification commands for an implemented project.")
    print("Project files and status are valid.")


def doctor_report(root=ROOT):
    layout_ok = True
    layout_error = ""
    try:
        state = project_status()
        check_layout(state)
    except Exception as exc:
        layout_ok = False
        layout_error = str(exc)
    security_audit = importlib.import_module("security_audit")
    findings = security_audit.scan_repo(root)
    pio_path = shutil.which("pio") or shutil.which("platformio")
    return {
        "layout_ok": layout_ok,
        "layout_error": layout_error,
        "security_audit_findings": len(findings),
        "findings": findings,
        "pio_available": bool(pio_path),
    }


def print_doctor(report):
    print(f"Layout & skills parity: {'OK' if report['layout_ok'] else 'FAIL — ' + report['layout_error']}")
    print(f"Security audit: {report['security_audit_findings']} finding(s)")
    print(f"PlatformIO CLI: {'available' if report['pio_available'] else 'missing'}")


def executable(name):
    if name == "bash" and os.name == "nt":
        git = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Git/bin/bash.exe"
        if git.is_file():
            return str(git)
    candidates = ("pio", "platformio") if name == "pio" else (name,)
    for candidate in candidates:
        if path := shutil.which(candidate):
            return path
    raise FileNotFoundError(f"{name} is required for this check.")


def verify(state, native_only):
    check_layout(state)
    checks = [item for item in checks_for(state) if not native_only or item["scope"] == "host"]
    if not checks:
        print("No host/build commands are configured for this stage.")
        return

    failed = []
    for check in checks:
        name = check["name"]
        program, *args = check["command"]
        print(f"Running {name} ({program} {' '.join(args)})", flush=True)
        try:
            subprocess.run([executable(program), *args], cwd=ROOT, check=True)
        except (OSError, subprocess.CalledProcessError) as error:
            failed.append(name)
            print(f"{name} failed: {error}", file=sys.stderr, flush=True)
    if failed:
        raise ValueError("Failed verification checks: " + ", ".join(failed))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("status", help="Show the stage and next work.")
    commands.add_parser("check", help="Check the project documentation layout and skills parity.")
    doc = commands.add_parser("doctor", help="Run layout, skills parity, security audit, and CLI readiness checks.")
    doc.add_argument("--json", action="store_true", help="Output structured JSON.")
    stage_cmd = commands.add_parser("set-stage", help="Update lifecycle stage and focus in project-status.json.")
    stage_cmd.add_argument("stage", choices=sorted(STAGES.keys()))
    stage_cmd.add_argument("focus", help="Short summary of stage focus.")
    verify_command = commands.add_parser("verify", help="Run the project's verification commands.")
    verify_command.add_argument("--native-only", action="store_true", help="Run host checks only.")
    args = parser.parse_args()
    try:
        state = project_status()
        if args.action == "status":
            document = STAGES[state["stage"]]
            print(state["name"])
            print(f"Stage: {document.split('/')[0]}")
            print(f"Focus: {state['focus']}")
            print(f"Read: {document}")
        elif args.action == "check":
            check_layout(state)
        elif args.action == "doctor":
            report = doctor_report(ROOT)
            if args.json:
                print(json.dumps(report, indent=2, ensure_ascii=False))
            else:
                print_doctor(report)
            if not report["layout_ok"] or report["security_audit_findings"] > 0:
                raise ValueError("Doctor found layout or security audit issues.")
        elif args.action == "set-stage":
            if not args.focus.strip():
                raise ValueError("Describe the focus of the stage.")
            state["stage"] = args.stage
            state["focus"] = args.focus.strip()
            (ROOT / "project-status.json").write_text(
                json.dumps(state, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
            )
            print(f"Updated stage={args.stage}: {state['focus']}")
        elif args.action == "verify":
            verify(state, args.native_only)
    except (OSError, ValueError, json.JSONDecodeError, FileNotFoundError) as error:
        print(f"Project command failed: {error}", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()

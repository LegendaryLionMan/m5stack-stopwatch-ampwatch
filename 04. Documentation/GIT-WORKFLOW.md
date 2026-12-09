# Git workflow across computers

## Set up another computer

Sign in to the GitHub account with access to this repository and clone it with `gh repo clone LegendaryLionMan/m5stack-stopwatch-ampwatch` or `git clone https://github.com/LegendaryLionMan/m5stack-stopwatch-ampwatch.git`. From the repository root, enable the local push guard on each clone and copy the local build header template:

```powershell
git config --local core.hooksPath .githooks
if (-not (Test-Path include\watch_config.h)) {
    Copy-Item include\watch_config.h.example include\watch_config.h
}
python tools/project.py status
python tools/project.py doctor
```

The `.githooks/pre-push` guard rejects accidental direct pushes to an existing `main` branch so day-to-day changes flow through pull requests.

## Make and merge a change

1. In a clean working tree, run `git fetch origin` and start a new branch from `origin/main`, for example `git switch -c feat/add-station-preset origin/main`. Give each task its own branch.
2. Commit the work on that branch, run `python tools/security_audit.py` and `python tools/project.py verify`, and push with `git push -u origin HEAD`.
3. Open a pull request into `main`. Describe the change and link its requirement IDs and test evidence. Review the diff and merge through GitHub once `merge-ready` passes.
4. After the merge, switch to `main` and run `git pull --ff-only`. Start the next change from the updated `origin/main`.

## Publish a release

Release creation uses annotated SemVer tags (`vX.Y.Z`) matching `CHANGELOG.md`, `tools/branding.json`, and `README.md`. See [05. Go-Live/RELEASE.md](../05.%20Go-Live/RELEASE.md) and `.github/workflows/release.yml`.

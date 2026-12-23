from __future__ import annotations

import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

import check_documentation as doc_check  # noqa: E402


class DocumentationCheckTests(unittest.TestCase):
    def test_repo_passes_deterministic_documentation_checks(self):
        self.assertEqual(doc_check.check_repo(ROOT), [])

    def test_skip_directories_apply_only_inside_the_checked_project(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / ".tmp" / "generated"
            scratch = root / ".tmp"
            scratch.mkdir(parents=True)
            (scratch / "scratch.md").write_text("[ignored](ignored.txt)")
            (root / "README.md").write_text(
                "[missing](missing.txt)\n\n1. " + "word " * 23 + "end.\n\n"
                "## Diagram\n\n```mermaid\nflowchart LR\n A --> B\n```\n"
            )
            links = doc_check.check_markdown_links(root)
            self.assertEqual(len(links), 1, links)
            self.assertIn("missing.txt", links[0])
            self.assertEqual(len(doc_check.check_mermaid_equivalents(root)), 1)
            self.assertTrue(doc_check.advisory_suggestions(root))

    def test_missing_asset_anchor_alt_svg_and_mermaid_equiv_fail_blocking(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "README.md").write_text(
                "# Title\n\n"
                "![broken](missing.png)\n\n"
                "[missing](#no-such-anchor)\n\n"
                "## Isolated Diagram\n\n"
                "```mermaid\nflowchart LR\n  A --> B\n```\n",
                encoding="utf-8",
            )
            (root / "quick-reference.html").write_text(
                "<html><body>"
                "<img src='nope.png'>"
                "<svg viewBox='0 0 10 10'><circle cx='5' cy='5' r='4'/></svg>"
                "</body></html>",
                encoding="utf-8",
            )
            (root / "project-status.json").write_text(
                json.dumps({"name": "Demo", "kind": "project", "companion_index": None}),
                encoding="utf-8",
            )
            errors = doc_check.check_repo(root)
            joined = "\n".join(errors)
            self.assertIn("missing.png", joined)
            self.assertIn("#no-such-anchor", joined)
            self.assertIn("Mermaid block lacks", joined)
            self.assertIn("missing non-empty alt", joined)
            self.assertIn("nope.png", joined)
            self.assertIn("<svg> needs", joined)
            self.assertNotEqual(doc_check.main(["--root", str(root)]), 0)

    def test_profile_flag_mismatch_blocks_while_custom_derived_skips(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "04. Documentation").mkdir(parents=True)
            (root / "platformio.ini").write_text(
                "[env:m5stack-stopwatch]\nbuild_flags = -std=gnu++17\n"
                "[env:m5stack-stopwatch-lvgl]\nextends = env:m5stack-stopwatch\nbuild_flags = -D STOPWATCH_MODULE_LVGL\n"
                "[env:m5stack-stopwatch-power]\nextends = env:m5stack-stopwatch\nbuild_flags = -D STOPWATCH_MODULE_POWER\n"
                "[env:m5stack-stopwatch-setup]\nextends = env:m5stack-stopwatch-power\nbuild_flags = -D STOPWATCH_MODULE_SETUP\n"
                "[env:m5stack-stopwatch-setup-ap]\nextends = env:m5stack-stopwatch-setup\nbuild_flags = -D STOPWATCH_MODULE_LVGL\n",
                encoding="utf-8",
            )
            selector_payload = {
                "profiles": [
                    {"key": "default", "env": "m5stack-stopwatch", "required_flags": []},
                    {"key": "lvgl", "env": "m5stack-stopwatch-lvgl", "required_flags": ["STOPWATCH_MODULE_LVGL"]},
                    {"key": "power", "env": "m5stack-stopwatch-power", "required_flags": ["STOPWATCH_MODULE_POWER"]},
                    {"key": "setup", "env": "m5stack-stopwatch-setup", "required_flags": ["STOPWATCH_MODULE_POWER", "STOPWATCH_MODULE_SETUP"]},
                    {"key": "setup-ap", "env": "m5stack-stopwatch-setup-ap", "required_flags": ["STOPWATCH_MODULE_POWER", "STOPWATCH_MODULE_SETUP", "STOPWATCH_MODULE_SETUP_AP"]},
                ]
            }
            for entry in selector_payload["profiles"]:
                entry.update(touch=entry["key"] == "lvgl",
                             power=entry["key"] in {"power", "setup", "setup-ap"},
                             usb_setup=entry["key"] in {"setup", "setup-ap"},
                             hotspot=entry["key"] == "setup-ap")
            selector = root / "04. Documentation" / "firmware-selector.html"
            selector.write_text(
                f'<!doctype html><html><body><script id="profile-catalog-data" type="application/json">{json.dumps(selector_payload)}</script></body></html>\n',
                encoding="utf-8",
            )
            errors = doc_check.check_profile_consistency(root)
            self.assertTrue(any("setup-ap" in e for e in errors), errors)
            ini = root / "platformio.ini"
            before, _, after = ini.read_text().rpartition("STOPWATCH_MODULE_LVGL")
            ini.write_text(before + "STOPWATCH_MODULE_SETUP_AP" + after)
            self.assertEqual(doc_check.check_profile_consistency(root), [])
            selector.write_text(selector.read_text().replace('"hotspot": false', '"hotspot": true', 1))
            errors = doc_check.check_profile_consistency(root)
            self.assertEqual(len(errors), 1, errors)
            self.assertIn("hotspot", errors[0])

            # Single-profile derived checkout (with standard m5stack-stopwatch or custom env) skips cleanly
            (root / "platformio.ini").write_text(
                "[env:m5stack-stopwatch]\nbuild_flags = -std=gnu++17\n"
                "[env:m5stack-stopwatch-bench]\nextends = env:m5stack-stopwatch\nbuild_flags = -D STOPWATCH_BENCH=1\n",
                encoding="utf-8",
            )
            self.assertEqual(doc_check.check_profile_consistency(root), [])
            (root / "platformio.ini").write_text("[env:solar-watch]\nbuild_flags = -std=gnu++17\n", encoding="utf-8")
            self.assertEqual(doc_check.check_profile_consistency(root), [])

    def test_advisory_detects_long_sentence_without_blocking_and_ignores_code_and_logs(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            long_step = "1. " + " ".join(["word"] * 24) + ".\n\n"
            long_desc = " ".join(["detail"] * 29) + ".\n\n"
            evidence_noise = (
                "<!-- project-evidence-log -->\n"
                "## Project evidence\n\n"
                + "1. " + " ".join(["historical"] * 40) + ".\n"
            )
            code_and_urls = (
                "```bash\n# " + " ".join(["ignored"] * 35) + "\n```\n\n"
                "| Col |\n| --- |\n| " + " ".join(["table"] * 30) + " |\n\n"
                "See [guide](https://example.invalid/" + ("segment-" * 15) + ").\n\n"
            )
            (root / "GUIDE.md").write_text(long_step + long_desc + code_and_urls + evidence_noise, encoding="utf-8")

            hints = doc_check.advisory_suggestions(root)
            rules = {h["rule"] for h in hints}
            self.assertIn("advisory.step_too_long", rules)
            self.assertIn("advisory.sentence_too_long", rules)
            self.assertEqual(len(hints), 2, hints)
            self.assertEqual(doc_check.main(["--root", str(root), "--advisory"]), 0)


if __name__ == "__main__":
    unittest.main()

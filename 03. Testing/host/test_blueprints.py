import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import boilerplate_upgrade
import project

ROOT = Path(__file__).resolve().parents[2]


class BlueprintsTests(unittest.TestCase):
    def test_blueprints_catalog_exists_and_is_managed(self):
        manifest = boilerplate_upgrade.load_manifest(ROOT)
        bps = project.discover_blueprints(ROOT)
        ids = [bp["id"] for bp in bps]
        self.assertIn("BP-01", ids)
        self.assertIn("BP-02", ids)
        self.assertIn("BP-03", ids)
        self.assertIn("BP-04", ids)
        for bp in bps:
            self.assertEqual(
                boilerplate_upgrade.classify_path(bp["path"], manifest),
                "managed",
                f"Blueprint {bp['path']} must be classified as managed.",
            )
            self.assertTrue(bp["version"])
            self.assertTrue(bp["title"])
            checks = project.parse_blueprint_checks(ROOT / bp["path"])
            self.assertGreater(
                len(checks), 0, f"Blueprint {bp['id']} must include ```json bp-verify checks."
            )

    def test_mark_and_unmark_blueprint_in_temp_project(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            status = {
                "name": "Demo Watch",
                "kind": "project",
                "stage": "00",
                "focus": "Testing blueprint tracking.",
                "template_revision": "a" * 40,
                "boilerplate": {
                    "repo": boilerplate_upgrade.DEFAULT_REPO,
                    "version": "1.7.10",
                    "revision": "a" * 40,
                    "synced_at": "2026-12-23",
                },
            }
            (root / "project-status.json").write_text(json.dumps(status, indent=2), encoding="utf-8")
            bp_dir = root / "04. Documentation" / "BLUEPRINTS"
            bp_dir.mkdir(parents=True)
            (bp_dir / "BP-01-demo.md").write_text(
                "# BP-01: Demo Blueprint\n\n"
                "- **Blueprint-ID:** `BP-01`\n"
                "- **Blueprint-Version:** `1.2`\n\n"
                "```json bp-verify\n"
                '{"checks":[{"label":"demo feature","paths":["feature.txt"],"patterns":["FEATURE_OK"]}]}\n'
                "```\n",
                encoding="utf-8",
            )
            with self.assertRaises(ValueError):
                project.mark_blueprint(root, "BP-01")
            (root / "feature.txt").write_text("FEATURE_OK\n", encoding="utf-8")
            res = project.mark_blueprint(root, "BP-01")
            self.assertEqual(res["blueprints"]["BP-01"], "1.2")
            loaded = project.read_status(root)
            self.assertEqual(loaded["blueprints"]["BP-01"], "1.2")
            listing = project.blueprint_status_list(root)
            self.assertEqual(listing[0]["status"], "applied")
            self.assertEqual(listing[0]["applied_version"], "1.2")
            self.assertEqual(project.verify_applied_blueprints(root), [])
            (root / "feature.txt").write_text("MISSING\n", encoding="utf-8")
            errs = project.verify_applied_blueprints(root)
            self.assertEqual(len(errs), 1)
            self.assertIn("FEATURE_OK", errs[0])
            res2 = project.unmark_blueprint(root, "BP-01")
            self.assertNotIn("BP-01", res2.get("blueprints", {}))

    def test_boilerplate_qrc_and_companion_have_accessible_theme_toggles(self):
        if project.read_status(ROOT).get("kind") != "template":
            self.skipTest("Template-only starter QRC/companion theme test")
        qrc = (ROOT / "quick-reference.html").read_text(encoding="utf-8")
        self.assertIn('id="btn-theme"', qrc)
        self.assertIn(':root[data-theme="dark"]', qrc)
        self.assertIn('prefers-color-scheme: dark', qrc)
        self.assertIn('aria-hidden="true"', qrc)
        self.assertIn('function toggleTheme()', qrc)

        comp = (ROOT / "companion" / "index.html").read_text(encoding="utf-8")
        self.assertIn('id="theme-toggle"', comp)
        self.assertIn(':root[data-theme="light"]', comp)
        self.assertIn('if (!HOTSPOT)', comp)
        self.assertIn('aria-hidden="true"', comp)


if __name__ == "__main__":
    unittest.main()

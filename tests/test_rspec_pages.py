#!/usr/bin/env python3
"""Checks our own menu projects (src/rspec/projects): each script was compiled after its last change, and each layout is what its
tool writes.

    python3 tests/test_rspec_pages.py
"""
import hashlib
import pathlib
import subprocess
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
PROJECTS = ROOT / "src/rspec/projects"


class Pages(unittest.TestCase):
    def test_scripts_are_compiled(self):
        for source in sorted(PROJECTS.glob("*/*.ad")):
            kept = source.with_suffix(".sha256").read_text().strip()
            self.assertEqual(hashlib.sha256(source.read_bytes()).hexdigest(), kept, f"{source.name}: run tools/build-menu-projects.sh")
            self.assertTrue(source.with_suffix(".adc").read_bytes().startswith(b"ADCH"))

    def test_layouts_are_written(self):
        for name in ("rspec", "lobby"):
            layout = PROJECTS / name / f"{name}.mproject"
            before = layout.read_bytes()
            try:
                subprocess.run([sys.executable, ROOT / f"tools/{name}-layout.py"], check=True)
                self.assertEqual(layout.read_bytes(), before, f"run tools/{name}-layout.py")
            finally:
                layout.write_bytes(before)

    def test_pictures_are_the_discs(self):
        for layout in PROJECTS.glob("*/*.mproject"):
            text = layout.read_text()
            self.assertNotIn("image/option/", text)
            self.assertNotIn("image/online/", text)


if __name__ == "__main__":
    unittest.main()

"""The release's two texts name every program the archive holds: dist/README.txt
(in the archive) and .github/release-notes.md (the release page). The list is
tools/release/make_release.py's PROGRAMS and RECOMPILERS, so a new recompiler
there fails this test until both texts mention it."""
from pathlib import Path
import os
import re
import sys
import unittest

from tests.games import ROOT

sys.path.insert(0, os.path.join(ROOT, "tools", "release"))
from make_release import NAMES, PROGRAMS, RECOMPILERS, SYSTEMS  # noqa: E402


class TestReleaseDocs(unittest.TestCase):
    def check(self, rel):
        text = Path(os.path.join(ROOT, rel)).read_text(encoding="utf-8")
        for prog in PROGRAMS + RECOMPILERS:
            with self.subTest(doc=rel, program=prog):
                self.assertRegex(text, r"(?<![\w-])" + re.escape(prog) + r"(?![\w-])")

    def test_program_names(self):  # every released system: NAMErecomp, built by its CMakeLists.txt
        for system in SYSTEMS:
            text = Path(os.path.join(ROOT, "systems", system, "CMakeLists.txt")).read_text(encoding="utf-8")
            for prog in (NAMES.get(system, system) + "recomp",):
                with self.subTest(system=system, program=prog):
                    self.assertRegex(text, r"add_executable\(" + re.escape(prog) + r"[ )]")

    def test_readme_txt(self):
        self.check(os.path.join("dist", "README.txt"))

    def test_release_notes(self):
        self.check(os.path.join(".github", "release-notes.md"))

    def test_no_system_headless(self):  # the systems' own headless programs are not in the archive
        for rel in (os.path.join("dist", "README.txt"), os.path.join(".github", "release-notes.md"), "README.md"):
            text = Path(os.path.join(ROOT, rel)).read_text(encoding="utf-8")
            for system in SYSTEMS:
                with self.subTest(doc=rel, system=system):
                    self.assertNotIn(NAMES.get(system, system) + "_headless", text)


if __name__ == "__main__":
    unittest.main()

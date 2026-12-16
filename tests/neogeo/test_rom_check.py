"""The Neo Geo ROM loader names the first missing chip (neogeo_rom_check)."""
import os
import subprocess
import tempfile
import unittest

from tests.games import ROOT, built

PROGRAM = os.path.join(os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build")),
                       "neogeo_rom_check.exe" if os.name == "nt" else "neogeo_rom_check")


@built(PROGRAM, "build neogeo_rom_check first")
class RomCheck(unittest.TestCase):
    def test_missing_chip(self):
        with tempfile.TemporaryDirectory() as empty:
            r = subprocess.run([PROGRAM, empty, "mslug"], capture_output=True, text=True)
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("mslug cslot1:maincpu 201-p1.p1: missing or damaged chip", r.stderr.splitlines())


if __name__ == "__main__":
    unittest.main()

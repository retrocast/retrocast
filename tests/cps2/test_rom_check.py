"""The CPS-2 ROM loader names the first missing chip (cps2_headless)."""
import os
import subprocess
import tempfile
import unittest

from tests.games import ROOT, built

PROGRAM = os.path.join(os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build")),
                       "cps2_headless.exe" if os.name == "nt" else "cps2_headless")


@built(PROGRAM, "build cps2_headless first")
class RomCheck(unittest.TestCase):
    def test_missing_chip(self):
        with tempfile.TemporaryDirectory() as empty:
            r = subprocess.run([PROGRAM, empty, "ssf2u"], capture_output=True, text=True)
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("ssf2u maincpu ssfu.03a: missing or damaged chip", r.stderr.splitlines())


if __name__ == "__main__":
    unittest.main()

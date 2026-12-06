"""Game Boy against two hardware-verified suites in the c-sp/game-boy-test-roms
collection (tests/fetch_test_roms.py fetch_gb_test_roms):

- Gambatte's tests (tools/reference/gb_gambatte.py): about 4,700 checks of
  what a DMG and a Color (CPU CGB C) showed after 15 frames.
- SameSuite: 78 ROMs, mostly sound, made for CPU CGB E; they report with
  mooneye's LD B,B and registers 3 5 8 13 21 34.

Most of both still fail; the counts below are what ours passes now and may
only go up (SameBoy, through the same harness: Gambatte 1,544 DMG and 2,643
Color).
"""
import os
import subprocess
import unittest
from concurrent.futures import ThreadPoolExecutor

from tests.fetch_test_roms import fetch_gb_test_roms
from tests.games import ROOT, built
from tools.reference.gb_gambatte import results

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
RUNNER = os.path.join(BUILD, "gb_headless" + (".exe" if os.name == "nt" else ""))
GAMBATTE = {"dmg08": 1335, "cgb04c": 2153}  # of 1,651 and 3,023
SAME_SUITE = 20  # of 78


@built(RUNNER, "build gb_headless first")
class TestHardwareSuites(unittest.TestCase):
    def test_gambatte(self):
        res = results(os.path.abspath(RUNNER), fetch_gb_test_roms(), jobs=os.cpu_count() or 4)
        for model, floor in GAMBATTE.items():
            with self.subTest(model=model):
                self.assertGreaterEqual(sum(ok for (_, m), ok in res.items() if m == model), floor)

    def test_same_suite(self):
        base = os.path.join(fetch_gb_test_roms(), "same-suite")
        roms = sorted(os.path.join(d, f) for d, _, fs in os.walk(base) for f in fs if f.endswith(".gb"))
        run = lambda rom: subprocess.run([RUNNER, rom, "--frames", "600", "--model", "cgb-e"],
                                         capture_output=True, text=True, timeout=120).stdout.strip().endswith("result: passed")
        with ThreadPoolExecutor(os.cpu_count() or 4) as ex:
            self.assertGreaterEqual(sum(ex.map(run, roms)), SAME_SUITE)


if __name__ == "__main__":
    unittest.main()

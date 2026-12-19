"""The MSX Z80 recompiler against the interpreter, in lockstep.

CI: the Master System's ROM of random legal Z80 instructions
(systems/mastersystem/tests/random_rom.c) as a plain MSX cartridge, started
by a stand-in BIOS (systems/msx/tests/boot_bios.c): msxtest_random, all of
it recompiled, 600 frames in lockstep with the interpreter. Locally, games
recompiled with msxrecomp can be diffed the same way:
  build/NAME_headless game.rom --bios BIOS --diff --coverage
"""
import os
import re
import subprocess
import unittest

from tests.games import ROOT, built

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
EXE = ".exe" if os.name == "nt" else ""
RUNNER = os.path.join(BUILD, "msxtest_random_headless" + EXE)
ROM = os.path.join(BUILD, "gen", "msxtest_random.rom")
BIOS = os.path.join(BUILD, "gen", "msx_boot.rom")


@built(RUNNER, "build the MSX recompiler and its test ROM first")
class TestRecompiledRandom(unittest.TestCase):
    def test_lockstep(self):
        r = subprocess.run([RUNNER, ROM, "--bios", BIOS, "--frames", "600", "--diff", "--coverage"],
                           capture_output=True, text=True, timeout=180)
        self.assertIn("diff: 600 frames, no difference", r.stdout, r.stdout + r.stderr)
        share = float(re.search(r"coverage: ([\d.]+)%", r.stdout).group(1))
        self.assertGreaterEqual(share, 99.9, r.stdout)  # the stand-in BIOS and instructions across 8 KB windows run interpreted

    def test_built_in_rom(self):  # no path: the ROM inside the program
        r = subprocess.run([RUNNER, "--bios", BIOS, "--frames", "10", "--diff"], capture_output=True, text=True, timeout=180)
        self.assertIn("diff: 10 frames, no difference", r.stdout, r.stdout + r.stderr)


if __name__ == "__main__":
    unittest.main()

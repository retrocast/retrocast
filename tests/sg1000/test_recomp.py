"""The SG-1000 Z80 recompiler against the interpreter, in lockstep.

CI: a ROM of random legal Z80 instructions made at build time
(systems/mastersystem/tests/random_rom.c, as an SG-1000 cartridge: sgtest_random: every opcode
table but DD CB / FD CB, memory writes, conditional branches), all of it
recompiled, 600 frames in lockstep with the interpreter. Locally, games
recompiled with sgrecomp can be diffed the same way:
  build/NAME_headless game.sg --diff --coverage (a ColecoVision game with --bios)
"""
import os
import re
import subprocess
import unittest

from tests.games import ROOT, built

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
EXE = ".exe" if os.name == "nt" else ""
RUNNER = os.path.join(BUILD, "sgtest_random_headless" + EXE)
ROM = os.path.join(BUILD, "gen", "sgtest_random.sg")


@built(RUNNER, "build the SG-1000 recompiler and its test ROM first")
class TestRecompiledRandom(unittest.TestCase):
    def test_lockstep(self):
        r = subprocess.run([RUNNER, ROM, "--frames", "600", "--diff", "--coverage"],
                           capture_output=True, text=True, timeout=180)
        self.assertIn("diff: 600 frames, no difference", r.stdout, r.stdout + r.stderr)
        share = float(re.search(r"coverage: ([\d.]+)%", r.stdout).group(1))
        self.assertEqual(share, 100.0, r.stdout)

    def test_built_in_rom(self):  # no path: the ROM inside the program
        r = subprocess.run([RUNNER, "--frames", "10", "--diff"], capture_output=True, text=True, timeout=180)
        self.assertIn("diff: 10 frames, no difference", r.stdout, r.stdout + r.stderr)

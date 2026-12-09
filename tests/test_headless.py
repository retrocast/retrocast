"""retrocast_headless (core/frontend/headless_main.c): the systems' window code
without a window. It must run a game as the system's own headless program
does (the same picture), and refuse what it can't do."""
import os
import subprocess
import tempfile
import unittest

from tests.games import built
from tests.nes.test_apu import make_rom, sta
from tests.nes.test_cpu import BUILD

EXE = ".exe" if os.name == "nt" else ""
UNIFIED = os.path.join(BUILD, "retrocast_headless" + EXE)
NES = os.path.join(BUILD, "nes_headless" + EXE)


@built(UNIFIED, "built with the window (FRONTEND=ON)")
class Headless(unittest.TestCase):
    def setUp(self):
        d = tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        self.rom = os.path.join(d.name, "red.nes")  # the backdrop colour set to red ($16), then a loop
        with open(self.rom, "wb") as f:
            f.write(make_rom(sta(0x2006, 0x3F) + sta(0x2006, 0x00) + sta(0x2007, 0x16)))
        if "not a system" in self.run_it(self.rom, "--system", "nes").stderr:
            self.skipTest("this build has no NES")

    def run_it(self, *args):
        return subprocess.run([UNIFIED, *args], capture_output=True, text=True, timeout=120)

    @unittest.skipUnless(os.path.exists(NES), "nes_headless not built")
    def test_same_picture_as_nes_headless(self):
        with tempfile.TemporaryDirectory() as d:
            a, b = os.path.join(d, "a.ppm"), os.path.join(d, "b.ppm")
            r = self.run_it(self.rom, "--frames", "60", "--ppm", a)
            self.assertEqual(r.returncode, 0, r.stderr)
            self.assertIn("system=nes frames=60", r.stdout)
            subprocess.run([NES, self.rom, "--frames", "60", "--ppm", b], check=True, capture_output=True, timeout=120)
            with open(a, "rb") as fa, open(b, "rb") as fb:
                self.assertEqual(fa.read(), fb.read())

    def test_refuses(self):
        self.assertEqual(self.run_it(self.rom, "--set", "no_such_key=1").returncode, 2)
        self.assertEqual(self.run_it(self.rom, "--system", "nope").returncode, 2)
        self.assertEqual(self.run_it(self.rom, "--bogus", "1").returncode, 2)
        self.assertEqual(self.run_it().returncode, 2)

    def test_state_round_trip(self):  # save at 30, load and run 30 more: the picture of 60 straight frames
        with tempfile.TemporaryDirectory() as d:
            st, a, b = (os.path.join(d, n) for n in ("s.state", "a.ppm", "b.ppm"))
            self.assertEqual(self.run_it(self.rom, "--frames", "30", "--save", st).returncode, 0)
            self.assertEqual(self.run_it(self.rom, "--frames", "30", "--load", st, "--ppm", a).returncode, 0)
            self.assertEqual(self.run_it(self.rom, "--frames", "60", "--ppm", b).returncode, 0)
            with open(a, "rb") as fa, open(b, "rb") as fb:
                self.assertEqual(fa.read(), fb.read())


if __name__ == "__main__":
    unittest.main()

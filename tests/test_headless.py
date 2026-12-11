"""retrocast --headless (core/frontend/headless_main.c): the systems' window code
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
UNIFIED = os.path.join(BUILD, "retrocast" + EXE)
NES = os.path.join(BUILD, "nes_headless" + EXE)


@built(UNIFIED, "retrocast (a FRONTEND build with a system)")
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
        return subprocess.run([UNIFIED, "--headless", *args], capture_output=True, text=True, timeout=120)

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

    @unittest.skipUnless(os.path.exists(NES), "nes_headless not built")
    def test_play_and_press_as_nes_headless(self):  # the same scripted input: the same picture on every frame tried
        pads = os.path.join(os.path.dirname(self.rom), "pads.nes")
        with open(pads, "wb") as f:  # pad 1's buttons, read over and over, as the backdrop colour
            f.write(make_rom([0xA9, 1, 0x8D, 0x16, 0x40, 0xA9, 0, 0x8D, 0x16, 0x40, 0x85, 0x00, 0xA2, 8,
                              0xAD, 0x16, 0x40, 0x4A, 0x26, 0x00, 0xCA, 0xD0, 0xF7]  # ROL the 8 bits into $00
                             + sta(0x2006, 0x3F) + sta(0x2006, 0x00)
                             + [0xA5, 0x00, 0x29, 0x3F, 0x8D, 0x07, 0x20, 0x4C, 0x00, 0xC0]))
        with tempfile.TemporaryDirectory() as d:
            a, b = os.path.join(d, "a.ppm"), os.path.join(d, "b.ppm")
            seen = set()
            for frames, inputs in [(303, ["--play", "1"]), (1000, ["--play", "1"]), (2000, ["--play", "7"]),
                                   (52, ["--press", "50:81"])]:
                with self.subTest(frames=frames, inputs=inputs):
                    r = self.run_it(pads, "--frames", str(frames), "--ppm", a, *inputs)
                    self.assertEqual(r.returncode, 0, r.stderr)
                    subprocess.run([NES, pads, "--frames", str(frames), "--ppm", b, *inputs],
                                   check=True, capture_output=True, timeout=120)
                    with open(a, "rb") as fa, open(b, "rb") as fb:
                        picture = fa.read()
                        self.assertEqual(picture, fb.read())
                    seen.add(picture)
            self.assertGreater(len(seen), 2)  # the input reached the picture

    def test_refuses(self):
        self.assertEqual(self.run_it(self.rom, "--set", "no_such_key=1").returncode, 2)
        self.assertEqual(self.run_it(self.rom, "--system", "nope").returncode, 2)
        self.assertEqual(self.run_it(self.rom, "--bogus", "1").returncode, 2)
        self.assertEqual(self.run_it().returncode, 2)

    def test_mark_iii_cartridge_as_md(self):  # a Master System game on a Mega Drive cartridge runs in Mark III mode
        rom = bytearray(0x8000)
        rom[0:3] = b"\x18\xfe\x00"  # Z80: JR -2
        rom[0x7FF0:0x7FF8] = b"TMR SEGA"
        rom[0x7FFF] = 0x4C  # region 4 (export Master System), 32 KB
        path = os.path.join(os.path.dirname(self.rom), "mark3.md")
        with open(path, "wb") as f:
            f.write(rom)
        if "system=sms" not in self.run_it(path, "--frames", "1").stdout:
            self.skipTest("this build has no Master System")
        r = self.run_it(path, "--system", "md", "--frames", "2")
        if "not a system" in r.stderr:
            self.skipTest("this build has no Mega Drive")
        self.assertIn("system=sms", r.stdout)

    def test_state_round_trip(self):  # save at 30, load and run 30 more: the picture of 60 straight frames
        with tempfile.TemporaryDirectory() as d:
            st, a, b = (os.path.join(d, n) for n in ("s.state", "a.ppm", "b.ppm"))
            self.assertEqual(self.run_it(self.rom, "--frames", "30", "--save", st).returncode, 0)
            self.assertEqual(self.run_it(self.rom, "--frames", "30", "--load", st, "--ppm", a).returncode, 0)
            self.assertEqual(self.run_it(self.rom, "--frames", "60", "--ppm", b).returncode, 0)
            with open(a, "rb") as fa, open(b, "rb") as fb:
                self.assertEqual(fa.read(), fb.read())


    def test_state_is_a_picture(self):  # a PNG of the visible picture, the state in a chunk viewers skip
        try:
            from PIL import Image, ImageChops
        except ImportError:
            self.skipTest("no Pillow")
        with tempfile.TemporaryDirectory() as d:
            st, ppm = os.path.join(d, "s.state.png"), os.path.join(d, "a.ppm")
            self.assertEqual(self.run_it(self.rom, "--frames", "30", "--save", st, "--ppm", ppm).returncode, 0)
            with open(st, "rb") as f:
                self.assertIn(b"rcSt", f.read())
            with Image.open(st) as png, Image.open(ppm) as whole:
                w, h = png.size
                self.assertGreater(w * h, 1)
                left, top = (whole.width - w) // 2, (whole.height - h) // 2
                crop = whole.convert("RGB").crop((left, top, left + w, top + h))
                self.assertIsNone(ImageChops.difference(png.convert("RGB"), crop).getbbox())


if __name__ == "__main__":
    unittest.main()

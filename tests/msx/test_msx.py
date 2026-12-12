"""MSX1: the machine's self-checks (systems/msx/tests/msx_tests.c), a boot
test on real games, and ZEXDOC/ZEXALL.

Needs the C build (-DSYSTEMS=msx -DTESTS=ON). The boot test needs a BIOS in
$MSX_BIOS (C-BIOS's main ROM, or main and logo joined) and the set (.zip
files) in roms/Microsoft - MSX or $MSX_ROMS_DIR; each sample game plays 900
frames with scripted input and must end on a picture of several colours.
ZEXDOC and ZEXALL run as CP/M programs from $ZEXALL_DIR (zexdoc.com,
zexall.com): every one of their 67 tests must pass. It takes about a minute.
Each skips without its files.
"""
import os
import re
import shutil
import subprocess
import tempfile
import unittest
import zipfile

from tests.games import ROOT, built

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
EXE = ".exe" if os.name == "nt" else ""
TESTS = os.path.join(BUILD, "msx_tests" + EXE)
RUNNER = os.path.join(BUILD, "msx_headless" + EXE)
RETROCAST = os.path.join(BUILD, "retrocast" + EXE)
SET = os.environ.get("MSX_ROMS_DIR", os.path.join(ROOT, "roms", "Microsoft - MSX"))
BIOS = os.environ.get("MSX_BIOS", "")
SAMPLE = ("Road Fighter (Japan) (Alt).zip", "Gradius (Japan) (Wii U Virtual Console).zip", "Nemesis 2 (Japan, Europe) (En) (Alt).zip")
ZEXALL = os.environ.get("ZEXALL_DIR", "")


def round_trip(test, game):
    """Save at 300, load and run 300 more: the picture of 600 straight frames (retrocast)."""
    d = os.path.dirname(game)
    st, a, b = (os.path.join(d, n) for n in ("s.state.png", "a.ppm", "b.ppm"))
    for args in (("--frames", "300", "--save", st), ("--frames", "300", "--load", st, "--ppm", a), ("--frames", "600", "--ppm", b)):
        r = subprocess.run([RETROCAST, "--headless", game, *args], capture_output=True, text=True, timeout=120)
        test.assertEqual(r.returncode, 0, r.stdout + r.stderr)
    with open(a, "rb") as fa, open(b, "rb") as fb:
        test.assertEqual(fa.read(), fb.read())


@built(TESTS, "build with SYSTEMS=msx and TESTS=ON first")
class TestMachine(unittest.TestCase):
    def test_machine(self):
        r = subprocess.run([TESTS], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


@built(RUNNER, "build the MSX headless program first")
@unittest.skipUnless(os.path.isfile(BIOS) and os.path.isdir(SET), "set $MSX_BIOS and the MSX set first")
class TestBoot(unittest.TestCase):
    def test_sample_shows_a_picture(self):
        with tempfile.TemporaryDirectory() as d:
            for name in SAMPLE:
                path = os.path.join(SET, name)
                if not os.path.exists(path):
                    continue  # another revision of the set
                with self.subTest(game=name):
                    with zipfile.ZipFile(path) as z:
                        rom = z.extract(max(z.infolist(), key=lambda i: i.file_size), d)
                    r = subprocess.run([RUNNER, rom, "--bios", BIOS, "--frames", "900", "--play"], capture_output=True, text=True, timeout=120)
                    self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
                    self.assertGreaterEqual(int(re.search(r"colours=(\d+)", r.stdout).group(1)), 4)

    @built(RETROCAST, "retrocast (a FRONTEND build)")
    def test_state_round_trip(self):  # Nemesis 2: the SCC's state too
        with tempfile.TemporaryDirectory() as d:
            shutil.copy(BIOS, os.path.join(d, "msx.rom"))  # the name retrocast looks for
            with zipfile.ZipFile(os.path.join(SET, SAMPLE[2])) as z:
                round_trip(self, z.extract(max(z.infolist(), key=lambda i: i.file_size), d))

    def test_no_bios_is_refused(self):
        r = subprocess.run([RUNNER, os.path.join(SET, "missing.rom")], capture_output=True, text=True)
        self.assertNotEqual(r.returncode, 0)


@built(RUNNER, "build the MSX headless program first")
@unittest.skipUnless(os.path.isfile(os.path.join(ZEXALL, "zexall.com")), "set $ZEXALL_DIR first")
class TestZexall(unittest.TestCase):
    def test_every_instruction_test_passes(self):
        for name in ("zexdoc.com", "zexall.com"):
            with self.subTest(program=name):
                r = subprocess.run([RUNNER, os.path.join(ZEXALL, name), "--cpm"], capture_output=True, text=True, timeout=600)
                self.assertEqual(r.returncode, 0, r.stderr)
                self.assertEqual(r.stdout.count("OK"), 67, r.stdout)
                self.assertNotIn("ERROR", r.stdout)


if __name__ == "__main__":
    unittest.main()

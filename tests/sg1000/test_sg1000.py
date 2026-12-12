"""SG-1000 and ColecoVision: the machine's self-checks
(systems/sg1000/tests/sg_tests.c), and a boot test on real games.

Needs the C build (-DSYSTEMS=sg1000 -DTESTS=ON). The boot test needs the ROM
set (.zip files) in roms/Sega - SG-1000 or $SG1000_ROMS_DIR; it skips
without them. Each sample game plays 900 frames with scripted input and must
end on a picture of several colours: The Castle has 8 KB of RAM at $8000,
King's Valley (Taiwan) 8 KB at $2000. The ColecoVision's needs its set in
roms/Coleco - ColecoVision or $COLECO_ROMS_DIR, its BIOS included; each game
runs through the BIOS screen
to one of its own.
"""
import os
import re
import subprocess
import tempfile
import unittest
import zipfile

from tests.games import ROOT, built

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
EXE = ".exe" if os.name == "nt" else ""
TESTS = os.path.join(BUILD, "sg_tests" + EXE)
RUNNER = os.path.join(BUILD, "sg_headless" + EXE)
SET = os.environ.get("SG1000_ROMS_DIR", os.path.join(ROOT, "roms", "Sega - SG-1000"))
SAMPLE = (
    "Flicky (Japan) (Rev 1).zip",
    "Girl's Garden (Japan, Australia) (Ja).zip",
    "Castle, The (Japan).zip",
    "King's Valley (Taiwan) (Unl).zip",
)
COLECO_SET = os.environ.get("COLECO_ROMS_DIR", os.path.join(ROOT, "roms", "Coleco - ColecoVision"))
COLECO_BIOS = "[BIOS] ColecoVision (USA, Europe).zip"
COLECO_SAMPLE = ("Donkey Kong (USA).zip", "Venture (USA, Europe).zip", "Zaxxon (USA, Europe).zip")


def extract(path, d):
    with zipfile.ZipFile(path) as z:
        return z.extract(max(z.infolist(), key=lambda i: i.file_size), d)


def colours(test, cmd):
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
    test.assertEqual(r.returncode, 0, r.stdout + r.stderr)
    m = re.search(r"colours=(\d+)", r.stdout)
    test.assertIsNotNone(m, r.stdout)
    return int(m.group(1))


@built(TESTS, "build with SYSTEMS=sg1000 and TESTS=ON first")
class TestMachine(unittest.TestCase):
    def test_machine(self):
        r = subprocess.run([TESTS], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


@built(RUNNER, "build the SG-1000 headless program first")
@unittest.skipUnless(os.path.isdir(SET), "no SG-1000 set in " + SET)
class TestBoot(unittest.TestCase):
    def test_sample_shows_a_picture(self):
        with tempfile.TemporaryDirectory() as d:
            for name in SAMPLE:
                path = os.path.join(SET, name)
                if not os.path.exists(path):
                    continue  # another revision of the set
                with self.subTest(game=name):
                    self.assertGreaterEqual(colours(self, [RUNNER, extract(path, d), "--frames", "900", "--play"]), 4)


@built(RUNNER, "build the SG-1000 headless program first")
@unittest.skipUnless(os.path.exists(os.path.join(COLECO_SET, COLECO_BIOS)), "no ColecoVision set with its BIOS in " + COLECO_SET)
class TestColecoBoot(unittest.TestCase):
    def test_sample_shows_a_picture(self):
        with tempfile.TemporaryDirectory() as d:
            bios = extract(os.path.join(COLECO_SET, COLECO_BIOS), d)
            for name in COLECO_SAMPLE:
                path = os.path.join(COLECO_SET, name)
                if not os.path.exists(path):
                    continue
                with self.subTest(game=name):
                    rom, shots = extract(path, d), [os.path.join(d, "300.ppm"), os.path.join(d, "1200.ppm")]
                    self.assertGreaterEqual(colours(self, [RUNNER, rom, "--bios", bios, "--frames", "1200", "--play",
                                                           "--ppm", shots[1]]), 4)
                    colours(self, [RUNNER, rom, "--bios", bios, "--frames", "300", "--ppm", shots[0]])
                    pictures = [open(f, "rb").read() for f in shots]
                    self.assertNotEqual(pictures[0], pictures[1], "still on the BIOS screen")
                    r = subprocess.run([RUNNER, rom], capture_output=True, text=True)
                    self.assertNotEqual(r.returncode, 0, "ran without its BIOS")


if __name__ == "__main__":
    unittest.main()

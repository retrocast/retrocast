"""SG-1000: the machine's self-checks (systems/sg1000/tests/sg_tests.c), and
a boot test on real games.

Needs the C build (-DSYSTEMS=sg1000 -DTESTS=ON). The boot test needs the ROM
set (.zip files) in roms/Sega - SG-1000 or $SG1000_ROMS_DIR; it skips
without them. Each sample game plays 900 frames with scripted input and must
end on a picture of several colours: The Castle has 8 KB of RAM at $8000,
King's Valley (Taiwan) 8 KB at $2000.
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
                with self.subTest(game=name), zipfile.ZipFile(path) as z:
                    member = max(z.infolist(), key=lambda i: i.file_size)
                    rom = z.extract(member, d)
                    r = subprocess.run([RUNNER, rom, "--frames", "900", "--play"],
                                       capture_output=True, text=True, timeout=120)
                    self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
                    m = re.search(r"colours=(\d+)", r.stdout)
                    self.assertIsNotNone(m, r.stdout)
                    self.assertGreaterEqual(int(m.group(1)), 4, r.stdout)


if __name__ == "__main__":
    unittest.main()

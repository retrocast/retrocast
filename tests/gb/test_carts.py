"""The Game Boy cartridge boards' C tests (systems/gb/tests/): Hudson's HuC1
and HuC3, the MBC7 and its EEPROM, the Pocket Camera and Bandai's TAMA5.
Each program exits 0 or fails an assert."""
import os
import subprocess
import unittest

from tests.games import ROOT, built

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
EXE = ".exe" if os.name == "nt" else ""


def program(name):
    return os.path.join(BUILD, name + EXE)


class TestCartridgeBoards(unittest.TestCase):
    def run_program(self, name):
        r = subprocess.run([program(name)], capture_output=True, text=True, timeout=300)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    @built(program("gb_hudson_tests"), "build with SYSTEMS=gb and TESTS=ON first")
    def test_hudson(self):
        self.run_program("gb_hudson_tests")

    @built(program("gb_mbc7_tests"), "build with SYSTEMS=gb and TESTS=ON first")
    def test_mbc7(self):
        self.run_program("gb_mbc7_tests")

    @built(program("gb_camera_tests"), "build with SYSTEMS=gb and TESTS=ON first")
    def test_camera(self):
        self.run_program("gb_camera_tests")

    @built(program("gb_tama5_tests"), "build with SYSTEMS=gb and TESTS=ON first")
    def test_tama5(self):
        self.run_program("gb_tama5_tests")


if __name__ == "__main__":
    unittest.main()

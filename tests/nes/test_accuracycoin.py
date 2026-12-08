"""AccuracyCoin (github.com/100thCoin/AccuracyCoin, commit a4807f1): 147
accuracy tests on one cartridge. Start on its first page runs them all; each
test leaves its result at $0400-$04FF: low bits 01 = pass, 10 = fail with the
error number above them (the ROM's README lists what each number checks).

Needs the C build (see tests/nes/test_cpu.py).
"""
import os
import re
import subprocess
import unittest

from tests.fetch_test_roms import fetch
from tests.nes.test_cpu import BUILD
from tests.games import built

RUNNER = os.path.join(BUILD, "nes_headless.exe" if os.name == "nt" else "nes_headless")


@built(RUNNER, "build the C runtime first (see tests/nes/test_cpu.py)")
class TestAccuracyCoin(unittest.TestCase):
    def test_all_pages(self):
        r = subprocess.run([RUNNER, fetch("AccuracyCoin.nes"), "--frames", "8000", "--press", "60:08",
                            "--peek", "400:256"], capture_output=True, text=True, timeout=600)
        got = {int(a, 16): int(v, 16) for a, v in re.findall(r"PEEK \$(\w+) = (\w+)", r.stdout)}
        failing = sorted("$%X = %02X" % (a, v) for a, v in got.items() if v & 3 == 2)
        passing = [a for a, v in got.items() if v & 3 == 1]
        self.assertEqual(failing, [], "failing (address = result; error number in bits 2-7)")
        self.assertEqual(len(passing), 147, "the run did not finish")


if __name__ == "__main__":
    unittest.main()

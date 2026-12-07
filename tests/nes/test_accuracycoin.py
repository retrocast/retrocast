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
# result address -> the test (its name in AccuracyCoin.asm) and its error number now.
# MESENCE: MesenCE 2.2.1 fails these too.
MESENCE = "fails in MesenCE 2.2.1 too"
PENDING = {
    0x458: "ArbitrarySpriteZero, error 2",
    0x45A: "MisalignedOAM_Behavior, error 1",
    0x45B: "Address2004_Behavior, error 4",
    0x45C: "APURegActivation, error 4",
    0x461: "IFlagLatency, error 14",
    0x46B: "DMABusConflict, error 2",
    0x478: "ImplicitDMAAbort, error 2",
    0x479: "ExplicitDMAAbort, error 2",
    0x47B: "OAM_Corruption, error 2",
    0x483: "StaleBGShiftRegisters, error 3",
    0x484: "Scanline0Sprites, error 2",
    0x486: "RenderingFlagBehavior, error 2",
    0x487: "BGSerialIn, error 2; " + MESENCE,
    0x48A: "Rendering2007Read, error 2",
    0x48C: "2004_Stress, error 2",
    0x48D: "2002FlagClearTiming, error 1",
    0x48E: "2007_Stress, error 2",
    0x48F: "StaleSpriteShiftRegs, error 3; " + MESENCE,
    0x490: "InternalDataBus, error 2",
    0x491: "ALERead, error 2; " + MESENCE,
    0x492: "HybridAddresses, error 2; " + MESENCE,
    0x493: "FrozenOAM2Inc, error 2; " + MESENCE,
    0x495: "MisalignedOAM2Addr, error 3",
    0x497: "DMCReloadTiming, error 1; " + MESENCE,
}


@built(RUNNER, "build the C runtime first (see tests/nes/test_cpu.py)")
class TestAccuracyCoin(unittest.TestCase):
    def test_all_pages(self):
        r = subprocess.run([RUNNER, fetch("AccuracyCoin.nes"), "--frames", "8000", "--press", "60:08",
                            "--peek", "400:256"], capture_output=True, text=True, timeout=600)
        got = {int(a, 16): int(v, 16) for a, v in re.findall(r"PEEK \$(\w+) = (\w+)", r.stdout)}
        failing = {a for a, v in got.items() if v & 3 == 2}
        passing = {a for a, v in got.items() if v & 3 == 1}
        self.assertGreaterEqual(len(passing) + len(failing), 140, "the run did not finish")
        self.assertEqual(sorted(hex(a) for a in failing - set(PENDING)), [], "newly failing")
        self.assertEqual(sorted(PENDING[a] for a in set(PENDING) & passing), [], "now passing: drop from PENDING")


if __name__ == "__main__":
    unittest.main()

"""Acid5200 (the 5200 part of Acid800 1.2, Altirra's test suite): 47 hardware
tests on one cartridge, run through atari5200_headless; the totals line it
prints at the end is read from screen RAM. Altirra 4.40 passes 46.

The real BIOS isn't ours to fetch, so a stand-in (bios()) boots the cartridge
and passes NMIs and IRQs through the BIOS's RAM vectors; with the real BIOS
the totals are the same.
"""
import os
import re
import subprocess
import tempfile
import unittest

from tests.fetch_test_roms import fetch_acid5200
from tests.games import ROOT, built

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
RUNNER = os.path.join(BUILD, "atari5200_headless.exe" if os.name == "nt" else "atari5200_headless")
PASSED = 18  # of 47: raise it when a fix passes more (systems/atari5200/docs/tests.md)


def bios():
    """2K at $F800: reset sets the RAM vectors ($0200 IRQ, $0202 VBI, $0204 VBI
    exit, $0206 DLI) and jumps through the cartridge's $BFFE. An NMI goes to the
    DLI or VBI vector with nothing pushed, as the 5200 BIOS (cpu_bugs reads the
    stack); the default VBI saves A, X, Y, counts the clock at $01-$02 and exits
    through $0204."""
    b = bytearray([0xFF] * 2048)

    def put(addr, code):
        b[addr - 0xF800:addr - 0xF800 + len(code)] = bytes(code)
    exit_, rti, vbi, nmi, irq = 0xF840, 0xF848, 0xF850, 0xF870, 0xF880
    put(exit_, [0x68, 0xA8, 0x68, 0xAA, 0x68, 0x40])                     # PLA TAY PLA TAX PLA RTI
    put(rti, [0x40])
    put(vbi, [0x48, 0x8A, 0x48, 0x98, 0x48, 0x8D, 0x0F, 0xD4,             # PHA TXA PHA TYA PHA; STA NMIRES
              0xE6, 0x02, 0xD0, 0x02, 0xE6, 0x01, 0x6C, 0x04, 0x02])     # INC $02; BNE; INC $01; JMP ($0204)
    put(nmi, [0x2C, 0x0F, 0xD4, 0x10, 0x03, 0x6C, 0x06, 0x02,             # BIT NMIST; BPL; JMP ($0206)
              0x6C, 0x02, 0x02])                                         # JMP ($0202)
    put(irq, [0x6C, 0x00, 0x02])                                         # JMP ($0200)
    reset = [0x78, 0xD8, 0xA2, 0xFF, 0x9A]                               # SEI CLD LDX #$FF TXS
    for vec, to in ((0x0200, rti), (0x0202, vbi), (0x0204, exit_), (0x0206, rti)):
        reset += [0xA9, to & 0xFF, 0x8D, vec & 0xFF, vec >> 8, 0xA9, to >> 8, 0x8D, (vec + 1) & 0xFF, vec >> 8]
    put(0xF800, reset + [0x6C, 0xFE, 0xBF])                              # JMP ($BFFE)
    put(0xFFFA, [nmi & 0xFF, nmi >> 8, 0x00, 0xF8, irq & 0xFF, irq >> 8])
    return bytes(b)


def screen(ram):
    """The text rows of the display list at its shadow pointer ($05/$06): Acid
    gives every row its own address."""
    def ch(c):
        c &= 0x7F
        return chr(c + 32) if c < 64 else chr(c - 64) if c < 96 else chr(c)
    pc, rows = ram[5] | ram[6] << 8, []
    for _ in range(64):
        op = ram[pc]
        if op == 0x41:
            break
        if op & 0x4F == 0x42:
            addr = ram[pc + 1] | ram[pc + 2] << 8
            rows.append("".join(ch(c) for c in ram[addr:addr + 40]).strip())
        pc += 3 if op & 0x40 else 1
    return rows


@built(RUNNER)
class TestAcid5200(unittest.TestCase):
    def test_suite(self):
        rom = fetch_acid5200()
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, "bios.bin"), "wb") as f:
                f.write(bios())
            with open(os.path.join(d, "snaps.txt"), "w") as f:
                f.write("snap 3600\n")
            subprocess.run([RUNNER, os.path.join(d, "bios.bin"), rom, "3600", "--script", os.path.join(d, "snaps.txt"),
                            "--snaps", d], check=True, capture_output=True, timeout=300)
            with open(os.path.join(d, "03600.ram"), "rb") as f:
                rows = screen(f.read())
        totals = next((re.findall(r"\d+", r) for r in rows if r.startswith("Passed:")), None)
        self.assertIsNotNone(totals, "the suite did not finish:\n" + "\n".join(rows))
        passed, failed, skipped = map(int, totals)
        self.assertEqual(passed + failed + skipped, 47)
        self.assertGreaterEqual(passed, PASSED, "\n".join(rows))


if __name__ == "__main__":
    unittest.main()

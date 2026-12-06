"""Game Boy PPU and save states: dmg-acid2 (background, window, objects, priorities, flips,
8x16, the 10-per-line limit) and cgb-acid2 (the same in CGB mode: map
attributes, palettes, VRAM bank 1, OAM-order priority) must match their
reference screenshots pixel for pixel; so must cgb-acid-hell (LCDC writes in
the middle of a line, a real device's photo). ROMs and screenshots from the
c-sp/game-boy-test-roms zip (tests/fetch_test_roms.py fetch_gb_test_roms)."""
import os
import struct
import subprocess
import tempfile
import unittest
import zlib

from tests.fetch_test_roms import fetch_gb_test_roms
from tests.gb.test_roms import RUNNER
from tests.games import built


def png_gray(path):
    """Rows of pixel values of a non-interlaced greyscale or paletted PNG
    (any bit depth up to 8): grey levels, or palette indices."""
    with open(path, "rb") as f:
        d = f.read()
    i, idat = 8, b""
    while i < len(d):
        n, t = struct.unpack(">I4s", d[i:i + 8])
        if t == b"IHDR":
            w, h, depth, ctype = struct.unpack(">IIBB", d[i + 8:i + 18])
            assert ctype in (0, 3) and depth <= 8, "greyscale or paletted only"
        elif t == b"IDAT":
            idat += d[i + 8:i + 8 + n]
        i += 12 + n
    raw, stride = zlib.decompress(idat), (w * depth + 7) // 8
    rows, prev, p = [], bytes(stride), 0
    for _ in range(h):
        kind, line = raw[p], bytearray(raw[p + 1:p + 1 + stride])
        p += 1 + stride
        for x in range(stride):  # filters: bytes per pixel is 1 below 8 bits
            a, b, c = (line[x - 1] if x else 0), prev[x], (prev[x - 1] if x else 0)
            if kind == 1: line[x] = (line[x] + a) & 255
            elif kind == 2: line[x] = (line[x] + b) & 255
            elif kind == 3: line[x] = (line[x] + (a + b) // 2) & 255
            elif kind == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        prev = bytes(line)
        rows.append([(line[x * depth // 8] >> (8 - depth - x * depth % 8)) & ((1 << depth) - 1) for x in range(w)])
    return rows


def png_rgb(path):
    """Rows of (r, g, b) of a paletted PNG."""
    with open(path, "rb") as f:
        d = f.read()
    i = d.index(b"PLTE") - 4
    n = struct.unpack(">I", d[i:i + 4])[0]
    pal = [tuple(d[i + 8 + k:i + 11 + k]) for k in range(0, n, 3)]
    return [[pal[v] for v in row] for row in png_gray(path)]


@built(RUNNER, "build gb_headless first")
class TestGbTiming(unittest.TestCase):
    def run_program(self, program, cgb=True):
        rom = bytearray(0x8000)
        rom[0x100:0x103] = bytes.fromhex("c3 50 01")  # JP $0150
        rom[0x143] = 0x80 if cgb else 0
        program += bytes.fromhex("e0 01 3e 81 e0 02 18 fe")  # Send A over serial.
        rom[0x150:0x150 + len(program)] = program
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "timing.gbc")
            with open(path, "wb") as f:
                f.write(rom)
            result = subprocess.run([RUNNER, path, "--frames", "3"],
                                    capture_output=True, text=True, timeout=10)
        return result.stdout.splitlines()[0]

    def test_ly_wraps_during_vblank(self):
        program = bytes.fromhex(
            "3e 40 e0 41 "        # Enable the LYC=0 STAT interrupt.
            "f0 44 fe 98 20 fa "  # Wait for LY = 152.
            "af e0 0f "           # Clear any earlier interrupt.
            "f0 44 b7 20 fb "     # Wait for LY = 0.
            "f0 41 e6 07 47 "     # Keep STAT mode and coincidence.
            "f0 0f e6 02 80 c6 30"  # Add the STAT interrupt flag and encode as ASCII.
        )
        for cgb, double_speed in ((False, False), (True, False), (True, True)):
            with self.subTest(cgb=cgb, double_speed=double_speed):
                switch_speed = bytes.fromhex("3e 01 e0 4d 10 00") if double_speed else b""
                self.assertEqual(self.run_program(switch_speed + program, cgb), "7")

    def test_stop_with_pending_interrupt_runs_padding_byte(self):
        program = bytes.fromhex(
            "f3 3e 01 ea ff ff e0 0f "  # DI, then set VBlank in IE and IF.
            "e0 4d 3e 41 10 3c"       # Arm KEY1, load 'A', STOP, INC A.
        )
        self.assertEqual(self.run_program(program), "B")

    def test_mode3_wx_write_delays_hblank_stat_interrupt(self):
        setup = bytes.fromhex(
            "f3 af e0 40 e0 0f "  # Disable LCD and clear IF.
            "e0 4a e0 43 "        # WY and SCX are zero.
            "3e ff e0 45 e0 4b "  # Keep LYC and WX out of range.
            "3e 08 e0 41 "        # Enable only the HBlank STAT source.
            "3e b1 e0 40"         # Start a new LCD frame with window enabled.
        )
        report_if = bytes.fromhex("f0 0f e6 02 c6 30")
        for cgb in (False, True):
            for wx, delay, expected in ((255, 31, "2"), (80, 31, "0"), (80, 33, "2")):
                with self.subTest(cgb=cgb, wx=wx, delay=delay):
                    write_wx = bytes((0x3E, wx, 0xE0, 0x4B))
                    program = setup + bytes(24) + write_wx + bytes(delay) + report_if
                    self.assertEqual(self.run_program(program, cgb), expected)

    def test_dmg_wx_zero_with_fine_scroll_delays_hblank(self):
        setup = bytes.fromhex(
            "f3 af e0 40 e0 4a e0 4b "  # LCD off, WY and WX zero.
            "3e 03 e0 43 "              # SCX fine scroll of three pixels.
            "3e b1 e0 40"              # LCD on, window enabled.
        )
        report_mode = bytes.fromhex("f0 41 e6 03 c6 30")
        for delay, expected in ((62, "3"), (63, "0")):
            with self.subTest(delay=delay):
                self.assertEqual(self.run_program(setup + bytes(delay) + report_mode, False),
                                 expected)

    def test_dmg_window_delays_hblank_with_background_disabled(self):
        setup = bytes.fromhex(
            "f3 af e0 40 e0 4a "  # LCD off, WY zero.
            "3e 50 e0 4b"         # WX=80, away from the screen edges.
        )
        report_mode = bytes.fromhex("f0 41 e6 03 c6 30")
        for lcdc, expected in ((0xB0, "3"), (0xB1, "3"), (0x90, "0")):
            with self.subTest(lcdc=lcdc):
                lcd_on = bytes((0x3E, lcdc, 0xE0, 0x40))
                self.assertEqual(self.run_program(setup + lcd_on + bytes(60) + report_mode,
                                                  False), expected)

    def test_vram_access_after_boot(self):
        # The delay puts the VRAM write in mode 3 if startup begins at line 0.
        program = bytes(16) + bytes.fromhex("3e 42 ea 00 80 fa 00 80")
        self.assertEqual(self.run_program(program), "B")


@built(RUNNER, "build gb_headless first")
class TestDmgAcid2(unittest.TestCase):
    def test_matches_reference(self):
        base = os.path.join(fetch_gb_test_roms(), "dmg-acid2")
        ref = png_gray(os.path.join(base, "dmg-acid2-dmg.png"))  # 2-bit: 0 black .. 3 white
        with tempfile.TemporaryDirectory() as tmp:
            out = os.path.join(tmp, "frame.pgm")
            subprocess.run([RUNNER, os.path.join(base, "dmg-acid2.gb"), "--frames", "120", "--pgm", out],
                           capture_output=True, check=False)
            with open(out, "rb") as f:
                pix = f.read().split(b"\n", 3)[3]
        ours = [[pix[y * 160 + x] // 85 for x in range(160)] for y in range(144)]
        bad = [(x, y) for y in range(144) for x in range(160) if ours[y][x] != ref[y][x]]
        self.assertEqual(len(bad), 0, f"{len(bad)} pixels differ, first at {bad[:5]}")


@built(RUNNER, "build gb_headless first")
class TestCgbAcid2(unittest.TestCase):
    def test_matches_reference(self):
        base = os.path.join(fetch_gb_test_roms(), "cgb-acid2")
        ref = png_rgb(os.path.join(base, "cgb-acid2.png"))
        with tempfile.TemporaryDirectory() as tmp:
            out = os.path.join(tmp, "frame.ppm")
            subprocess.run([RUNNER, os.path.join(base, "cgb-acid2.gbc"), "--frames", "120", "--ppm", out],
                           capture_output=True, check=False)
            with open(out, "rb") as f:
                pix = f.read().split(b"\n", 3)[3]
        bad = [(x, y) for y in range(144) for x in range(160)
               if tuple(pix[(y * 160 + x) * 3:(y * 160 + x) * 3 + 3]) != ref[y][x]]
        self.assertEqual(len(bad), 0, f"{len(bad)} pixels differ, first at {bad[:5]}")


@built(RUNNER, "build gb_headless first")
class TestCgbAcidHell(unittest.TestCase):
    def test_matches_reference(self):
        base = os.path.join(fetch_gb_test_roms(), "cgb-acid-hell")
        ref = png_rgb(os.path.join(base, "cgb-acid-hell.png"))
        with tempfile.TemporaryDirectory() as tmp:
            out = os.path.join(tmp, "frame.ppm")
            subprocess.run([RUNNER, os.path.join(base, "cgb-acid-hell.gbc"), "--frames", "120", "--ppm", out],
                           capture_output=True, check=False)
            with open(out, "rb") as f:
                pix = f.read().split(b"\n", 3)[3]
        bad = [(x, y) for y in range(144) for x in range(160)
               if tuple(pix[(y * 160 + x) * 3:(y * 160 + x) * 3 + 3]) != ref[y][x]]
        self.assertEqual(len(bad), 0, f"{len(bad)} pixels differ, first at {bad[:5]}")


@built(RUNNER, "build gb_headless first")
class TestGbStates(unittest.TestCase):
    def test_save_load_continues_identically(self):
        """Running 600 frames straight, or saving at 300, loading and running
        300 more, ends on the same picture (a ROM whose screen keeps changing)."""
        rom = os.path.join(fetch_gb_test_roms(), "blargg", "cpu_instrs", "cpu_instrs.gb")
        with tempfile.TemporaryDirectory() as tmp:
            st, a, b, c = (os.path.join(tmp, n) for n in ("s.state", "a.pgm", "b.pgm", "c.pgm"))
            subprocess.run([RUNNER, rom, "--frames", "600", "--state-at", "300", st, "--pgm", a], capture_output=True)
            subprocess.run([RUNNER, rom, "--load-state", st, "--frames", "300", "--pgm", b], capture_output=True)
            subprocess.run([RUNNER, rom, "--frames", "300", "--pgm", c], capture_output=True)
            with open(a, "rb") as f, open(b, "rb") as g, open(c, "rb") as h:
                straight, resumed, halfway = f.read(), g.read(), h.read()
        self.assertEqual(straight, resumed)
        self.assertNotEqual(straight, halfway, "the screen should change between frame 300 and 600")


if __name__ == "__main__":
    unittest.main()

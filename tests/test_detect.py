"""Which system a file is for, from its bytes (core/detect.h): the C
detectors (system_detect, as retrocast picks the system) and the CMake rules
for the ROMS list (cmake/detect_system.cmake) on the same made-up files; both
must give the same answer."""
from pathlib import Path
import io
import os
import shutil
import struct
import subprocess
import tempfile
import unittest
import zipfile

from tests.games import ROOT, built

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
EXE = ".exe" if os.name == "nt" else ""
RUNNER = os.path.join(BUILD, "system_detect" + EXE)
CMAKE_ID = {"nes": "nes", "gb": "gb", "genesis": "md", "atari2600": "a26", "mastersystem": "sms", "gamegear": "gg", "cps1": "cps1", "pce": "pce", "atari7800": "a78", "atari5200": "a52",
            "sg1000": "sg", "colecovision": "col", "msx": "msx", "snes": "snes", "n64": "n64"}
LOGO = bytes.fromhex("ceed6666cc0d000b03730083000c000d0008111f8889000edccc6ee6ddddd999"
                     "bbbb67636e0eecccdddc999fbbb9333e")


def gb(checksum_ok=True):
    rom = bytearray(0x8000)
    rom[0x104:0x134] = LOGO
    rom[0x134:0x13F] = b"TEST"
    x = 0
    for b in rom[0x134:0x14D]:
        x = (x - b - 1) & 0xFF
    rom[0x14D] = x if checksum_ok else x ^ 1
    return bytes(rom)


def genesis(sega=b"SEGA MEGA DRIVE "):
    rom = bytearray(0x400)
    rom[0x100:0x100 + len(sega)] = sega
    return bytes(rom)


def atari(size=4096, vector_ok=True):
    rom = bytearray(size)
    rom[-3] = 0xF0 if vector_ok else 0x00  # reset vector's high byte: $Fxxx is in $1000-$1FFF
    return bytes(rom)


def sms(header=True, region=0x4):
    rom = bytearray(0x8000)
    if header:
        rom[0x7FF0:0x7FF8] = b"TMR SEGA"
        rom[0x7FFF] = region << 4 | 0xC
    return bytes(rom)


def gg(region=0x6):
    rom = bytearray(0x8000)
    rom[0x7FF0:0x7FF8] = b"TMR SEGA"
    rom[0x7FFF] = region << 4 | 0xC
    return bytes(rom)


def pce(vector=0xE0, header=0, banks=32):
    rom = bytearray(header + banks * 0x2000)
    rom[header + 0x1FFF] = vector
    return bytes(rom)


def a78():
    rom = bytearray(128 + 4096)
    rom[1:10] = b"ATARI7800"
    rom[49:53] = (4096).to_bytes(4, "big")
    return bytes(rom)


def car(mapper):
    return b"CART" + mapper.to_bytes(4, "big") + bytes(8 + 4096)


def nes():
    return b"NES\x1a\x01\x01" + bytes(10) + bytes(0x4000 + 0x2000)


def both_headers():  # an iNES header and "SEGA" at $100: two sure answers
    rom = bytearray(nes()[:0x600])
    rom[0x100:0x104] = b"SEGA"
    return bytes(rom)


def zipped():
    b = io.BytesIO()
    with zipfile.ZipFile(b, "w") as z:
        z.writestr("game.bin", bytes(range(256)) * 64)
    return b.getvalue()


CASES = [  # file name, bytes, expected id (None: refused)
    ("other.zip", zipped(), None),  # a zip of no CPS-1 game
    ("game.nes", nes(), "nes"),
    ("disk.fds", b"FDS\x1a\x01" + bytes(11) + bytes(65500), "nes"),
    ("raw.fds", b"\x01*NINTENDO-HVC*" + bytes(65500), "nes"),
    ("game.gb", gb(), "gb"),
    ("game.gbc", gb(), "gb"),
    ("no_extension", gb(), "gb"),
    ("hacked.gb", gb(checksum_ok=False), "gb"),  # logo only: 70, + the extension
    ("game.md", genesis(), "md"),
    ("game.bin", genesis(b" SEGA GENESIS"), "md"),
    ("game.sms", sms(), "sms"),
    ("no_extension_sms", sms(), "sms"),
    ("japan.sms", sms(header=False), "sms"),  # no header: weak, the extension decides
    ("japan.bin", sms(header=False), None),
    ("game.gg", gg(), "gg"),
    ("game.sms", gg(), "gg"),  # the region nibble decides, not the extension
    ("no_extension_gg", gg(region=0x5), "gg"),
    ("game.a26", atari(), "a26"),
    ("bank.a26", atari(8192, vector_ok=False), "a26"),  # weak, the extension decides
    ("game.bin", atari(2048), None),  # weak: without .a26 (or --system) no system is picked
    ("game.pce", pce(), "pce"),
    ("game.sgx", pce(), "pce"),
    ("GAME.PCE", pce(), "pce"),
    ("reversed.pce", pce(vector=0x07), "pce"),  # $E0 with its bits reversed
    ("copier.pce", pce(header=512), "pce"),
    ("sf2.pce", pce(banks=320), "pce"),  # 2.5 MB
    ("vector.pce", pce(vector=0x80), None),
    ("huge.pce", pce(banks=513), None),
    ("odd.pce", pce()[:-1], None),
    ("game.bin", pce(), None),  # weak: .pce or --system
    ("game.sms", pce(banks=4), "sms"),
    ("signed.bin", a78(), "a78"),
    ("raw.a78", bytes(4096), "a78"),
    ("headerless.bin", bytes(16384 - 8) + bytes([0xff, 0xc7]) + bytes(6), "a78"),  # No-Intro's 7800 dumps
    ("not7800.bin", bytes(16384 - 8) + bytes([0xff, 0x37]) + bytes(6), None),  # signed from $3000: no
    ("banked.a78", bytes(131072), "a78"),
    ("odd.a78", bytes(4095), None),
    ("raw.a52", bytes(4096), "a52"),
    ("raw.5200", bytes(40960), "a52"),
    ("supported.car", car(20), "a52"),
    ("unsupported.car", car(255), None),
    ("both.nes", both_headers(), "nes"),  # two sure answers, the extension decides
    ("both.rom", both_headers(), None),  # two sure answers, nothing decides: --system
    ("random.bin", bytes(range(256)) * 5, None),
    ("odd.a26", atari(3000), None),  # not a cartridge size
    ("tiny.nes", b"NES", None),
]

AB = b"AB\x10\x40" + bytes(0x8000 - 4)
SG_MSX_CASES = [
    ("game.sg", bytes(0x8000), "sg"),
    ("game.bin", bytes(0x8000), None),
    ("taiwan.sg", AB, "sg"),  # an MSX port keeping its header
    ("tank.sg", bytes(0x4000) + AB[:0x4000], "sg"),  # its header at 16 KB
    ("game.rom", AB, "msx"),
    ("game.bin", AB, "msx"),
    ("big.rom", AB + bytes(0x18000), "msx"),  # 128 KB: no SG-1000 cartridge
    ("game.col", b"\x55\xaa" + bytes(0x4000 - 2), "col"),
]


def snes(hirom=False, checksum=True, copier=False, title=b"RETROCAST TEST GAME  ", board=None):
    """A 64 KB cartridge with its header where the board puts it."""
    rom = bytearray(0x10000)
    h = 0xFFC0 if hirom else 0x7FC0
    rom[h + 21], rom[h + 23] = 0x21 if hirom else 0x20, 6
    rom[h:h + len(title)] = title
    if board:
        rom[h + 21:h + 23] = board  # map mode and chips
    rom[h + 60:h + 62] = b"\x00\x80"
    rom[0x8000 if hirom else 0] = 0x78  # SEI
    if checksum:
        rom[h + 28:h + 32] = b"\xcb\xed\x34\x12"  # complement $EDCB, then checksum $1234
    return (bytes(512) if copier else b"") + bytes(rom)


def zipped(name, data):
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w") as z:
        z.writestr(name, data, zipfile.ZIP_DEFLATED)
    return out.getvalue()


SNES_CASES = [
    ("game.sfc", snes(), "snes"),
    ("game.sfc", snes(hirom=True), "snes"),
    ("game.smc", snes(copier=True), "snes"),
    ("game.sfc", snes(checksum=False), "snes"),  # a valid map, size and region: weaker, still SNES
    ("game.zip", zipped("game.sfc", snes(hirom=True)), "snes"),
    ("unlabelled.bin", snes(checksum=False, title=b"CONTRA3 THE ALIEN WARS"), "snes"),
    ("game.smc", snes(copier=True, title=b"CONTRA3 THE ALIEN WARS"), "snes"),
    ("game.zip", zipped("game.sfc", snes(title=b"CONTRA3 THE ALIEN WARS")), "snes"),
    ("game.sfc", snes(checksum=False, board=b"\x23\x35"), "snes"),  # SA-1
    ("game.smc", snes(copier=True, board=b"\x23\x34"), "snes"),
    ("game.sfc", snes(checksum=False, board=b"\x20\x13"), "snes"),  # Super FX
    ("game.sfc", snes(checksum=False, board=b"\x20\xf3"), "snes"),  # Cx4
    ("game.sfc", snes(checksum=False, board=b"\x32\x43"), "snes"),  # S-DD1
    ("ocean.sfc", snes(board=b"\x32\x45") + bytes(0x5F0000), "snes"),  # 6 MB, on this board only
    ("ocean.zip", zipped("ocean.sfc", snes(board=b"\x32\x45") + bytes(0x5F0000)), "snes"),
    ("ocean.sfc", snes() + bytes(0x5F0000), None),
    ("game.sfc", snes(checksum=False, board=b"\x23\x00"), None),
    ("game.sfc", snes(title=b"RETROCAST TEST GAME  S"), None),
    ("game.sfc", bytes(0x10000), None),
]


def chd(data):
    """A CHD, not packed, of one data track (2,048 bytes a sector)."""
    sectors = len(data) // 2048
    note = b"TRACK:1 TYPE:MODE1 SUBTYPE:NONE FRAMES:%d PREGAP:0 PGTYPE:MODE1 PGSUB:NONE POSTGAP:0\0" % sectors
    hunk, words = 2448, lambda n, *v: b"".join(x.to_bytes(n, "big") for x in v)
    first = 4  # the data's first hunk: the header, the map and the note come before
    head = b"MComprHD" + words(4, 124, 5, 0, 0, 0, 0) + words(8, sectors * hunk, 124, 1000) + words(4, hunk, hunk) + bytes(60)
    out = head + words(4, *range(first, first + sectors))
    out = out.ljust(1000, b"\0") + b"CHT2\x01" + words(3, len(note)) + bytes(8) + note
    return out.ljust(first * hunk, b"\0") + b"".join(data[i * 2048:(i + 1) * 2048] + bytes(400) for i in range(sectors))


N64_CASES = [(name, bytes.fromhex(word) + bytes(size - 4), want) for name, word, size, want in [
    ("game.z64", "80371240", 0x1000, "n64"),
    ("game.v64", "37804012", 0x2000, "n64"),
    ("game.n64", "40123780", 0x2000, "n64"),
    ("no_extension", "80371240", 0x100000, "n64"),
    ("game.z64", "80371241", 0x100001, None),
    ("short.z64", "80371240", 0x800, None),
]]


@built(RUNNER, "build system_detect first")
class TestDetect(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def write(self, i, name, data):
        d = os.path.join(self.tmp.name, str(i))
        os.makedirs(d, exist_ok=True)
        path = os.path.join(d, name)
        with open(path, "wb") as f:
            f.write(data)
        return path

    def test_c_detectors(self):
        built_ids = subprocess.run([RUNNER, "--systems"], capture_output=True, text=True).stdout.split()
        if not set(CMAKE_ID.values()).issubset(built_ids):
            self.skipTest("needs every system built (SYSTEMS), not " + " ".join(built_ids))
        for i, (name, data, want) in enumerate(CASES):
            with self.subTest(file=name, want=want):
                r = subprocess.run([RUNNER, self.write(i, name, data)], capture_output=True, text=True)
                if want is None:
                    self.assertEqual(r.returncode, 1, r.stdout)
                    self.assertIn("--system", r.stderr)
                else:
                    self.assertEqual((r.returncode, r.stdout.strip()), (0, want), r.stderr)

    def test_sg1000_and_msx(self):  # not in CASES: opt-in systems, absent from most builds
        built_ids = subprocess.run([RUNNER, "--systems"], capture_output=True, text=True).stdout.split()
        if not {"sg", "col", "msx"}.issubset(built_ids):
            self.skipTest("needs SYSTEMS=sg1000;msx")
        for i, (name, data, want) in enumerate(SG_MSX_CASES):
            with self.subTest(file=name, want=want):
                r = subprocess.run([RUNNER, self.write("sgmsx%d" % i, name, data)], capture_output=True, text=True)
                self.assertEqual((r.returncode, r.stdout.strip()), (1, "") if want is None else (0, want), r.stderr)

    def test_snes(self):  # not in CASES: opt-in, absent from most builds
        built_ids = subprocess.run([RUNNER, "--systems"], capture_output=True, text=True).stdout.split()
        if "snes" not in built_ids:
            self.skipTest("needs SYSTEMS=snes")
        for i, (name, data, want) in enumerate(SNES_CASES):
            with self.subTest(file=name, want=want):
                r = subprocess.run([RUNNER, self.write("snes%d" % i, name, data)], capture_output=True, text=True)
                self.assertEqual((r.returncode, r.stdout.strip()), (1, "") if want is None else (0, want), r.stderr)

    def test_n64(self):  # not in CASES: opt-in, absent from most builds
        built_ids = subprocess.run([RUNNER, "--systems"], capture_output=True, text=True).stdout.split()
        if "n64" not in built_ids:
            self.skipTest("needs SYSTEMS=n64")
        for i, (name, data, want) in enumerate(N64_CASES):
            with self.subTest(file=name, want=want):
                r = subprocess.run([RUNNER, self.write("n64%d" % i, name, data)], capture_output=True, text=True)
                self.assertEqual((r.returncode, r.stdout.strip()), (1, "") if want is None else (0, want), r.stderr)

    def test_discs(self):  # a .cue sheet: by its first data track, through the .bin files it names
        built_ids = subprocess.run([RUNNER, "--systems"], capture_output=True, text=True).stdout.split()
        if not {"pce", "md"}.issubset(built_ids):
            self.skipTest("needs SYSTEMS=pce;genesis")
        data = bytearray(20 * 2048)
        data[0x820:0x820 + 23] = b"PC Engine CD-ROM SYSTEM"
        sega = b"SEGADISCSYSTEM  ".ljust(20 * 2048, b"\0")
        track = '  TRACK %02d %s\n    INDEX 01 00:00:%02d\n'
        first = 'FILE "d.bin" BINARY\n' + track % (1, "MODE1/2048", 0)
        cooked = 'FILE "a.bin" BINARY\n' + track % (1, "AUDIO", 0) + 'FILE "d.bin" BINARY\n' + track % (2, "MODE1/2048", 0)
        for i, (name, sheet, d_bin, want) in enumerate([
                ("game.cue", cooked, bytes(data), "pce"),
                ("GAME.CUE", cooked, bytes(data), "pce"),
                ("sega.cue", first, sega, "md"),
                ("boot.cue", first, sega.replace(b"SEGADISCSYSTEM", b"SEGABOOTDISC  "), "md"),
                ("other.cue", cooked, bytes(len(data)), None),  # another system's
                ("audio.cue", 'FILE "a.bin" BINARY\n' + track % (1, "AUDIO", 0), b"", None),
                ("no_file.cue", cooked, None, None)]):
            path = self.write("disc%d" % i, name, sheet.encode())
            self.write("disc%d" % i, "a.bin", bytes(2352 * 75))
            if d_bin is not None:
                self.write("disc%d" % i, "d.bin", d_bin)
            with self.subTest(file=name, want=want):
                r = subprocess.run([RUNNER, path], capture_output=True, text=True)
                self.assertEqual((r.returncode, r.stdout.strip()), (1, "") if want is None else (0, want), r.stderr)
                self.assertIn("d.bin" if d_bin is None else "", r.stderr)  # the missing file is named

        for name, first, want in (("game.chd", bytes(data), "pce"), ("sega.chd", sega, "md"), ("other.chd", bytes(len(data)), None)):
            with self.subTest(file=name):
                r = subprocess.run([RUNNER, self.write(name, name, chd(first))], capture_output=True, text=True)
                self.assertEqual((r.returncode, r.stdout.strip()), (1, "") if want is None else (0, want), r.stderr)

    def test_cps2_program_chip(self):
        built_ids = subprocess.run([RUNNER, "--systems"], capture_output=True, text=True).stdout.split()
        if "cps2" not in built_ids:
            self.skipTest("CPS-2 detector is absent")
        file = io.BytesIO()
        with zipfile.ZipFile(file, "w") as archive:
            archive.writestr("renamed.bin", b"x")
        raw = bytearray(file.getvalue())
        central = raw.index(b"PK\x01\x02")
        # Detection reads the central directory. The ROM loader checks actual bytes.
        struct.pack_into("<I", raw, central + 16, 0xaf654792)
        struct.pack_into("<I", raw, central + 24, 524288)
        path = self.write("cps2", "ssf2.zip", raw)
        result = subprocess.run([RUNNER, path],
                                capture_output=True, text=True)
        self.assertEqual((result.returncode, result.stdout.strip()), (0, "cps2"), result.stderr)
        if shutil.which("cmake"):
            result = subprocess.run(
                ["cmake", "-DFILE=" + path, "-P", os.path.join(ROOT, "cmake", "detect_system.cmake")],
                capture_output=True, text=True)
            self.assertEqual((result.returncode, result.stderr.strip()), (0, "cps2"))

    def test_neogeo_cartridge_chip(self):
        built_ids = subprocess.run([RUNNER, "--systems"], capture_output=True, text=True).stdout.split()
        if "neogeo" not in built_ids:
            self.skipTest("Neo Geo detector is absent")
        for i, (name, crc, size, want) in enumerate([
                ("mslug.zip", 0x08d8daa5, 2097152, "neogeo"),  # its program chip, renamed
                ("kof97k.zip", 0xbbea9070, 131072, "neogeo"),   # a clone with only its sound program
                ("neogeo.zip", 0x9036d879, 131072, None)]):      # the BIOS alone: no game
            file = io.BytesIO()
            with zipfile.ZipFile(file, "w") as archive:
                archive.writestr("renamed.bin", b"x")
            raw = bytearray(file.getvalue())
            central = raw.index(b"PK\x01\x02")
            struct.pack_into("<I", raw, central + 16, crc)
            struct.pack_into("<I", raw, central + 24, size)
            path = self.write("neogeo%d" % i, name, raw)
            with self.subTest(file=name):
                result = subprocess.run([RUNNER, path], capture_output=True, text=True)
                self.assertEqual(result.returncode, 0 if want else 1, result.stderr)
                if want:
                    self.assertEqual(result.stdout.strip(), want)
                if shutil.which("cmake"):
                    result = subprocess.run(
                        ["cmake", "-DFILE=" + path, "-P", os.path.join(ROOT, "cmake", "detect_system.cmake")],
                        capture_output=True, text=True)
                    self.assertEqual(result.returncode == 0, want is not None, result.stderr)
                    if want:
                        self.assertEqual(result.stderr.strip(), want)

    @unittest.skipUnless(shutil.which("cmake"), "no cmake")
    def test_cmake_rules_agree(self):
        script = os.path.join(ROOT, "cmake", "detect_system.cmake")
        for i, (name, data, want) in enumerate(CASES + SG_MSX_CASES + SNES_CASES + N64_CASES):
            with self.subTest(file=name, want=want):
                r = subprocess.run(["cmake", "-DFILE=" + self.write(i, name, data), "-P", script],
                                   capture_output=True, text=True)
                if want is None:
                    self.assertNotEqual(r.returncode, 0, r.stderr)
                else:
                    self.assertEqual(r.returncode, 0, r.stderr)
                    self.assertEqual(CMAKE_ID[r.stderr.strip()], want)  # message() prints to stderr

CPS1 = os.environ.get("CPS1_ROMS_DIR", os.path.join(ROOT, "roms", "CAPCOM - Play System I"))
CPS2_ZIP = os.path.join(os.path.dirname(CPS1), "CAPCOM - Play System II", "sfa.zip")
SCRIPT = os.path.join(ROOT, "cmake", "detect_system.cmake")


class TestCps1(unittest.TestCase):
    """A CPS-1 zip is matched to the game table (systems/cps1/runtime/games.c)
    by its files' CRCs: the C detector and the CMake rule, which reads the
    table itself."""

    def cmake(self, path, *defs):
        return subprocess.run(["cmake", "-DFILE=" + path, *defs, "-P", SCRIPT], capture_output=True, text=True)

    @unittest.skipUnless(os.path.exists(os.path.join(CPS1, "ffight.zip")), "no ffight.zip in " + CPS1)
    @built(RUNNER, "build system_detect first (-DTESTS=ON)")
    def test_cps1_zip(self):
        game = os.path.join(CPS1, "ffight.zip")
        r = subprocess.run([RUNNER, game], capture_output=True, text=True)
        self.assertEqual((r.returncode, r.stdout.strip()), (0, "cps1"), r.stderr)
        r = self.cmake(game)
        self.assertEqual((r.returncode, r.stderr.strip()), (0, "cps1"))
        if os.path.exists(CPS2_ZIP):
            result = subprocess.run([RUNNER, CPS2_ZIP], capture_output=True, text=True)
            self.assertNotEqual(result.stdout.strip(), "cps1")
            r = self.cmake(CPS2_ZIP)
            self.assertEqual((r.returncode, r.stderr.strip()), (0, "cps2"))

    @unittest.skipUnless(shutil.which("cmake"), "no cmake")
    def test_cps1_table_parse(self):  # a games.c the rule cannot read fails loudly
        src = Path(os.path.join(ROOT, "systems", "cps1", "runtime", "games.c")).read_text(encoding="utf-8")
        broken = src.replace("{0xf9a5ce83,", "{ 0xf9a5ce83,", 1)
        self.assertNotEqual(src, broken)
        with tempfile.TemporaryDirectory() as d:
            games = os.path.join(d, "games.c")
            open(games, "w", encoding="utf-8").write(broken)
            other = os.path.join(d, "game.nes")
            Path(other).write_bytes(nes())
            r = self.cmake(other, "-DGAMES_C=" + games)
            self.assertNotEqual(r.returncode, 0, r.stderr)
            self.assertIn("games.c", r.stderr)
            empty = '\n    {"empty", "Empty", CPS1_PLAIN, {0}, CPSB_04, 0, {\n    }},\n};'
            zero = src.replace("\n};", empty, 1)  # a game of no files would match any zip
            open(games, "w", encoding="utf-8").write(zero)
            r = self.cmake(other, "-DGAMES_C=" + games)
            self.assertNotEqual(r.returncode, 0, r.stderr)
            self.assertIn("games.c", r.stderr)

    @unittest.skipUnless(os.path.exists(os.path.join(CPS1, "ffight.zip")), "no ffight.zip in " + CPS1)
    def test_cps1_short_crc(self):  # 0x0b605e44 written 0xb605e44 is the same number in C, and in the rule
        src = Path(os.path.join(ROOT, "systems", "cps1", "runtime", "games.c")).read_text(encoding="utf-8")
        with tempfile.TemporaryDirectory() as d:
            games = os.path.join(d, "games.c")
            open(games, "w", encoding="utf-8").write(src.replace("{0x0b605e44,", "{0xb605e44,", 1))
            r = self.cmake(os.path.join(CPS1, "ffight.zip"), "-DGAMES_C=" + games)
            self.assertEqual((r.returncode, r.stderr.strip()), (0, "cps1"))


if __name__ == "__main__":
    unittest.main()

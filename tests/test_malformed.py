"""Broken files given to retrocast --headless: each system's loader, the ZIP
reader, save states and input recordings. Each must be refused or played
without a crash; on a sanitizer build (-DSANITIZE=ON) also without a memory
or undefined-behaviour error, which the sanitizer reports on stderr."""
import io
import os
import random
import subprocess
import tempfile
import unittest
import zipfile

from tests.games import ROOT, built
from tests.nes.test_apu import make_rom, sta
from tests.nes.test_cpu import BUILD

EXE = ".exe" if os.name == "nt" else ""
RETROCAST = os.path.join(BUILD, "retrocast" + EXE)
SANITIZER = ("runtime error:", "AddressSanitizer", "UndefinedBehaviorSanitizer")

# --system, the file's name (an arcade zip named as a set the loader knows, so it opens it)
SYSTEMS = [("nes", "game.nes"), ("gb", "game.gb"), ("genesis", "game.md"), ("atari2600", "game.a26"),
           ("mastersystem", "game.sms"), ("gg", "game.gg"), ("pce", "game.pce"), ("atari7800", "game.a78"),
           ("atari5200", "game.a52"), ("cps1", "ffight.zip"), ("cps2", "ssf2t.zip"), ("neogeo", "mslug.zip"),
           ("sg", "game.sg"), ("col", "game.col"), ("msx", "game.rom"), ("snes", "game.sfc"), ("n64", "game.z64")]


def noise(n, seed):
    return random.Random(seed).randbytes(n)


def zipped(files):
    b = io.BytesIO()
    with zipfile.ZipFile(b, "w") as z:
        for name, data in files.items():
            z.writestr(name, data)
    return b.getvalue()


def broken_files(system):
    """{name: bytes}: the same few for every system, and the system's own lies."""
    out = {"empty": b"", "one byte": b"\x01", "zeros": bytes(16), "noise 64K": noise(65536, 1),
           "noise odd size": noise(70001, 2)}
    if system == "nes":
        out["PRG and CHR larger than the file"] = b"NES\x1a\xff\xff\x00\x00" + bytes(8) + noise(32768, 3)
        out["NES 2.0 exponent sizes"] = b"NES\x1a\x02\x01\x00\x08\x00\xff" + bytes(6) + noise(32768, 4)
        out["header only"] = b"NES\x1a\x02\x01" + bytes(10)
        out["mapper 255"] = b"NES\x1a\x02\x01\xf0\xf0" + bytes(8) + noise(40960, 5)
    if system == "gb":
        rom = bytearray(noise(32768, 6))
        rom[0x147], rom[0x148], rom[0x149] = 0x1B, 0x08, 0x05  # MBC5, 8 MB, 128 KB RAM claimed in a 32 KB file
        out["sizes larger than the file"] = bytes(rom)
        out["header cut short"] = bytes(rom[:0x140])
    if system == "atari7800":
        out["header larger than the file"] = b"\x01ATARI7800" + bytes(39) + b"\x7f\xff\xff\xff" + bytes(76) + noise(16384, 7)
    if system == "col":
        out["header, larger than 32 KB"] = b"\xaa\x55" + noise(0x9000, 12)
    if system == "msx":
        out["header, a mapper's ROM"] = b"AB" + noise(0x20000, 13)
        out["header, over 4 MB"] = b"AB" + bytes(0x400000)
    if system == "n64":
        for name, word in (("big", "80371240"), ("little", "40123780"), ("swapped", "37804012")):
            out[f"{name}-endian first word, no boot code"] = bytes.fromhex(word) + noise(70001, 14)
    if system in ("cps1", "cps2", "neogeo"):
        good = zipped({"a.bin": noise(4096, 8), "b.bin": noise(8192, 9)})
        out["zip cut in half"] = good[:len(good) // 2]
        out["zip with no files"] = zipped({})
        out["zip of noise"] = zipped({"x": noise(100000, 10)})
        out["zip, directory corrupted"] = good[:-30] + noise(30, 11)
    return out


def failure(r):
    """Why a run counts as a crash, or None: a signal, a Windows exception code, or a sanitizer report."""
    for s in SANITIZER:
        if s in r.stderr:
            return r.stderr[-2000:]
    if r.returncode < 0 or r.returncode > 255:
        return f"exit {r.returncode}\n{r.stderr[-2000:]}"
    return None


@built(RETROCAST, "retrocast (a FRONTEND build with a system)")
class Malformed(unittest.TestCase):
    def setUp(self):
        d = tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        self.dir = d.name

    def run_it(self, *args):
        return subprocess.run([RETROCAST, "--headless", *args, "--frames", "30"], capture_output=True, text=True,
                              errors="replace", timeout=300, cwd=self.dir)

    def has(self, system):
        r = self.run_it(os.path.join(self.dir, "none"), "--system", system)
        return "not a system of this program" not in r.stderr

    def test_broken_games(self):
        for bios, size in (("coleco.rom", 0x2000), ("msx.rom", 0x8000)):  # the BIOS settings' defaults, beside the game: noise
            with open(os.path.join(self.dir, bios), "wb") as f:
                f.write(noise(size, 14))
        for system, file in SYSTEMS:
            if not self.has(system):
                continue
            for name, data in broken_files(system).items():
                with self.subTest(system=system, file=name):
                    path = os.path.join(self.dir, file)
                    with open(path, "wb") as f:
                        f.write(data)
                    self.assertIsNone(failure(self.run_it(path, "--system", system)))
                    # guessed from the bytes too: the detectors read it first
                    self.assertIsNone(failure(self.run_it(path)))

    def test_broken_discs(self):
        if not self.has("pce"):
            self.skipTest("this build has no PC Engine")
        def write(name, data):
            with open(os.path.join(self.dir, name), "wb") as f:
                f.write(data)
        data = bytearray(noise(40 * 2048, 15))
        data[0x820:0x837] = b"PC Engine CD-ROM SYSTEM"
        write("d.bin", data)
        good = b'FILE "d.bin" BINARY\n TRACK 01 MODE1/2048\n  INDEX 01 00:00:00\n'
        path = os.path.join(self.dir, "game.cue")
        write("game.cue", good)
        r = self.run_it(path)
        self.assertEqual(r.returncode, 1, r.stderr)
        self.assertIn("System Card", r.stderr)  # none there: said, with where to put it
        write("syscard3.pce", noise(0x40000, 16))
        cases = {"noise for a card": good, "empty": b"", "noise": noise(5000, 17), "no such file": good.replace(b"d.bin", b"e.bin"),
                 "itself": good.replace(b"d.bin", b"game.cue"), "past the file": good.replace(b"00:00:00", b"70:00:00"),
                 "cut short": good[:30], "a time of letters": good.replace(b"00:00:00", b"aa:bb:cc")}
        for name, sheet in cases.items():
            write("game.cue", sheet)
            for system in ((), ("--system", "pce")):
                with self.subTest(sheet=name, system=system):
                    self.assertIsNone(failure(self.run_it(path, *system)))

        with open(os.path.join(ROOT, "tests", "discs", "cdlz.chd"), "rb") as f:
            image = f.read()
        old = image[:15] + b"\x04" + image[16:]
        for name, data in {"empty": b"", "noise": noise(5000, 18), "header only": image[:124], "cut in half": image[:len(image) // 2],
                           "old version": old, "its map noise": image[:200] + noise(len(image) - 200, 19), "whole": image}.items():
            write("game.chd", data)
            for system in ((), ("--system", "pce")):
                with self.subTest(chd=name, system=system):
                    r = self.run_it(os.path.join(self.dir, "game.chd"), *system)
                    self.assertIsNone(failure(r))
                    self.assertIn("chdman copy" if name == "old version" else "", r.stderr)

    def test_mega_cd_discs(self):
        if not self.has("genesis"):
            self.skipTest("this build has no Genesis")
        def write(name, data):
            with open(os.path.join(self.dir, name), "wb") as f:
                f.write(data)
        path = os.path.join(self.dir, "game.cue")
        write("game.cue", b'FILE "d.bin" BINARY\n TRACK 01 MODE1/2048\n  INDEX 01 00:00:00\n')
        bios = bytearray(noise(0x20000, 21))
        bios[0x100:0x104], bios[0x180:0x183], bios[0x1F0:0x1F1] = b"SEGA", b"BR ", b"E"
        for letter, code in (("U", 0x7A), ("E", 0x64), ("J", 0xA1)):  # none there: said, with the one it wants
            write("d.bin", b"SEGADISCSYSTEM  ".ljust(0x20B, b"\0") + bytes([code]) + noise(40 * 2048 - 0x20C, 22))
            for name, data in (("none", None), ("noise", noise(0x20000, 23)), ("short", bytes(bios[:0x1F1])), ("another region's", bytes(bios))):
                if data:
                    write("bios_CD_%s.bin" % letter, data)
                with self.subTest(bios=name, disc=letter):
                    r = self.run_it(path)
                    self.assertIsNone(failure(r))
                    if (name, letter) != ("another region's", "E"):  # there it is the right one, and runs noise
                        self.assertEqual(r.returncode, 1, r.stderr)
                        self.assertIn("bios_CD_%s.bin" % letter, r.stderr)

    def test_broken_states_and_recordings(self):  # on a game that runs: the state and recording readers
        if not self.has("nes"):
            self.skipTest("this build has no NES")
        rom = os.path.join(self.dir, "red.nes")
        with open(rom, "wb") as f:
            f.write(make_rom(sta(0x2006, 0x3F) + sta(0x2006, 0x00) + sta(0x2007, 0x16)))
        good = os.path.join(self.dir, "good.state")
        r = subprocess.run([RETROCAST, "--headless", rom, "--frames", "10", "--save", good],
                           capture_output=True, text=True, timeout=120)
        self.assertEqual(r.returncode, 0, r.stderr)
        with open(good, "rb") as f:
            state = f.read()
        cases = {"empty": b"", "noise": noise(len(state), 12), "cut short": state[:len(state) // 3],
                 "header only": state[:16], "too long": state + noise(4096, 13)}
        flipped = bytearray(state)
        for i in range(0, len(flipped), 97):
            flipped[i] ^= 0xFF
        cases["bytes flipped"] = bytes(flipped)
        for name, data in cases.items():
            path = os.path.join(self.dir, "bad.state")
            with open(path, "wb") as f:
                f.write(data)
            with self.subTest(state=name):
                self.assertIsNone(failure(self.run_it(rom, "--load", path)))
            path = os.path.join(self.dir, "bad.rcin")
            with open(path, "wb") as f:
                f.write(data if name != "noise" else b"RCIN" + data)
            with self.subTest(recording=name):
                self.assertIsNone(failure(self.run_it(rom, "--replay", path)))


if __name__ == "__main__":
    unittest.main()

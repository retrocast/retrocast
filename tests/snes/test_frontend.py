"""The retrocast frontend with an SNES game, without starting SDL: detection of
raw, copier and ZIP images, pictures, sound, PAL, states and refusals, on the
build's synthetic cartridge (sys_snes/snes-recomp-test.sfc)."""

import os
from pathlib import Path
import subprocess
import unittest
from tempfile import TemporaryDirectory
import wave
from zipfile import ZIP_DEFLATED, ZipFile
from zlib import crc32

from tests.games import ROOT, built

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
EXE = os.path.join(BUILD, "retrocast" + (".exe" if os.name == "nt" else ""))
FIXTURE = os.path.join(BUILD, "sys_snes", "snes-recomp-test.sfc")


def run(exe, cart, *args, check=True):
    env = os.environ.copy()
    return subprocess.run(
        [exe, "--headless", cart, "--frames", "4", *args],
        check=check, env=env, capture_output=True, text=True, timeout=30,
    )


def check(exe, fixture):
    rom = bytearray(Path(fixture).read_bytes())
    rom[0x7fdc:0x7fe0] = b"\xcb\xed\x34\x12"
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        raw, copier, archive = (root / name for name in ("unlabelled.bin", "copier.smc", "one.zip"))
        raw.write_bytes(rom)
        copier.write_bytes(bytes(512) + rom)
        with ZipFile(archive, "w", ZIP_DEFLATED) as z:
            z.writestr("game.dat", rom)
            z.writestr("notes.txt", "SNES frontend regression fixture")
        pictures = []
        for i, cart in enumerate((raw, copier, archive)):
            ppm, audio = root / f"{i}.ppm", root / f"{i}.wav"
            result = run(exe, cart, "--ppm", ppm, "--wav", audio)
            assert "system=snes frames=4" in result.stdout, result.stdout
            pixels = ppm.read_bytes()
            assert pixels.startswith(b"P6\n512 478\n255\n")
            pictures.append(pixels)
            with wave.open(str(audio), "rb") as wav:
                assert (wav.getnchannels(), wav.getframerate(), wav.getsampwidth()) == (2, 32040, 2)
                assert 2110 <= wav.getnframes() <= 2150
        assert pictures[0] == pictures[1] == pictures[2]
        assert not list(root.glob("*.sav"))

        unusual = bytearray(rom)
        unusual[0x7fd5] = 0x50
        raw.write_bytes(unusual)
        assert "system=snes frames=4" in run(exe, raw).stdout

        overflow = bytearray(rom)
        overflow[0x7fc0:0x7fd6] = b"CONTRA3 THE ALIEN WARS"
        raw.write_bytes(overflow)
        with ZipFile(archive, "w", ZIP_DEFLATED) as z:
            z.writestr("renamed.bin", overflow)
        for cart in (raw, archive):
            ppm = root / "overflow.ppm"
            assert "system=snes frames=4" in run(exe, cart, "--ppm", ppm).stdout
            assert ppm.read_bytes() == pictures[0]
        overflow[0x7fd6] = 3  # a non-ROM-only cartridge cannot use the exception
        raw.write_bytes(overflow)
        assert run(exe, raw, "--system", "snes", check=False).returncode

        with ZipFile(archive, "w", ZIP_DEFLATED) as z:
            z.writestr("trimmed.bin", rom[:-23])
        assert "system=snes frames=4" in run(exe, archive).stdout

        pal = bytearray(rom)
        pal[0x7fd9] = 2
        raw.write_bytes(pal)
        result = run(exe, raw, "--wav", root / "pal.wav")
        assert "tag=PAL" in result.stdout
        with wave.open(str(root / "pal.wav"), "rb") as wav:
            assert 2540 <= wav.getnframes() <= 2580

        raw.write_bytes(rom)
        state = root / "fixture.state.png"
        baseline = root / "uninterrupted.ppm"
        resumed = root / "resumed.ppm"
        audio = root / "uninterrupted.wav"
        tail = root / "resumed.wav"
        run(exe, raw, "--frames", "8", "--ppm", baseline, "--wav", audio)
        run(exe, raw, "--save", state)
        assert state.read_bytes().startswith(b"\x89PNG\r\n\x1a\n")
        prefix = root / "prefix.wav"
        run(exe, raw, "--wav", prefix)
        run(exe, raw, "--load", state, "--ppm", resumed, "--wav", tail)
        assert baseline.read_bytes() == resumed.read_bytes()
        with wave.open(str(prefix), "rb") as first, wave.open(str(audio), "rb") as full:
            full.readframes(first.getnframes())
            with wave.open(str(tail), "rb") as last:
                assert last.getnframes() == full.getnframes() - first.getnframes()
                assert last.readframes(last.getnframes()) == full.readframes(full.getnframes())
        raw.write_bytes(rom[:-1] + bytes([rom[-1] ^ 1]))
        result = run(exe, raw, "--load", state, check=False)
        assert result.returncode == 1 and "another game" in result.stderr
        raw.write_bytes(rom)
        original = state.read_bytes()
        other_version = bytearray(original)
        chunk = original.index(b"rcSt")
        length = int.from_bytes(original[chunk - 4:chunk], "big")
        crc_at = chunk + 4 + length
        other_version[chunk + 20] ^= 0x80
        other_version[crc_at:crc_at + 4] = crc32(other_version[chunk:crc_at]).to_bytes(4, "big")
        state.write_bytes(other_version)
        result = run(exe, raw, "--load", state, check=False)
        assert result.returncode == 1 and "another version" in result.stderr
        damaged = bytearray(original)
        damaged[damaged.index(b"rcSt") + 32] ^= 0x80
        state.write_bytes(damaged)
        result = run(exe, raw, "--load", state, check=False)
        assert result.returncode == 1 and "damaged" in result.stderr

        with ZipFile(archive, "w", ZIP_DEFLATED) as z:
            z.writestr("first.bin", rom)
            z.writestr("second.bin", pal)
        result = run(exe, archive, check=False)
        assert result.returncode == 1 and "expected one readable SNES cartridge" in result.stderr

        weak = bytearray(rom)
        weak[0x7fc0:0x7fd5] = bytes(21)
        weak[0x7fdc:0x7fe0] = bytes(4)
        with ZipFile(archive, "w", ZIP_DEFLATED) as z:
            z.writestr("prototype.bin", weak)
        result = run(exe, archive, "--system", "snes")
        assert "system=snes frames=4" in result.stdout

        archive.write_bytes(b"PK\x03\x04\x00")
        result = run(exe, archive, "--system", "snes", check=False)
        assert result.returncode == 1 and "expected one readable SNES cartridge" in result.stderr


class TestFrontend(unittest.TestCase):
    @built(EXE, "build with SYSTEMS=snes, TESTS=ON and the frontend first")
    @built(FIXTURE, "build with SYSTEMS=snes and TESTS=ON first")
    def test_frontend(self):
        check(EXE, FIXTURE)

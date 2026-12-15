"""Exercise the normal retrocast detector and frontend without starting SDL."""

import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import wave
from zipfile import ZIP_DEFLATED, ZipFile


def run(exe, cart, ipl, *args, check=True):
    env = os.environ.copy()
    env.pop("SNES_IPL", None)
    return subprocess.run(
        [exe, "--headless", cart, "--frames", "4", "--set", f"ipl={ipl}", *args],
        check=check, env=env, capture_output=True, text=True, timeout=30,
    )


def check(exe, fixture):
    rom = bytearray(Path(fixture).read_bytes())
    rom[0x7fdc:0x7fe0] = b"\xcb\xed\x34\x12"
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        ipl = root / "fixture.ipl"
        ipl.write_bytes(bytes(64))
        raw, copier, archive = (root / name for name in ("unlabelled.bin", "copier.smc", "one.zip"))
        raw.write_bytes(rom)
        copier.write_bytes(bytes(512) + rom)
        with ZipFile(archive, "w", ZIP_DEFLATED) as z:
            z.writestr("game.dat", rom)
            z.writestr("notes.txt", "SNES frontend regression fixture")
        pictures = []
        for i, cart in enumerate((raw, copier, archive)):
            ppm, audio = root / f"{i}.ppm", root / f"{i}.wav"
            result = run(exe, cart, ipl, "--ppm", ppm, "--wav", audio)
            assert "system=snes frames=4" in result.stdout, result.stdout
            pixels = ppm.read_bytes()
            assert pixels.startswith(b"P6\n512 478\n255\n")
            pictures.append(pixels)
            with wave.open(str(audio), "rb") as wav:
                assert (wav.getnchannels(), wav.getframerate(), wav.getsampwidth()) == (2, 32000, 2)
                assert 2110 <= wav.getnframes() <= 2150
        assert pictures[0] == pictures[1] == pictures[2]
        assert not list(root.glob("*.sav"))

        unusual = bytearray(rom)
        unusual[0x7fd5] = 0x50
        raw.write_bytes(unusual)
        assert "system=snes frames=4" in run(exe, raw, ipl).stdout

        with ZipFile(archive, "w", ZIP_DEFLATED) as z:
            z.writestr("trimmed.bin", rom[:-23])
        assert "system=snes frames=4" in run(exe, archive, ipl).stdout

        pal = bytearray(rom)
        pal[0x7fd9] = 2
        raw.write_bytes(pal)
        result = run(exe, raw, ipl, "--wav", root / "pal.wav")
        assert "tag=PAL" in result.stdout
        with wave.open(str(root / "pal.wav"), "rb") as wav:
            assert 2540 <= wav.getnframes() <= 2580

        with ZipFile(archive, "w", ZIP_DEFLATED) as z:
            z.writestr("first.bin", rom)
            z.writestr("second.bin", pal)
        result = run(exe, archive, ipl, check=False)
        assert result.returncode == 1 and "expected one readable SNES cartridge" in result.stderr

        weak = bytearray(rom)
        weak[0x7fc0:0x7fd5] = bytes(21)
        weak[0x7fdc:0x7fe0] = bytes(4)
        with ZipFile(archive, "w", ZIP_DEFLATED) as z:
            z.writestr("prototype.bin", weak)
        result = run(exe, archive, ipl, "--system", "snes")
        assert "system=snes frames=4" in result.stdout

        archive.write_bytes(b"PK\x03\x04\x00")
        result = run(exe, archive, ipl, "--system", "snes", check=False)
        assert result.returncode == 1 and "expected one readable SNES cartridge" in result.stderr


if __name__ == "__main__":
    check(*sys.argv[1:])

"""Synthetic ROM fixture and end-to-end checks for the SNES AOT runner."""

from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory


def make_rom(path):
    rom = bytearray(65536)
    program = bytes.fromhex(
        "78 20 00 81 18 fb c2 30 20 00 81 e2 10 20 00 81 "
        "c2 10 e2 20 20 00 81 e2 10 20 00 81 "
        "22 00 81 01 a9 6b 8f 00 20 7e 22 00 20 7e "
        "9c 00 43 a9 22 8d 01 43 9c 02 43 9c 03 43 9c 04 43 "
        "a9 01 8d 05 43 9c 06 43 8d 0b 42 "
        "a9 80 8d 00 42 58 cb 80 fd"
    )
    rom[:len(program)] = program
    # LDA #$34; NOP in 8-bit mode, LDA #$EA34 in 16-bit mode.
    rom[0x100:0x104] = bytes.fromhex("a9 34 ea 60")
    rom[0x8100:0x8105] = bytes.fromhex("a9 56 85 10 6b")
    # NMI writes graphics state before returning to WAI.
    rom[0x200:0x208] = bytes.fromhex("e6 04 a9 0f 8d 00 21 40")
    rom[0x7fc0:0x7fd5] = b"RETROCAST RECOMP TEST"
    rom[0x7fd5] = 0x20
    rom[0x7fea:0x7fec] = bytes.fromhex("00 82")
    rom[0x7ffc:0x7ffe] = bytes.fromhex("00 80")
    path.write_bytes(rom)


def run(exe, *args, check=True):
    return subprocess.run([exe, *args], check=check, capture_output=True, text=True, timeout=30)


def check(interpreter, compiled, rom, trace):
    entries = set(trace.read_text(encoding="ascii").splitlines()[1:])
    assert {f"008100 {mode} a9" for mode in range(5)} <= entries
    assert "018100 3 a9" in entries
    assert "008200 3 e6" in entries
    assert any(entry.startswith("7e2000 ") for entry in entries)  # the RTL it writes to RAM
    with TemporaryDirectory() as tmp:
        folder = Path(tmp)
        frames = [str(folder / name) for name in ("oracle.ppm", "blocks.ppm", "diff.ppm")]
        run(interpreter, rom, "-", "3", frames[0])
        run(compiled, rom, "-", "3", frames[1])
        result = run(compiled, "--diff", rom, "-", "3", frames[2])
        count = int(re.search(r"lockstep compiled instructions=(\d+)", result.stdout)[1])
        assert count >= 40, result.stdout
        expected = Path(frames[0]).read_bytes()
        assert all(Path(path).read_bytes() == expected for path in frames[1:])
        wrong = folder / "different.sfc"
        data = bytearray(rom.read_bytes())
        data[-1] ^= 1
        wrong.write_bytes(data)
        refused = run(compiled, wrong, "-", "3", "-", check=False)
        assert refused.returncode and "compiled ROM identity" in refused.stderr
        print(f"SNES recompiler: {count} compiled instructions in lockstep across 3 frames")


if __name__ == "__main__":
    if sys.argv[1] == "make":
        _, _, runner, rom, trace = sys.argv
        make_rom(Path(rom))
        run(runner, "--trace", trace, rom, "-", "1", "-")
    else:
        _, _, interpreter, compiled, rom, trace = sys.argv
        check(interpreter, compiled, Path(rom), Path(trace))

"""The Cx4's data ROM, 1,024 numbers of 24 bits, as the C table systems/snes/runtime/cx4_rom.inc.

    python tools/gen/snes_cx4_rom.py            write the table
    python tools/gen/snes_cx4_rom.py DUMP       compare it with a dump of the ROM (3,072 bytes)

The ROM holds only mathematics: 1/n, square roots, sine, arcsine, tangent and cosine, each rounded down.
"""
import math
import sys
from pathlib import Path

OUT = Path(__file__).resolve().parents[2] / "systems/snes/runtime/cx4_rom.inc"


def table():
    quarter = [math.pi / 2 * i / 128 for i in range(128)]  # a quarter turn
    values = [0xFFFFFF] + [0x800000 // n for n in range(1, 256)]
    values += [math.isqrt(n << 40) for n in range(256)]
    values += [int(0x1000000 * math.sin(a)) for a in quarter]
    values += [int(0x1000000 * math.asin(i / 128) / math.pi) for i in range(128)]
    values += [0x10000 if i == 64 else int(0x10000 * math.tan(a)) for i, a in enumerate(quarter)]
    values += [min(int(0x1000000 * math.cos(a)), 0xFFFFFF) for a in quarter]
    return values


def main():
    values = table()
    if len(sys.argv) > 1:
        dump = Path(sys.argv[1]).read_bytes()
        same = dump == b"".join(v.to_bytes(3, "little") for v in values)
        sys.exit(0 if same else "the dump differs")
    lines = ["/* Made by tools/gen/snes_cx4_rom.py: do not edit. */"]
    lines += [" ".join(f"0x{v:06x}," for v in values[i:i + 8]) for i in range(0, len(values), 8)]
    OUT.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()

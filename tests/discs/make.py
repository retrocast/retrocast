"""Makes the small CHD images here, which core/disc_test.c reads: python tests/discs/make.py CHDMAN (MAME's).
The same disc once for each codec: audio, raw data with its gap and its error correction, and plain data."""
import math
import os
import random
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
R = random.Random(1)


def times2(v):
    return (v << 1 ^ (0x11D if v & 0x80 else 0)) & 0xFF


THIRD = {times2(v) ^ v: v for v in range(256)}


def corrected(sector):
    """The sector with its P and Q bytes (ECMA-130, annex A)."""
    for columns, rows, column, row, to in ((86, 24, 2, 86, 0x81C), (52, 43, 86, 88, 0x8C8)):
        for c in range(columns):
            a = b = 0
            for r in range(rows):
                v = sector[12 + ((c >> 1) * column + (c & 1) + r * row) % (columns * rows)]
                a, b = times2(a ^ v), b ^ v
            a = THIRD[times2(a) ^ b]
            sector[to + c], sector[to + columns + c] = a, a ^ b
    return bytes(sector)


def text(n):
    words = [b"sector ", b"of ", b"a ", b"made-up ", b"disc, ", b"for ", b"tests; ", bytes(9), b"\x01\x02\x03\x04"]
    return b"".join(R.choice(words) for _ in range(n))[:n]


def raw(i):
    lba = i + 150
    head = bytes([0] + [255] * 10 + [0]) + bytes(int(str(v), 16) for v in (lba // 4500, lba // 75 % 60, lba % 75)) + b"\x01"
    return corrected(bytearray(head + text(2048) + bytes(288)))


def tone(sectors):
    out = bytearray()
    for i in range(sectors * 588):
        for hz in (440, 660):
            out += int(9000 * math.sin(i * hz * math.tau / 44100) + R.randrange(-6, 7)).to_bytes(2, "little", signed=True)
    return bytes(out)


with tempfile.TemporaryDirectory() as d:
    for name, data in (("a", tone(10)), ("b", b"".join(raw(10 + i) for i in range(21))), ("c", text(2048 * 9))):
        with open(os.path.join(d, name), "wb") as f:
            f.write(data)
    cue = os.path.join(d, "x.cue")
    with open(cue, "w") as f:
        f.write('FILE "a" BINARY\n TRACK 01 AUDIO\n  INDEX 01 00:00:00\nFILE "b" BINARY\n TRACK 02 MODE1/2352\n  INDEX 00 00:00:00\n'
                '  INDEX 01 00:00:03\nFILE "c" BINARY\n TRACK 03 MODE1/2048\n  PREGAP 00:02:00\n  INDEX 01 00:00:00\n')
    for codec in ("cdlz", "cdzl", "cdfl", "cdzs"):
        subprocess.run([sys.argv[1], "createcd", "-f", "-i", cue, "-o", os.path.join(HERE, codec + ".chd"), "-c", codec],
                       check=True, stdout=subprocess.DEVNULL)
    if len(sys.argv) > 2:  # a copy of the sheet and its files, to compare with
        for name in os.listdir(d):
            with open(os.path.join(d, name), "rb") as a, open(os.path.join(sys.argv[2], name), "wb") as b:
                b.write(a.read())

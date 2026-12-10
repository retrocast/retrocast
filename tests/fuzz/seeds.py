"""Seed ZIPs for the arcade fuzz targets: tests/fuzz/seeds.py OUT.

A set's loader opens a ZIP only when every chip it needs is there by CRC and
size, which random bytes never are. These seeds hold each chip of one set
(and its parents: the Neo Geo BIOS) as zeros whose last four bytes make the
chip's CRC: no ROM data, a few KB deflated, and the fuzzer starts from a set
the loader takes. Writes OUT/fuzz_<system>/<set>.zip, the names CMakeLists.txt
gives the targets, and OUT/qsound.zip and OUT/5200.rom, which CPS-2 and the Atari 5200
read beside the game (run.sh puts them in FUZZ_FOLDER).
"""
import os
import re
import sys
import zipfile
import zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
SETS = {"cps1": "ffight", "cps2": "ssf2t", "neogeo": "mslug"}


def forge(size, crc):
    """size bytes, zeros but the last four, whose CRC-32 is crc."""
    start = zlib.crc32(bytes(size - 4))
    # the CRC of the last four bytes is affine in their 32 bits: solve it over GF(2)
    base = zlib.crc32(bytes(4), start)
    rows = [(zlib.crc32((1 << i).to_bytes(4, "little"), start) ^ base, 1 << i) for i in range(32)]
    want, x = crc ^ base, 0
    for bit in range(32):  # Gaussian elimination, one pivot per output bit
        pivot = next((r for r in rows if r[0] >> bit & 1), None)
        if pivot is None:
            continue
        rows = [((a ^ pivot[0], b ^ pivot[1]) if a >> bit & 1 and (a, b) != pivot else (a, b)) for a, b in rows if (a, b) != pivot]
        if want >> bit & 1:
            want ^= pivot[0]
            x ^= pivot[1]
    data = bytes(size - 4) + x.to_bytes(4, "little")
    assert zlib.crc32(data) == crc
    return data


def cps1_chips(set_id):
    text = open(os.path.join(ROOT, "systems/cps1/runtime/games.c"), encoding="utf-8").read()
    entry = re.search(r'\n    \{"%s",.*?(?=\n    \{")' % set_id, text, re.S).group(0)
    return [(int(c, 16), eval(n, {"K": 1024})) for c, n in re.findall(r"\{(0x[0-9a-fA-F]+), ([^,]+), CPS1_R_", entry)]


def romset_chips(system, set_id):
    text = open(os.path.join(ROOT, "systems/%s/runtime/games.c" % system), encoding="utf-8").read()
    chips, game = [], set_id
    while game:
        for array in re.findall(r"static const RomLoad chips_%s_\w+\[\] = \{(.*?)\n\};" % re.escape(game), text, re.S):
            for crc, size, wiring in re.findall(r'\{"[^"]*", (0x[0-9a-fA-F]+), (\d+), [^}]*?(ROM_\w+)', array):
                if wiring not in ("ROM_FILL", "ROM_COPY", "ROM_UNDUMPED"):
                    chips.append((int(crc, 16), int(size)))
        parent = re.search(r'\n    \{"%s", (?:"(\w+)"|NULL)' % re.escape(game), text)
        game = parent.group(1) if parent and parent.group(1) != game else None
    return chips


def main(out):
    for system, set_id in SETS.items():
        chips = cps1_chips(set_id) if system == "cps1" else romset_chips(system, set_id)
        assert chips, (system, set_id)
        folder = os.path.join(out, "fuzz_" + system)
        os.makedirs(folder, exist_ok=True)
        with zipfile.ZipFile(os.path.join(folder, set_id + ".zip"), "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for i, (crc, size) in enumerate(dict.fromkeys(chips)):
                z.writestr("%02d.bin" % i, forge(size, crc))
    # CPS-2's Q-Sound DSP program, read from qsound.zip beside the set (systems/cps2/runtime/sound.c)
    with zipfile.ZipFile(os.path.join(out, "qsound.zip"), "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("dl-1425.bin", forge(0x6000, 0xD6CF5EF5))
    # the Atari 5200 BIOS, looked for beside the cartridge (systems/atari5200/frontend.c)
    with open(os.path.join(out, "5200.rom"), "wb") as f:
        f.write(forge(2048, 0x4248D3E3))


if __name__ == "__main__":
    main(sys.argv[1])

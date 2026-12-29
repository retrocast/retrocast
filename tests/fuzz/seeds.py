"""Seed ZIPs for the arcade fuzz targets: tests/fuzz/seeds.py OUT.

A set's loader opens a ZIP only when every chip it needs is there by CRC and
size, which random bytes never are. These seeds hold each chip of one set
(and its parents: the Neo Geo BIOS) as zeros whose last four bytes make the
chip's CRC: no ROM data, a few KB deflated, and the fuzzer starts from a set
the loader takes. Writes OUT/fuzz_<system>/<set>.zip, the names CMakeLists.txt
gives the targets, and OUT/qsound.zip and OUT/5200.rom, which CPS-2 and the Atari 5200
read beside the game (run.sh puts them in FUZZ_FOLDER). OUT/games/ holds a
made-up game for each system without a test ROM, for its state target.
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
    games(os.path.join(out, "games"))
    sheets(os.path.join(out, "fuzz_disc"))
    chds(out)


def chds(out):
    """The images of tests/discs, and the first packed part of each for its decoder."""
    os.makedirs(os.path.join(out, "fuzz_unpack"), exist_ok=True)
    for which, codec in enumerate(("cdlz", "cdfl", "cdzs", "cdzl")):  # as fuzz_unpack.c numbers them
        with open(os.path.join(ROOT, "tests", "discs", codec + ".chd"), "rb") as f:
            image = f.read()
        with open(os.path.join(out, "fuzz_disc", codec + ".chd"), "wb") as f:
            f.write(image)
        where = int.from_bytes(image[40:48], "big")
        first = int.from_bytes(image[where + 4:where + 10], "big")
        size = 8 * 2352
        part = image[first:first + size] if codec == "cdfl" else image[first + 3:first + 3 + int.from_bytes(image[first + 1:first + 3], "big")]
        with open(os.path.join(out, "fuzz_unpack", codec), "wb") as f:
            f.write(bytes([which]) + size.to_bytes(2, "little") + part)


def sheets(out):
    """Two .cue sheets over the file x that fuzz_disc.c puts beside them (500 sectors)."""
    os.makedirs(out, exist_ok=True)
    for name, text in (("tracks", "FILE x BINARY\nTRACK 01 AUDIO\nINDEX 01 00:00:00\nTRACK 02 MODE1/2352\nINDEX 00 00:01:00\n"
                                  "INDEX 01 00:03:00\nTRACK 03 MODE2/2336\nPREGAP 00:02:00\nINDEX 01 00:05:00\nPOSTGAP 00:00:10\n"),
                       ("files", "CATALOG 0000000000000\r\nFILE \"x\" BINARY\r\n  TRACK 01 MODE1/2048\r\n    INDEX 01 00:00:00\r\n"
                                 "FILE \"x\" MOTOROLA\r\n  TRACK 02 AUDIO\r\n    INDEX 00 00:00:00\r\n    INDEX 01 00:02:00\r\n")):
        with open(os.path.join(out, name + ".cue"), "wb") as f:
            f.write(text.encode())


def games(out):
    """A tiny game each, which loops: enough for a machine to run and save a state."""
    os.makedirs(out, exist_ok=True)

    def write(name, data):
        with open(os.path.join(out, name), "wb") as f:
            f.write(data)

    rom = bytearray(b"\xea" * 4096)  # 2600: STA WSYNC; JMP $F000
    rom[0:5] = b"\x85\x02\x4c\x00\xf0"
    rom[0xFFC:0x1000] = b"\x00\xf0\x00\xf0"
    write("game.a26", rom)
    rom = bytearray(b"\xea" * 0x8000)  # 7800, at $8000: SEI; JMP $8001
    rom[0:4] = b"\x78\x4c\x01\x80"
    rom[-6:] = b"\x00\x80\x00\x80\x00\x80"
    header = bytearray(128)
    header[0], header[1:10], header[17:21] = 1, b"ATARI7800", b"fuzz"
    header[49:53] = len(rom).to_bytes(4, "big")
    header[100:116] = b"ACTUAL CART DATA"
    write("game.a78", header + rom)
    for name, region in (("game.sms", 4), ("game.gg", 6)):  # DI; IN A,($7E); JR -4
        rom = bytearray(0x8000)
        rom[0:5] = b"\xf3\xdb\x7e\x18\xfc"
        rom[0x7FF0:0x7FF8] = b"TMR SEGA"
        rom[0x7FFF] = region << 4 | 0xC
        write(name, rom)
    rom = bytearray(0x8000)  # PC Engine, bank 0 at $E000: SEI; JMP $E001
    rom[0:4] = b"\x78\x4c\x01\xe0"
    rom[0x1FFE:0x2000] = b"\x00\xe0"
    write("game.pce", rom)
    write("game.sg", b"\xdb\xbf\x18\xfc" + bytes(0x2000 - 4))  # SG-1000: IN A,($BF); JR -4
    rom = bytearray(0x4000)  # MSX, at $4000: its header, then IN A,($99); JR -4
    rom[0:4], rom[16:20] = b"AB\x10\x40", b"\xdb\x99\x18\xfc"
    write("game.rom", rom)
    # a stand-in BIOS beside it, which starts the cartridge as the real one does: DI; slots BIOS,
    # cartridge, cartridge, RAM; LD SP,$F380; JP (the INIT address of its header, at $4002)
    write("msx.rom", b"\xf3\x3e\xd4\xd3\xa8\x31\x80\xf3\x2a\x02\x40\xe9" + bytes(0x8000 - 12))
    rom = bytearray(0x2000)  # ColecoVision, at $8000: its header (start at $800C), then IN A,($BF); JR -4
    rom[0:2], rom[10:12], rom[12:16] = b"\xaa\x55", b"\x0c\x80", b"\xdb\xbf\x18\xfc"
    write("game.col", rom)
    # a stand-in BIOS beside it, which starts the cartridge as the real one does: DI; LD HL,($800A); JP (HL)
    write("coleco.rom", b"\xf3\x2a\x0a\x80\xe9" + bytes(0x2000 - 5))
    # SNES LoROM, at $8000: SEI; BRA -2
    # SA-1: LDA #$90; STA $2204; STZ $2200 starts it at $9000: INC $00; LDA $2302; BRA -7
    # Super FX: LDA #$18; STA $303A; LDA #$90; STA $301F starts it at $9000: INC R0; PLOT; BRA -4
    # Cx4: LDA #$90; STA $7F4A; STZ $7F4F starts it at $9000: LD A,reg $2E; WRRAM; INC MAR; JMP 0
    # S-DD1: LDA #1; STA $4800; STA $4801, then a decompressing DMA from $C0:1000 to $2180
    for name, board, code, chip in (
            ("game.sfc", b"\x20\x00\x05\x00", b"\x78\x80\xfe", b""),
            ("sa1.sfc", b"\x23\x35\x05\x03", b"\xa9\x90\x8d\x04\x22\x9c\x00\x22\x80\xfe",
             b"\xe6\x00\xad\x02\x23\x80\xf9"),
            ("superfx.sfc", b"\x20\x15\x05\x00", b"\xa9\x18\x8d\x3a\x30\xa9\x90\x8d\x1f\x30\x80\xfe",
             b"\xd0\x4c\x05\xfc\x01"),
            ("cx4.sfc", b"\x20\xf3\x05\x00", b"\xa9\x90\x8d\x4a\x7f\x9c\x4f\x7f\x80\xfe",
             b"\x2e\x60\x00\xe8\x00\x40\x00\x08"),
            ("sdd1.sfc", b"\x32\x45\x05\x03",
             b"\xa9\x01\x8d\x00\x48\x8d\x01\x48\xa9\x08\x8d\x00\x43\xa9\x80\x8d\x01\x43"
             b"\x9c\x02\x43\xa9\x10\x8d\x03\x43\xa9\xc0\x8d\x04\x43\x8d\x05\x43"
             b"\xa9\x01\x8d\x0b\x42\x80\xfe", b"\x4b\x93\xd5\x26\x7e\x08\xf1\x5c\xa7\x3d\x60\x9e")):
        rom = bytearray(0x8000)
        rom[0:len(code)], rom[0x1000:0x1000 + len(chip)] = code, chip
        rom[0x7FBF:0x7FD5] = b"\x10RETROCAST TEST GAME  "  # $10: which custom chip, the Cx4
        rom[0x7FD5:0x7FD9], rom[0x7FD9] = board, 1  # map, chips, 32 KB, RAM; USA
        rom[0x7FFC:0x7FFE] = b"\x00\x80"
        total = sum(rom) + 0x1FE  # the checksum and its complement add 0x1FE
        rom[0x7FDC:0x7FE0] = ((total & 0xFFFF) ^ 0xFFFF).to_bytes(2, "little") + (total & 0xFFFF).to_bytes(2, "little")
        write(name, rom)


if __name__ == "__main__":
    main(sys.argv[1])

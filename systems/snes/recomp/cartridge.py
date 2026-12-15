"""SNES cartridge inspection at configure time and during recompilation."""

import argparse
from pathlib import Path
from zipfile import BadZipFile, ZipFile, is_zipfile


MAX_ROM = 4194304 + 512
MAX_ARCHIVE_WORK = 32 * 1024 * 1024


def word(data, at):
    return int.from_bytes(data[at:at + 2], "little")


def header(image):
    rom = image[512:] if len(image) % 32768 == 512 else image
    if not 32768 <= len(rom) <= 4194304:
        return None
    best = None
    for hirom, at in enumerate((0x7FC0, 0xFFC0)):
        h = rom[at:at + 64]
        if len(h) != 64:
            continue
        pc = word(h, 60)
        if pc < 0x8000 or h[21] & 15 != hirom:
            continue
        entry = pc if hirom else pc & 32767
        reset = rom[entry]
        quality = 2 + sum(32 <= c <= 126 for c in h[:21])
        if word(h, 30) and word(h, 30) ^ word(h, 28) == 65535:
            quality += 12
        if reset in (0x78, 0x18, 0x5C, 0x4C, 0x9C, 0xA9):
            quality += 4
        if reset in (0, 255):
            quality -= 8
        if quality > 0 and (best is None or quality > best[0]):
            best = quality, h, hirom
    return (rom, *best[1:]) if best else None


def score(image):
    selected = header(image)
    if selected is None:
        return 0
    _, h, hirom = selected
    normal = h[21] & 0xEF == 0x20 + hirom
    letters = sum(33 <= c <= 126 or 0xA1 <= c <= 0xDF for c in h[:21])
    printable = letters + h[:21].count(0) + h[:21].count(32)
    if letters < 3:
        return 0
    checksum = word(h, 30)
    if printable >= 15 and 0 < checksum < 65535 and checksum ^ word(h, 28) == 65535:
        return 90 if normal and printable >= 19 else 70
    return 50 if normal and printable >= 19 and 5 <= h[23] <= 12 and h[24] <= 7 and h[25] <= 20 else 0


def inspect(path):
    if not is_zipfile(path):
        image = path.read_bytes() if path.stat().st_size <= MAX_ROM else b""
        return image, score(image)
    image, confidence = None, 0
    budget = MAX_ARCHIVE_WORK
    with ZipFile(path) as archive:
        for entry in archive.infolist():
            if not 32768 <= entry.file_size <= MAX_ROM:
                continue
            budget -= entry.file_size
            if budget < 0:
                return None, confidence
            try:
                candidate = archive.read(entry)
            except (BadZipFile, RuntimeError, NotImplementedError):
                continue
            value = score(candidate)
            if value:
                confidence = max(value, confidence)
                if image is not None:
                    return None, confidence
                image = candidate
    return image, confidence


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    args = parser.parse_args()
    try:
        print(inspect(args.rom)[1])
    except (OSError, BadZipFile):
        print(0)

"""One Atari 7800 game in A7800 and in ours, from power-on through the BIOS,
compared at given frames: RAM byte for byte and the picture. No input.

    python tools/reference/a7800.py GAME OUT --frames 120,600 --bios-ntsc USA.bin --bios-pal EUR.bin --headless PATH [--a7800 DIR]

A7800 (https://github.com/7800-devtools/a7800, the 7800 community's build of
MAME's driver; default DIR .tools/a7800) needs an .a78 header to know the
board, so a headerless GAME gets one: the board from the CRC table of
systems/atari7800/runtime/image.c (what ours picks), PAL when the name has
"(Europe)". Both emulators run that same OUT/game.a78, A7800 as a7800 or
a7800p with the BIOS in OUT/rom, ours with --bios. A7800 runs in OUT and
writes nothing elsewhere.

Each A7800 frame is matched to the closest of our frames by RAM (A78_RAM logs
ours after every frame; the two may count frames from different points), as
tools/reference/a2600_stella.py does. OUT gets ours/, a7800/, sheet_NNNNN.png
(ours left) and compare.csv: per frame our matching frame, the RAM bytes that
differ (first few as addresses), and the share of pixels that agree once each
of our colours is mapped to the A7800 colour it most often sits on, with
A7800's picture shifted (x, y) to fit.
"""
import argparse
import csv
import glob
import os
import re
import shutil
import subprocess
import zipfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
IMAGE_C = os.path.join(HERE, "..", "..", "systems", "atari7800", "runtime", "image.c")
# image.c's boards as legacy header flags (SuperGame 2 and its ninth bank 8 are added by size)
FLAGS = {"RAM": 4, "MIRRORED": 0x80, "POKEY": 1, "ABSOLUTE": 0x200, "ACTIVISION": 0x100}


def header(data, name):
    """data as an .a78: unchanged if it has a header, else with one."""
    if data[1:10] == b"ATARI7800":
        return data
    boards = dict(re.findall(r"\{0x([0-9a-f]{8}), (\w+)\}", open(IMAGE_C).read()))
    flags = FLAGS.get(boards.get("%08x" % zlib.crc32(data)), 0)
    if flags in (0, 4, 0x80, 1) and len(data) > 0xC000:
        flags |= 2 | (8 if len(data) == 9 * 0x4000 else 0)
    h = bytearray(128)
    h[0] = 3
    h[1:10] = b"ATARI7800"
    h[17:17 + len(name[:32].encode("ascii", "replace"))] = name[:32].encode("ascii", "replace")
    h[49:53] = len(data).to_bytes(4, "big")
    h[53:55] = flags.to_bytes(2, "big")
    h[55] = h[56] = 1  # joysticks
    h[57] = 1 if "(Europe)" in name else 0
    h[100:128] = b"ACTUAL CART DATA STARTS HERE"
    return bytes(h) + data


def compare(ours, theirs):
    """(match, x, y): our colours mapped to A7800's, its picture shifted by (x, y)."""
    import numpy as np
    pack = lambda p: p[:, :, 0].astype(np.int64) << 16 | p[:, :, 1].astype(np.int64) << 8 | p[:, :, 2]
    o, t = pack(ours), pack(theirs)
    if t.shape[1] >= 2 * o.shape[1]:
        t = t[:, ::2]
    h, w = min(o.shape[0], t.shape[0]) - 16, min(o.shape[1], t.shape[1]) - 16
    best = (-1.0, 0, 0)
    for dy in range(17):
        for dx in range(17):
            a, b = o[8:8 + h, 8:8 + w], t[dy:dy + h, dx:dx + w]
            if b.shape != a.shape:
                continue
            keys, counts = np.unique(a << 24 | b, return_counts=True)
            top = {}
            for k, c in zip(keys >> 24, counts):
                top[k] = max(top.get(k, 0), c)
            score = sum(top.values()) / a.size
            if score > best[0]:
                best = (score, dx - 8, dy - 8)
    return best


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("out")
    ap.add_argument("--frames", default="120,600")
    ap.add_argument("--bios-ntsc", required=True)
    ap.add_argument("--bios-pal", required=True)
    ap.add_argument("--headless", required=True)
    ap.add_argument("--a7800", default=os.path.join(HERE, "..", "..", ".tools", "a7800"))
    a = ap.parse_args()
    import numpy as np
    from PIL import Image

    frames = sorted(int(f) for f in a.frames.split(","))
    out = os.path.abspath(a.out)
    ours, theirs, rom = (os.path.join(out, d) for d in ("ours", "a7800", "rom"))
    for d in (ours, theirs, rom):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    name = os.path.splitext(os.path.basename(a.game))[0]
    game = os.path.join(out, "game.a78")
    open(game, "wb").write(header(open(a.game, "rb").read(), name))
    pal = open(game, "rb").read()[57] & 1
    bios = os.path.abspath(a.bios_pal if pal else a.bios_ntsc)
    driver = "a7800p" if pal else "a7800"
    with zipfile.ZipFile(os.path.join(rom, driver + ".zip"), "w") as z:
        z.write(bios, "c300558-001a.u7" if pal else "7800.u7")

    headless = os.path.abspath(a.headless)
    ram_log = os.path.join(ours, "ram.bin")
    subprocess.run([headless, game, "--bios", bios, "--frames", str(max(frames) + 10)], check=True,
                   env={**os.environ, "A78_RAM": ram_log}, stdout=subprocess.DEVNULL)
    log = open(ram_log, "rb").read()
    our_ram = [log[i:i + 4096] for i in range(0, len(log), 4096)]

    exe = os.path.join(os.path.abspath(a.a7800), "a7800.exe" if os.name == "nt" else "a7800")
    subprocess.run([exe, driver, "-cart", game, "-rompath", rom, "-snapshot_directory", theirs,
                    "-nvram_directory", theirs,  # emptied above: each run from power-on, no saved cartridge RAM
                    "-autoboot_script", os.path.join(HERE, "a7800.lua"), "-video", "none", "-sound", "none",
                    "-nothrottle", "-skip_gameinfo", "-seconds_to_run", str(max(frames) // 50 + 30)],
                   cwd=out, env={**os.environ, "A7800_FRAMES": ",".join(map(str, frames))},
                   capture_output=True, text=True, timeout=600)

    rows = []
    for f in frames:
        ram_file = os.path.join(theirs, "%05d.ram" % f)
        png = (glob.glob(os.path.join(theirs, "**", "%05d.png" % f), recursive=True) or [""])[0]
        if not os.path.exists(ram_file) or not png:
            raise SystemExit("A7800 wrote nothing for frame %d" % f)
        ram = open(ram_file, "rb").read()
        cands = [(sum(x != y for x, y in zip(our_ram[g - 1], ram)), g)
                 for g in range(max(1, f - 10), min(len(our_ram), f + 10) + 1)]
        diff, g = min(cands, key=lambda c: (c[0], abs(c[1] - f)))
        first = ["%04X" % (0x1800 + i) for i, (x, y) in enumerate(zip(our_ram[g - 1], ram)) if x != y][:8]
        ppm = os.path.join(ours, "%05d.ppm" % g)
        subprocess.run([headless, game, "--bios", bios, "--frames", str(g), "--ppm", ppm], check=True,
                       stdout=subprocess.DEVNULL)
        o, t = Image.open(ppm).convert("RGB"), Image.open(png).convert("RGB")
        match, x, y = compare(np.asarray(o), np.asarray(t))
        rows.append([f, g, diff, " ".join(first), "%.4f" % match, x, y])
        sheet = Image.new("RGB", (o.width + 8 + t.width, max(o.height, t.height)))
        sheet.paste(o, (0, 0))
        sheet.paste(t, (o.width + 8, 0))
        sheet.save(os.path.join(out, "sheet_%05d.png" % f))
    with open(os.path.join(out, "compare.csv"), "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["a7800_frame", "our_frame", "ram_differ", "first_addresses", "pixels_mapped", "x", "y"])
        w.writerows(rows)
    for r in rows:
        print(*r)


if __name__ == "__main__":
    main()

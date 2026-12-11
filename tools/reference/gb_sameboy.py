"""One Game Boy / Color game in SameBoy and in ours, from power-on with no
input, compared at given frames: WRAM and HRAM byte for byte, and the picture.

    python tools/reference/gb_sameboy.py GAME OUT --frames 120,600 --headless PATH [--sameboy DIR]

SameBoy (https://github.com/LIJI32/SameBoy; default DIR .tools/sameboy-src, a
clone of its source) runs through gb_sameboy.c, built once with gcc against
its Core/ into DIR/gb_sameboy.exe; the boot ROMs come from DIR/../sameboy (the
release). The model is the one the header asks for: CGB E or DMG B, as ours.
SameBoy runs the boot ROM; frames count from its end, as ours starts in the
state it leaves. Colour correction is off: ours shows the raw 5-bit colours.

Each SameBoy frame is matched to the closest of our frames by RAM (GB_RAM logs
ours after every frame), as nes_mesen.py does; OUT gets ours/, sameboy/ and
compare.csv: per frame our matching frame, the bytes that differ (first few as
addresses: WRAM offsets, then HRAM as FF80+), and the share of pixels that
agree once each of our colours is mapped to SameBoy's it most often sits on,
against the better of our pictures at that frame and the one before
(our_picture).
"""
import argparse
import csv
import glob
import os
import shutil
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")


def mapped(ours, theirs):
    """The share of pixels whose colour maps to SameBoy's there."""
    import numpy as np
    pack = lambda p: p[:, :, 0].astype(np.int64) << 16 | p[:, :, 1].astype(np.int64) << 8 | p[:, :, 2]
    o, t = pack(ours), pack(theirs)
    h, w = min(o.shape[0], t.shape[0]), min(o.shape[1], t.shape[1])
    o, t = o[:h, :w], t[:h, :w]
    keys, counts = np.unique(o << 24 | t, return_counts=True)
    top = {}
    for k, c in zip(keys >> 24, counts):
        top[k] = max(top.get(k, 0), c)
    return sum(top.values()) / o.size


def build(src):
    exe = os.path.join(src, "gb_sameboy.exe")
    here = os.path.join(HERE, "gb_sameboy.c")
    if not os.path.exists(exe) or os.path.getmtime(exe) < os.path.getmtime(here):  # rebuilt when the harness changes
        core = [c for c in glob.glob(os.path.join(src, "Core", "*.c"))
                if not any(k in c for k in ("debugger", "disassembler", "cheat", "rewind", "symbol_hash"))]
        subprocess.run(["gcc", "-O2", "-std=gnu11", "-D_GNU_SOURCE", "-D_USE_MATH_DEFINES", "-DGB_INTERNAL",
                        "-DGB_DISABLE_DEBUGGER", "-DGB_DISABLE_CHEATS", "-DGB_DISABLE_CHEAT_SEARCH",
                        "-DGB_DISABLE_REWIND", '-DGB_VERSION="ref"', '-DGB_COPYRIGHT_YEAR=""', "-I" + src, "-w",
                        *core, os.path.join(HERE, "gb_sameboy.c"), "-o", exe], check=True)
    return exe


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("out")
    ap.add_argument("--frames", default="120,600")
    ap.add_argument("--headless", required=True)
    ap.add_argument("--sameboy", default=os.path.join(ROOT, ".tools", "sameboy-src"))
    a = ap.parse_args()
    import numpy as np
    from PIL import Image

    frames = sorted(int(f) for f in a.frames.split(","))
    out = os.path.abspath(a.out)
    ours, theirs = os.path.join(out, "ours"), os.path.join(out, "sameboy")
    for d in (ours, theirs):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    src = os.path.abspath(a.sameboy)
    exe = build(src)
    game = os.path.abspath(a.game)
    headless = os.path.abspath(a.headless)
    cgb = open(game, "rb").read()[0x143] & 0x80

    ram_log = os.path.join(ours, "ram.bin")
    subprocess.run([headless, game, "--frames", str(max(frames) + 10)], env={**os.environ, "GB_RAM": ram_log},
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    log = open(ram_log, "rb").read() if os.path.exists(ram_log) else b""
    if log:
        os.remove(ram_log)  # tens of MB per game: a sweep would fill the disk
    size = 0x8000 + 0x7F
    our_ram = [log[i:i + size] for i in range(0, len(log) - size + 1, size)]
    if not our_ram:
        raise SystemExit("ours ran no frame")

    r = subprocess.run([exe, game, os.path.join(src, "..", "sameboy"), "cgb" if cgb else "dmg",
                        ",".join(map(str, frames)), theirs], capture_output=True, text=True, timeout=300)
    if r.returncode:
        raise SystemExit("SameBoy: " + (r.stderr.strip() or "exit %d" % r.returncode))

    rows = []
    for f in frames:
        ram = open(os.path.join(theirs, "%05d.ram" % f), "rb").read()
        n = len(ram) - 0x7F  # SameBoy's WRAM: 8 KB on DMG, 32 KB on CGB
        pick = lambda o: o[:n] + o[0x8000:]
        cands = [(sum(x != y for x, y in zip(pick(our_ram[g - 1]), ram)), g)
                 for g in range(max(1, f - 10), min(len(our_ram), f + 10) + 1)]
        if not cands:
            raise SystemExit("ours stopped before frame %d" % f)
        diff, g = min(cands, key=lambda c: (c[0], abs(c[1] - f)))
        name = lambda i: "%04X" % i if i < n else "FF%02X" % (0x80 + i - n)
        first = [name(i) for i, (x, y) in enumerate(zip(pick(our_ram[g - 1]), ram)) if x != y][:8]
        theirs_px = np.asarray(Image.open(os.path.join(theirs, "%05d.ppm" % f)).convert("RGB"))
        share, picture = "", ""
        for p in (g - 1, g):
            ppm = os.path.join(ours, "%05d.ppm" % p)
            subprocess.run([headless, game, "--frames", str(p), "--ppm", ppm], stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL)
            if p > 0 and os.path.exists(ppm):
                m = mapped(np.asarray(Image.open(ppm).convert("RGB")), theirs_px)
                if share == "" or m > float(share):
                    share, picture = "%.4f" % m, p
        rows.append([f, g, diff, " ".join(first), share, picture])
    with open(os.path.join(out, "compare.csv"), "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["sameboy_frame", "our_frame", "ram_differ", "first_addresses", "pixels_mapped", "our_picture"])
        w.writerows(rows)
    for r in rows:
        print(*r)


if __name__ == "__main__":
    main()

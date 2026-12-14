"""One PC Engine game in Mednafen and in ours, from power-on with no input,
compared at given frames: work RAM byte for byte, and the picture.

    python tools/reference/pce_mednafen.py GAME OUT --frames 120,600 --headless PATH [--core DLL]

Mednafen runs as its libretro core, mednafen_pce (default
.tools/mednafen-pce/mednafen_pce_libretro.dll, from
https://buildbot.libretro.com/nightly/windows/x86_64/latest/), through
libretro_dump.c, built once with gcc into the core's folder. The core's RAM
starts with the 8 KB of work RAM, compared with ours. A game whose name says
Japan runs ours as a PC Engine (PCE_REGION=japan), else as a TurboGrafx-16.

As genesis_blastem.py: each frame matched to the closest of ours by RAM
(PCE_RAM logs ours after every frame), our pictures from two frames before to
two after scored after mapping each of our colours to Mednafen's it most
often sits on, over the area both show after aligning their different crops.
OUT gets ours/, mednafen/ and compare.csv.
"""
import argparse
import csv
import os
import shutil
import subprocess

from gb_sameboy import mapped  # noqa: E402  (same folder)
from genesis_blastem import build  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")


def best_offset(o, t):
    """Best mapped score within 12 pixels of left or center alignment.

    Ours is the displayed dots only; Mednafen's is its fixed window (256 dots at
    5.37 MHz, 343 at 7.16), with the picture placed by HDS. A narrow picture sits
    (HDS - 2) * 8 dots in at 5.37 MHz, near the middle, so it is searched there.
    shortcut: the placement itself is not scored here; vdc_test checks it."""
    center_dx = (o.shape[1] - t.shape[1]) // 2
    columns = range(min(0, center_dx) - 12, max(0, center_dx) + 13)
    best = 0.0
    for dy in range(-12, 13):
        oy, ty = max(0, -dy), max(0, dy)  # row oy of ours over row ty of theirs
        h = min(o.shape[0] - oy, t.shape[0] - ty)
        for dx in columns:
            ox, tx = max(0, dx), max(0, -dx)  # column ox of ours over column tx of theirs
            w = min(o.shape[1] - ox, t.shape[1] - tx)
            if w > 0:
                best = max(best, mapped(o[oy:oy + h, ox:ox + w], t[ty:ty + h, tx:tx + w]))
    return best


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("out")
    ap.add_argument("--frames", default="120,600")
    ap.add_argument("--headless", required=True)
    ap.add_argument("--core", default=os.path.join(ROOT, ".tools", "mednafen-pce", "mednafen_pce_libretro.dll"))
    a = ap.parse_args()
    import numpy as np
    from PIL import Image

    frames = sorted(int(f) for f in a.frames.split(","))
    out = os.path.abspath(a.out)
    ours, theirs = os.path.join(out, "ours"), os.path.join(out, "mednafen")
    for d in (ours, theirs):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    core = os.path.abspath(a.core)
    exe = build(core)
    game = os.path.abspath(a.game)
    headless = os.path.abspath(a.headless)

    ram_log = os.path.join(ours, "ram.bin")
    env = {**os.environ, "PCE_REGION": "japan" if "japan" in os.path.basename(game).lower() else "usa"}
    subprocess.run([headless, game, str(max(frames) + 10), "-"], env={**env, "PCE_RAM": ram_log},
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    log = open(ram_log, "rb").read() if os.path.exists(ram_log) else b""
    if log:
        os.remove(ram_log)  # tens of MB per game: a sweep would fill the disk
    size = 0x2000
    our_ram = [log[i:i + size] for i in range(0, len(log) - size + 1, size)]
    if not our_ram:
        raise SystemExit("ours ran no frame")

    r = subprocess.run([exe, core, game, ",".join(map(str, frames)), theirs], capture_output=True,
                       text=True, timeout=300)
    if r.returncode:
        raise SystemExit("Mednafen: " + (r.stderr.strip() or "exit %d" % r.returncode))

    rows = []
    for f in frames:
        ram = open(os.path.join(theirs, "%05d.ram" % f), "rb").read()[:size]
        pick = lambda o: o
        cands = [(sum(x != y for x, y in zip(pick(our_ram[g - 1]), ram)), g)
                 for g in range(max(1, f - 10), min(len(our_ram), f + 10) + 1)]
        if not cands:
            raise SystemExit("ours stopped before frame %d" % f)
        diff, g = min(cands, key=lambda c: (c[0], abs(c[1] - f)))
        name = lambda i: "%04X" % i
        first = [name(i) for i, (x, y) in enumerate(zip(pick(our_ram[g - 1]), ram)) if x != y][:8]
        theirs_px = np.asarray(Image.open(os.path.join(theirs, "%05d.ppm" % f)).convert("RGB"))
        share, picture = "", ""
        # the picture may be a frame or two from the one the RAM pairs with: try g-2 to g+2
        for p in range(g - 2, g + 3):
            ppm = os.path.join(ours, "%05d.ppm" % p)
            subprocess.run([headless, game, str(p), ppm], env=env, stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL)
            if p > 0 and os.path.exists(ppm):
                o = np.asarray(Image.open(ppm).convert("RGB"))
                m = best_offset(o, theirs_px)
                if share == "" or m > float(share):
                    share, picture = "%.4f" % m, p
        rows.append([f, g, diff, " ".join(first), share, picture])
    with open(os.path.join(out, "compare.csv"), "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["mednafen_frame", "our_frame", "ram_differ", "first_addresses", "pixels_mapped", "our_picture"])
        w.writerows(rows)
    for r in rows:
        print(*r)


if __name__ == "__main__":
    main()

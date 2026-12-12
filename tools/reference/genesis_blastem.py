"""One Genesis game in BlastEm and in ours, from power-on with no input,
compared at given frames: 68000 RAM byte for byte, and the picture.

    python tools/reference/genesis_blastem.py GAME OUT --frames 120,600 --headless PATH [--core DLL]

BlastEm runs as its libretro core (default .tools/blastem/blastem_libretro.dll,
from https://buildbot.libretro.com/nightly/windows/x86_64/latest/) through
libretro_dump.c, built once with gcc into the core's folder. The core keeps
RAM as host-order 16-bit words: swapped to the 68000's byte order.

Each BlastEm frame is matched to the closest of our frames by RAM (GEN_RAM
logs ours after every frame), as gb_sameboy.py does; OUT gets ours/, blastem/
and compare.csv: per frame our matching frame, the RAM bytes that differ
(first few as offsets from $FF0000), and the share of pixels that agree once
each of our colours is mapped to BlastEm's it most often sits on, against
the best of our pictures from two frames before that frame to two after
(our_picture): BlastEm's picture and RAM are up to two frames apart.
Pictures of different sizes (BlastEm may add the border) are cropped at the
centre to the smaller.
"""
import argparse
import csv
import os
import shutil
import subprocess

from gb_sameboy import mapped  # noqa: E402  (same folder)

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")


def build(core):
    exe = os.path.join(os.path.dirname(core), "libretro_dump.exe")
    src = os.path.join(HERE, "libretro_dump.c")
    if not os.path.exists(exe) or os.path.getmtime(exe) < os.path.getmtime(src):
        subprocess.run(["gcc", "-O2", "-w", os.path.join(HERE, "libretro_dump.c"), "-o", exe] + ([] if os.name == "nt" else ["-ldl"]),
                       check=True)
    return exe


def centre(a, h, w):
    y, x = (a.shape[0] - h) // 2, (a.shape[1] - w) // 2
    return a[y:y + h, x:x + w]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("out")
    ap.add_argument("--frames", default="120,600")
    ap.add_argument("--headless", required=True)
    ap.add_argument("--core", default=os.path.join(ROOT, ".tools", "blastem", "blastem_libretro.dll"))
    a = ap.parse_args()
    import numpy as np
    from PIL import Image

    frames = sorted(int(f) for f in a.frames.split(","))
    out = os.path.abspath(a.out)
    ours, theirs = os.path.join(out, "ours"), os.path.join(out, "blastem")
    for d in (ours, theirs):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    core = os.path.abspath(a.core)
    exe = build(core)
    game = os.path.abspath(a.game)
    headless = os.path.abspath(a.headless)

    ram_log = os.path.join(ours, "ram.bin")
    subprocess.run([headless, game, "--frames", str(max(frames) + 10)], env={**os.environ, "GEN_RAM": ram_log},
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    log = open(ram_log, "rb").read() if os.path.exists(ram_log) else b""
    if log:
        os.remove(ram_log)  # tens of MB per game: a sweep would fill the disk
    size = 0x10000
    our_ram = [log[i:i + size] for i in range(0, len(log) - size + 1, size)]
    if not our_ram:
        raise SystemExit("ours ran no frame")

    r = subprocess.run([exe, core, game, ",".join(map(str, frames)), theirs, "--swap16"], capture_output=True,
                       text=True, timeout=300)
    if r.returncode:
        raise SystemExit("BlastEm: " + (r.stderr.strip() or "exit %d" % r.returncode))

    rows = []
    for f in frames:
        ram = open(os.path.join(theirs, "%05d.ram" % f), "rb").read()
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
        # BlastEm's picture is up to two frames from the one its RAM pairs with (the core
        # shows a frame when it ends, not at vblank): try g-2 to g+2
        for p in range(g - 2, g + 3):
            ppm = os.path.join(ours, "%05d.ppm" % p)
            subprocess.run([headless, game, "--frames", str(p), "--ppm", ppm], stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL)
            if p > 0 and os.path.exists(ppm):
                o = np.asarray(Image.open(ppm).convert("RGB"))
                h, w = min(o.shape[0], theirs_px.shape[0]), min(o.shape[1], theirs_px.shape[1])
                m = mapped(centre(o, h, w), centre(theirs_px, h, w))
                if share == "" or m > float(share):
                    share, picture = "%.4f" % m, p
        rows.append([f, g, diff, " ".join(first), share, picture])
    with open(os.path.join(out, "compare.csv"), "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["blastem_frame", "our_frame", "ram_differ", "first_addresses", "pixels_mapped", "our_picture"])
        w.writerows(rows)
    for r in rows:
        print(*r)


if __name__ == "__main__":
    main()

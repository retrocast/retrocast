"""One ColecoVision cartridge in Gearcoleco and in ours, from power-on with
no input, through the BIOS, compared at given frames: the 1 KB of RAM byte
for byte, and the picture.

    python tools/reference/coleco_gearcoleco.py GAME OUT --bios BIOS --headless PATH [--frames 900,1800] [--core SO]

Gearcoleco runs as its libretro core (default
.tools/gearcoleco/gearcoleco_libretro.so, or the .dll, from
https://buildbot.libretro.com/nightly/), through libretro_dump.c, built once
with gcc into the core's folder. The core looks for the BIOS as
colecovision.rom in its system folder, which libretro_dump makes the output
folder. The BIOS screen lasts about 11 seconds: the default frames are past it.

Gearcoleco fills RAM with bytes of its own at power-on (some games seed
their random numbers from them) and runs NTSC: ours starts from its RAM
after the first frame (sg_headless --ram) and runs NTSC too, so PAL is not
compared. As genesis_blastem.py: each frame matched to the closest of ours by RAM
(SG_RAM logs ours after every frame), our pictures from two frames before to
two after scored after mapping each of our colours to Gearcoleco's it most
often sits on (both show the 256 x 192 area); OUT gets ours/, gearcoleco/ and
compare.csv.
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
CORE = os.path.join(ROOT, ".tools", "gearcoleco", "gearcoleco_libretro." + ("dll" if os.name == "nt" else "so"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("out")
    ap.add_argument("--bios", required=True)
    ap.add_argument("--frames", default="900,1800")
    ap.add_argument("--headless", required=True)
    ap.add_argument("--core", default=CORE)
    a = ap.parse_args()
    import numpy as np
    from PIL import Image

    frames = sorted(int(f) for f in a.frames.split(","))
    out = os.path.abspath(a.out)
    ours, theirs = os.path.join(out, "ours"), os.path.join(out, "gearcoleco")
    for d in (ours, theirs):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    core = os.path.abspath(a.core)
    exe = build(core)
    game, bios = os.path.abspath(a.game), os.path.abspath(a.bios)
    shutil.copy(bios, os.path.join(theirs, "colecovision.rom"))

    r = subprocess.run([exe, core, game, ",".join(map(str, sorted({1, *frames}))), theirs], capture_output=True,
                       text=True, timeout=300)
    if r.returncode:
        raise SystemExit("Gearcoleco: " + (r.stderr.strip() or "exit %d" % r.returncode))
    # theirs runs NTSC (the core's default timing) and fills RAM with its own bytes: ours too
    ours_run = [os.path.abspath(a.headless), game, "--bios", bios, "--ntsc",
                "--ram", os.path.join(theirs, "00001.ram"), "--frames"]

    ram_log = os.path.join(ours, "ram.bin")
    subprocess.run(ours_run + [str(max(frames) + 10)], env={**os.environ, "SG_RAM": ram_log},
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    log = open(ram_log, "rb").read() if os.path.exists(ram_log) else b""
    if log:
        os.remove(ram_log)
    step, size = 0x2000, 0x400  # SG_RAM logs the 8 KB buffer; the ColecoVision uses its first 1 KB
    our_ram = [log[i:i + size] for i in range(0, len(log) - step + 1, step)]
    if not our_ram:
        raise SystemExit("ours ran no frame")

    rows = []
    for f in frames:
        ram = open(os.path.join(theirs, "%05d.ram" % f), "rb").read()[:size]
        cands = [(sum(x != y for x, y in zip(our_ram[g - 1], ram)), g)
                 for g in range(max(1, f - 10), min(len(our_ram), f + 10) + 1)]
        if not cands:
            raise SystemExit("ours stopped before frame %d" % f)
        diff, g = min(cands, key=lambda c: (c[0], abs(c[1] - f)))
        first = ["%04X" % (0x6000 + i) for i, (x, y) in enumerate(zip(our_ram[g - 1], ram)) if x != y][:8]
        theirs_px = np.asarray(Image.open(os.path.join(theirs, "%05d.ppm" % f)).convert("RGB"))
        share, picture = "", ""
        # the picture may be a frame or two from the one the RAM pairs with: try g, then g-1 and g+1,
        # then g-2 and g+2 (a tie, as on a still screen, keeps the nearest)
        for p in (q for q in (g, g - 1, g + 1, g - 2, g + 2) if q > 0):
            ppm = os.path.join(ours, "%05d.ppm" % p)
            subprocess.run(ours_run + [str(p), "--ppm", ppm], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            if os.path.exists(ppm):
                m = mapped(np.asarray(Image.open(ppm).convert("RGB")), theirs_px)
                if share == "" or m > float(share):
                    share, picture = "%.4f" % m, p
        rows.append([f, g, diff, " ".join(first), share, picture])
    with open(os.path.join(out, "compare.csv"), "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["gearcoleco_frame", "our_frame", "ram_differ", "first_addresses", "pixels_mapped", "our_picture"])
        w.writerows(rows)
    for r in rows:
        print(*r)


if __name__ == "__main__":
    main()

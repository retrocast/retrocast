"""One Master System, Game Gear or SG-1000 game in Emulicious and in ours, from
power-on with no input, compared at given frames: work RAM byte for byte,
and the picture.

    python tools/reference/sms_emulicious.py GAME OUT --frames 120,600 --headless PATH [--emulicious DIR]

Emulicious (https://emulicious.net; default DIR .tools/emulicious, its
Windows zip) has no headless mode: SmsEmulicious.java drives its core classes
(java runs the source with Emulicious.jar on the class path), without a BIOS,
as ours starts the cartridge directly. A .gg runs as a Game Gear; a .sg or
.sc (SG-1000, SC-3000) on Emulicious's Master System, whose VDP has the
TMS9918's modes, against sg_headless.

Its picture holds the border and blanking around the active area, at a
fixed place (AREA; the 192-line mode, as ours). Then, as genesis_blastem.py:
each frame matched to the closest of ours by RAM
(SMS_RAM logs ours after every frame), pictures from two frames before to two
after scored after mapping each of our colours to Emulicious's it most often
sits on; OUT gets ours/, emulicious/ and compare.csv.
"""
import argparse
import csv
import os
import shutil
import subprocess
import tempfile

from gb_sameboy import mapped  # noqa: E402  (same folder)

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")


# where the active area sits in Emulicious's 342 x 262 picture (found by matching
# edges on Shinobi and Lemmings, whose pictures then agree in every pixel)
AREA = {"sms": (0, 31), "gg": (24, 79)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("out")
    ap.add_argument("--frames", default="120,600")
    ap.add_argument("--headless", required=True)
    ap.add_argument("--emulicious", default=os.path.join(ROOT, ".tools", "emulicious"))
    a = ap.parse_args()
    import numpy as np
    from PIL import Image

    frames = sorted(int(f) for f in a.frames.split(","))
    out = os.path.abspath(a.out)
    ours, theirs = os.path.join(out, "ours"), os.path.join(out, "emulicious")
    for d in (ours, theirs):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    jar = os.path.join(os.path.abspath(a.emulicious), "Emulicious.jar")
    game = os.path.abspath(a.game)
    headless = os.path.abspath(a.headless)

    ram_log = os.path.join(ours, "ram.bin")
    sg = game.lower().endswith((".sg", ".sc"))  # sg_headless logs its RAM unmirrored, as Emulicious's 8 KB
    subprocess.run([headless, game, "--frames", str(max(frames) + 10)], env={**os.environ, "SG_RAM" if sg else "SMS_RAM": ram_log},
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    log = open(ram_log, "rb").read() if os.path.exists(ram_log) else b""
    if log:
        os.remove(ram_log)  # tens of MB per game: a sweep would fill the disk
    size = 0x2000
    our_ram = [log[i:i + size] for i in range(0, len(log) - size + 1, size)]
    if not our_ram:
        raise SystemExit("ours ran no frame")

    gg = game.lower().endswith(".gg")
    # Emulicious keeps cartridge RAM in a .sav beside the game and loads it next time:
    # run it on a copy in an empty folder so every run starts from power-on
    with tempfile.TemporaryDirectory() as tmp:
        copy = os.path.join(tmp, os.path.basename(game))
        shutil.copyfile(game, copy)
        r = subprocess.run(["java", "-cp", jar, os.path.join(HERE, "SmsEmulicious.java"), copy, "gg" if gg else "sms",
                            ",".join(map(str, frames)), theirs], capture_output=True, text=True, timeout=300)
    if r.returncode:
        lines = [x for x in (r.stderr + r.stdout).strip().splitlines() if x.strip()]
        raise SystemExit("Emulicious: " + (lines[0][:160] if lines else "exit %d" % r.returncode))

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
        # the picture may be a frame or two from the one the RAM pairs with: try g-2 to g+2
        for p in range(g - 2, g + 3):
            ppm = os.path.join(ours, "%05d.ppm" % p)
            subprocess.run([headless, game, "--frames", str(p), "--ppm", ppm], stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL)
            if p > 0 and os.path.exists(ppm):
                o = np.asarray(Image.open(ppm).convert("RGB"))
                y, x = AREA["gg" if gg else "sms"]
                # the Game Gear's LCD is 16 lines lower in the 224-line mode
                m = max(mapped(o, theirs_px[t:t + o.shape[0], x:x + o.shape[1]]) for t in ((y, y + 16) if gg else (y,)))
                if share == "" or m > float(share):
                    share, picture = "%.4f" % m, p
        rows.append([f, g, diff, " ".join(first), share, picture])
    with open(os.path.join(out, "compare.csv"), "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["emulicious_frame", "our_frame", "ram_differ", "first_addresses", "pixels_mapped", "our_picture"])
        w.writerows(rows)
    for r in rows:
        print(*r)


if __name__ == "__main__":
    main()

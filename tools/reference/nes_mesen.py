"""One NES game in MesenCE and in ours, from power-on with no input, compared
at given frames: CPU RAM byte for byte and the picture.

    python tools/reference/nes_mesen.py GAME.nes OUT --frames 120,600 --headless PATH [--mesen DIR]

MesenCE (https://github.com/nesdev-org/MesenCE, 2.2.1, the continuation of the
archived Mesen2; default DIR .tools/mesence) runs
in its test-runner mode, without a window. A settings.json beside Mesen.exe
makes it portable (no setup window, nothing in the user's Documents); the
harness writes one if there is none, with script file access on (the Lua
script writes its dumps) and RAM zero at power-on, as ours.

Each Mesen frame is matched to the closest of our frames by RAM (NES_RAM logs
ours after every frame), as tools/reference/a2600_stella.py does. OUT gets
ours/, mesen/ and compare.csv: per frame our matching frame, the RAM bytes that
differ (first few as addresses), and the share of pixels that agree once each
of our colours is mapped to the Mesen colour it most often sits on, against
the better of our pictures at that frame and the one before (our_picture):
Mesen's frame ends at vblank, so its RAM then pairs with the picture ours has
a frame earlier.
"""
import argparse
import csv
import glob
import json
import os
import shutil
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
SETTINGS = {"Debug": {"ScriptWindow": {"AllowIoOsAccess": True}}, "Nes": {"RamPowerOnState": "AllZeros"}}


def mapped(ours, theirs):
    """The share of pixels whose colour maps to Mesen's there."""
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


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("out")
    ap.add_argument("--frames", default="120,600")
    ap.add_argument("--headless", required=True)
    ap.add_argument("--mesen", default=os.path.join(HERE, "..", "..", ".tools", "mesence"))
    a = ap.parse_args()
    import numpy as np
    from PIL import Image

    frames = sorted(int(f) for f in a.frames.split(","))
    out = os.path.abspath(a.out)
    ours, theirs = os.path.join(out, "ours"), os.path.join(out, "mesen")
    for d in (ours, theirs):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    mesen = os.path.abspath(a.mesen)
    settings = os.path.join(mesen, "settings.json")
    if not os.path.exists(settings):
        json.dump(SETTINGS, open(settings, "w"))
    game = os.path.abspath(a.game)
    headless = os.path.abspath(a.headless)

    ram_log = os.path.join(ours, "ram.bin")
    subprocess.run([headless, game, "--frames", str(max(frames) + 10)], env={**os.environ, "NES_RAM": ram_log},
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    log = open(ram_log, "rb").read() if os.path.exists(ram_log) else b""
    if log:
        os.remove(ram_log)  # tens of MB per game: a sweep would fill the disk
    our_ram = [log[i:i + 2048] for i in range(0, len(log), 2048)]
    if not our_ram:
        raise SystemExit("ours ran no frame")

    # power-on, as ours: Mesen keeps battery and EEPROM saves in Saves/ and loads them on the next run
    stem = os.path.splitext(os.path.basename(game))[0]
    for old in glob.glob(os.path.join(glob.escape(os.path.join(mesen, "Saves")), glob.escape(stem) + ".*")):
        os.remove(old)
    subprocess.run([os.path.join(mesen, "Mesen.exe"), "--testrunner", game, os.path.join(HERE, "nes_mesen.lua")],
                   cwd=theirs, env={**os.environ, "NES_FRAMES": ",".join(map(str, frames)), "NES_OUT": theirs},
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300)

    rows = []
    for f in frames:
        ram_file, png = (os.path.join(theirs, "%05d.%s" % (f, x)) for x in ("ram", "png"))
        if not os.path.exists(ram_file) or not os.path.exists(png):
            raise SystemExit("Mesen wrote nothing for frame %d" % f)
        ram = open(ram_file, "rb").read()
        cands = [(sum(x != y for x, y in zip(our_ram[g - 1], ram)), g)
                 for g in range(max(1, f - 10), min(len(our_ram), f + 10) + 1)]
        if not cands:
            raise SystemExit("ours stopped before frame %d" % f)
        diff, g = min(cands, key=lambda c: (c[0], abs(c[1] - f)))
        first = ["%03X" % i for i, (x, y) in enumerate(zip(our_ram[g - 1], ram)) if x != y][:8]
        # Mesen's picture at its frame end is the one ours has a frame earlier (its frame ends at
        # vblank, after the picture; the RAM then is what ours has a frame later): try both
        theirs_px = np.asarray(Image.open(png).convert("RGB"))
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
        w.writerow(["mesen_frame", "our_frame", "ram_differ", "first_addresses", "pixels_mapped", "our_picture"])
        w.writerows(rows)
    for r in rows:
        print(*r)


if __name__ == "__main__":
    main()

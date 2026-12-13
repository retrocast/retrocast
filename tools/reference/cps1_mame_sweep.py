"""Every set of MAME's cps1.cpp in MAME and in ours, the pictures compared at
given frames (no input; no RAM, which MAME's Lua could add).

    python tools/reference/cps1_mame_sweep.py ROMS OUT [--retrocast PATH] [--mame EXE] [--mame-roms DIR] [--frames 600,1800] [--jobs N]

MAME (default .tools/mame/mame.exe, 0.289) snapshots frame F through
tools/arcade/neogeo_mame_snap.lua (NEOGEO_SNAP_FRAME; it counts the screen's
frames, so a reset doesn't restart it), one run a frame, with an empty NVRAM
folder: ours starts with none. Ours runs retrocast --headless ZIP --frames F --ppm. Frame
F is the F-th frame from power-on in both (checked on ffight's warning screen).
--mame-roms: MAME's own copy of the sets, for sets it refuses over files it
doesn't emulate with (PLDs a folder lacks: a zero-filled file of the right size
only makes it warn).

The sets are MAME's own list (-listsource), so a set ours doesn't run, or the
folder lacks, still gets its row, with the reason; name is MAME's (-listfull).
OUT/SET/ holds both pictures; OUT/sweep.csv one row per set and frame:
pixels_mapped is the share of pixels that agree once each of our colours is
mapped to the MAME colour it most often sits on. A set either side can't run
gets one row with the message.
"""
import argparse
import csv
import os
import re
import shutil
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
LUA = os.path.join(HERE, "..", "arcade", "neogeo_mame_snap.lua")


def mapped(ours, theirs):
    """Share of pixels equal once each of our colours is mapped to MAME's."""
    import numpy as np
    from PIL import Image
    a = np.asarray(Image.open(ours).convert("RGB")).astype(np.uint32)
    b = np.asarray(Image.open(theirs).convert("RGB")).astype(np.uint32)
    if a.shape != b.shape:  # a vertical game ours keeps unturned: MAME's snapshot is turned, either way
        if a.shape[1::-1] != b.shape[:2]:
            return 0.0
        return max(mapped_arrays(np.rot90(a, k), b) for k in (1, -1))
    return mapped_arrays(a, b)


def mapped_arrays(a, b):
    import numpy as np
    ka = (a[..., 0] << 16 | a[..., 1] << 8 | a[..., 2]).ravel()
    kb = (b[..., 0] << 16 | b[..., 1] << 8 | b[..., 2]).ravel()
    pairs, counts = np.unique(ka.astype(np.uint64) << 24 | kb, return_counts=True)
    best = {}
    for p, n in zip(pairs, counts):
        c = int(p) >> 24
        if n > best.get(c, (0, 0))[0]:
            best[c] = (n, int(p) & 0xFFFFFF)
    return sum(n for n, _ in best.values()) / ka.size


SOURCE = "/cps1.cpp"  # MAME's driver; cps2_mame_sweep.py sets its own, and ours_run()


def mame_args(name):
    """The machine and its media on MAME's command line, and the folder its snapshots go to."""
    return [name], name


def ours_run(a, name, f, ours):
    """Ours to frame f, its picture into ours."""
    return subprocess.run([a.retrocast, "--headless", os.path.join(a.roms, name + ".zip"), "--frames", str(f), "--ppm", ours],
                          capture_output=True, text=True, timeout=600)


def mame_sets(mame):
    """{set: MAME's full name} of every set in SOURCE."""
    src = subprocess.run([mame, "-listsource"], capture_output=True, text=True).stdout.split()
    sets = {n for n, f in zip(src[::2], src[1::2]) if f.endswith(SOURCE)}
    full = subprocess.run([mame, "-listfull", *sorted(sets)], capture_output=True, text=True).stdout
    return {n: t.strip().strip('"') for n, t in (l.split(None, 1) for l in full.splitlines()[1:]) if n in sets}


def one(name, a):
    if not os.path.exists(os.path.join(a.roms, name + ".zip")):
        return [[name, "", "", "not in the folder"]]
    d = os.path.join(a.out, name)
    os.makedirs(d, exist_ok=True)
    rows = []
    for f in a.frames:
        theirs = os.path.join(d, "mame_%05d.png" % f)
        ours = os.path.join(d, "ours_%05d.ppm" % f)
        if not os.path.exists(theirs):
            with tempfile.TemporaryDirectory() as t:
                env = dict(os.environ, NEOGEO_SNAP_FRAME=str(f))
                args, snaps = mame_args(name)
                r = subprocess.run([a.mame, *args, "-rompath", a.mame_roms, "-hashpath", os.path.join(os.path.dirname(a.mame), "hash"), "-snapshot_directory", t,
                                    "-nvram_directory", os.path.join(t, "nv"), "-cfg_directory", os.path.join(t, "cfg"),
                                    "-autoboot_script", LUA, "-video", "none", "-sound", "none", "-nothrottle",
                                    "-skip_gameinfo", "-seconds_to_run", str(f // 50 + 30)],
                                   capture_output=True, text=True, env=env, cwd=t, timeout=600)
                snap = os.path.join(t, snaps, "0000.png")
                if not os.path.exists(snap):
                    msg = ((r.stdout + r.stderr).strip().splitlines() or ["no snapshot"])[-1]
                    return [[name, f, "", "mame: " + msg[:120]]]
                shutil.copy(snap, theirs)
                rtc = os.path.join(t, snaps, "rtc.txt")  # MAME's calendar start (neogeo_mame_snap.lua), for ours
                if os.path.exists(rtc):
                    shutil.copy(rtc, os.path.join(d, "rtc_%05d.txt" % f))
        if not os.path.exists(ours):
            r = ours_run(a, name, f, ours)
            if r.returncode or not os.path.exists(ours):
                msg = ((r.stdout + r.stderr).strip().splitlines() or ["exit %d" % r.returncode])[-1]
                return [[name, f, "", "ours: " + msg[:120]]]
            ran = re.search(r"tag=(\w+)\s*$", r.stdout, re.M)
            if ran and ran[1] != name:  # the zip's ROMs matched another set of ours
                os.remove(ours)
                return [[name, f, "", "ours: runs it as " + ran[1]]]
        rows.append([name, f, "%.4f" % mapped(ours, theirs), ""])
    print(name, [r[2] for r in rows], flush=True)
    return rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("roms")
    ap.add_argument("out")
    ap.add_argument("--retrocast", default=os.path.join(HERE, "..", "..", "build", "retrocast" + (".exe" if os.name == "nt" else "")))
    ap.add_argument("--mame", default=os.path.join(HERE, "..", "..", ".tools", "mame", "mame.exe"))
    ap.add_argument("--mame-roms", help="the sets for MAME (default ROMS)")
    ap.add_argument("--frames", default="600,1800")
    ap.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))  # sets at once
    a = ap.parse_args()
    a.roms, a.out = os.path.abspath(a.roms), os.path.abspath(a.out)
    a.retrocast, a.mame = os.path.abspath(a.retrocast), os.path.abspath(a.mame)
    a.mame_roms = os.path.abspath(a.mame_roms or a.roms)
    a.frames = [int(x) for x in a.frames.split(",")]
    full = mame_sets(a.mame)
    assert full, "no %s sets from %s" % (SOURCE, a.mame)
    with ThreadPoolExecutor(a.jobs) as ex:
        rows = [[r[0], full[r[0]], *r[1:]] for got in ex.map(lambda n: one(n, a), sorted(full)) for r in got]
    with open(os.path.join(a.out, "sweep.csv"), "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["game", "name", "mame_frame", "pixels_mapped", "error"])
        w.writerows(rows)


if __name__ == "__main__":
    main()

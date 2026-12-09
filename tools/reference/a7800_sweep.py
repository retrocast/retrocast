"""Every cartridge of a folder through a7800.py, at frames 120 and 600.

    python tools/reference/a7800_sweep.py ROMS OUT --bios-ntsc USA.bin --bios-pal EUR.bin --headless PATH [--a7800 DIR] [--jobs N]

Writes OUT/<game>/ (the harness's output; a game already done is kept) and
OUT/sweep.csv, one row per game and frame; a game the harness could not run
gets one row with its last message. --jobs runs N games at once (each has its
own folder, A7800's settings in it).
"""
import argparse
import csv
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))

ap = argparse.ArgumentParser()
ap.add_argument("roms")
ap.add_argument("out")
ap.add_argument("--bios-ntsc", required=True)
ap.add_argument("--bios-pal", required=True)
ap.add_argument("--headless", required=True)
ap.add_argument("--a7800")
ap.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))  # games at once
a = ap.parse_args()
out = os.path.abspath(a.out)
os.makedirs(out, exist_ok=True)
names = [n for n in sorted(os.listdir(a.roms)) if os.path.splitext(n)[1].lower() in (".a78", ".bin")]


def one(name):
    """The game's rows: compare.csv's, or one error row."""
    d = os.path.join(out, re.sub(r"[^A-Za-z0-9]+", "_", os.path.splitext(name)[0]).strip("_"))
    if not os.path.exists(os.path.join(d, "compare.csv")):
        cmd = [sys.executable, os.path.join(HERE, "a7800.py"), os.path.join(a.roms, name), d, "--frames", "120,600",
               "--bios-ntsc", os.path.abspath(a.bios_ntsc), "--bios-pal", os.path.abspath(a.bios_pal),
               "--headless", os.path.abspath(a.headless)]
        if a.a7800:
            cmd += ["--a7800", a.a7800]
        try:
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=600)
            failed = r.returncode and ((r.stdout + r.stderr).strip().splitlines() or ["exit %d" % r.returncode])[-1]
        except subprocess.TimeoutExpired:
            failed = "timed out"
        if failed:
            print(name, "error", failed[:160], flush=True)
            return [[name, "error", "", "", failed[:160], "", "", ""]]
    got = [[name] + row for row in list(csv.reader(open(os.path.join(d, "compare.csv"))))[1:]]
    print(name, got[-1][1:], flush=True)
    return got


with ThreadPoolExecutor(a.jobs) as ex:
    rows = [row for got in ex.map(one, names) for row in got]
with open(os.path.join(out, "sweep.csv"), "w", newline="") as fh:
    w = csv.writer(fh)
    w.writerow(["game", "a7800_frame", "our_frame", "ram_differ", "first_addresses", "pixels_mapped", "x", "y"])
    w.writerows(rows)

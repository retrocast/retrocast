"""Every cartridge of a folder through a5200_altirra.py, at frames 120 and 600.

    python tools/reference/a5200_altirra_sweep.py ROMS OUT --bios 5200.rom --headless PATH [--jobs N]

Writes OUT/<game>/ (the harness's output; a game already done is kept) and
OUT/sweep.csv, one row per game and frame. --jobs runs N games (Altirra
windows) at once; each run has its own settings file. A game that takes
over 10 minutes is an error row.
"""
import argparse, csv, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
ap = argparse.ArgumentParser()
ap.add_argument("roms"); ap.add_argument("out")
ap.add_argument("--bios", required=True); ap.add_argument("--headless", required=True)
ap.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))  # games at once
a = ap.parse_args()
HERE = os.path.dirname(os.path.abspath(__file__))
roms, out = os.path.abspath(a.roms), os.path.abspath(a.out)
snaps = os.path.join(out, "snaps.txt")
os.makedirs(out, exist_ok=True)
open(snaps, "w").write("snap 120" + chr(10) + "snap 600" + chr(10))
names = [n for n in sorted(os.listdir(roms)) if n.lower().endswith(".a52") and "[BIOS]" not in n]


def one(name):
    """The game's rows: compare.csv's, or one error row."""
    d = os.path.join(out, re.sub(r"[^A-Za-z0-9]+", "_", name[:-4]).strip("_"))  # Altirra's debugger splits paths at spaces
    if not os.path.exists(os.path.join(d, "compare.csv")):
        try:
            r = subprocess.run([sys.executable, os.path.join(HERE, "a5200_altirra.py"), os.path.join(roms, name),
                                snaps, d, "--bios", a.bios, "--headless", os.path.abspath(a.headless)],
                               capture_output=True, text=True, timeout=600)
        except subprocess.TimeoutExpired:
            print(name, "error", flush=True)
            return [[name, "error", "timed out", "", "", ""]]
        if r.returncode:
            print(name, "error", flush=True)
            return [[name, "error", ((r.stdout + r.stderr).strip().splitlines() or [""])[-1][:120], "", "", ""]]
    got = [[name] + row for row in list(csv.reader(open(os.path.join(d, "compare.csv"))))[1:]]
    print(name, got[-1][1:], flush=True)
    return got


with ThreadPoolExecutor(a.jobs) as ex:
    rows = [row for got in ex.map(one, names) for row in got]
with open(os.path.join(out, "sweep.csv"), "w", newline="") as fh:
    w = csv.writer(fh); w.writerow(["game", "frame", "ram_diff", "first", "picture", "x", "y"]); w.writerows(rows)

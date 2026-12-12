"""Every .col of a folder (the BIOS, "[BIOS]" in its name, left out) through
coleco_gearcoleco.py, at frames 900 and 1800.

    python tools/reference/coleco_gearcoleco_sweep.py ROMS OUT --bios BIOS --headless PATH [--core SO] [--jobs N]

Writes OUT/<game>/ (the harness's output; a game already done is kept) and
OUT/sweep.csv, one row per game and frame; a game the harness could not run
gets one row with its last message. --jobs runs N games at once.
"""
import argparse
import csv
import os
import queue
import re
import subprocess
import sys
import threading

HERE = os.path.dirname(os.path.abspath(__file__))

ap = argparse.ArgumentParser()
ap.add_argument("roms")
ap.add_argument("out")
ap.add_argument("--bios", required=True)
ap.add_argument("--headless", required=True)
ap.add_argument("--core")
ap.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))  # games at once
a = ap.parse_args()
sys.path.insert(0, HERE)
from genesis_blastem import build  # once, before the jobs start
from coleco_gearcoleco import CORE
build(os.path.abspath(a.core or CORE))
out = os.path.abspath(a.out)
os.makedirs(out, exist_ok=True)
names = sorted(n for n in os.listdir(a.roms) if n.lower().endswith(".col") and "[BIOS]" not in n)
stem = lambda name: re.sub(r"[^A-Za-z0-9]+", "_", os.path.splitext(name)[0]).strip("_")
folder = lambda name: os.path.join(out, stem(name) + "_" + os.path.splitext(name)[1][1:].lower())
failed = {}
todo = queue.Queue()
for name in names:
    if not os.path.exists(os.path.join(folder(name), "compare.csv")):
        todo.put(name)


def worker():
    while True:
        try:
            name = todo.get_nowait()
        except queue.Empty:
            return
        cmd = [sys.executable, os.path.join(HERE, "coleco_gearcoleco.py"), os.path.join(a.roms, name), folder(name),
               "--bios", os.path.abspath(a.bios), "--headless", os.path.abspath(a.headless)]
        if a.core:
            cmd += ["--core", a.core]
        try:
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=600)
            error = r.returncode and ((r.stdout + r.stderr).strip().splitlines() or ["exit %d" % r.returncode])[-1]
        except subprocess.TimeoutExpired:
            error = "timed out"
        if error:
            failed[name] = error[:160]
        print(name, "error " + error[:160] if error else "done", flush=True)


threads = [threading.Thread(target=worker) for _ in range(max(1, a.jobs))]
for t in threads:
    t.start()
for t in threads:
    t.join()

rows = []
for name in names:
    if name in failed:
        rows.append([name, "error", "", "", failed[name], "", ""])
        continue
    for row in list(csv.reader(open(os.path.join(folder(name), "compare.csv"))))[1:]:
        rows.append([name] + row)
with open(os.path.join(out, "sweep.csv"), "w", newline="") as fh:
    w = csv.writer(fh)
    w.writerow(["game", "gearcoleco_frame", "our_frame", "ram_differ", "first_addresses", "pixels_mapped", "our_picture"])
    w.writerows(rows)

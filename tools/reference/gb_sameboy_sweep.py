"""Every .gb and .gbc of a folder through gb_sameboy.py, at frames 120 and 600.

    python tools/reference/gb_sameboy_sweep.py ROMS OUT --headless PATH [--sameboy DIR] [--jobs N]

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
ap.add_argument("--headless", required=True)
ap.add_argument("--sameboy")
ap.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))  # games at once
a = ap.parse_args()
sys.path.insert(0, HERE)
from gb_sameboy import ROOT, build  # once, before the jobs start
build(os.path.abspath(a.sameboy or os.path.join(ROOT, ".tools", "sameboy-src")))
out = os.path.abspath(a.out)
os.makedirs(out, exist_ok=True)
names = sorted(n for n in os.listdir(a.roms) if n.lower().endswith((".gb", ".gbc")))
stem = lambda name: re.sub(r"[^A-Za-z0-9]+", "_", os.path.splitext(name)[0]).strip("_")
both = {stem(n) for n in names if n.lower().endswith(".gb")}  # a .gb and a .gbc of one name: the .gbc gets _gbc
folder = lambda name: os.path.join(out, stem(name) + ("_gbc" if name.lower().endswith(".gbc") and stem(name) in both else ""))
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
        cmd = [sys.executable, os.path.join(HERE, "gb_sameboy.py"), os.path.join(a.roms, name), folder(name),
               "--frames", "120,600", "--headless", os.path.abspath(a.headless)]
        if a.sameboy:
            cmd += ["--sameboy", a.sameboy]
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
    w.writerow(["game", "sameboy_frame", "our_frame", "ram_differ", "first_addresses", "pixels_mapped", "our_picture"])
    w.writerows(rows)

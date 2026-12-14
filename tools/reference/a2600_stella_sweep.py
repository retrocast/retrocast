"""Every cartridge of a folder through a2600_stella.py, at frames 120 and 600.

    python tools/reference/a2600_stella_sweep.py ROMS OUT --headless PATH [--stella DIR] [--jobs N]

Writes OUT/<game>/ (the harness's output; a game already done is kept) and
OUT/sweep.csv, one row per game and frame; a game the harness could not run
gets one row with its last message. --jobs runs N games at once, each worker
with its own copy of the Stella folder in OUT/_stellaN (the harness writes its
script there).
"""
import argparse
import csv
import os
import queue
import re
import shutil
import subprocess
import sys
import threading

HERE = os.path.dirname(os.path.abspath(__file__))

ap = argparse.ArgumentParser()
ap.add_argument("roms")
ap.add_argument("out")
ap.add_argument("--headless", required=True)
ap.add_argument("--stella", default=os.path.join(HERE, "..", "..", ".tools", "stella", "bin", "Stella-7.0c"))
ap.add_argument("--match-riot-timer", action="store_true", help="match Stella’s startup INTIM per game")
ap.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))  # games at once
a = ap.parse_args()
out = os.path.abspath(a.out)
os.makedirs(out, exist_ok=True)
names = sorted(n for n in os.listdir(a.roms) if os.path.splitext(n)[1].lower() in (".a26", ".bin"))
folder = lambda name: os.path.join(out, re.sub(r"[^A-Za-z0-9]+", "_", os.path.splitext(name)[0]).strip("_"))
failed = {}
todo = queue.Queue()
for name in names:
    if not os.path.exists(os.path.join(folder(name), "compare.csv")):
        todo.put(name)


def worker(stella):
    while True:
        try:
            name = todo.get_nowait()
        except queue.Empty:
            return
        cmd = [sys.executable, os.path.join(HERE, "a2600_stella.py"), os.path.join(a.roms, name), folder(name),
               "--frames", "120,600", "--headless", os.path.abspath(a.headless), "--stella", stella]
        if a.match_riot_timer:
            cmd.append("--match-riot-timer")
        try:
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
            error = r.returncode and ((r.stdout + r.stderr).strip().splitlines() or ["exit %d" % r.returncode])[-1]
        except subprocess.TimeoutExpired:
            error = "timed out"
        if error:
            failed[name] = error[:160]
        print(name, "error " + error[:160] if error else "done", flush=True)


stellas = [os.path.abspath(a.stella)]
if a.jobs > 1:
    stellas = []
    for i in range(a.jobs):
        copy = os.path.join(out, "_stella%d" % i)
        if not os.path.exists(copy):
            shutil.copytree(a.stella, copy)
        stellas.append(copy)
threads = [threading.Thread(target=worker, args=(s,)) for s in stellas]
for t in threads:
    t.start()
for t in threads:
    t.join()

rows = []
for name in names:
    if name in failed:
        rows.append([name, "error", "", "", failed[name], "", "", ""])
        continue
    for row in list(csv.reader(open(os.path.join(folder(name), "compare.csv"))))[1:]:
        rows.append([name] + row)
with open(os.path.join(out, "sweep.csv"), "w", newline="") as fh:
    w = csv.writer(fh)
    w.writerow(["game", "stella_frame", "our_frame", "ram_differ", "first_addresses", "pixels_agree", "our_top_line", "pixels_mapped"])
    w.writerows(rows)

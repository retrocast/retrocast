"""Compare a Nintendo 64 library with Mupen64Plus-Next (libretro) and angrylion's renderer.

    python tools/reference/n64_mupen_sweep.py FOLDER OUT --headless n64_headless --core mupen64plus_next_libretro.dll

Every game of FOLDER (.z64, .v64, .n64, also in a .7z or .zip, subfolders too) runs from
power-on without input. Mupen64Plus does not keep a console's time, so a game reaches a
picture some fields earlier or later there: ours at each of --frames is compared with every
second one of the core's up to --window fields away, and the closest counts. Both have a
Controller Pak: many games stop at a warning without one.
OUT/sweep.csv: the field, the share of pixels within 8 levels and exactly the same, how many
fields away the closest was, the colours of ours. Needs numpy; 7-Zip for .7z.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

import numpy as np
from genesis_blastem import build

ROMS = (".z64", ".v64", ".n64")
SEVENZIP = shutil.which("7z") or r"C:\Program Files\7-Zip\7z.exe"
FIELDS = ("game", "frame", "status", "within_8", "exact", "fields_away", "colours", "detail")
OPTIONS = [part for option in ("rdp-plugin=angrylion", "rsp-plugin=parallel", "cpucore=cached_interpreter",
                               "angrylion-multithread=1", "angrylion-sync=High", "pak1=memory")
           for part in ("--option", "mupen64plus-" + option)]


def run(command, timeout=240):
    return subprocess.run([str(c) for c in command], capture_output=True, text=True, errors="replace", timeout=timeout)


def picture(path):
    data = path.read_bytes()
    width, height = map(int, data.split(None, 3)[1:3])
    return np.frombuffer(data[len(data) - width * height * 3:], np.uint8).reshape(height, width, 3).astype(np.int16)


def closest(ours, folder, frame, window):
    """(within 8, exact, fields away) for the core's picture nearest to ours, or None: none of its size."""
    best = None
    for f in range(frame - window, frame + window + 1, 2):
        theirs = picture(folder / f"{f:05}.ppm")
        # an interlaced picture is one field here and both in the core's
        fields = (theirs[::2], theirs[1::2]) if len(theirs) == 2 * len(ours) else (theirs,)
        for field in fields:
            if field.shape != ours.shape:
                continue
            error = np.abs(ours - field).max(2)
            found = (float((error <= 8).mean()), float((error == 0).mean()), f - frame)
            best = max(best or found, found)
    return best


def check(path, args, reference):
    name = path.name
    with TemporaryDirectory(dir=args.out) as tmp:
        folder = Path(tmp)
        rom = path
        try:
            if path.suffix.lower() not in ROMS:
                run([SEVENZIP, "e", "-y", "-o" + tmp, path])
                rom = max((f for f in folder.iterdir() if f.suffix.lower() in ROMS), key=lambda f: f.stat().st_size, default=None)
                if not rom:
                    return [(name, "", "no ROM in the archive", "", "", "", "", "")]
            ours = {}
            for frame in args.frames:
                r = run([args.headless, rom, "--frames", frame, "--ppm", folder / "ours"])
                if r.returncode:
                    return [(name, "", "refused", "", "", "", "", r.stderr.strip()[:200])]
                if (folder / "ours").exists():  # none before the game sets the VI up
                    ours[frame] = picture(folder / "ours")
            wanted = sorted({f for frame in args.frames for f in range(frame - args.window, frame + args.window + 1, 2)})
            r = run([reference, args.core, rom, ",".join(map(str, wanted)), folder, "--pictures", *OPTIONS])
            if r.returncode:
                return [(name, "", "the reference failed", "", "", "", "", f"exit {r.returncode}: {r.stderr.strip()[-160:]}")]
            rows = []
            for frame in args.frames:
                if frame not in ours:
                    rows.append((name, frame, "no picture", "", "", "", "", ""))
                    continue
                colours = len(np.unique(ours[frame].reshape(-1, 3), axis=0))
                found = closest(ours[frame], folder, frame, args.window)
                rows.append((name, frame, "compared", f"{found[0]:.4f}", f"{found[1]:.4f}", found[2], colours, "") if found
                            else (name, frame, "another size", "", "", "", colours, f"{ours[frame].shape[1::-1]}"))
            return rows
        except (OSError, ValueError, subprocess.TimeoutExpired) as error:
            return [(name, "", "error", "", "", "", "", str(error)[:200])]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("roms", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--headless", type=Path, required=True)
    parser.add_argument("--core", type=Path, required=True)
    parser.add_argument("--frames", type=int, nargs="+", default=[600, 1200])
    parser.add_argument("--window", type=int, default=180, help="more for games that load at another speed")
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 1) * 3 // 4))
    parser.add_argument("--match", default="", help="only the games whose name holds this")
    args = parser.parse_args()
    if not 0 <= args.window < min(args.frames) or args.jobs < 1:
        parser.error("frames must be above the window, and jobs positive")
    for key in ("headless", "core", "out"):
        setattr(args, key, getattr(args, key).resolve())
    args.out.mkdir(parents=True, exist_ok=True)
    reference = Path(build(str(args.core))).resolve()
    games = sorted((p for p in args.roms.rglob("*") if p.suffix.lower() in ROMS + (".7z", ".zip") and args.match in p.name),
                   key=lambda p: p.name)
    with (args.out / "sweep.csv").open("w", newline="", encoding="utf-8") as file, ThreadPoolExecutor(args.jobs) as pool:
        writer = csv.writer(file)
        writer.writerow(FIELDS)
        for i, rows in enumerate(pool.map(lambda p: check(p, args, reference), games), 1):
            writer.writerows(rows)
            file.flush()
            if i % 50 == 0 or i == len(games):
                print(f"{i}/{len(games)}", flush=True)


if __name__ == "__main__":
    main()

"""Every SNES cartridge in a folder recompiled and run in lockstep with the interpreter.

    python tools/reference/snes_diff.py FOLDER OUT --build DIR [--cc gcc] [--frames N] [--jobs N]

DIR is a gcc or clang build with SYSTEMS=snes. Each game
(.sfc/.smc, or a .zip holding one) is copied out of FOLDER, traced for N frames
(snes_headless --trace), turned into C (the build's snesrecomp),
compiled, and run for N frames with --diff: every instruction's bus cycles and
CPU state, and the whole machine after every frame, against the interpreter.
OUT/diff.csv: the result, where it diverged, and the share of instructions run
recompiled. Games already done (OUT/<name>.json) are kept: delete OUT to run again.
"""
import argparse
import csv
import glob
import json
import os
import re
import subprocess
import sys
import tempfile
import zipfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXE = ".exe" if os.name == "nt" else ""
SUFFIXES = (".sfc", ".smc", ".swc", ".fig")
FIELDS = ("game", "result", "frame", "pc", "compiled", "interpreted", "share", "detail")


def rom_bytes(path):
    if not path.lower().endswith(".zip"):
        with open(path, "rb") as f:
            return f.read()
    with zipfile.ZipFile(path) as z:
        members = [m for m in z.infolist() if m.filename.lower().endswith(SUFFIXES)]
        if len(members) != 1:
            raise ValueError(f"{len(members)} cartridge images in archive")
        return z.read(members[0])


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("folder")
    ap.add_argument("out")
    ap.add_argument("--build", required=True)
    ap.add_argument("--cc", default="gcc")
    ap.add_argument("--frames", type=int, default=1800)
    ap.add_argument("--jobs", type=int, default=4)
    a = ap.parse_args()
    out, build = (os.path.abspath(p) for p in (a.out, a.build))
    os.makedirs(out, exist_ok=True)
    headless = os.path.join(build, "snes_headless" + EXE)
    inc = ["-I" + os.path.join(ROOT, d) for d in ("cpu/65816", "cpu/spc700", "systems/snes/runtime")]
    libs = [os.path.join(build, p) for p in ("sys_snes/libsnes_machine.a", "sys_snes/libsnes_apu.a",
                                             "cpu_65816/libcpu65816.a", "cpu_spc700/libspc700.a", "libcore.a")]
    for path in [headless, os.path.join(build, "snesrecomp" + EXE)] + libs:
        if not os.path.isfile(path):
            sys.exit(f"{path}: not found (a gcc/clang build with SYSTEMS=snes)")

    def game(name):
        done = os.path.join(out, name + ".json")
        if os.path.exists(done):
            with open(done, encoding="utf-8") as f:
                return json.load(f)
        row = dict.fromkeys(FIELDS, "")
        row["game"] = name
        with tempfile.TemporaryDirectory() as work:
            rom, trace = os.path.join(work, "game.sfc"), os.path.join(work, "game.trace")
            try:
                with open(rom, "wb") as f:
                    f.write(rom_bytes(os.path.join(a.folder, name)))
                frames = str(a.frames)
                r = subprocess.run([headless, "--trace", trace, rom, frames, "-"],
                                   capture_output=True, text=True, timeout=600)
                if r.returncode:
                    row["result"] = "unsupported" if r.returncode == 3 else "trace failed"
                    row["detail"] = r.stderr.strip()[:200]
                else:
                    blocks = os.path.join(work, "blocks.inc")
                    subprocess.run([os.path.join(build, "snesrecomp" + EXE), "-o", blocks, "--trace", trace],
                                   check=True, capture_output=True, timeout=600)
                    exe = os.path.join(work, "game" + EXE)
                    c = subprocess.run([a.cc, "-O1", "-std=c11", "-DSNES_RECOMPILED_HEADLESS", "-I" + work, *inc,
                                        *glob.glob(os.path.join(work, "blocks_*.c")),
                                        os.path.join(ROOT, "systems/snes/recomp/compile.c"),
                                        os.path.join(ROOT, "systems/snes/tests/headless.c"), *libs, "-o", exe],
                                       capture_output=True, text=True, timeout=1800)
                    if c.returncode:
                        row["result"], row["detail"] = "compile failed", c.stderr.strip()[-200:]
                    else:
                        r = subprocess.run([exe, "--diff", rom, frames, "-"],
                                           capture_output=True, text=True, timeout=1800)
                        m = re.search(r"compiled instructions=(\d+) interpreted=(\d+)", r.stdout)
                        if m:
                            row["compiled"], row["interpreted"] = int(m[1]), int(m[2])
                            total = row["compiled"] + row["interpreted"]
                            row["share"] = round(row["compiled"] / total, 4) if total else ""
                        d = re.search(r"diverged at frame (\d+), PC ([0-9a-f]+)", r.stderr)
                        row["result"] = "same" if r.returncode == 0 else "diverged" if d else "failed"
                        if d:
                            row["frame"], row["pc"] = int(d[1]), d[2]
                        elif r.returncode:
                            row["detail"] = (r.stderr or r.stdout).strip()[:200]
            except (OSError, ValueError, zipfile.BadZipFile, subprocess.SubprocessError) as error:
                row["result"], row["detail"] = "error", str(error)[:200]
        with open(done, "w", encoding="utf-8") as f:
            json.dump(row, f)
        print(f"{row['result']:12} {row['share']!s:7} {name}", flush=True)
        return row

    names = sorted(n for n in os.listdir(a.folder) if n.lower().endswith(SUFFIXES + (".zip",)))
    with ThreadPoolExecutor(a.jobs) as pool:
        rows = list(pool.map(game, names))
    with open(os.path.join(out, "diff.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, FIELDS)
        w.writeheader()
        w.writerows(rows)
    counts = {}
    for row in rows:
        counts[row["result"]] = counts.get(row["result"], 0) + 1
    print(counts)


if __name__ == "__main__":
    main()

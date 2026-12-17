"""One Atari 2600 game in Stella and in ours, compared at given frames: RAM
byte for byte and the picture.

    python tools/reference/a2600_stella.py GAME.a26 OUT --frames 60,300 --headless PATH [--stella DIR]

Windows only as written (Stella's Windows build). DIR (default
.tools/stella/bin/Stella-7.0c, the gitignored tools folder) holds Stella.exe;
-baseinappdir keeps its settings there. No input in either.

Stella starts in its debugger, which runs autoexec.script: for each frame,
"frame N" then a RAM dump and a snapshot, each under its own exec prefix.
Stella's frame F is the F-th VSYNC after power-on, as our tia.frames counts,
but the two may not start counting at the same point, so each Stella dump is
matched to the closest of our frames' RAM (A26_RAM logs ours after every
frame) and the offset is reported. OUT gets stella/, ours/ and compare.csv:
per frame the matching frame of ours, the RAM bytes that differ and the share
of pixels that agree (Stella's snapshot is 2x wide; ours is scaled to it),
exactly and with each of our colours mapped to Stella's (agree()).
"""
import argparse
import csv
import os
import re
import shutil
import subprocess
import time

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_STELLA = os.path.join(HERE, "..", "..", ".tools", "stella", "bin", "Stella-7.0c")


def stella(rom, frames, out, folder, timeout=60, timer=None):
    """Stella's RAM (128 bytes) and snapshot path for each frame."""
    os.makedirs(out, exist_ok=True)
    lines, last = [], 0
    if timer is not None:
        # Capture INTIM during the same power-on as the reference frames.
        with open(os.path.join(out, "timer.script"), "w") as script:
            script.write("dump 284 284 1\n")
        lines.append("exec timer timer")
    for f in frames:
        script = os.path.join(out, f"f{f}.script")
        with open(script, "w") as s:
            s.write(f"frame #{f - last}\ndump 80 ff 1\nsaveSnap\n")  # '#': the debugger reads hex otherwise
        lines.append(f"exec f{f} f{f}")  # found in -userdir (exec takes no quoted path)
        last = f
    with open(os.path.join(folder, "autoexec.script"), "w") as s:
        s.write("\n".join(lines) + "\n")
    # a SaveKey or AtariVox EEPROM from an earlier run (Stella keeps it in its own nvram/): power-on, as ours
    shutil.rmtree(os.path.join(folder, "nvram"), ignore_errors=True)
    # RAM and A/X/Y/P zero at power-on, as ours (Stella's player defaults randomise them)
    p = subprocess.Popen([os.path.join(folder, "Stella.exe"), "-baseinappdir", "-debug",
                          "-plr.ramrandom", "false", "-plr.cpurandom", "0",
                          "-snapsavedir", out, "-userdir", out, rom])
    want = [f"_dbg_f{f}.dump" for f in frames]
    if timer is not None:
        want.append("_dbg_timer.dump")
    try:
        for _ in range(timeout * 4):
            names = os.listdir(out)
            if all(any(n.endswith(w) for n in names) for w in want) and \
               sum(n.endswith(".png") for n in names) >= len(frames):
                time.sleep(0.5)
                break
            time.sleep(0.25)
        else:
            raise SystemExit("Stella wrote no dumps (is Stella.exe in " + folder + "?)")
    finally:
        p.kill()
    if timer is not None:
        dump = next(n for n in os.listdir(out) if n.endswith("_dbg_timer.dump"))
        with open(os.path.join(out, dump)) as stream:
            reading = re.search(r"^0?284:\s+([0-9a-f]{2})", stream.read(), re.I | re.M)
        if reading is None:
            raise ValueError("Stella did not dump the startup INTIM value")
        timer.append(int(reading[1], 16))
    result = {}
    for f in frames:
        dump = next(n for n in os.listdir(out) if n.endswith(f"_dbg_f{f}.dump"))
        ram = bytearray()
        for line in open(os.path.join(out, dump)):
            m = re.match(r"([0-9a-f]{2}): (.*)", line)
            if m:
                ram += bytes(int(x, 16) for x in m.group(2).replace("-", " ").split())
        snap = next((n for n in os.listdir(out) if f"_dbg_f{f}_" in n and n.endswith(".png")), None)
        result[f] = (bytes(ram[:128]), snap and os.path.join(out, snap))
    return result


def ours(rom, frames, out, headless, options=()):
    """Our RAM after every frame up to the last asked, and a picture at each closest frame (later)."""
    os.makedirs(out, exist_ok=True)
    log = os.path.join(out, "ram.bin")
    env = dict(os.environ, A26_RAM=log)
    subprocess.run([headless, rom, "--frames", str(max(frames) + 60), *options], env=env, check=True, stdout=subprocess.DEVNULL)
    data = open(log, "rb").read()
    return [data[i:i + 128] for i in range(0, len(data), 128)]


def picture(rom, frame, path, headless, options=()):
    subprocess.run([headless, rom, "--frames", str(frame), "--ppm", path, *options], check=True, stdout=subprocess.DEVNULL)
    return path


def agree(ours_ppm, stella_png):
    """(exact, mapped, line): the share of pixels that agree in colour, the
    share once each of our colours is mapped to the Stella colour it most
    often sits on (tells a palette difference from a wrong picture), and the
    line of ours at Stella's top: ours is every line at 160 wide, Stella's
    snapshot the visible ones at 320, so ours is doubled across and slid down."""
    import numpy as np
    from PIL import Image
    b = np.asarray(Image.open(stella_png).convert("RGB")).astype(np.int64)
    a = np.asarray(Image.open(ours_ppm).convert("RGB")).astype(np.int64)
    b = b[:, :, 0] << 16 | b[:, :, 1] << 8 | b[:, :, 2]
    a = (a[:, :, 0] << 16 | a[:, :, 1] << 8 | a[:, :, 2]).repeat(-(-b.shape[1] // a.shape[1]), axis=1)[:, :b.shape[1]]
    h = b.shape[0]
    best = (0.0, 0.0, 0)
    for dy in range(0, a.shape[0] - h + 1):
        o = a[dy:dy + h]
        exact = float((o == b).mean())
        keys, counts = np.unique(o << 24 | b, return_counts=True)
        top = {}
        for k, c in zip(keys >> 24, counts):
            top[k] = max(top.get(k, 0), c)
        best = max(best, (exact, sum(top.values()) / b.size, dy), key=lambda t: (t[1], t[0]))
    return best


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("out")
    ap.add_argument("--frames", default="60,300")
    ap.add_argument("--headless", required=True)
    ap.add_argument("--stella", default=DEFAULT_STELLA)
    ap.add_argument("--match-riot-timer", action="store_true", help="use Stella's startup INTIM in both runs")
    a = ap.parse_args()
    a.headless = os.path.abspath(a.headless)  # ours() runs it from another folder
    frames = sorted(int(f) for f in a.frames.split(","))
    rom = os.path.abspath(a.rom)
    timer = [] if a.match_riot_timer else None
    st = stella(rom, frames, os.path.abspath(os.path.join(a.out, "stella")), os.path.abspath(a.stella), timer=timer)
    options = ["--riot-timer", str(timer[0])] if timer else []
    if timer:
        print(f"Stella startup INTIM: ${timer[0]:02X}")
    our_ram = ours(rom, frames, os.path.join(a.out, "ours"), a.headless, options)
    rows = []
    for f in frames:
        ram, snap = st[f]
        # the closest of our frames within 10 of F
        cands = [(sum(x != y for x, y in zip(our_ram[g - 1], ram)), g) for g in range(max(1, f - 10), min(len(our_ram), f + 10) + 1)]
        diff, g = min(cands, key=lambda c: (c[0], abs(c[1] - f)))
        first = [f"{0x80 + i:02X}" for i, (x, y) in enumerate(zip(our_ram[g - 1], ram)) if x != y][:8]
        share, mapped, dy = agree(picture(rom, g, os.path.join(a.out, "ours", f"f{g}.ppm"), a.headless, options), snap) if snap else (None, None, 0)
        rows.append([f, g, diff, " ".join(first), f"{share:.4f}" if snap else "", dy, f"{mapped:.4f}" if snap else ""])
        print(f"stella frame {f}: our frame {g}, {diff} RAM bytes differ {' '.join(first)}, pixels agree {rows[-1][4]}, "
              f"{rows[-1][6]} with colours mapped (our line {dy} at Stella's top)")
    with open(os.path.join(a.out, "compare.csv"), "w", newline="") as c:
        w = csv.writer(c)
        w.writerow(["stella_frame", "our_frame", "ram_differ", "first_addresses", "pixels_agree", "our_top_line", "pixels_mapped"])
        w.writerows(rows)


if __name__ == "__main__":
    main()

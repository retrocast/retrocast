"""One Atari 5200 game in Altirra and in ours, compared at the script's snap
frames: RAM byte for byte and the picture.

    python tools/reference/a5200_altirra.py GAME.a52 SCRIPT OUT --bios 5200.rom --headless PATH [--altirra DIR]

Windows only (Altirra is a Windows program). DIR (default .tools/altirra, the
gitignored tools folder) holds Altirra64.exe; --bios is copied to
DIR/firmware/5200.rom and each run gets fresh settings (settings()).
Altirra has controller 1 at rest and 2-4 unplugged, so ours run "unplugged"
too (players 2-4 read 228): a game's stick code takes the same path and time.

SCRIPT: "snap F ..." lines (atari5200_headless --script). Altirra cannot take
our input lines, so a script with any is refused.
shortcut: no input in Altirra; feed its debugger or window keys when a game
needs play past its title.

Altirra runs once per snap: its debugger runs to scan line 0 F times (gs 0:
where our frames end), writes RAM, and the picture is taken from its window (PrintWindow). OUT gets ours/, altirra/,
sheet_NNNNN.png (ours left, Altirra right) and compare.csv: per snap the RAM
bytes that differ (and the first few addresses) and the share of pixels that
agree once each of our colours is mapped to the Altirra colour it most often
sits on (the palettes differ), with Altirra's picture shifted (x, y) to fit.
"""
import argparse
import csv
import ctypes
import os
import shutil
import subprocess
import time
from ctypes import wintypes

HERE = os.path.dirname(os.path.abspath(__file__))
TWO_CHIP_SOURCE = os.path.join(HERE, "..", "..", "systems", "atari5200", "runtime", "cart.c")


def car(data, two_chip):
    """Altirra's CAR header: the 5200 cartridge type by size."""
    kind = {4096: 20, 8192: 19, 16384: 6 if two_chip else 16, 32768: 4, 40960: 7}[len(data)]
    if len(data) == 40960:  # Bounty Bob's dump has its fixed 8K first; Altirra knows only type 7, fixed 8K last
        data = data[0x2000:] + data[:0x2000]
    return b"CART" + kind.to_bytes(4, "big") + (sum(data) & 0xFFFFFFFF).to_bytes(4, "big") + bytes(4) + data


def window_picture(pid):
    """The client area of the process's "Video Display" child, as RGB."""
    from PIL import Image
    u, g = ctypes.windll.user32, ctypes.windll.gdi32
    found = []
    proc = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    def child(h, _):
        buf = ctypes.create_unicode_buffer(64)
        u.GetWindowTextW(h, buf, 64)
        if buf.value == "Video Display" and u.IsWindowVisible(h):
            found.append(h)
        return True

    def top(h, _):
        owner = wintypes.DWORD()
        u.GetWindowThreadProcessId(h, ctypes.byref(owner))
        if owner.value == pid:
            u.EnumChildWindows(h, proc(child), 0)
        return True

    u.EnumWindows(proc(top), 0)
    if not found:
        return None
    h = found[0]
    r = wintypes.RECT()
    u.GetClientRect(h, ctypes.byref(r))
    w, ht = r.right, r.bottom
    screen = u.GetDC(h)
    dc = g.CreateCompatibleDC(screen)
    bmp = g.CreateCompatibleBitmap(screen, w, ht)
    g.SelectObject(dc, bmp)
    u.PrintWindow(h, dc, 3)  # client area, full content
    header = (ctypes.c_uint32 * 10)(40, w, (-ht) & 0xFFFFFFFF, 1 | (32 << 16), 0, 0, 0, 0, 0, 0)
    pixels = ctypes.create_string_buffer(w * ht * 4)
    g.GetDIBits(dc, bmp, 0, ht, pixels, header, 0)
    g.DeleteObject(bmp), g.DeleteDC(dc), u.ReleaseDC(h, screen)
    return Image.frombuffer("RGB", (w, ht), pixels.raw, "raw", "BGRX", 0, 1)


def settings(path):
    """Altirra's settings (its .ini, read with /portablealt): the BIOS at
    firmware\\5200.rom beside Altirra64.exe, registered under the id Altirra
    gives a path (FNV-1a of it in lower case, top bit set: firmwaremanager.cpp),
    the point filter at 2x, our 192 colour clocks by 240 lines, RAM zero; it runs
    on without focus."""
    rel = "firmware\\5200.rom"
    h = 14695981039346656037
    for c in rel.lower():
        h = ((h ^ ord(c)) * 1099511628211) & (2 ** 64 - 1)
    key = "User\\Software\\virtualdub.org\\Altirra"
    view = ['"Display: Filter mode" = 0', '"Display: Stretch mode" = 3', '"Display: Show indicators" = 0',
            '"GTIA: Overscan mode" = 1', '"GTIA: Vertical overscan mode" = 3', '"Memory: Cold start pattern" = 0',
            '"Pause when inactive" = 0']  # a profile setting: a sweep's windows run on without focus
    lines = ["[%s]" % key, '"ShownSetupWizard" = 1', "",
             "[%s\\Firmware\\Available\\%016X]" % (key, h | 1 << 63),
             '"Name" = "5200 BIOS"', '"Path" = "%s"' % rel.replace("\\", "\\\\"), '"Type" = "kernel5200"', '"Flags" = 0', "",
             "[%s\\Profiles\\00000000]" % key] + view + ["", "[%s\\Profiles\\43A2A6AC]" % key,  # 43A2A6AC: "5200 Console"
             '"_Name" = "5200 Console"', '"_Visible" = 1', '"Hardware mode" = 2'] + view
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")


def altirra(exe, cart, frame, out_dir):
    """Run Altirra frame frames from power-on; (ram path, picture) or raises."""
    os.makedirs(out_dir, exist_ok=True)
    ram = os.path.join(out_dir, "%05d.ram" % frame)
    log = os.path.join(out_dir, "%05d.log" % frame)
    batch = os.path.join(out_dir, "%05d.txt" % frame)
    run_ini = os.path.join(out_dir, "settings.ini")
    settings(run_ini)  # afresh: Altirra writes its settings back on exit
    for f in (ram, log):
        if os.path.exists(f):
            os.remove(f)
    with open(batch, "w") as fh:
        # scan line 0: where our frames end. Altirra queues its own "g" after the batch,
        # so a breakpoint on line 1 stops it there: the window keeps frame F's picture.
        fh.write("gs 0\n" * frame + ".writemem %s 0 L4000\nbx vpos=1\n" % ram)
    # Altirra wants the quotes after the colon: /debugcmd:".batch x", not "/debugcmd:.batch x"
    p = subprocess.Popen('"%s" /portablealt:"%s" /skipsetup /defprofile:5200 /kernelref:"5200 BIOS" /cart "%s" /debug '
                         '/debugcmd:".logopen %s" /debugcmd:".batch %s"' % (exe, run_ini, cart, log, batch))
    try:
        deadline = time.time() + 60 + frame / 30
        while not os.path.exists(ram) or os.path.getsize(ram) < 0x4000:
            if time.time() > deadline or p.poll() is not None:
                raise SystemExit("Altirra gave no RAM for frame %d (see %s)" % (frame, log))
            time.sleep(0.2)
        time.sleep(0.5)  # the display catches up with the stopped frame
        picture = window_picture(p.pid)
    finally:
        p.kill()
    return ram, picture


def compare(ours, theirs):
    """(match, x, y): the share of our pixels whose colour maps to Altirra's
    there, each of our colours mapped to the Altirra colour it most often
    sits on, with Altirra's picture (one pixel in two) shifted by (x, y)."""
    import numpy as np
    o = ours[:, :, 0].astype(np.int64) << 16 | ours[:, :, 1].astype(np.int64) << 8 | ours[:, :, 2]
    t = theirs[:, :, 0].astype(np.int64) << 16 | theirs[:, :, 1].astype(np.int64) << 8 | theirs[:, :, 2]
    best = (-1.0, 0, 0)
    h, w = o.shape
    cy, cx = (t.shape[0] - 2 * h) // 2, (t.shape[1] - 2 * w) // 2  # Altirra centres the frame
    for y in range(max(0, cy - 8), cy + 9):
        for x in range(max(0, cx - 8), cx + 9):
            b = t[y:y + 2 * h:2, x:x + 2 * w:2]
            if b.shape != o.shape:
                continue
            pairs = o * (1 << 24) + b
            keys, counts = np.unique(pairs, return_counts=True)
            top = {}
            for k, c in zip(keys, counts):
                top[k >> 24] = max(top.get(k >> 24, 0), c)
            score = sum(top.values()) / o.size
            if score > best[0]:
                best = (score, x - cx, y - cy)
    return best


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("script")
    ap.add_argument("out")
    ap.add_argument("--bios", required=True)
    ap.add_argument("--headless", required=True)
    ap.add_argument("--altirra", default=os.path.join(HERE, "..", "..", ".tools", "altirra"))
    a = ap.parse_args()
    a.headless = os.path.abspath(a.headless)  # run from another folder
    import numpy as np
    import zlib
    from PIL import Image

    tool = os.path.abspath(a.altirra)
    exe = os.path.join(tool, "Altirra64.exe")
    if not os.path.exists(exe):
        raise SystemExit("no Altirra64.exe in " + tool + " (https://www.virtualdub.org/altirra.html)")
    os.makedirs(os.path.join(tool, "firmware"), exist_ok=True)
    shutil.copy(a.bios, os.path.join(tool, "firmware", "5200.rom"))

    out = os.path.abspath(a.out)
    if " " in out:  # Altirra's .logopen and .batch take one word: it would wait, then time out
        raise SystemExit("OUT must have no spaces in its path (Altirra's debugger splits it): " + out)
    ours, theirs = os.path.join(out, "ours"), os.path.join(out, "altirra")
    for d in (ours, theirs):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    snaps = []
    for line in open(a.script):
        w = line.split("#")[0].split()
        if w[:1] == ["snap"]:
            snaps += [int(f) for f in w[1:]]
        elif w:
            raise SystemExit("Altirra takes no input: only snap lines (%s)" % line.strip())
    if not snaps:
        raise SystemExit("the script has no snap line")

    data = open(a.game, "rb").read()
    two_chip = ("0x%08xu" % zlib.crc32(data)) in open(TWO_CHIP_SOURCE).read()
    cart = os.path.join(out, "game.car")
    open(cart, "wb").write(car(data, two_chip))

    script = os.path.join(out, "script.txt")  # ours with no controller either: Altirra's are unplugged
    with open(script, "w") as fh:
        fh.write("unplugged\n" + open(a.script).read())
    r = subprocess.run([a.headless, a.bios, a.game, str(max(snaps)), "--script", script,
                        "--snaps", ours], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("ours: " + r.stdout + r.stderr)

    rows = []
    for f in sorted(set(snaps)):
        ram, picture = altirra(exe, cart, f, theirs)
        mine = open(os.path.join(ours, "%05d.ram" % f), "rb").read()
        other = open(ram, "rb").read()
        diff = [i for i in range(0x4000) if mine[i] != other[i]]
        o = Image.open(os.path.join(ours, "%05d.ppm" % f)).convert("RGB")
        match = x = y = ""
        if picture:
            picture.save(os.path.join(theirs, "%05d.png" % f))
            m, x, y = compare(np.asarray(o), np.asarray(picture))
            match = "%.3f" % m
            sheet = Image.new("RGB", (o.width * 2 + 8 + picture.width, max(o.height * 2, picture.height)))
            sheet.paste(o.resize((o.width * 2, o.height * 2), Image.NEAREST), (0, 0))
            sheet.paste(picture, (o.width * 2 + 8, 0))
            sheet.save(os.path.join(out, "sheet_%05d.png" % f))
        rows.append([f, len(diff), " ".join("%04x" % i for i in diff[:8]), match, x, y])
    with open(os.path.join(out, "compare.csv"), "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["frame", "ram_diff", "first", "picture", "x", "y"])
        w.writerows(rows)
    for row in rows:
        print(*row)


if __name__ == "__main__":
    main()

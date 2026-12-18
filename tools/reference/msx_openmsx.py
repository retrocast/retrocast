"""One MSX cartridge in openMSX and in ours, both on C-BIOS's MSX1, from
power-on with no input, compared at given frames: the 64 KB of RAM, the
16 KB of VRAM and the VDP's registers, byte for byte, and the picture.

    python tools/reference/msx_openmsx.py GAME OUT --headless PATH [--frames 300,1200] [--openmsx DIR]

GAME may be a .zip: its largest file is unpacked into OUT/ours and both run that.
openMSX (default DIR .tools/openmsx: the release's Windows zip unpacked,
openmsx.exe at its top, or Linux's openmsx; C-BIOS comes with it in
share/machines) runs unthrottled under a Tcl script in a home of its own,
which dumps the "Main RAM", "VRAM" and "VDP regs" debuggables and a raw
screenshot (its window draws only while throttled: it is turned on a tenth
of a second before) after a given emulated time
(a frame is 228 x 262 Z80 clocks, and ours ends 42 lines after openMSX's) and the mapper openMSX picked (it knows
most dumps by their SHA-1). Ours gets C-BIOS's main and logo ROMs in one
file, RAM all $FF at power-on as openMSX's (msx_headless --ram; ours
starts at 0) and runs NTSC as the C-BIOS_MSX1
machine does.

As coleco_gearcoleco.py: each frame matched to the closest of ours by RAM
(MSX_RAM logs ours after every frame), then that frame's VRAM and registers
compared (msx_headless --vram), less the bytes neither side wrote (openMSX
starts VRAM with a pattern, ours with zeros). The picture: the screenshot's
active area (AREA, inside its border) against ours of frames g-2 to g+2,
the best share after mapping each of our colours to openMSX's (as
sms_emulicious.py). OUT gets ours/, openmsx/, openmsx_home/ and compare.csv.
"""
import argparse
import csv
import os
import shutil
import subprocess
import sys
import zipfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
FRAME = 228 * 262 / 3579545  # seconds
# openMSX's frame N ends at the start of its vertical sync; ours after the
# last of 262 lines, 42 lines later (found by matching a game that writes
# VRAM all through the frame: Animal Land's VRAM is closest at +42)
LATER = 42 * 228 / 3579545
AREA = (24, 32)  # the active picture's top left in openMSX's 320x240 raw screenshot

sys.path.insert(0, HERE)
from gb_sameboy import mapped  # noqa: E402  (same folder)

SCRIPT = """set ::out {OUT}
set throttle off
proc dump {f last} {
    screenshot -raw [format "%s/%05d.png" $::out $f]
    if {$last} { after time 1 exit }  ;# end even if what follows fails
    foreach {name ext} {{Main RAM} ram VRAM vram {VDP regs} regs} {
        set h [open [format "%s/%05d.%s" $::out $f $ext] wb]
        fconfigure $h -translation binary
        puts -nonewline $h [debug read_block $name 0 [expr {$ext eq "regs" ? 8 : [debug size $name]}]]
        close $h
    }
    if {$last} {
        set h [open "$::out/mapper.txt" w]
        foreach d [machine_info device] {
            catch {
                set i [machine_info device $d]
                if {[dict exists $i mappertype] && ![string match C-BIOS* $d]} { puts $h [dict get $i mappertype] }
            }
        }
        close $h
        exit
    }
}
"""


def openmsx_env(home):
    """openMSX's settings in a home of its own: runs side by side would
    otherwise share (and break) one settings file."""
    shutil.rmtree(home, ignore_errors=True)
    os.makedirs(home)
    return {**os.environ, "OPENMSX_HOME": home}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("game")
    ap.add_argument("out")
    ap.add_argument("--frames", default="300,1200")
    ap.add_argument("--headless", required=True)
    ap.add_argument("--openmsx", default=os.path.join(ROOT, ".tools", "openmsx"))
    a = ap.parse_args()

    frames = sorted(int(f) for f in a.frames.split(","))
    out = os.path.abspath(a.out)
    ours, theirs = os.path.join(out, "ours"), os.path.join(out, "openmsx")
    for d in (ours, theirs):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    d = os.path.abspath(a.openmsx)
    game = os.path.abspath(a.game)
    if zipfile.is_zipfile(game):  # ours runs raw files only: both get the dump inside
        with zipfile.ZipFile(game) as z:
            entry = max(z.infolist(), key=lambda i: i.file_size)
            game = os.path.join(ours, "game" + (os.path.splitext(entry.filename)[1] or ".rom"))
            with open(game, "wb") as fh:
                fh.write(z.read(entry))

    script = SCRIPT.replace("{OUT}", "{" + theirs + "}")
    want = frames
    script += "after time 0.000001 {dump 0 0}\n"  # VRAM as openMSX powers on (a pattern of its own)
    for f in want:
        script += "after time %.9f {set throttle on}\n" % (f * FRAME + LATER - 0.1)
        script += "after time %.9f {dump %d %d}\n" % (f * FRAME + LATER, f, f == want[-1])
        script += "after time %.9f {set throttle off}\n" % (f * FRAME + LATER + 0.000001)
    with open(os.path.join(theirs, "dump.tcl"), "w") as fh:
        fh.write(script)
    exe = os.path.join(d, "openmsx.exe" if os.name == "nt" else "openmsx")
    r = subprocess.run([exe, "-machine", "C-BIOS_MSX1", "-cart", game, "-script", os.path.join(theirs, "dump.tcl")],
                       env=openmsx_env(os.path.join(out, "openmsx_home")), capture_output=True, text=True, timeout=600)
    if not os.path.exists(os.path.join(theirs, "mapper.txt")):
        raise SystemExit("openMSX: " + (r.stderr.strip()[-300:] or "exit %d" % r.returncode))
    mapper = open(os.path.join(theirs, "mapper.txt")).read().split()

    bios = os.path.join(ours, "cbios.rom")
    with open(bios, "wb") as fh:
        for n in ("cbios_main_msx1.rom", "cbios_logo_msx1.rom"):
            fh.write(open(os.path.join(d, "share", "machines", n), "rb").read())
    ram0 = os.path.join(ours, "ram0.bin")
    with open(ram0, "wb") as fh:
        fh.write(b"\xff" * 0x10000)
    ours_run = [os.path.abspath(a.headless), game, "--bios", bios, "--ntsc", "--ram", ram0]

    ram_log = os.path.join(ours, "ram.bin")
    subprocess.run(ours_run + ["--frames", str(max(frames) + 10)], env={**os.environ, "MSX_RAM": ram_log},
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    size = 0x10000
    our_ram = []
    if os.path.exists(ram_log):
        with open(ram_log, "rb") as fh:
            while len(chunk := fh.read(size)) == size:
                our_ram.append(chunk)
        os.remove(ram_log)  # 64 KB a frame
    if not our_ram:
        raise SystemExit("ours ran no frame")

    vram0 = open(os.path.join(theirs, "00000.vram"), "rb").read()
    rows = []
    for f in frames:
        ram = open(os.path.join(theirs, "%05d.ram" % f), "rb").read()
        cands = [(sum(x != y for x, y in zip(our_ram[g - 1], ram)), g)
                 for g in range(max(1, f - 10), min(len(our_ram), f + 10) + 1)]
        if not cands:
            raise SystemExit("ours stopped before frame %d" % f)
        diff, g = min(cands, key=lambda c: (c[0], abs(c[1] - f)))
        first = ["%04X" % i for i, (x, y) in enumerate(zip(our_ram[g - 1], ram)) if x != y][:8]
        vram_file = os.path.join(ours, "%05d.vram" % g)
        subprocess.run(ours_run + ["--frames", str(g), "--vram", vram_file], stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL)
        mine = open(vram_file, "rb").read()
        their_vram = open(os.path.join(theirs, "%05d.vram" % f), "rb").read()
        their_regs = open(os.path.join(theirs, "%05d.regs" % f), "rb").read()
        # a byte neither wrote (openMSX's still its power-on value, ours 0) is left out
        vram_diff = sum(x != y and not (y == z and x == 0) for x, y, z in zip(mine[:0x4000], their_vram, vram0))
        regs = "same" if mine[0x4000:] == their_regs else "%s/%s" % (mine[0x4000:].hex(), their_regs.hex())
        share, picture = "", ""
        shot = os.path.join(theirs, "%05d.png" % f)
        if os.path.exists(shot):
            theirs_px = np.asarray(Image.open(shot).convert("RGB"))
            y, x = AREA
            for p in range(max(1, g - 2), g + 3):  # the picture may be a frame or two from the one the RAM pairs with
                ppm = os.path.join(ours, "%05d.ppm" % p)
                subprocess.run(ours_run + ["--frames", str(p), "--ppm", ppm], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                if os.path.exists(ppm):
                    o = np.asarray(Image.open(ppm).convert("RGB"))
                    m = mapped(o, theirs_px[y:y + o.shape[0], x:x + o.shape[1]])
                    if share == "" or m > float(share):
                        share, picture = "%.4f" % m, p
        rows.append([f, g, diff, " ".join(first), vram_diff, regs, " ".join(mapper), share, picture])
    with open(os.path.join(out, "compare.csv"), "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["openmsx_frame", "our_frame", "ram_differ", "first_addresses", "vram_differ", "vdp_regs", "openmsx_mapper",
                    "pixels_mapped", "our_picture"])
        w.writerows(rows)
    for r in rows:
        print(*r)


if __name__ == "__main__":
    main()

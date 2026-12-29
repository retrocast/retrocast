"""Mega CD discs in Genesis Plus GX and in ours, a contact sheet to compare by eye: per game two rows, ours above, with
Start pressed at the same frames. A game that does not run to the last frame, or has a halted 68000, is printed.

    python tools/reference/genesis_cd_sheet.py FOLDER OUT --headless PATH [--core DLL] [--only TEXT] [--jobs N]

FOLDER has the discs (.cue or .chd) and the BIOSes, bios_CD_U.bin, bios_CD_E.bin and bios_CD_J.bin. The core (default
.tools/gpgx/genesis_plus_gx_libretro.dll, from https://buildbot.libretro.com/nightly/windows/x86_64/latest/) runs through
libretro_dump.c, with the RAM cartridge it plugs in by itself left out. OUT gets the pictures, each side's sound as
OUT/<game>/ours.wav and in OUT/<game>/ref, and sheet0.png, sheet1.png, ... of five games. The two drift apart by some frames:
the drive's seek times are estimates in both.
"""
import argparse
import glob
import os
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor

from genesis_blastem import build  # noqa: E402  (same folder)

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
FRAMES = [300, 1000, 1600, 2400, 3300, 4200, 5400, 7000]
PRESSES = [600, 1300, 2000, 2800, 3700, 4600, 5600, 6200]
W, H = 160, 112


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folder")
    ap.add_argument("out")
    ap.add_argument("--headless", required=True)
    ap.add_argument("--core", default=os.path.join(ROOT, ".tools", "gpgx", "genesis_plus_gx_libretro.dll"))
    ap.add_argument("--only", default="")
    ap.add_argument("--jobs", type=int, default=(os.cpu_count() or 2) * 5 // 8)
    a = ap.parse_args()
    from PIL import Image

    core, folder, headless = (os.path.abspath(p) for p in (a.core, a.folder, a.headless))
    dump = build(core)
    games = [g for g in sorted(glob.glob(folder + "/*.cue") + glob.glob(folder + "/*.chd")) if a.only in os.path.basename(g)]
    outs = {g: os.path.join(os.path.abspath(a.out), os.path.splitext(os.path.basename(g))[0]) for g in games}

    def run(job):
        game, frame = job
        out = outs[game]
        if frame:
            args = [headless, game, "--frames", str(frame), "--ppm", "%s/%d.ppm" % (out, frame)]
            if frame == FRAMES[-1]:
                args += ["--wav", out + "/ours.wav"]
        else:
            shutil.rmtree(out + "/ref", ignore_errors=True)
            os.makedirs(out + "/ref")
            for bios in glob.glob(folder + "/bios_CD_?.bin"):  # its system folder
                shutil.copy(bios, out + "/ref")
            args = [dump, core, game, ",".join(map(str, FRAMES)), out + "/ref", "--pictures", "--sound",
                    "--option", "genesis_plus_gx_cart_bram=disabled", "--option", "genesis_plus_gx_cart_size=disabled"]
        for at in PRESSES:
            args += ["--press", "%d:08" % at if frame else str(at)]
        r = subprocess.run(args, capture_output=True, text=True)
        if r.returncode:
            print(os.path.basename(game), frame or "Genesis Plus GX", (r.stdout + r.stderr).strip().split("\n")[-1])

    with ThreadPoolExecutor(a.jobs) as pool:
        list(pool.map(run, [(g, f) for f in [0] + FRAMES[::-1] for g in games]))
    for k in range(0, len(games), 5):
        sheet = Image.new("RGB", (len(FRAMES) * (W + 2), 5 * (2 * H + 8)), (90, 0, 90))
        for row, game in enumerate(games[k:k + 5]):
            for i, frame in enumerate(FRAMES):
                for j, name in enumerate(("%d.ppm" % frame, "ref/%05d.ppm" % frame)):
                    if os.path.exists(os.path.join(outs[game], name)):
                        picture = Image.open(os.path.join(outs[game], name)).convert("RGB").resize((W, H))
                        sheet.paste(picture, (i * (W + 2), row * (2 * H + 8) + j * (H + 2)))
        sheet.save(os.path.join(a.out, "sheet%d.png" % (k // 5)))
    print("%d games, %s" % (len(games), os.path.join(a.out, "sheet*.png")))


if __name__ == "__main__":
    main()

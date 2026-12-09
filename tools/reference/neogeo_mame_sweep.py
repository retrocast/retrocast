"""cps1_mame_sweep.py for the Neo Geo (MVS, MAME's default BIOS): every game of
MAME's neogeo.cpp in MAME and in ours (neogeo_headless FOLDER SET FRAMES, the
picture through NEOGEO_FRAME), our calendar started where MAME's was
(neogeo_mame_snap.lua's rtc.txt, as NEOGEO_RTC).

    python tools/reference/neogeo_mame_sweep.py ROMS OUT --headless PATH [--aes] [--frames 600,1800] [--jobs N]

--aes: the AES console on both sides, MAME's aes driver with the set as its
cartridge (-cart SET, from its neogeo software list), ours NEOGEO_MODE=aes.
"""
import os
import subprocess
import sys

import cps1_mame_sweep as sweep

mame_sets = sweep.mame_sets


def games(mame):
    """MAME's neogeo.cpp less the BIOSes and the boards (neogeo, aes, ng_mv1...)."""
    return {k: v for k, v in mame_sets(mame).items() if k not in ("neogeo", "aes") and not k.startswith("ng_")}


def ours_run(a, name, f, ours):
    env = {k: v for k, v in os.environ.items() if not k.startswith("NEOGEO_")}
    env.update(NEOGEO_FRAME=ours, NEOGEO_MODE="aes" if AES else "mvs")
    rtc = os.path.join(os.path.dirname(ours), "rtc_%05d.txt" % f)
    if os.path.exists(rtc):
        with open(rtc) as fh:
            env["NEOGEO_RTC"] = fh.read().strip()
    return subprocess.run([a.headless, a.roms, name, str(f)], capture_output=True, text=True, env=env, timeout=600)


AES = "--aes" in sys.argv
if AES:
    sys.argv.remove("--aes")
    sweep.mame_args = lambda name: (["aes", "-cart", name], "aes")
sweep.SOURCE = "/neogeo.cpp"
sweep.ours_run = ours_run
sweep.mame_sets = games

if __name__ == "__main__":
    sweep.main()

"""cps1_mame_sweep.py for the Neo Geo (MVS, MAME's default BIOS): every game of
MAME's neogeo.cpp in MAME and in ours (neogeo_headless FOLDER SET FRAMES, the
picture through NEOGEO_FRAME), our calendar started where MAME's was
(neogeo_mame_snap.lua's rtc.txt, as NEOGEO_RTC).

    python tools/reference/neogeo_mame_sweep.py ROMS OUT --headless PATH [--frames 600,1800] [--jobs N]
"""
import os
import subprocess

import cps1_mame_sweep as sweep

mame_sets = sweep.mame_sets


def games(mame):
    """MAME's neogeo.cpp less the BIOSes and the boards (neogeo, aes, ng_mv1...)."""
    return {k: v for k, v in mame_sets(mame).items() if k not in ("neogeo", "aes") and not k.startswith("ng_")}


def ours_run(a, name, f, ours):
    env = {k: v for k, v in os.environ.items() if not k.startswith("NEOGEO_")}
    env.update(NEOGEO_FRAME=ours, NEOGEO_MODE="mvs")
    rtc = os.path.join(os.path.dirname(ours), "rtc_%05d.txt" % f)
    if os.path.exists(rtc):
        with open(rtc) as fh:
            env["NEOGEO_RTC"] = fh.read().strip()
    return subprocess.run([a.headless, a.roms, name, str(f)], capture_output=True, text=True, env=env, timeout=600)


sweep.SOURCE = "/neogeo.cpp"
sweep.ours_run = ours_run
sweep.mame_sets = games

if __name__ == "__main__":
    sweep.main()

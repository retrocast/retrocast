"""cps1_mame_sweep.py for the Neo Geo (MVS, MAME's default BIOS): every game of
MAME's neogeo.cpp in MAME and in ours (retrocast --headless SET.zip --frames F
--ppm), our calendar started where MAME's was (neogeo_mame_snap.lua's rtc.txt,
as --set rtc=...).

    python tools/reference/neogeo_mame_sweep.py ROMS OUT [--retrocast PATH] [--aes] [--frames 600,1800] [--jobs N]

--aes: the AES console on both sides, MAME's aes driver with the set as its
cartridge (-cart SET, from its neogeo software list), ours --set mode=aes.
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
    args = [a.retrocast, "--headless", os.path.join(a.roms, name + ".zip"), "--frames", str(f), "--ppm", ours,
            "--set", "mode=" + ("aes" if AES else "mvs")]
    rtc = os.path.join(os.path.dirname(ours), "rtc_%05d.txt" % f)
    if os.path.exists(rtc):
        with open(rtc) as fh:
            args += ["--set", "rtc=" + fh.read().strip()]
    return subprocess.run(args, capture_output=True, text=True, timeout=600)


AES = "--aes" in sys.argv
if AES:
    sys.argv.remove("--aes")
    sweep.mame_args = lambda name: (["aes", "-cart", name], "aes")
sweep.SOURCE = "/neogeo.cpp"
sweep.ours_run = ours_run
sweep.mame_sets = games

if __name__ == "__main__":
    sweep.main()

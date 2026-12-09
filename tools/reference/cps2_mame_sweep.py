"""cps1_mame_sweep.py for the CPS-2: every set of MAME's cps2.cpp in MAME and
in ours (retrocast --headless ZIP --frames F --ppm).

    python tools/reference/cps2_mame_sweep.py ROMS OUT [--retrocast PATH] [--mame-roms DIR] [--frames 600,1800] [--jobs N]
"""
import os
import subprocess

import cps1_mame_sweep as sweep


def ours_run(a, name, f, ours):
    return subprocess.run([a.retrocast, "--headless", os.path.join(a.roms, name + ".zip"), "--frames", str(f), "--ppm", ours],
                          capture_output=True, text=True, timeout=600)


sweep.SOURCE = "/cps2.cpp"
sweep.ours_run = ours_run

if __name__ == "__main__":
    sweep.main()

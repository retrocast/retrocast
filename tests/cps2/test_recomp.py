"""CPS-2 games recompiled through -DROMS (NAME_headless), in lockstep with the
interpreter for 3,000 frames. Skipped where the game was not recompiled or
its set is not in $CPS2_ROMS_DIR (CI)."""
import os
import subprocess
import unittest

from tests.games import ROOT

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
EXE = ".exe" if os.name == "nt" else ""
SET = os.environ.get("CPS2_ROMS_DIR", os.path.join(ROOT, "roms", "CAPCOM - Play System II"))


class TestRecomp(unittest.TestCase):
    def lockstep(self, game):
        runner = os.path.join(BUILD, game + "_headless" + EXE)
        if not (os.path.exists(runner) and os.path.exists(os.path.join(SET, game + ".zip"))):
            self.skipTest("%s not recompiled (-DROMS) or %s.zip not in %s" % (game, game, SET))
        r = subprocess.run([runner, "--frames", "3000", "--diff"], cwd=SET, env=dict(os.environ, CPS2_PLAY="fight"), capture_output=True, text=True, timeout=1800)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("Lockstep passed", r.stdout, r.stdout + r.stderr)

    def test_19xx(self):
        self.lockstep("19xx")

    def test_xmcota(self):
        self.lockstep("xmcota")


if __name__ == "__main__":
    unittest.main()

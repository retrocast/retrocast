"""The Nintendo 64's build contract (docs/architecture.md, "Adding a system"),
on a test ROM of dillonb's n64-tests that the build traces and recompiles as
-DROMS does a game (n64test_basic): in lockstep with the interpreter, with the
ROM built in, and its states the interpreter's."""
import os
import subprocess
import tempfile
import unittest

from tests.games import ROOT, built

BUILD = os.path.abspath(os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build")))
EXE = ".exe" if os.name == "nt" else ""
HEADLESS = os.path.join(BUILD, "n64test_basic_headless" + EXE)
WINDOW = os.path.join(BUILD, "n64test_basic" + EXE)
RETROCAST = os.path.join(BUILD, "retrocast" + EXE)
ROM = os.path.join(ROOT, "tests", "roms", "n64", "dillon", "basic.z64")


def run(*args):
    return subprocess.run(args, capture_output=True, text=True, timeout=120)


@built(HEADLESS, "tests/fetch_test_roms.py --n64, then configure and build again")
class TestRecompiledRom(unittest.TestCase):
    def test_lockstep(self):  # no path: the ROM inside the program
        for args in ([], [ROM], [ROM, "--scale", "2"]):  # scaled: its threads run beside the machine
            r = run(HEADLESS, *args, "--frames", "60", "--diff", "--coverage")
            self.assertIn("diff: 60 frames, no difference", r.stdout, r.stdout + r.stderr)
            self.assertGreater(float(r.stdout.split("coverage: ")[1].split("%")[0]), 90, r.stdout)

    @built(WINDOW)
    def test_state_across_builds(self):  # saved by the recompiled game, loaded by the interpreter
        with tempfile.TemporaryDirectory() as d:
            state = os.path.join(d, "s.png")
            for args in ([WINDOW, "--save"], [RETROCAST, "--load"]):
                r = run(args[0], "--headless", ROM, "--frames", "20", args[1], state)
                self.assertEqual(r.returncode, 0, r.stderr)


if __name__ == "__main__":
    unittest.main()

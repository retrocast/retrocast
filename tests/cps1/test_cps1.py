"""CPS-1: the runtime self-checks, and Final Fight reaching its title.

Needs the C build (-DTESTS=ON). The game test needs the CPS-1 set (.zip
files) in roms/CAPCOM - Play System I or $CPS1_ROMS_DIR; it skips without
it. Final Fight plays 1,200 frames, a coin tapped, and must end on its
title, a picture of many colours; with Start pressed on the title, the
last 10 seconds of 2,400 frames of play must not be silent.
"""
from pathlib import Path
import os
import re
import shutil
import subprocess
import tempfile
import array
import concurrent.futures
import hashlib
import math
import unittest
import wave
import zipfile

from tests.games import ROOT, built

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
EXE = ".exe" if os.name == "nt" else ""
TESTS = os.path.join(BUILD, "cps1_tests" + EXE)
RUNNER = os.path.join(BUILD, "cps1_headless" + EXE)
SET = os.environ.get("CPS1_ROMS_DIR", os.path.join(ROOT, "roms", "CAPCOM - Play System I"))


@built(TESTS, "build the CPS-1 self-checks first")
class TestRuntime(unittest.TestCase):
    def test_self_checks(self):
        r = subprocess.run([TESTS], capture_output=True, text=True, timeout=60)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)


@built(RUNNER, "build the CPS-1 headless program first")
class TestHeadless(unittest.TestCase):
    def test_unknown_zip(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "x.zip")
            with zipfile.ZipFile(path, "w") as z:
                z.writestr("x.bin", os.urandom(4096))
            r = subprocess.run([RUNNER, path, "--frames", "1"], capture_output=True, text=True, timeout=60)
            self.assertEqual(r.returncode, 1)
            self.assertIn("not a CPS-1 game", r.stdout + r.stderr)

    @unittest.skipUnless(os.path.exists(os.path.join(SET, "ffight.zip")), "no ffight.zip in " + SET)
    def test_ffight_free_play_setting(self):
        frontend = Path(BUILD, "retrocast" + EXE).resolve()
        if not frontend.is_file():
            self.skipTest("build the SDL frontend first")
        with tempfile.TemporaryDirectory() as d:
            rom, ppm = Path(d, "ffight.zip"), Path(d, "out.ppm")
            shutil.copyfile(Path(SET, "ffight.zip"), rom)
            replay = Path(d, "free.rcin")
            change = b"free_play=on"
            replay.write_bytes(b"RCIN\x02cps1" + b"\0\0\0\0\x80" + bytes((1, len(change))) +
                               change + b"\0" * (5 * 1199))

            def picture(*options):
                r = subprocess.run(
                    [frontend, "--headless", rom, "--frames", "1200", "--ppm", ppm,
                     "--press", "540:8", "--press", "850:8", *options],
                    capture_output=True, text=True, timeout=60,
                )
                self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
                return ppm.read_bytes()

            default = picture()
            free = picture("--set", "free_play=on")
            self.assertNotEqual(free, default)
            self.assertEqual(picture("--set", "free_play=on", "--set", "free_play=default"), default)
            self.assertEqual(picture("--replay", replay), free)

    @unittest.skipUnless(os.path.exists(os.path.join(SET, "ffight.zip")), "no ffight.zip in " + SET)
    def test_ffight_title(self):
        with tempfile.TemporaryDirectory() as d:
            ppm = os.path.join(d, "out.ppm")
            r = subprocess.run([RUNNER, os.path.join(SET, "ffight.zip"), "--frames", "1200", "--play", "--ppm", ppm],
                               capture_output=True, text=True, timeout=300)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            m = re.search(r"colours=(\d+)", r.stdout)
            self.assertIsNotNone(m, r.stdout)
            self.assertGreaterEqual(int(m.group(1)), 16, r.stdout)
            self.assertTrue(os.path.getsize(ppm) > 384 * 224 * 3)

    @unittest.skipUnless(os.path.exists(os.path.join(SET, "ffight.zip")), "no ffight.zip in " + SET)
    def test_ffight_sound(self):
        with tempfile.TemporaryDirectory() as d:
            out = os.path.join(d, "out.wav")
            r = subprocess.run([RUNNER, os.path.join(SET, "ffight.zip"), "--frames", "2400", "--play", "--wav", out],
                               capture_output=True, text=True, timeout=300)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            with wave.open(out) as w:
                self.assertEqual((w.getnchannels(), w.getsampwidth(), w.getframerate()), (1, 2, 55930))
                rate = w.getframerate()
                data = array.array("h", w.readframes(w.getnframes()))
            last = data[-10 * rate:]
            rms = math.sqrt(sum(x * x for x in last) / len(last))
            self.assertGreater(rms, 300)
            self.assertGreater(len(set(last)), 100)

    @unittest.skipUnless(os.path.exists(os.path.join(SET, "ffight.zip")), "no ffight.zip in " + SET)
    def test_ffight_state(self):  # a state at 1,400, loaded and run 100 frames: the same picture as 1,500 straight
        game = os.path.join(SET, "ffight.zip")
        with tempfile.TemporaryDirectory() as d:
            st, a, b = (os.path.join(d, n) for n in ("s.state", "a.ppm", "b.ppm"))
            r = subprocess.run([RUNNER, game, "--frames", "1500", "--play", "--state-at", "1400", st, "--ppm", a],
                               capture_output=True, text=True, timeout=300)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            r = subprocess.run([RUNNER, game, "--frames", "100", "--play", "--load-state", st, "--ppm", b],
                               capture_output=True, text=True, timeout=300)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertEqual(Path(a).read_bytes(), Path(b).read_bytes())

    @unittest.skipUnless(all(os.path.exists(os.path.join(SET, z)) for z in ("wofr1.zip", "qsound.zip")), "no wofr1.zip and qsound.zip in " + SET)
    def test_wof_sound(self):  # Q-Sound: 600 frames of --play are stereo, not silent, and the same samples as when checked
        with tempfile.TemporaryDirectory() as d:  # against MAME's qsoundhle (docs/verification-log.md)
            out = os.path.join(d, "out.wav")
            r = subprocess.run([RUNNER, os.path.join(SET, "wofr1.zip"), "--frames", "600", "--play", "--wav", out],
                               capture_output=True, text=True, timeout=300)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            with wave.open(out) as w:
                self.assertEqual((w.getnchannels(), w.getsampwidth(), w.getframerate()), (2, 2, 24038))
                raw = w.readframes(w.getnframes())
            data = array.array("h", raw)
            self.assertGreater(max(abs(x) for x in data), 1000)
            self.assertGreater(len(set(data)), 1000)
            self.assertEqual(hashlib.sha256(raw).hexdigest()[:16], "41d8cab1fee417e9")

    @unittest.skipUnless(all(os.path.exists(os.path.join(SET, z)) for z in ("sf2ua.zip", "sf2.zip")), "no sf2ua.zip and sf2.zip in " + SET)
    def test_split_clone(self):  # a MAME split clone: 17 of its 23 chips from sf2.zip beside it
        r = subprocess.run([RUNNER, os.path.join(SET, "sf2ua.zip"), "--frames", "1500"], capture_output=True, text=True, timeout=300)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertGreaterEqual(int(re.search(r"colours=(\d+)", r.stdout).group(1)), 16, r.stdout)




@built(RUNNER, "build the CPS-1 headless program first")
@unittest.skipUnless(os.path.isdir(SET), "no CPS-1 set in " + SET)
class TestBoot(unittest.TestCase):
    def test_games_show_a_picture(self):  # each zip in the set that is a whole game of the table, 3,000 frames of --play
        zips = sorted(f for f in os.listdir(SET) if f.endswith(".zip"))
        run = lambda z: subprocess.run([RUNNER, os.path.join(SET, z), "--frames", "3000", "--play"], capture_output=True, text=True, timeout=300)
        with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 4) as pool:  # one process a core: the games share nothing
            runs = list(pool.map(run, zips))
        for z, r in zip(zips, runs):
            with self.subTest(zip=z):
                if re.search(r"not a CPS-1 game|is missing|lacks the file|needs qsound.zip", r.stderr):
                    continue  # not one of the table's sets, or not whole: tools/arcade/cps1_audit.py lists it
                self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
                self.assertNotIn("halted", r.stdout)
                self.assertGreaterEqual(int(re.search(r"colours=(\d+)", r.stdout).group(1)), 8, r.stdout)  # dynwar: its text intro


class TestRecomp(unittest.TestCase):
    """Games recompiled through -DROMS (NAME_headless), in lockstep with the
    interpreter: no difference in 3,000 frames of --play, most of the time in
    recompiled code. Skipped where the game was not recompiled (CI)."""

    def lockstep(self, game):
        runner = os.path.join(BUILD, game + "_headless" + EXE)
        path = os.path.join(SET, game + ".zip")
        if not (os.path.exists(runner) and os.path.exists(path)):
            self.skipTest("%s not recompiled (-DROMS) or %s.zip not in %s" % (game, game, SET))
        r = subprocess.run([runner, path, "--frames", "3000", "--play", "--diff", "--coverage"], capture_output=True, text=True, timeout=1200)
        self.assertIn("diff: 3000 frames, no difference", r.stdout, r.stdout + r.stderr)
        self.assertGreater(float(re.search(r"coverage: ([\d.]+)%", r.stdout).group(1)), 90, r.stdout)

    def test_ffight(self):
        self.lockstep("ffight")

    def test_sf2(self):
        self.lockstep("sf2")

    def test_wof(self):  # the Q-Sound board
        self.lockstep("wof")

    def test_dino(self):
        self.lockstep("dino")


if __name__ == "__main__":
    unittest.main()

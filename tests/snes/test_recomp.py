"""The SNES recompiler end to end, on the build's synthetic cartridge
(sys_snes/snes-recomp-test.sfc, written by snes_recomp_rom and traced by
snes_headless): the trace holds the expected entries, snes_recomp_tests
draws the interpreter's frames, runs in lockstep with it, and refuses
another ROM."""
import os
from pathlib import Path
import re
import subprocess
import unittest
from tempfile import TemporaryDirectory

from tests.games import ROOT, built

BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
EXE = ".exe" if os.name == "nt" else ""
INTERPRETER = os.path.join(BUILD, "snes_headless" + EXE)
COMPILED = os.path.join(BUILD, "snes_recomp_tests" + EXE)
ROM = Path(BUILD, "sys_snes", "snes-recomp-test.sfc")
TRACE = Path(BUILD, "sys_snes", "snes-recomp-test.trace")


def run(exe, *args, check=True):
    return subprocess.run([exe, *map(str, args)], check=check, capture_output=True, text=True, timeout=30)


class TestRecompiler(unittest.TestCase):
    @built(COMPILED, "build with SYSTEMS=snes and TESTS=ON first")
    def test_lockstep(self):
        entries = set(TRACE.read_text(encoding="ascii").splitlines()[1:])
        self.assertLessEqual({f"008100 {mode} a9" for mode in range(5)}, entries)
        self.assertIn("018100 3 a9", entries)
        self.assertIn("008200 3 e6", entries)
        self.assertTrue(any(e.startswith("7e2000 ") for e in entries))  # the RTL it writes to RAM
        with TemporaryDirectory() as tmp:
            folder = Path(tmp)
            frames = [folder / name for name in ("oracle.ppm", "blocks.ppm", "diff.ppm")]
            run(INTERPRETER, ROM, 3, frames[0])
            run(COMPILED, ROM, 3, frames[1])
            result = run(COMPILED, "--diff", ROM, 3, frames[2])
            count = int(re.search(r"lockstep compiled instructions=(\d+)", result.stdout)[1])
            self.assertGreaterEqual(count, 40, result.stdout)
            expected = frames[0].read_bytes()
            self.assertTrue(all(p.read_bytes() == expected for p in frames[1:]))
            wrong = folder / "different.sfc"
            data = bytearray(ROM.read_bytes())
            data[-1] ^= 1
            wrong.write_bytes(data)
            refused = run(COMPILED, wrong, 3, "-", check=False)
            self.assertTrue(refused.returncode and "compiled ROM identity" in refused.stderr, refused.stderr)

"""Local Sega diagnostics using the supplied firmware and cartridge images."""

import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
import zipfile

from tests.games import ROOT, built


BUILD = Path(os.environ.get("RETROCAST_BUILD", Path(ROOT) / "build"))
RUNNER = BUILD / ("32x_headless.exe" if os.name == "nt" else "32x_headless")
LIBRARY = os.environ.get("RETROCAST_32X_DIR")


@built(str(RUNNER))
@unittest.skipUnless(LIBRARY, "set RETROCAST_32X_DIR to the local 32X library")
class TestMarsCheck(unittest.TestCase):
    def setUp(self):
        self.library = Path(LIBRARY)
        self.assertTrue(self.library.is_dir(), f"32X library is unavailable: {self.library}")
        scratch = Path(ROOT) / "scratch"
        scratch.mkdir(exist_ok=True)
        temporary = tempfile.TemporaryDirectory(dir=scratch)
        self.addCleanup(temporary.cleanup)
        self.target = Path(temporary.name)

    def inputs(self, revision):
        names = (
            ("Mars Check Program Version 1.0", revision, "check.32x"),
            ("[BIOS] 32X M68000", "USA", "68k.bin"),
            ("[BIOS] 32X SH-2 Master", "USA", "master.bin"),
            ("[BIOS] 32X SH-2 Slave", "USA", "slave.bin"),
        )
        inputs = []
        for prefix, version, name in names:
            matches = sorted(path for path in self.library.glob("*.zip")
                             if path.name.startswith(prefix) and version in path.name)
            self.assertEqual(len(matches), 1, (prefix, matches))
            with zipfile.ZipFile(matches[0]) as archive:
                members = [entry for entry in archive.infolist() if not entry.is_dir()]
                self.assertEqual(len(members), 1)
                self.assertLessEqual(members[0].file_size, 0x400000)
                image = self.target / name
                image.write_bytes(archive.read(members[0]))
                inputs.append(image)
        return inputs

    def test_auto_demo_boots_with_both_sh2s(self):
        picture = self.target / "check.ppm"
        inputs = self.inputs("Set 2")
        self.assertEqual(hashlib.sha256(inputs[0].read_bytes()).hexdigest(),
                         "6c08179e657e5ad31e8a162e5bbaf1dea0c58d7ed450cc9d7c12af135c46f75c")
        run = subprocess.run([RUNNER.resolve(), *inputs, "--frames", "60",
                              "--ppm", picture], capture_output=True, text=True, timeout=30)
        self.assertEqual(run.returncode, 0, run.stderr + run.stdout)
        self.assertRegex(run.stdout, r"SH-2 PCs: 060[0-3][0-9A-F]{4} 060[0-3][0-9A-F]{4}")
        magic, dimensions, depth, pixels = picture.read_bytes().split(b"\n", 3)
        self.assertEqual((magic, dimensions, depth), (b"P6", b"320 224", b"255"))
        self.assertEqual(len(pixels), 320 * 224 * 3)
        self.assertGreater(len(set(pixels)), 1)

    def test_manual_diagnostics_finish_without_errors(self):
        inputs = self.inputs("Set 1")
        self.assertEqual(hashlib.sha256(inputs[0].read_bytes()).hexdigest(),
                         "1b7b804bdacd15edf7da7ec5fadc7048a3024a138703e7f3f8f1d00a6f5ece0c")
        replay = self.target / "advance.rcin"
        ram = self.target / "work-ram.bin"
        start, released = bytes((8, 0, 0, 0, 0)), bytes(5)
        # Enter manual mode, then advance between diagnostic screens.
        replay.write_bytes(b"RCIN\x0232x\0" + start * 30 + (released * 34 + start * 6) * 200)
        run = subprocess.run([RUNNER.resolve(), *inputs, "--frames", "6000",
                              "--replay", replay, "--ram", ram],
                             capture_output=True, text=True, timeout=240)
        self.assertEqual(run.returncode, 0, run.stderr + run.stdout)
        # Set 1's completion signature, followed by its error count at $FFE03A.
        self.assertRegex(run.stdout, r"communication: 4F4B 2020 .* 454E 4420 ")
        self.assertEqual(ram.read_bytes()[0xe03a:0xe03c], b"\0\0")

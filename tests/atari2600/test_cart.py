"""Exercise fixed and bank-switched Atari cartridge hardware."""
import os
import struct
import subprocess
import tempfile
import unittest

from pathlib import Path

from tests.games import ROOT, built


RUNNER = os.path.join(os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build")),
                      "atari2600_cart_tests.exe" if os.name == "nt" else "atari2600_cart_tests")


@built(RUNNER, "build the Atari 2600 cartridge tests first")
class TestCartridge(unittest.TestCase):
    def test_raw_rom_size_limits(self):
        runner = RUNNER.replace("atari2600_cart_tests", "atari2600_headless")
        rom = bytearray(2048)
        rom[:3] = bytes((0x4C, 0, 0xF0))
        rom[-4:-2] = bytes((0, 0xF0))
        with tempfile.TemporaryDirectory() as directory:
            for name, data, succeeds in (("game.a26", rom, True),
                                         ("empty.a26", b"", False),
                                         ("oversized.a26", bytes(32769), False)):
                with self.subTest(name=name):
                    path = os.path.join(directory, name)
                    with open(path, "wb") as file:
                        file.write(data)
                    result = subprocess.run([runner, path, "--frames", "1"],
                                            capture_output=True, text=True, check=False)
                    self.assertEqual(result.returncode == 0, succeeds, result.stderr)

    def test_cartridge_banks_and_mirroring(self):
        result = subprocess.run([RUNNER], capture_output=True, text=True, check=False)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_bus_and_riot(self):
        runner = RUNNER.replace("atari2600_cart_tests", "atari2600_bus_tests")
        result = subprocess.run([runner], capture_output=True, text=True, check=False)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_runtime_and_save_states(self):
        runner = RUNNER.replace("atari2600_cart_tests", "atari2600_runtime_tests")
        with tempfile.TemporaryDirectory() as directory:
            result = subprocess.run([runner, os.path.join(directory, "game.state")],
                                    capture_output=True, text=True, check=False)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_console_switch_replay(self):
        runner = RUNNER.replace("atari2600_cart_tests", "atari2600_headless")
        rom = bytearray(2048)
        rom[:8] = bytes.fromhex("ad 82 02 85 80 4c 00 f0")  # Copy SWCHB to $80.
        rom[-4:-2] = bytes((0, 0xF0))
        # Flags: $02 sets all three switches, $04 Color, $08 left A, $10 right A.
        frames = [(0, 0), (0, 0x0A), (0, 0), (0, 0x16), (0, 0), (0, 0x02)]
        with tempfile.TemporaryDirectory() as directory:
            rom_path = Path(directory, "switches.a26")
            replay = Path(directory, "switches.rcin")
            copy = Path(directory, "recorded.rcin")
            ram = Path(directory, "ram.bin")
            rom_path.write_bytes(rom)
            replay.write_bytes(b"RCIN\x02a26\0" + b"".join(struct.pack("<HHB", pad, 0, flags)
                                                           for pad, flags in frames))
            result = subprocess.run(
                [runner, rom_path, "--replay", replay, "--record", copy],
                env=dict(os.environ, A26_RAM=str(ram)), capture_output=True, text=True,
            )
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(copy.read_bytes(), replay.read_bytes())
            self.assertEqual(list(ram.read_bytes()[::128]), [0x3F, 0x77, 0x77, 0xBF, 0xBF, 0x37])

    def test_frontend_switch_settings(self):
        runner = Path(RUNNER.replace("atari2600_cart_tests", "retrocast")).resolve()
        if not runner.is_file():
            self.skipTest("build the SDL frontend first")
        rom = bytearray(2048)
        code = bytes.fromhex("a9 02 85 00 85 02 a9 00 85 00 85 01 ad 82 02 29 fe 85 09 "
                             "a2 ff 85 02 ca d0 fb a2 06 85 02 ca d0 fb 4c 00 f0")
        rom[:len(code)] = code
        rom[-4:-2] = bytes((0, 0xF0))
        with tempfile.TemporaryDirectory() as directory:
            rom_path = Path(directory, "switches.a26")
            out = Path(directory, "frame.ppm")
            replay = Path(directory, "switches.rcin")
            rom_path.write_bytes(rom)

            def capture(*args):
                result = subprocess.run(
                    [runner, "--headless", rom_path, "--frames", "4", "--ppm", out, *args],
                    capture_output=True, text=True,
                )
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                return out.read_bytes()

            default = capture()
            selected = capture("--set", "left_difficulty=a", "--set", "right_difficulty=a",
                               "--set", "tv_type=bw", "--set", "left_difficulty=auto")
            self.assertNotEqual(selected, default)
            # Apply the same switch positions from a recording. They win over local settings.
            replay.write_bytes(b"RCIN\x02a26\0" + b"\0\0\0\0\x12" + 15 * b"\0")
            self.assertEqual(capture("--replay", replay, "--set", "left_difficulty=a"), selected)

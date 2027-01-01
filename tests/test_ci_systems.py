"""tools/release/ci_systems.py: which systems a change selects for CI."""
import os
import sys
import unittest

from tests.games import ROOT

sys.path.insert(0, os.path.join(ROOT, "tools", "release"))
from ci_systems import SYSTEMS, label, shaders, systems_for  # noqa: E402


class TestCiSystems(unittest.TestCase):
    def test_own_folder_selects_one_system(self):
        self.assertEqual(systems_for(["systems/gb/runtime/ppu.c", "tests/gb/test_ppu.py"]), ["gb"])
        self.assertEqual(systems_for(["systems/nes/runtime/apu.c"]), ["nes"])
        self.assertEqual(systems_for(["systems/atari2600/runtime/cart.c"]), ["atari2600", "atari7800"])
        self.assertEqual(systems_for(["systems/atari7800/runtime/maria.c"]), ["atari7800"])
        self.assertEqual(systems_for(["systems/atari5200/runtime/antic.c"]), ["atari5200"])
        self.assertEqual(systems_for(["systems/mastersystem/runtime/sms.c", "tests/mastersystem/test_sms.py"]), ["mastersystem"])
        self.assertEqual(systems_for(["systems/cps1/runtime/load.c", "tests/cps1/test_cps1.py"]), ["cps1"])
        self.assertEqual(systems_for(["systems/sg1000/runtime/sg1000.c", "tests/sg1000/test_sg1000.py"]), ["sg1000"])
        self.assertEqual(systems_for(["systems/32x/runtime/mars.c"]), ["32x"])
        self.assertEqual(systems_for(["systems/genesis/runtime/md.c"]), ["genesis", "32x"])
        self.assertEqual(systems_for(["systems/msx/runtime/msx.c", "tests/msx/test_msx.py"]), ["msx"])
        self.assertEqual(systems_for(["systems/mastersystem/tests/random_rom.c"]), ["mastersystem", "sg1000", "msx"])

    def test_reference_tool_selects_its_system(self):
        self.assertEqual(systems_for(["tools/reference/snes_bsnes_sweep.py"]), ["snes"])
        self.assertEqual(systems_for(["tools/reference/32x_picodrive.py"]), ["32x"])
        self.assertEqual(systems_for(["tools/reference/a2600_stella.py"]), ["atari2600"])
        self.assertEqual(systems_for(["tools/reference/SmsEmulicious.java"]), ["mastersystem"])
        self.assertEqual(systems_for(["tools/reference/coleco_gearcoleco.py"]), ["sg1000"])
        self.assertEqual(systems_for(["tools/reference/msx_openmsx.py"]), ["msx"])
        self.assertEqual(systems_for(["tools/reference/bench.py"]), list(SYSTEMS))

    def test_label(self):
        self.assertEqual(label(list(SYSTEMS)), "all")
        self.assertEqual(label(["nes", "gb"]), "nes, gb")

    def test_shaders_recompiled(self):
        self.assertTrue(shaders(["README.md", "core/frontend/shaders/crt/shader.msl"]))
        self.assertTrue(shaders(["tools/gen/shaders.py"]))
        self.assertTrue(shaders(["systems/n64/gpu/layout.h"]))
        self.assertFalse(shaders(["core/frontend/shaders/crt/test.c", "core/frontend/shaders.c", "systems/n64/gpu/rdp_gpu.c"]))

    def test_docs_select_nothing(self):
        self.assertEqual(systems_for(["README.md", "systems/nes/README.md", "docs/roadmap.md", "dist/README.txt",
                                      "systems/snes/docs/coverage.png"]), [])

    def test_nightly_runs_select_nothing(self):
        self.assertEqual(systems_for([".github/workflows/fuzz.yml", ".github/workflows/threads.yml", "tests/fuzz/run.sh", "tests/fuzz/fuzz_open.c"]), [])
        self.assertEqual(systems_for(["tests/fuzz/seeds.py"]), SYSTEMS)  # tests/state_hashes.py, every system's save state, uses it

    def test_site_selects_nothing(self):
        self.assertEqual(systems_for(["site/style.css", "site/index.html", "tools/release/site_build.py",
                                      "tests/test_site_data.py", ".github/workflows/pages.yml"]), [])

    def test_shared_code_selects_every_system(self):
        for f in ("core/frontend/sdl3_main.c", "CMakeLists.txt", "tests/fetch_test_roms.py", ".github/workflows/ci.yml"):
            self.assertEqual(systems_for([f, "systems/gb/runtime/gb.c"]), SYSTEMS, f)

    def test_cpu_folder_selects_its_systems(self):
        self.assertEqual(systems_for(["cpu/6502/c6502.c"]), ["nes", "atari2600", "atari7800", "atari5200"])
        self.assertEqual(systems_for(["cpu/sm83/sm83_ops.h", "systems/gb/runtime/gb.c"]), ["gb"])
        self.assertEqual(systems_for(["cpu/6502/ops.c", "cpu/sm83/sm83.c"]), ["nes", "gb", "atari2600", "atari7800", "atari5200"])
        self.assertEqual(systems_for(["cpu/z80/z80.c"]), ["genesis", "mastersystem", "cps1", "cps2", "neogeo", "sg1000", "msx", "32x"])
        self.assertEqual(systems_for(["cpu/z80/z80_ops.h", "cpu/sm83/sm83.c"]), ["gb", "genesis", "mastersystem", "cps1", "cps2", "neogeo", "sg1000", "msx", "32x"])
        self.assertEqual(systems_for(["cpu/README.md"]), [])
        self.assertEqual(systems_for(["cpu/m68k/m68k.c"]), ["genesis", "cps1", "cps2", "neogeo", "32x"])
        self.assertEqual(systems_for(["cpu/sh2/sh2.c"]), ["32x"])
        self.assertEqual(systems_for(["cpu/huc6280/huc6280.c"]), ["pce"])
        self.assertEqual(systems_for(["cpu/vr4300/vr4300.c"]), ["n64"])
        self.assertEqual(systems_for(["cpu/65816/cpu65816.c"]), ["snes"])
        self.assertEqual(systems_for(["cpu/spc700/spc700.c", "systems/snes/runtime/apu.c"]), ["snes"])

    def test_unknown_cpu_selects_every_system(self):
        for f in ("cpu/arm7/arm7.c", "cpu/CMakeLists.txt"):
            self.assertEqual(systems_for([f]), SYSTEMS, f)

    def test_two_systems(self):
        self.assertEqual(systems_for(["systems/gb/runtime/gb.c", "systems/nes/runtime/nes.c"]), ["nes", "gb"])


if __name__ == "__main__":
    unittest.main()

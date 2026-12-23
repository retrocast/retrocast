"""The console against n64-systemtest (project64's build with the base, timing and
cycle sets): 6314 tests with values recorded on a console, run by n64_headless.

Needs the ROM: python tests/fetch_test_roms.py --n64 (skipped without it, failed when
SST_REQUIRED is set).
"""
import os
import re
import subprocess
import unittest

from tests.fetch_test_roms import ROMS
from tests.games import ROOT, built

BUILD = os.path.abspath(os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build")))
HEADLESS = os.path.join(BUILD, "n64_headless" + (".exe" if os.name == "nt" else ""))
ROM = os.path.join(ROMS, "n64", "n64-systemtest.z64")
SELF_MODIFYING = "icache: Self-modifying code within basic block "
# what is not emulated yet (systems/n64/docs/roadmap.md): one that passes leaves this list
KNOWN = {
    # MI's repeat mode, and a register of the RDRAM chips
    "MI Repeat: SB", "MI Repeat: SH", "MI Repeat: SW", "MI Repeat: SD", "MI Repeat: Wrap2KiB",
    "rdram-regs: Read more",
    # RDRAM slowed by the VI
    "Timing: Load Miss (with VI enabled)' with 'true", "Timing: Load Miss (with VI enabled)' with 'false",
    "Timing: Load from uncached (with VI enabled)' with '(true, 24, 36.3)",
    # code the pipeline has fetched before it is changed
    "Fire exception through CTC1 (followed by MFC1)", "Fire exception through CTC1 (followed by MFC2)",
    "icache: Modify target of branch (from within delay slot) (cycle accurate)",
    SELF_MODIFYING + "(multiple writes)",
    SELF_MODIFYING + "(single write) (cycle accurate)' with '(false, 6, 8)",
    SELF_MODIFYING + "(single write) (cycle accurate)' with '(false, 7, 8)",
    SELF_MODIFYING + "(with explicit dcache HitWriteBack) (cycle accurate)' with '(false, 7, 8)",
    SELF_MODIFYING + "(with i-cache invalidation) (cycle accurate)' with '(false, 6, 7)",
    SELF_MODIFYING + "(with implicit dcache write back) (cycle accurate)' with '(false, 7, 8)",
}


@built(HEADLESS)
@unittest.skipUnless(os.path.exists(ROM) or os.environ.get("SST_REQUIRED"), "python tests/fetch_test_roms.py --n64 first")
class TestSystemtest(unittest.TestCase):
    def test_all_sets(self):
        r = subprocess.run([HEADLESS, ROM, "--frames", "20000", "--until", "Cycle: ", "--text"],
                           capture_output=True, text=True, errors="replace", timeout=1200)
        self.assertEqual(r.returncode, 0, r.stdout[-2000:] + r.stderr)
        failed = re.findall(r"^Test '(.+)' failed: ", r.stdout, re.M)
        self.assertEqual(sorted(failed), sorted(KNOWN))
        for count in ("Base: Failed 6 of 4689 ", "Timing: Failed 3 of 1616 ", "Cycle: Failed 9 of 9 "):  # every test ran
            self.assertIn(count, r.stdout)


if __name__ == "__main__":
    unittest.main()

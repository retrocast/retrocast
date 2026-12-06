"""Score a GBEmulatorShootout checkout using gb_headless and its reference images.

Use a separate checkout in scratch. For the 261-case baseline use e7e6d80.
Requires Pillow, requests, tqdm and pyautogui (imports from the upstream runner).
"""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import importlib
import json
import math
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image

GROUPS = "acid blargg daid ax6 mooneye samesuite ashiepaws cpp mealybug".split()
MODELS = {"DMG": "dmg", "CGB": "cgb-e", "SGB": "sgb"}


def score(headless, test, ppm):
    if not test.pass_result:
        return "INFO"
    # shortcut: sample a few frames, use the upstream GUI runner to check transient results.
    # Give the RTC sub-second test time to finish its final timed check.
    for seconds in (test.runtime, test.runtime + 5, test.runtime + 6):
        frames = max(1, math.ceil(seconds * 4194304 / 70224))
        ppm.unlink(missing_ok=True)
        run = subprocess.run(
            [headless, test.rom, "--model", MODELS[test.model], "--exact",
             "--frames", str(frames), "--ppm", ppm],
            capture_output=True, text=True, timeout=90,
        )
        # The ROM result protocol can return nonzero even with a valid screenshot.
        if not ppm.is_file():
            raise RuntimeError(f"{test.name}: no screenshot ({run.returncode})\n{run.stderr}")
        with Image.open(ppm) as screenshot:
            if test.checkResult(screenshot) == "PASS":
                return "PASS"
    return "FAIL"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--shootout", required=True, type=Path)
    parser.add_argument("--headless", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--jobs", default=8, type=int)
    args = parser.parse_args()
    headless, output = args.headless.resolve(), args.output.resolve()
    upstream = args.shootout.resolve()
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(upstream))
    os.chdir(upstream)  # Upstream test definitions resolve their ROMs relative to cwd.
    cases = [(group, test) for group in GROUPS
             for test in importlib.import_module(f"testroms.{group}").all]

    with TemporaryDirectory() as work, ThreadPoolExecutor(max_workers=args.jobs) as pool:
        def run(item):
            index, (group, test) = item
            result = score(headless, test, Path(work) / f"{index}.ppm")
            return group, test.name, test.model, result

        results = list(pool.map(run, enumerate(cases)))

    output.write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    for group in GROUPS:
        counts = Counter(result for suite, _, _, result in results if suite == group)
        print(group, dict(counts))
    print("Total", dict(Counter(result for _, _, _, result in results)))


if __name__ == "__main__":
    main()

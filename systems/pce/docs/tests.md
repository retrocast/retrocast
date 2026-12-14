# PC Engine test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Game sweep, frames 120 / 600 | 485 HuCard dumps | 475 / 465 of 485 at 99.9%+ of Mednafen's picture | Mednafen (libretro nightly, commit unknown) | 2026-12-14 | Horizontal placement by HDS |
| SuperGrafx HuCards | five exclusive dumps, frames 120 and 600 | 9 of 10 at 100%, 1941 frame 600 at 99.25% | Mednafen SuperGrafx libretro | 2026-12-14 | SuperGrafx |
| PCE CTest and Python | MSVC Release with SDL | 6 of 6 CTest, 11 of 12 Python (CPU corpus skipped) | | 2026-12-14 | SuperGrafx |
| HuCard regression | 485 HuCards, frame 600, main against branch | 485 of 485 byte-identical | pce_headless on main | 2026-12-14 | SuperGrafx |
| SuperGrafx lockstep | Battle Ace, 600 scripted frames | all frames matched, three save-state resumes matched | interpreter | 2026-12-14 | SuperGrafx |
| SingleStepTests huc6280 | v1, commit 4ce378e | 640,000 of 640,000 (2,500 for each of 256 opcodes) | its own expected states (generated from Mesen2) | 2026-12-01 | P1 |
| Unit tests (CTest) | the three `pce_` C suites and three frontend/core suites | 6 of 6 | MAME 0.289's `huc6270` for line width | 2026-12-13 | Wide and mixed video modes |
| Python tests | `tests/pce` | 11 of 12 (SingleStepTests corpus skipped) | | 2026-12-13 | Wide and mixed video modes |
| Native capture regression, frame 600 | 485 HuCard dumps | 485 of 485 byte-identical | previous build | 2026-12-13 | Wide and mixed video modes |
| Game sweep, frame 120 | 485 HuCard dumps | 470 of 485 at 99.9%+ of Mednafen's picture | Mednafen (libretro nightly, commit unknown) | 2026-12-13 | The scroll latch |
| Game sweep, frame 600 | same | 461 of 485 at 99.9%+ | same | 2026-12-13 | same |

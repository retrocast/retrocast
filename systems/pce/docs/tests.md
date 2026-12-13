# PC Engine test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| SingleStepTests huc6280 | v1, commit 4ce378e | 640,000 of 640,000 (2,500 for each of 256 opcodes) | its own expected states (generated from Mesen2) | 2026-12-01 | P1 |
| Unit tests (CTest) | the three `pce_` C suites and three frontend/core suites | 6 of 6 | MAME 0.289's `huc6270` for line width | 2026-12-13 | Wide and mixed video modes |
| Python tests | `tests/pce` | 11 of 12 (SingleStepTests corpus skipped) | | 2026-12-13 | Wide and mixed video modes |
| Native capture regression, frame 600 | 485 HuCard dumps | 485 of 485 byte-identical | previous build | 2026-12-13 | Wide and mixed video modes |
| Game sweep, frame 120 | 485 HuCard dumps | 457 of 485 at 99.9%+ of Mednafen's picture | Mednafen (libretro nightly, commit unknown) | 2026-12-09 | The CD-ROM signal; the Mednafen comparison's columns |
| Game sweep, frame 600 | same | 448 of 485 at 99.9%+ | same | 2026-12-09 | same |

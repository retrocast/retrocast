# CPS-1 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Unit tests (ctest) | `cps1_tests` | all | | 2026-12-09 | The MAME sweep |
| Python tests | `tests/cps1`, with the ROM folder | 10 of 14 (4 skipped: they need `-DROMS`) | | 2026-12-09 | The MAME sweep |
| Game sweep, frame 600 | 203 sets | 157 at 99.9%+ of MAME's picture, 171 at 99%+, 185 at 95%+ | MAME 0.289 | 2026-12-09 | The MAME sweep |
| Game sweep, frame 1800 | same | 120 at 99.9%+, 143 at 99%+, 167 at 95%+ | same | 2026-12-09 | same |

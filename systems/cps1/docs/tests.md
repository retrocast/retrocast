# CPS-1 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Unit tests | `cps1_tests` | all | | 2026-12-12 | Difficulty, lives and free-play DIP switches |
| Python tests | `tests/cps1`, with the ROM folder | 11 of 15 (4 skipped: they need `-DROMS`) | | 2026-12-12 | Difficulty, lives and free-play DIP switches |
| Game sweep, frame 600 | the 214 sets ours runs, of 233 | 167 at 99.9%+ of MAME's picture, 182 at 99%+, 196 at 95%+ | MAME 0.289 | 2026-12-09 | The MAME sweep |
| Game sweep, frame 1800 | same | 126 at 99.9%+, 151 at 99%+, 177 at 95%+ | same | 2026-12-09 | same |

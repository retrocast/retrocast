# Neo Geo test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Unit tests | `neogeo_machine_test` | all | MAME 0.289 for V-Liner's input ports | 2026-12-13 | V-Liner controls |
| Python tests | `tests/neogeo` | 6 of 6 | | 2026-12-13 | V-Liner controls |
| CTest | SDL menu, settings and input log | 3 of 3 | | 2026-12-13 | V-Liner controls |
| V-Liner play | five MVS sets | 5 of 5 exit setup, accept a coin, register a bet and start the reels | MAME 0.289 | 2026-12-13 | V-Liner controls |
| Game sweep, frame 600 | MVS, MAME's default BIOS; the 280 of `neogeo.cpp`'s 283 games with every chip dumped | 273 at 99.9%+ of MAME's picture | MAME 0.289 | 2026-12-09 | The MAME sweep |
| Game sweep, frame 1800 | same | 270 at 99.9%+, 271 at 99%+, 271 at 95%+ | same | 2026-12-12 | DIP switches |
| AES sweep, frame 600 | `neogeo_mame_sweep.py --aes`: MAME's `aes` with the set as its cartridge; the 270 sets both run | 267 at 99.9%+, 269 at 99%+ | MAME 0.289 | 2026-12-09 | The MAME sweep |
| AES sweep, frame 1800 | same | 265 at 99.9%+, 267 at 99%+, 268 at 95%+ | same | 2026-12-09 | same |

# Neo Geo test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Game sweep, frame 600 | MVS, MAME's default BIOS; the 280 of `neogeo.cpp`'s 283 games with every chip dumped | 273 at 99.9%+ of MAME's picture | MAME 0.289 | 2026-12-09 | The MAME sweep |
| Game sweep, frame 1800 | same | 270 at 99.9%+, 271 at 99%+, 271 at 95%+ | same | 2026-12-12 | DIP switches |
| AES sweep, frame 600 | `neogeo_mame_sweep.py --aes`: MAME's `aes` with the set as its cartridge; the 270 sets both run | 267 at 99.9%+, 269 at 99%+ | MAME 0.289 | 2026-12-09 | The MAME sweep |
| AES sweep, frame 1800 | same | 265 at 99.9%+, 267 at 99%+, 268 at 95%+ | same | 2026-12-09 | same |

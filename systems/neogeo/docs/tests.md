# Neo Geo test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Game sweep, frame 600 | MVS, MAME's default BIOS; the 280 of `neogeo.cpp`'s 283 games with every chip dumped | 273 at 99.9%+ of MAME's picture | MAME 0.289 | 2026-12-09 | The MAME sweep |
| Game sweep, frame 1800 | same | 269 at 99.9%+, 271 at 99%+, 271 at 95%+ | same | 2026-12-09 | same |
| AES boot probe, frame 1184 | `neogeo_boot.py --aes` | 254 of 270 comparable sets match MAME's `aes` | MAME 0.289 | 2026-12-04 | [compatibility-aes](compatibility-aes.md) |

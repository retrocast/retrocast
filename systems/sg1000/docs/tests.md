# SG-1000 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| SingleStepTests z80 (the shared Z80) | commit ebe1875 | 1,604 of 1,604 files | its own expected states and bus cycles | 2026-11-22 | [Genesis: Z80 (C1)](../../genesis/docs/verification-log.md) |
| Game sweep, frame 120 | 213 .sg and 27 .sc dumps | 216 of 240 at 99.9%+ of Emulicious's picture | Emulicious (build of 2026-03-27) | 2026-12-12 | P1: the SG-1000 |
| Game sweep, frame 600 | same | 212 of 240 at 99.9%+ | same | 2026-12-12 | same |

The sweep: `tools/reference/sms_emulicious_sweep.py ROMS OUT --headless build/sg_headless`.

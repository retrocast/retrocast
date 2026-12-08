# Master System and Game Gear test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| SingleStepTests z80 (the shared Z80) | commit ebe1875 | 1,604 of 1,604 files | its own expected states and bus cycles | 2026-11-22 | [Genesis: Z80 (C1)](../../genesis/docs/verification-log.md) |
| ZEXDOC (SMS port) | 0.21 | 79 of 79 lines OK, "Tests complete" | its own CRCs, recorded on a real SMS | 2026-12-09 | Palette per line, the 224-line mode, ZEXALL |
| ZEXALL (SMS port) | 0.21 | 79 of 79 lines OK, "Tests complete" | same | 2026-12-09 | same |
| Game sweep, frame 120 | 718 .sms and 795 .gg dumps | 1,264 of 1,513 at 99.9%+ of Emulicious's picture (Master System 630 of 718, Game Gear 634 of 795) | Emulicious (2022-10-25 build) | 2026-12-09 | same |
| Game sweep, frame 600 | same | 1,269 of 1,513 at 99.9%+ (Master System 599, Game Gear 670) | same | 2026-12-09 | same |

ZEXDOC and ZEXALL run with `sms_headless ROM --frames 1500000 --sram FILE`; they
write their report to cartridge RAM as text.

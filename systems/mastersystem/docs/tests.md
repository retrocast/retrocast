# Master System and Game Gear test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| SingleStepTests z80 (the shared Z80) | commit ebe1875 | 1,604 of 1,604 files | its own expected states and bus cycles | 2026-11-22 | [Genesis: Z80 (C1)](../../genesis/docs/verification-log.md) |
| ZEXDOC (SMS port) | 0.21 | 79 of 79 lines OK, "Tests complete" | its own CRCs, recorded on a real SMS | 2026-12-09 | Palette per line, the 224-line mode, ZEXALL |
| ZEXALL (SMS port) | 0.21 | 79 of 79 lines OK, "Tests complete" | same | 2026-12-09 | same |
| Game sweep, frame 120 | 718 .sms and 795 .gg dumps | 1,266 of 1,513 at 99.9%+ of Emulicious's picture | Emulicious (build of 2026-03-27) | 2026-12-09 | same |
| Game sweep, frame 600 | same | 1,279 of 1,513 at 99.9%+ | same | 2026-12-09 | The BIOS's VDP state, the frame flag before its interrupt |

ZEXDOC and ZEXALL run with `sms_headless ROM --frames 1500000 --sram FILE`; they
write their report to cartridge RAM as text.

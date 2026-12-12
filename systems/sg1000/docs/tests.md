# SG-1000, ColecoVision and MSX1 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| SingleStepTests z80 (the shared Z80) | commit ebe1875 | 1,604 of 1,604 files | its own expected states and bus cycles | 2026-11-22 | [Genesis: Z80 (C1)](../../genesis/docs/verification-log.md) |
| Game sweep, frame 120 | 213 .sg and 27 .sc dumps | 216 of 240 at 99.9%+ of Emulicious's picture | Emulicious (build of 2026-03-27) | 2026-12-12 | P1: the SG-1000 |
| Game sweep, frame 600 | same | 212 of 240 at 99.9%+ | same | 2026-12-12 | same |
| ColecoVision sweep, frame 900 | 199 .col dumps (the BIOS and the Monitor Test left out) | 195 of 199 at 99.9%+ of Gearcoleco's picture | Gearcoleco 1.8.2-11-gc6412a6 (libretro) | 2026-12-12 | P2: the ColecoVision |
| ColecoVision sweep, frame 1800 | same | 188 of 199 at 99.9%+ | same | 2026-12-12 | same |
| MSX sweep, frame 300 | 949 .rom dumps (No-Intro MSX, the BIOSes left out) | VRAM equal for 857 of 949, within 64 bytes for 919; VDP registers equal for 942 | openMSX 21.0, C-BIOS 0.29 | 2026-12-12 | P3: MSX1 |
| MSX sweep, frame 1200 | same | VRAM equal for 727, within 64 bytes for 839; registers 932 | same | 2026-12-12 | same |
| ZEXDOC and ZEXALL (as CP/M programs) | agn453/ZEXALL | 67 of 67 each | their own CRCs | 2026-12-12 | same |

The sweeps: `tools/reference/sms_emulicious_sweep.py ROMS OUT --headless build/sg_headless`;
`tools/reference/coleco_gearcoleco_sweep.py ROMS OUT --bios BIOS --headless build/sg_headless`;
`tools/reference/msx_openmsx_sweep.py ROMS OUT --headless build/sg_headless` (needs openMSX and C-BIOS).

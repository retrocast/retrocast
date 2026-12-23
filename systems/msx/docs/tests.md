# MSX1 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Game Master II mapper | Both Japanese dumps and a synthetic banking probe | Four VRAM and VDP-register checkpoints matched. All seven probe bytes matched and both SRAM pages survived reopening. | openMSX 22.0 | 2026-12-18 | Game Master II ROM banking and battery SRAM |
| MSX CTests | Windows Clang Release with SDL, Clang ASan/UBSan machine test | 5 of 5 and 1 of 1 | In-tree tests | 2026-12-18 | Game Master II ROM banking and battery SRAM |
| MSX Python tests | C-BIOS and the ROM library | 5 of 6 (ZEXDOC/ZEXALL skipped) | | 2026-12-18 | Game Master II ROM banking and battery SRAM |
| TMS9918A 4K and 16K VRAM addressing | eight dumps, frames 300, 600 and 1200 | VRAM matched at 22 of 24 checkpoints | openMSX 22.0 | 2026-12-17 | TMS9918A 4K and 16K VRAM addressing |
| MSX picture regression sweep | 949 dumps, frames 300 and 1200 | 949 of 949 pictures matched at both checkpoints | Retrocast `3f3db6b` | 2026-12-17 | TMS9918A 4K and 16K VRAM addressing |
| R-Type and Cross Blaim | four dumps, frames 300 and 1200 | VRAM and VDP registers equal in all eight comparisons | openMSX 22.0 | 2026-12-13 | R-Type and Cross Blaim |
| Mapper recompiler lockstep | the two main dumps, 1,800 frames with `--play` | both equal | the interpreter | 2026-12-13 | R-Type and Cross Blaim |
| SingleStepTests z80 (the shared Z80) | commit ebe1875 | 1,604 of 1,604 files | its own expected states and bus cycles | 2026-11-22 | [Genesis: Z80 (C1)](../../genesis/docs/verification-log.md) |
| MSX sweep, frame 300 | 949 .rom dumps (No-Intro MSX, the BIOSes left out) | VRAM equal for 857 of 949, within 64 bytes for 919; VDP registers equal for 942 | openMSX 21.0, C-BIOS 0.29 | 2026-12-12 | [P3: MSX1](verification-log.md) |
| MSX sweep, frame 1200 | same | VRAM equal for 727, within 64 bytes for 839; registers 932 | same | 2026-12-12 | same |
| openMSX picture, frame 300 | 949 .rom dumps | 897 of 949 at 99.9%+ of openMSX's picture (942 at 95%+); VRAM equal for 861 | openMSX 22.0 (Windows), C-BIOS | 2026-12-13 | R-Type and Cross Blaim |
| openMSX picture, frame 1200 | same | 784 at 99.9%+ (903 at 95%+); VRAM equal for 731 | same | 2026-12-13 | same |
| ZEXDOC and ZEXALL (as CP/M programs) | agn453/ZEXALL | 67 of 67 each | their own CRCs | 2026-12-12 | same |
| Recompiler lockstep (random instructions) | `msxtest_random` (every opcode table but DD CB / FD CB) | 600 of 600 frames equal, 99.99% recompiled | the interpreter | 2026-12-12 | [P4: the recompiler](verification-log.md) |
| Recompiler lockstep (games, 1800 frames with `--play`) | 15 games: plain, Konami, Konami SCC, ASCII 8, ASCII 16 | 15 of 15 equal | the interpreter | 2026-12-12 | same |
| Boot list (`site_data.py`, the site's) | 575 titles of the No-Intro set | 502 boot, 73 partial | a picture of three colours or more | 2026-12-18 | [Compatibility pages with region names](../../../docs/verification-log.md) |
| Save states (saved at 300, loaded, run to 600) | the 944 cartridges `retrocast` detects (of 949) | 944 of 944 equal | 600 straight frames: picture and sound | 2026-12-12 | [P6: save states](verification-log.md) |

The sweep: `tools/reference/msx_openmsx_sweep.py ROMS OUT --headless build/msx_headless` (needs openMSX and C-BIOS).

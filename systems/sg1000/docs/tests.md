# SG-1000 and ColecoVision test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| SG-1000 and ColecoVision Python tests | Windows Clang Release with SDL | 6 of 6 | Machine checks, recompiler lockstep, boot and save states | 2026-12-17 | [TMS9918A VRAM addressing](../../../docs/verification-log.md) |
| SingleStepTests z80 (the shared Z80) | commit ebe1875 | 1,604 of 1,604 files | its own expected states and bus cycles | 2026-11-22 | [Genesis: Z80 (C1)](../../genesis/docs/verification-log.md) |
| Game sweep, frame 120 | 213 .sg and 27 .sc dumps | 213 of 240 at 99.9%+ of Emulicious's picture | Emulicious (build of 2026-03-27) | 2026-12-13 | [P8: release](verification-log.md) |
| Game sweep, frame 600 | same | 212 of 240 at 99.9%+ | same | 2026-12-13 | same |
| ColecoVision sweep, frame 900 | 199 .col dumps (the BIOS and the Monitor Test left out) | 194 of 199 at 99.9%+ of Gearcoleco's picture | Gearcoleco (libretro nightly of 2026-12-13) | 2026-12-13 | [P8: release](verification-log.md) |
| ColecoVision sweep, frame 1800 | same | 188 of 199 at 99.9%+ | same | 2026-12-13 | same |
| Recompiler lockstep (random instructions) | `sgtest_random` (every opcode table but DD CB / FD CB) | 600 of 600 frames equal, 100% recompiled | the interpreter | 2026-12-12 | [P4: the recompiler](verification-log.md) |
| Recompiler lockstep (games, 1800 frames with `--play`) | 6 SG-1000 and 4 ColecoVision games | 10 of 10 equal | the interpreter | 2026-12-12 | same |
| Save states (saved at 300, loaded, run to 600) | every cartridge: 239 SG-1000 / SC-3000, 199 ColecoVision | 438 of 438 equal | 600 straight frames: picture and sound | 2026-12-12 | [P6: save states](verification-log.md) |

The sweeps: `tools/reference/sms_emulicious_sweep.py ROMS OUT --headless build/sg_headless`;
`tools/reference/coleco_gearcoleco_sweep.py ROMS OUT --bios BIOS --headless build/sg_headless`.
The MSX1's: [systems/msx](../../msx/docs/tests.md).

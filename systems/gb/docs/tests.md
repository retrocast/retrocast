# Game Boy test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| MBC6 cartridge | `gb_mbc6_tests` and Net de Get | bus tests, boot, save-state and battery persistence passed | Pan Docs, MAME 0.289 for the in-game room | 2026-12-13 | MBC6 and Net de Get |
| CTest | MSVC Release with SDL | 4 of 4 | | 2026-12-13 | MBC6 and Net de Get |
| Python tests | `tests/gb` | 35 of 36, one expected failure | | 2026-12-13 | MBC6 and Net de Get |
| SingleStepTests sm83 | commit f9c3021 | 500 of 500 opcode files | its own expected states | 2026-11-19 | Game Boy G1: SM83 CPU |
| GBEmulatorShootout, all groups | commit e7e6d80 | 258 of 261 | its own pictures and pass marks | 2026-12-07 | DMG window toggled at its WX match |
| ↳ blargg | Shootout e7e6d80 | 51 of 51 | its own pass marks | 2026-12-07 | same |
| ↳ mooneye | Shootout e7e6d80 | 97 of 97 | its own pass marks | 2026-12-07 | same |
| ↳ Mealybug tearoom (DMG) | Shootout e7e6d80 | 24 of 24 | its own pictures | 2026-12-07 | same |
| ↳ SameSuite | Shootout e7e6d80 | 66 of 68 (the 2 SGB tests fail) | its own pass marks | 2026-12-07 | same |
| ↳ daid | Shootout e7e6d80 | 8 of 8 | its own pictures | 2026-12-07 | same |
| ↳ cpp (cpp-test-roms) | Shootout e7e6d80 | 3 of 4 (the SGB test fails) | its own pictures | 2026-12-07 | same |
| ↳ acid (dmg-acid2, cgb-acid2, cgb-acid-hell) | Shootout e7e6d80 | 3 of 3 | its own pictures | 2026-12-07 | same |
| ↳ ax6, ashiepaws | Shootout e7e6d80 | 6 of 6 | its own pictures | 2026-12-07 | same |
| Gambatte tests, DMG-08 | c-sp game-boy-test-roms v7.0 | 1,340 of 1,651 | the result each ROM's name encodes | 2026-12-07 | DMG LCDC object and window enable in mode 3 |
| Gambatte tests, CGB-04C | c-sp game-boy-test-roms v7.0 | 2,160 of 3,023 | the result each ROM's name encodes | 2026-12-07 | Color VBlank flag a dot into line 144 |
| Game sweep, frame 120 | 3,837 .gb and .gbc dumps | 3,374 of 3,702 run at 99.9%+ of SameBoy's picture; 135 do not run | SameBoy ea667ad | 2026-12-12 | The TAMA5 board |
| Game sweep, frame 600 | same | 3,301 of 3,701 at 99.9%+ | SameBoy ea667ad | 2026-12-11 | same |

Other references used while fixing: DocBoy 63fba7b (PPU and speed switch).
The Gambatte groups with the most failures are OAM DMA, DMA, sprites and
the window on CGB-04C, and OAM DMA and mode-STAT interrupts on DMG-08.

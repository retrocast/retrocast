# SG-1000, ColecoVision and MSX1 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | P2: the ColecoVision (its BIOS, memory map and pads) | the next machine on the same chips |
| 2 | P3: MSX1 (BIOS, slots, AY-3-8910, mappers); ZEXDOC and ZEXALL run as an MSX program | the third machine; the Z80's exerciser on this system |
| 3 | P4: the recompiler (Z80, as `smsrecomp`) | |
| 4 | P5: the window, input, sound, the game's own saves, a `retrocast` detector | games can't be played with a window yet |
| 5 | P6: save states | |
| 6 | P7: the build contract (`ROMS`, `AUTO_HINTS`, `EMBED_ROM`, `FRONTEND`) | |
| 7 | P8: release: the default `SYSTEMS`, CI, the release kit, the docs and the site | |
| 8 | VRAM access timing: writes closer together than the chip allows are lost | Arno Dash v1.00 is clean here, garbled in Emulicious |
| 9 | The interrupt's place within line 193 | games seeding from the R register drift from Emulicious (Congo Bongo, Champion Boxing) |
| 10 | The SC-3000 keyboard (the 8255 PPI), Terebi Oekaki's tablet | SC-3000 programs and Terebi Oekaki wait for them |
| 11 | TI's noise register (15 bits) in place of Sega's | the noise's tone |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| P1 · SG-1000 | Z80, cartridges and their RAM, the TMS9918A (`core/devices`), the SN76489 (`core/audio`), pads, Pause, timing | `sg_tests`; `tests/sg1000/test_sg1000.py` (four games); the Emulicious sweep |

How each was checked: [verification log](verification-log.md).

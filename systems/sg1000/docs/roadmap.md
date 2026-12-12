# SG-1000, ColecoVision and MSX1 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | P3: MSX1 (BIOS, slots, AY-3-8910, mappers); ZEXDOC and ZEXALL run as an MSX program | the third machine; the Z80's exerciser on this system |
| 2 | P4: the recompiler (Z80, as `smsrecomp`) | |
| 3 | P5: the window, input (all twelve ColecoVision keys), sound, the game's own saves, a `retrocast` detector | games can't be played with a window yet; keypad 5 to 0 have no button |
| 4 | P6: save states | |
| 5 | P7: the build contract (`ROMS`, `AUTO_HINTS`, `EMBED_ROM`, `FRONTEND`) | |
| 6 | P8: release: the default `SYSTEMS`, CI, the release kit, the docs and the site | |
| 7 | VRAM access timing: writes closer together than the chip allows are lost | Arno Dash v1.00 is clean here, garbled in Emulicious |
| 8 | The interrupt's place within line 193 | games seeding from the R register drift from Emulicious (Congo Bongo, Champion Boxing); likely also why Beamrider and Sector Alpha show another moment of their animation than Gearcoleco |
| 9 | The ColecoVision against openMSX (the issue's reference for it), and PAL against any reference | Gearcoleco is the only one run, NTSC only |
| 10 | The ColecoVision's PSG READY wait (the Z80 held after each write) | a few T-states per write: timing only |
| 11 | MegaCart (over 32 KB) and the Super Game Module | homebrew only: no cartridge of the No-Intro set needs them |
| 12 | The SC-3000 keyboard (the 8255 PPI), Terebi Oekaki's tablet | SC-3000 programs and Terebi Oekaki wait for them |
| 13 | TI's noise register (15 bits) in place of Sega's | the noise's tone |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| P1 · SG-1000 | Z80, cartridges and their RAM, the TMS9918A (`core/devices`), the SN76489 (`core/audio`), pads, Pause, timing | `sg_tests`; `tests/sg1000/test_sg1000.py` (four games); the Emulicious sweep |
| P2 · ColecoVision | its BIOS, memory map, ports, both controllers, the NMI, the M1 wait state, Lord of the Dungeon's RAM | `sg_tests`; `tests/sg1000/test_sg1000.py` (three games); the Gearcoleco sweep |

How each was checked: [verification log](verification-log.md).

# SG-1000, ColecoVision and MSX1 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | P4: the recompiler (Z80, as `smsrecomp`) | |
| 2 | P5: the window, input (all twelve ColecoVision keys, the MSX keyboard), sound, the game's own saves, a `retrocast` detector | games can't be played with a window yet; keypad 5 to 0 have no button |
| 3 | P6: save states | |
| 4 | P7: the build contract (`ROMS`, `AUTO_HINTS`, `EMBED_ROM`, `FRONTEND`) | |
| 5 | P8: release: the default `SYSTEMS`, CI, the release kit, the docs and the site | |
| 6 | VRAM access timing: writes closer together than the chip allows are lost | Arno Dash v1.00 is clean here, garbled in Emulicious |
| 7 | The interrupt's place within line 193 | games seeding from the R register drift from Emulicious (Congo Bongo, Champion Boxing); likely also why Beamrider and Sector Alpha show another moment of their animation than Gearcoleco |
| 8 | The ColecoVision against openMSX (the issue's reference for it), and PAL against any reference | Gearcoleco is the only one run, NTSC only |
| 9 | The ColecoVision's PSG READY wait (the Z80 held after each write) | a few T-states per write: timing only |
| 10 | MegaCart (over 32 KB) and the Super Game Module | homebrew only: no cartridge of the No-Intro set needs them |
| 11 | The SC-3000 keyboard (the 8255 PPI), Terebi Oekaki's tablet | SC-3000 programs and Terebi Oekaki wait for them |
| 12 | TI's noise register (15 bits) in place of Sega's | the noise's tone |
| 13 | MSX special mappers (R-Type, Cross Blaim, Harry Fox, Game Master 2, Koei, MSX-Write, Synthesizer, Playball) and the ASCII boards' SRAM | 17 cartridges of the No-Intro set |
| 14 | MSX VRAM in the TMS9918's 4K mode: openMSX moves the bytes a game wrote in 16K mode | 6 games' VRAM differs from openMSX's (Ninjakun, Juno First, Mil Caras, ...) |
| 15 | MSX interrupt timing within the frame | C-BIOS's stack bytes and games seeding from timing drift from openMSX (Fa Tetris, Mr. Do, Thunder Ball after frame 140-230) |
| 16 | MSX key click, cassette, SCC deformation register, PAL MSX, a real MSX BIOS | none checked |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| P1 · SG-1000 | Z80, cartridges and their RAM, the TMS9918A (`core/devices`), the SN76489 (`core/audio`), pads, Pause, timing | `sg_tests`; `tests/sg1000/test_sg1000.py` (four games); the Emulicious sweep |
| P3 · MSX1 | slots, the PPI and keyboard, the AY-3-8910 (`core/audio`) and joysticks, plain, Konami, Konami SCC, ASCII 8 and 16 mappers with openMSX's guess, the SCC; ZEXDOC and ZEXALL via `--cpm` | `sg_tests`; `tests/sg1000/test_sg1000.py` (three games, ZEXDOC/ZEXALL); the openMSX sweep |
| P2 · ColecoVision | its BIOS, memory map, ports, both controllers, the NMI, the M1 wait state, Lord of the Dungeon's RAM | `sg_tests`; `tests/sg1000/test_sg1000.py` (three games); the Gearcoleco sweep |

How each was checked: [verification log](verification-log.md).

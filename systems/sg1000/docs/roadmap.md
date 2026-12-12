# SG-1000 and ColecoVision roadmap

The MSX1 has its own: [systems/msx](../../msx/docs/roadmap.md).

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | P5: the window, input (all twelve ColecoVision keys), sound, the game's own saves, a `retrocast` detector | games can't be played with a window yet; keypad 5 to 0 have no button |
| 2 | P6: save states | |
| 3 | P7: the build contract (`ROMS`, `AUTO_HINTS`, `EMBED_ROM`, `FRONTEND`) | |
| 4 | P8: release: the default `SYSTEMS`, CI, the release kit, the docs and the site | |
| 5 | VRAM access timing: writes closer together than the chip allows are lost | Arno Dash v1.00 is clean here, garbled in Emulicious |
| 6 | The interrupt's place within line 193 | games seeding from the R register drift from Emulicious (Congo Bongo, Champion Boxing); likely also why Beamrider and Sector Alpha show another moment of their animation than Gearcoleco |
| 7 | The ColecoVision against openMSX (the issue's reference for it), and PAL against any reference | Gearcoleco is the only one run, NTSC only |
| 8 | The ColecoVision's PSG READY wait (the Z80 held after each write) | a few T-states per write: timing only |
| 9 | MegaCart (over 32 KB) and the Super Game Module | homebrew only: no cartridge of the No-Intro set needs them |
| 10 | The SC-3000 keyboard (the 8255 PPI), Terebi Oekaki's tablet | SC-3000 programs and Terebi Oekaki wait for them |
| 11 | TI's noise register (15 bits) in place of Sega's | the noise's tone |
| 12 | Recompile the ColecoVision's BIOS too (`sgrecomp --bios`, used when the player's BIOS matches) | its routines run in the interpreter: 25-50% of a ColecoVision game's time is recompiled, against 80-100% on the SG-1000 |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| P1 · SG-1000 | Z80, cartridges and their RAM, the TMS9918A (`core/devices`), the SN76489 (`core/audio`), pads, Pause, timing | `sg_tests`; `tests/sg1000/test_sg1000.py` (four games); the Emulicious sweep |
| P4 · recompiler | `sgrecomp`: the cartridge's ROM-backed code in C blocks keyed by address (no banking); entry points from the vectors, the ColecoVision header and `--misses` traces; `sg_recompile()`; `sg_headless --misses`, `--diff`, `--coverage` | `tests/sg1000/test_recomp.py` (a random-instruction ROM, 600 frames in lockstep, 100% recompiled); 10 games in lockstep for 1800 frames |
| P2 · ColecoVision | its BIOS, memory map, ports, both controllers, the NMI, the M1 wait state, Lord of the Dungeon's RAM | `sg_tests`; `tests/sg1000/test_sg1000.py` (three games); the Gearcoleco sweep |

How each was checked: [verification log](verification-log.md).

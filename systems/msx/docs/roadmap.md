# MSX1 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | P4: the recompiler (Z80, as `smsrecomp`) | |
| 2 | P5: the window, input (the MSX keyboard), sound, a `retrocast` detector | games can't be played with a window yet; keys beyond the pad's can't be pressed |
| 3 | P6: save states | |
| 4 | P7: the build contract (`ROMS`, `AUTO_HINTS`, `EMBED_ROM`, `FRONTEND`) | |
| 5 | P8: release: the default `SYSTEMS`, CI, the release kit, the docs and the site | |
| 6 | Special mappers (R-Type, Cross Blaim, Harry Fox, Game Master 2, Koei, MSX-Write, Synthesizer, Playball) and the ASCII boards' SRAM | 17 cartridges of the No-Intro set |
| 7 | VRAM in the TMS9918's 4K mode: openMSX moves the bytes a game wrote in 16K mode | 6 games' VRAM differs from openMSX's (Ninjakun, Juno First, Mil Caras, ...) |
| 8 | Interrupt timing within the frame | C-BIOS's stack bytes and games seeding from timing drift from openMSX (Fa Tetris, Mr. Do, Thunder Ball after frame 140-230) |
| 9 | Key click, cassette, SCC deformation register, PAL MSX, a real MSX BIOS | none checked |
| 10 | MSX2: the V9938, memory mappers, the sub-ROM | the MSX2 set doesn't run |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| Its own system | moved out of `systems/sg1000`: its own machine, Z80 copy, `msx_headless`, `msx_tests`, `tests/msx` | 15 cartridges byte-identical before and after |
| P3 · MSX1 | slots, the PPI and keyboard, the AY-3-8910 (`core/audio`) and joysticks, plain, Konami, Konami SCC, ASCII 8 and 16 mappers with openMSX's guess, the SCC; ZEXDOC and ZEXALL via `--cpm` | `msx_tests`; `tests/msx/test_msx.py` (three games, ZEXDOC/ZEXALL); the openMSX sweep |

How each was checked: [verification log](verification-log.md).

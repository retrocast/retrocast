# MSX1 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | The whole keyboard: Shift, Ctrl, Graph, the symbols, keys held together, and typed keys in recordings | letters, digits, Space, Return, Esc and Backspace type one at a time, not recorded |
| 2 | Special mappers (Harry Fox, Koei, MSX-Write, Synthesizer, Playball) and the ASCII boards' SRAM | other cartridges with dedicated banking or battery RAM |
| 3 | Interrupt timing within the frame | C-BIOS's stack bytes and games seeding from timing drift from openMSX (Fa Tetris, Mr. Do, Thunder Ball after frame 140-230) |
| 4 | Key click, cassette, SCC deformation register, PAL MSX, a real MSX BIOS | none checked |
| 5 | MSX2: the V9938, memory mappers, the sub-ROM | the MSX2 set doesn't run |
| 6 | Recompile the BIOS too, when the player's matches | C-BIOS's routines run in the interpreter: 49-90% of most games' time is recompiled |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| Game Master II | Konami ROM and SRAM banking, battery file and save states | SRAM probe against openMSX and recompiler lockstep |
| TMS9918A VRAM addressing | Switching register 1 bit 7 changes how the VDP addresses the installed 16 KiB | Ninjakun, Juno First, Mil Caras and the other affected dumps checked against openMSX |
| P8 · release | in the default `SYSTEMS`; `msxrecomp` in the release and the kit (an MSX game on a stand-in BIOS in its check); the site's list (`site_data.py`, `MSX_BIOS`) | every cartridge through `retrocast`; the kit check's steps by hand |
| P7 · build contract | `-DROMS` takes MSX games (`cmake/detect_system.cmake`); `msx_recompile` builds the window program with `FRONTEND`; the window keeps `NAME.misses`; a recompiled game's states next to the program | `tests/test_detect.py`; Nemesis 2 built: the program's picture equal to `retrocast`'s at frame 1800, `NAME.misses` written |
| P6 · save states | `msx_save`/`msx_load`: the machine's struct (the SCC's included), refused for another game, its registers cut to their bits and its clocks checked; `fuzz_state_msx` | saved at frame 300, loaded and run on: the picture and sound of 600 straight frames, for every cartridge `retrocast` opens; `tests/msx/test_msx.py` |
| P5 · window | `retrocast` plays it: a detector (the "AB" header), the window, sound, two joysticks, keys typed from the keyboard, the BIOS by the `bios` setting | `retrocast --headless` gives the same picture as `msx_headless` (Gradius); `tests/test_malformed.py` |
| P4 · recompiler | `msxrecomp`: the cartridge's code in C blocks keyed by address and 8 KB bank, checked against the bank after every instruction; entry points from the header and `--misses` traces; `msx_recompile()`; `msx_headless --misses`, `--diff`, `--coverage` | `tests/msx/test_recomp.py` (a random-instruction ROM, 600 frames in lockstep, 99.99% recompiled); 15 games over the five mappers in lockstep for 1800 frames |
| Its own system | moved out of `systems/sg1000`: its own machine, Z80 copy, `msx_headless`, `msx_tests`, `tests/msx` | 15 cartridges byte-identical before and after |
| P3 · MSX1 | slots, the PPI and keyboard, the AY-3-8910 (`core/audio`) and joysticks, plain, Konami, Konami SCC, ASCII 8 and 16 mappers with openMSX's guess, the SCC; ZEXDOC and ZEXALL via `--cpm` | `msx_tests`; `tests/msx/test_msx.py` (three games, ZEXDOC/ZEXALL); the openMSX sweep |

How each was checked: [verification log](verification-log.md).

# SG-1000 and ColecoVision roadmap

The MSX1 has its own: [systems/msx](../../msx/docs/roadmap.md).

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | VRAM access timing: writes closer together than the chip allows are lost | Arno Dash v1.00 is clean here, garbled in Emulicious |
| 2 | The interrupt's place within line 193 | games seeding from the R register drift from Emulicious (Congo Bongo, Champion Boxing); likely also why Beamrider and Sector Alpha show another moment of their animation than Gearcoleco |
| 3 | The ColecoVision against openMSX (the issue's reference for it), and PAL against any reference | Gearcoleco is the only one run, NTSC only |
| 4 | The ColecoVision's PSG READY wait (the Z80 held after each write) | a few T-states per write: timing only |
| 5 | MegaCart (over 32 KB) and the Super Game Module | homebrew only: no cartridge of the No-Intro set needs them |
| 6 | The SC-3000 keyboard (the 8255 PPI), Terebi Oekaki's tablet | SC-3000 programs and Terebi Oekaki wait for them |
| 7 | TI's noise register (15 bits) in place of Sega's | the noise's tone |
| 8 | Recompile the ColecoVision's BIOS too (`sgrecomp --bios`, used when the player's BIOS matches) | its routines run in the interpreter: 25-50% of a ColecoVision game's time is recompiled, against 80-100% on the SG-1000 |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| P8 · release | in the default `SYSTEMS`; `sgrecomp` in the release and the kit (an SG-1000 and a ColecoVision game in its check); the site's SG-1000 and ColecoVision lists (`site_data.py`); the TMS9918A's pattern loop rewritten (MSVC 19.51 `/O2` drew a stray pixel) | the Emulicious and Gearcoleco sweeps again; `sg_tests`; the kit check's steps by hand |
| P7 · build contract | `-DROMS` takes SG-1000 and ColecoVision games (`cmake/detect_system.cmake`, the C detectors' rules); `sg_recompile` builds the window program with `FRONTEND`, the ColecoVision game's as `colecovision_system` with its own `NAME.ini`; `COLECO_BIOS` for its trace; the window keeps `NAME.misses`; a recompiled game's states next to the program | `tests/test_detect.py` (the CMake rules agree); a build with a game of each: the program's picture equal to `retrocast`'s at frame 1800, `NAME.misses` written and recompiled |
| P6 · save states | `sg_save`/`sg_load`: the machine's struct, refused for another game or machine, its registers cut to their bits and its clocks checked; `fuzz_state_sg1000`; `.sg` files with an MSX "AB" header (Taiwanese conversions) detected as SG-1000 | saved at frame 300, loaded and run on: the picture and sound of 600 straight frames, for every cartridge of both sets; `tests/sg1000/test_sg1000.py` |
| P1 · SG-1000 | Z80, cartridges and their RAM, the TMS9918A (`core/devices`), the SN76489 (`core/audio`), pads, Pause, timing | `sg_tests`; `tests/sg1000/test_sg1000.py` (four games); the Emulicious sweep |
| P5 · window | `retrocast` plays both: detectors (`.sg`/`.sc`; the ColecoVision's header), the window, sound, the pads, the ColecoVision's keypad (six keys on the pad, all ten digits on the keyboard), its BIOS by the `bios` setting; no cartridge keeps a save of its own | `retrocast --headless` gives the same picture as `sg_headless` (an SG-1000 and a ColecoVision game); `tests/test_malformed.py` |
| P4 · recompiler | `sgrecomp`: the cartridge's ROM-backed code in C blocks keyed by address (no banking); entry points from the vectors, the ColecoVision header and `--misses` traces; `sg_recompile()`; `sg_headless --misses`, `--diff`, `--coverage` | `tests/sg1000/test_recomp.py` (a random-instruction ROM, 600 frames in lockstep, 100% recompiled); 10 games in lockstep for 1800 frames |
| P2 · ColecoVision | its BIOS, memory map, ports, both controllers, the NMI, the M1 wait state, Lord of the Dungeon's RAM | `sg_tests`; `tests/sg1000/test_sg1000.py` (three games); the Gearcoleco sweep |

How each was checked: [verification log](verification-log.md).

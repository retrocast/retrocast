# Super Nintendo roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | DSP-2, DSP-3, DSP-4, ST010 and ST011 (P5): the same NEC DSP family as the DSP-1 | one game each (Dungeon Master, SD Gundam GX, Top Gear 3000, F1 ROC II, Morita Shogi) |
| 2 | SPC7110 with its clock, OBC-1, S-RTC (P5) | Far East of Eden Zero and two Momotarou games, Metal Combat, Daikaijuu Monogatari II |
| 3 | Audio compared with bsnes sample by sample, DSP-1 timing against a cartridge | not checked |
| 4 | ST018 (P5): an ARM CPU | one game, Morita Shogi 2 |
| 5 | The SA-1's and the Super FX's code recompiled, and their cycles interleaved with the S-CPU's inside an instruction | speed and exact timing; they are interpreted, whole instructions at a time |
| 6 | A register written while a line is drawn changes the rest of that line only | the picture unit draws a line whole, near its end: Doom and Dirt Trax FX lose one line at the edge of their border |
| 7 | Joushou Mahjong Tenpai's sound program, 16 cycles behind bsnes at frame 316 | one game; the cause is not known |
| 8 | A DMA's first cycle after the CPU's next one, as on the console, not before it | exact order inside an instruction; the total time is already right. Needs a 65816 core that can pause in an instruction |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| P5 · S-DD1 | the decompressor inside DMA, the ROM's megabytes mapped anywhere, cartridges of 6 MB (`runtime/sdd1.c`) | `snes_machine_tests`; the decompressor against ares's on random streams; the four cartridges against bsnes; two games in lockstep |
| P5 · Cx4 | the HG51B169 with its two-page program cache, DMA, waits, interrupt and its share of the bus (`runtime/cx4.c`); its data ROM computed, not dumped | `snes_machine_tests`; the 15 cartridges against bsnes; three games in lockstep |
| P5 · Super FX | the RISC chip with its instruction cache, ROM and RAM buffers, pixel caches, both clocks and its share of the cartridge's bus (`runtime/superfx.c`) | `snes_machine_tests`; the 56 cartridges against bsnes; six games in lockstep |
| Speed after the exact timing | the sound CPU caught up at port accesses and line ends, idle cycles run up to the next event, cheaper opcode and ROM lookups, SA-1 polling loops and timers | the speed from before the timing work again; every frame's picture, sound and memory the same over the whole library |
| Timing against bsnes | the sound CPU at 32,040 Hz with each port change on its own cycle; register reads four clocks before the cycle's end; reset, DMA and HDMA on bsnes's clocks; NMI and IRQ four clocks after their flags | every register access of seven games traced against bsnes for 620 frames (six identical); the library sweep; the SA-1 Speed Test's DMA rows |
| P5 · SA-1 | the second 65816 with its memory map, bus conflicts, DMA, both character conversions, timers, interrupts and arithmetic (`runtime/sa1.c`); HDMA enabled in mid-frame and the automatic pad read's clock, which its games showed wrong | `snes_machine_tests`; the 51 cartridges against bsnes; the SA-1 Speed Test's figures; eight games in lockstep |
| Contra III header | The US title's final letter overwrites the mapper byte. The runtime and CMake recognize the ROM-only LoROM header by content. | Four dumps booted and compared with bsnes. The retail ZIP built and ran in lockstep. |
| Rendering speed | Decode each tile row in spans, evaluate windows between their boundaries, and use packed RGB555 color math | Frame and audio comparisons with the previous renderer and headless throughput against bsnes |
| P9 · release | in the default `SYSTEMS`, CI and the release kit (an SNES game in its check); `snesrecomp` in C, replacing the Python scripts, and the `ROMS` rule in CMake, so a build needs no Python; the sound IPL built in, so no dump is needed; the docs; the site's list (`site_data.py`) | the kit check's steps by hand; `tests/test_release_docs.py`, `tests/test_site_data.py` |
| P8 · build contract | `-DROMS` takes SNES games (`cmake/detect_system.cmake`, the C detector's rule); `snes_recompile` builds `NAME` and `NAME_headless`; `AUTO_HINTS` traces with scripted input; `EMBED_ROM` | `tests/test_detect.py`; Super Mario World built: `--diff` matched for 1,800 frames |
| P7 · save states | F2/F4 and the menu; the machine's state ranges, refused for another game or firmware, every index checked | `snes_state_tests`; the frontend's save, load and run-on test; the same bytes from every compiler |
| P6 · window | `retrocast` plays it: the detector, two pads, 32 kHz stereo, battery saves, the IPL and firmware by settings (the IPL built in since P9) | `snes_frontend_tests`, `tests/test_malformed.py`; six games' pictures equal to `snes_headless`'s |
| P5 · DSP-1 | the µPD7725 with the DSP-1 and DSP-1B firmware, on the LoROM and HiROM boards | 13 commands per revision against bsnes; Pilotwings and Super Mario Kart in lockstep |
| P4 · recompiler | traces to guarded C blocks (`recomp/`), RAM code included; `--diff` checks every instruction and frame | 35 of 35 supported sample games identical over 1,800 frames |
| P3 · machine | the PPU, DMA/HDMA, LoROM and HiROM maps, timing on the line | the bsnes sweep over the whole library; Gilyon's test ROMs |
| P2 · sound | the SPC700, the S-DSP and the APU's timers and ports | SingleStepTests spc700; blargg's SPC tests; the DSP against bsnes |
| P1 · CPU | the 65816, both modes, interrupts | SingleStepTests 65816 (5,080,400 cases) |

How each was checked: [verification log](verification-log.md).

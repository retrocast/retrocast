# SNES test suites

The latest totals and reference versions are recorded in the
[verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date |
|---|---|---|---|---|
| Contra III header | Four US-derived dumps, raw/copier/ZIP inputs for retail | Four booted. Retail reached stage 1 and recompiled in lockstep for 1,800 frames. | bsnes 115 pictures and Retrocast interpreter | 2026-12-17 |
| SA-1 cartridges, frames 120 / 600 / 1,200 / 1,800 | 51 images | 51 boot, 35 match at all four frames (99.95% or more of the pixels) | bsnes 115 with bus conflicts on and power-on memory constant | 2026-12-21 |
| S-DD1 cartridges, frames 120 / 600 / 1,200 / 1,800 / 2,400 / 3,000 | 4 images | 23 of 24 pictures identical | bsnes 115 | 2026-12-29 |
| S-DD1 decompressor | 400 random streams, 12,899,121 bytes | all identical | ares `99a40a48`'s decompressor, compiled beside it | 2026-12-29 |
| S-DD1 cartridges in recompiler lockstep, 900 frames | 2 games | 2 of 2 identical | The interpreter, per instruction and per frame | 2026-12-29 |
| Cx4 cartridges, frames 120 / 600 / 1,200 / 1,800 | 15 images | 56 of 60 pictures identical; the other four are two betas whose Cx4 bsnes does not recognize | bsnes 115 running the Cx4's program | 2026-12-29 |
| Cx4 cartridges in recompiler lockstep, 900 frames | 3 games | 3 of 3 identical | The interpreter, per instruction and per frame | 2026-12-29 |
| Super FX cartridges, frames 120 / 600 / 1,200 / 1,800 | 56 images | 56 start, 134 of 224 pictures match, 19 images at all four frames | bsnes 115 with bus conflicts on and power-on memory constant | 2026-12-29 |
| Super FX cartridges in recompiler lockstep, 900 frames | 6 games | 6 of 6 identical | The interpreter, per instruction and per frame | 2026-12-29 |
| SA-1 cartridges in recompiler lockstep, 600 frames | 8 games | 8 of 8 identical | The interpreter, per instruction and per frame | 2026-12-21 |
| Register accesses against bsnes, 620 frames | 7 games (Gangan Gan-chan, N-Warp Daisakusen, ActRaiser, Rocketeer, Street Fighter II (Europe), Rushing Beat Shura, Joushou Mahjong Tenpai) | 6 of 7 identical in every sound-port, pad and `$42xx` access, value, line and clock | bsnes 115 with its accesses logged | 2026-12-22 |
| Sound port hangs, start moved in 24 steps | Hiouden, Robotrek, Slap Stick (Japan and beta), Fireteam Rogue (two) | 0 of 144 runs hang | Blank or frozen screen at frame 600 or 900 | 2026-12-21 |
| Automatic pad read, start and end of its busy flag | NTSC and PAL, 80 cases | 80 of 80 | bsnes 115, the beam position a ROM latches | 2026-12-21 |
| SNES CTests | Windows MinGW GCC 16.2 Release with SDL | 14 of 14 | Includes both SingleStepTests suites and DSP-1 firmware | 2026-12-29 |
| 65816, all 256 opcodes in both modes | `307c63f5` | 5,080,400 of 5,080,400 | SingleStepTests/65816 v1 | 2026-12-17 |
| 65816 boundary cases | In-tree | 8 of 8 | Expected state and bus trace | 2026-12-17 |
| SPC700, all 256 opcodes | `67d15f49` | 256,000 of 256,000 | SingleStepTests/spc700 v1 | 2026-12-17 |
| SPC700, all 256 opcodes | `bb117564` | 256,000 of 256,000 | Archived ProcessorTests SPC700 v1 | 2026-12-16 |
| SNES APU | In-tree | 5 of 5 | Expected timer and I/O behavior, the cycle a port changes on, each instruction's cycles, bsnes `11fa5e76` DSP output | 2026-12-22 |
| SNES machine | In-tree | 23 of 23 | LoROM, HiROM, DMA/HDMA and their clocks, HDMA enabled in the frame, the automatic pad read, the SA-1's memory, arithmetic, DMA, timer wrap and interrupts, programs on the Super FX and the Cx4, S-DD1 streams, frame scheduling against single stepping, frame timing, the sound clock, the cycle a register is read on, IRQ and scanline events during bus cycles, tile rows, overlapping PPU windows, color math, and DSP-1 host and board behavior | 2026-12-29 |
| PPU scanline comparison | 8,000 randomized scanlines | 8,000 of 8,000 identical | Retrocast `8b2bbff`, modes 0–7 | 2026-12-17 |
| SNES scanline and bus timing regression | 1,800 frames per cartridge | 11 of 11 matched | Video, stereo PCM, WRAM and SPC RAM against Retrocast `8b2bbff` | 2026-12-17 |
| SNES scanline and bus timing library check, frames 120 / 600 / 1,800 | 4,123 archives | 3,789 of 3,789 accepted cartridges matched | Pictures and final CPU and APU PCs against Retrocast `8b2bbff` | 2026-12-17 |
| DSP-1 and DSP-1B command responses | Both mask ROM revisions | 26 of 26 | bsnes 115, 13 commands per revision including a three-scanline raster stream | 2026-12-16 |
| Gilyon SNES test ROMs | v1.4 | 3 of 3 ROMs | On-screen success and bsnes 115 | 2026-12-15 |
| SNES library sweep, frames 120 / 600 | 4,123 archives | 3,765 / 3,676 exact of 3,845 / 3,844 measured | bsnes 115 libretro, default viewport and palette, power-on memory constant | 2026-12-22 |
| Games without the new chips, 600 frames of picture, sound and memory | 4,123 archives | 3,845 of 3,845 accepted cartridges identical | Retrocast `eccc60a` | 2026-12-29 |
| SNES optimization regression sweep, first 120 frames | 4,123 archives | 3,790 of 3,790 accepted cartridges matched | Video, stereo PCM, WRAM and SPC RAM against Retrocast `7787115` | 2026-12-16 |
| SNES recompiler lockstep, 1,800 frames | 39 games | 35 of 35 supported identical | The interpreter, per instruction and per frame | 2026-12-15 |
| DSP-1 cartridges in recompiler lockstep, 1,800 frames | Pilotwings and Super Mario Kart (USA) | 2 of 2 identical | The interpreter, per instruction and per frame | 2026-12-15 |
| SNES frontend | In-tree | 2 of 2 | Detection, NTSC and PAL output, stereo sample timing, two pads, reset and cartridge saves | 2026-12-17 |
| SNES save states | In-tree machine and frontend fixtures | 2 of 2 | Byte-identical run-on, SRAM, partial DSP-1 transfer, the SA-1, Super FX, Cx4 and S-DD1, and rejection of invalid states | 2026-12-29 |
| Blargg SPC test ROMs | `8223a080` archive | 4 of 4 ROMs | On-screen pass reports | 2026-12-15 |

## Running the 65816 tests

```sh
cmake -S . -B build -G Ninja -DSYSTEMS=snes -DTESTS=ON
cmake --build build
ctest --test-dir build -C Release --output-on-failure -R cpu65816
```

`cpu65816` runs the hand-written checks. `cpu65816_single_step` runs
[SingleStepTests/65816](https://github.com/SingleStepTests/65816/tree/307c63f5673c8c6b861c52f71ddb89212a227480/v1):
`python tests/fetch_test_roms.py --sst-snes` downloads it for both SNES CPUs
and packs it into `tests/roms/sst_65816` and `tests/roms/sst_spc700`
(~465 MB). Without those files the suites are skipped; CI sets
`SST_REQUIRED=1`, so there they fail instead. The suite expects one native
and one emulation file for each opcode. The four block-move files carry
100 cases each. Each of the other files carries 10,000 cases.

The runner checks final registers, RAM, the address and data buses, and the
cycle qualifications represented in the corpus. Reset and external interrupt
sequences are covered by standalone tests.

## Running the SPC700 and S-DSP tests

```sh
cmake -S . -B build -G Ninja -DSYSTEMS=snes -DTESTS=ON
cmake --build build
ctest --test-dir build -C Release --output-on-failure -R "spc700|snes_apu"
```

`spc700_single_step` runs
[SingleStepTests/spc700](https://github.com/SingleStepTests/spc700/tree/67d15f492b2740964abd4efd1229e0ec9c342228/v1),
which `--sst-snes` (above) fetches too. The runner compares final state and every
bus cycle, including discarded reads and halted bus patterns.

## Running the SNES machine and the library sweep

For `retrocast` and the two frontend tests, see the [SNES frontend](frontend.md).

The build also provides `snes_headless`.
Pass a raw cartridge image and one or more
increasing frame and output pairs.

DSP cartridges need the matching user-supplied mask ROM. Set `SNES_DSP1`
for the original DSP-1 dump used by Pilotwings and `SNES_DSP1B` for the
revised dump used by Super Mario Kart. Use absolute paths when running
the sweep. Each dump contains 2,048 little-endian 24-bit program words
followed by 1,024 little-endian 16-bit data words, totaling 8,192 bytes.
The same environment variables enable the `snes_dsp1_firmware` test and
apply to both `snes_headless` and `snes_recompiled_headless`.

```sh
snes_headless game.sfc 120 frame120.ppm 600 frame600.ppm
python tools/reference/snes_bsnes_sweep.py ROMS scratch/snes-sweep --headless PATH --core BSNES --jobs 8
```

The sweep opens raw cartridge files and single-cartridge ZIP archives.
It writes one CSV row per compared checkpoint or a status row when a
cartridge cannot be compared. Pixel scores use the default bsnes libretro
viewport and palette, account for doubled output dimensions, and compare
the same numbered frames. Title screens are checked by inspecting selected
captures.

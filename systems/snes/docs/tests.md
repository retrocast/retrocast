# SNES test suites

The latest totals and reference versions are recorded in the
[verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date |
|---|---|---|---|---|
| 65816, all 256 opcodes in both modes | `307c63f5` | 5,080,400 of 5,080,400 | SingleStepTests/65816 v1 | 2026-12-16 |
| 65816 boundary cases | In-tree | 8 of 8 | Expected state and bus trace | 2026-12-16 |
| SPC700, all 256 opcodes | `67d15f49` | 256,000 of 256,000 | SingleStepTests/spc700 v1 | 2026-12-15 |
| SPC700, all 256 opcodes | `bb117564` | 256,000 of 256,000 | Archived ProcessorTests SPC700 v1 | 2026-12-16 |
| SNES APU | In-tree | 3 of 3 | Expected timer and I/O behavior, bsnes `11fa5e76` DSP output | 2026-12-16 |
| SNES machine | In-tree | 11 of 11 | LoROM, HiROM, DMA/HDMA, frame timing, tile rows, overlapping PPU windows, color math, and DSP-1 host and board behavior | 2026-12-16 |
| PPU scanline comparison | 8,000 randomized scanlines | 8,000 of 8,000 identical | Retrocast `7787115`, modes 0–7 | 2026-12-16 |
| DSP-1 and DSP-1B command responses | Both mask ROM revisions | 26 of 26 | bsnes 115, 13 commands per revision including a three-scanline raster stream | 2026-12-16 |
| Gilyon SNES test ROMs | v1.4 | 3 of 3 ROMs | On-screen success and bsnes 115 | 2026-12-15 |
| SNES library sweep, frames 120 / 600 | 4,123 archives | 3,478 / 2,999 exact of 3,790 measured at each frame | bsnes 115 libretro, default viewport and palette | 2026-12-15 |
| SNES optimization regression sweep, first 120 frames | 4,123 archives | 3,790 of 3,790 accepted cartridges matched | Video, stereo PCM, WRAM and SPC RAM against Retrocast `7787115` | 2026-12-16 |
| SNES recompiler lockstep, 1,800 frames | 39 games | 35 of 35 supported identical | The interpreter, per instruction and per frame | 2026-12-15 |
| DSP-1 cartridges in recompiler lockstep, 1,800 frames | Pilotwings and Super Mario Kart (USA) | 2 of 2 identical | The interpreter, per instruction and per frame | 2026-12-15 |
| SNES frontend | In-tree | 2 of 2 | Detection, NTSC and PAL output, stereo sample timing, two pads, reset and cartridge saves | 2026-12-16 |
| SNES save states | In-tree machine and frontend fixtures | 2 of 2 | Byte-identical run-on, SRAM, partial DSP-1 transfer, and rejection of invalid states | 2026-12-16 |
| Blargg SPC test ROMs | `8223a080` archive | 4 of 4 ROMs | On-screen pass reports | 2026-12-15 |

## Running the 65816 tests

```sh
cmake -S cpu/65816 -B build/65816 -DBUILD_TESTING=ON
cmake --build build/65816 --config Release
ctest --test-dir build/65816 -C Release --output-on-failure
```

Set `CPU65816_SST` to the `v1` directory from
[SingleStepTests/65816](https://github.com/SingleStepTests/65816/tree/307c63f5673c8c6b861c52f71ddb89212a227480/v1)
and rerun CTest to include the reference traces. The suite expects one native
and one emulation file for each opcode. The four block-move files carry
100 cases each. Each of the other files carries 10,000 cases.

The runner checks final registers, RAM, the address and data buses, and the
cycle qualifications represented in the corpus. Reset and external interrupt
sequences are covered by standalone tests.

## Running the SPC700 and S-DSP tests

```sh
cmake -S systems/snes -B build/snes-apu -DBUILD_TESTING=ON
cmake --build build/snes-apu --config Release
ctest --test-dir build/snes-apu -C Release --output-on-failure
```

Set `SPC700_SST` to the `v1` directory from
[SingleStepTests/spc700](https://github.com/SingleStepTests/spc700/tree/67d15f492b2740964abd4efd1229e0ec9c342228/v1)
or the archived
[ProcessorTests SPC700 directory](https://github.com/SingleStepTests/ProcessorTests/tree/bb11756436da8fd16cce86aef63dc6725f48836f/spc700/v1)
to include the full opcode suite. The runner compares final state and every
bus cycle, including discarded reads and halted bus patterns.

## Running the SNES machine and the library sweep

For `retrocast` and the two frontend tests, see the [SNES frontend](frontend.md).

The standalone SNES build also provides `snes_headless`.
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

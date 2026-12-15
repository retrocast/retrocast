# SNES verification log

What was checked, how, and the result. Newest first.

## 2026-12-15 · SNES machine review and compatibility

- Rebuilt with MSVC at `-W4 -WX` and GCC at `-Wall -Wextra -Werror`
  (WSL); both built without warnings and passed all four CTest checks.
- Reran the full library sweep from a fresh build. Totals matched the
  earlier report except one more exact match at frame 600 (644). 71
  checkpoints scored differently from the earlier report, which may
  have started before the last PPU change. Three runs of one of those
  games gave byte-identical captures. The report is
  `scratch/snes-sw2/sweep.csv`.
- Wrote `compatibility.md` with `tools/release/site_data.py snes`, which
  runs `snes_headless` with `$SNES_IPL` (CRC 44bb3a40) because SNES has
  no frontend yet. The page is not on the site. Of 2,365 titles, 2,175
  boot, 28 are partial and 162 are not yet supported. 2,106 titles have
  a Match, and 440 of them are at 99.9% or above.
- A BG scroll write takes its low three bits from the previous scroll
  write rather than the layer's own value. The low-then-high order
  games use gives the same result.


- Added the standalone 5A22 machine with LoROM and HiROM mapping, WRAM
  and SRAM, scanline timing, controllers, IRQ/NMI, DMA and HDMA. It drives
  the SPC700, S-DSP and the PPU. The headless runner captures video with
  tiled backgrounds in modes 0–6, Mode 7, sprites, windows and color math.
- Ran Gilyon's three v1.4 ROMs with `snes_headless` and bsnes 115.
  At frame 1800, the basic and full 65816 ROMs and the SPC700 ROM all
  displayed success. The full ROM's test 0027 identified a pointer wrap
  in 5A22 emulation mode. The machine selects that behavior and the
  CPU's standalone bus test checks the wrapped read.
- Verified the Super Mario World and F-Zero title screens on LoROM and
  the Final Fantasy III title on HiROM. Donkey Kong Country and
  Super Metroid also progressed into their attract sequences.
- Four standalone tests cover LoROM, HiROM, DMA/HDMA and frame NMI.
  The APU and machine checks passed in Clang Release, Clang UBSan and
  MSVC Release builds.
- Reran both CPU corpora in the standalone machine build. All 5,080,400
  65816 cases and all 256,000 archived SPC700 cases passed, as did eight
  standalone 65816 checks.
- All four ROMs in the archived blargg SPC suite displayed `PASSED TESTS`.
  `spc_mem_access_times` and `spc_timer` passed by frame 1800,
  `spc_smp` by frame 7200, and `spc_dsp6` by frame 30000.
- Swept all 4,123 archives in the local SNES library with
  `tools/reference/snes_bsnes_sweep.py`, comparing frames 120 and 600
  against bsnes libretro 115 (core SHA-256 `be84b8fb3befe13e9d24649d5ae91f14761ad63cdba375b05c7033c0cc96f973`).
  The report is `scratch/snes-p3/final-sweep/sweep.csv`. It includes
  7,186 measured checkpoints, 326 geometry differences, 336 rejected
  headers or coprocessors, 18 images over 4 MiB and 13 archives with
  no matching cartridge member.
- The 3,604 measured frame-120 captures had 1,702 exact matches.
  The 3,582 measured frame-600 captures had 643 exact matches. Median
  agreement within eight RGB levels per channel was 99.88% at frame
  120 and 91.52% at frame 600. For the 3,050 nonuniform reference
  captures at frame 600 it was 85.80%.
- Exact PPU, DMA contention, main CPU and APU clock alignment,
  and timing on physical hardware remain unchecked.

## 2026-12-15 · SPC700 and S-DSP review

- Rebuilt with MSVC at `-W4 -WX` and with GCC at `-Wall -Wextra -Werror`
  (WSL); both built without warnings and passed both CTest checks. On
  the MSVC build the SPC700 suite passed 256,000 of 256,000 cases
  across 1,182,940 bus cycles.
- Rebuilt the bsnes `SPC_DSP` comparison against the current `sdsp.c`:
  0 mismatches over 96,000 phases. Its hashes are the ones
  `apu_tests` checks.
- `sdsp_gaussian.inc`, built from ares's Gaussian construction, now
  carries ares's ISC notice, as `spc700.c` and `sdsp.c` already did.

## 2026-12-15 · SPC700 and S-DSP

- Added all SPC700 opcodes and a standalone SNES APU. The SPC700 and S-DSP
  share 64 KiB of audio RAM. The APU handles the I/O ports, three timers,
  optional caller-supplied IPL overlay, clock division, and a stereo
  sample callback. The DSP clocks its voice and echo stages in 32 phases.
- Built with Clang 22.1.8 using warnings as errors and ran
  `ctest --test-dir scratch/build-snes-apu --output-on-failure --verbose`
  with `SPC700_SST` set to the pinned v1 directory. All 256,000
  SingleStepTests passed across 1,182,940 bus cycles in each corpus
  (`67d15f49` and archived ProcessorTests `bb117564`). Both sets of 256
  files matched their pinned Git object IDs.
- Compared 96,000 DSP phases with bsnes's `SPC_DSP` at `11fa5e76`
  in Gaussian mode. All 3,000 stereo frames matched, as did the register
  snapshots and final audio RAM. The fixture exercises BRR filters,
  modulation, noise, ADSR, GAIN, key transitions and echo feedback.
- All three in-tree APU checks also passed under UndefinedBehaviorSanitizer.
  The CI changes job builds the standalone APU and runs these checks.
- GCC 15.2 and MSVC 19.51 built with warnings as errors and passed the
  APU checks and full SPC700 suite.
- SNES test ROMs, full machine synchronization, and timing against a
  physical S-SMP/S-DSP remain unchecked.

## 2026-12-15 · 65816 review

- Rebuilt with MSVC at `-W4 -WX` and with GCC at `-Wall -Wextra -Werror`
  (WSL); both built without warnings. Reran the corpus against the
  MSVC build: 5,080,400 of 5,080,400 cases passed across 26,144,846
  cycles, and the seven standalone tests passed.
- `cpu65816.c` now carries ares's ISC copyright and permission notice,
  which the licence requires in copies. `LICENSE` did not hold it.
- CI's changes job builds `cpu/65816` and runs its standalone tests. A
  change there no longer selects every system, because none uses the
  65816 yet. The 3.1 GB corpus is not fetched in CI.

## 2026-12-15 · 65816 instruction set and interrupt handling

- Implemented the remaining opcodes with shared addressing and ALU paths.
  The bus distinguishes operand and opcode fetches, vector reads,
  memory-locked cycles and unqualified bus activity. Block moves return
  after each byte so the machine can service interrupts between bytes.
- Added reset, IRQ and NMI entry, interrupt polling before the final
  instruction cycle, and WAI wake-up. The standalone tests check bank
  wrapping, reset from STP, CLI and RTI timing, simultaneous IRQ/NMI,
  a last-cycle IRQ assertion and a masked IRQ waking WAI.
- Built with Clang 22.1.8 using warnings as errors. All seven standalone
  tests passed in Release and under UndefinedBehaviorSanitizer.
- Ran `ctest --test-dir scratch/build-65816-full --output-on-failure --verbose`
  with `CPU65816_SST` pointing to the 512 files from SingleStepTests/65816
  v1 at `307c63f5`. All 5,080,400 cases passed across 26,144,846 cycles.
  The runner compares final registers and RAM, each cycle's address and
  data, VDA, VPA, VPB, RWB, E, M, X and MLB, and the WAI/STP halt marker.
- Console reset and interrupt timing, the SNES test ROMs, and full machine
  integration remain unchecked.

## 2026-12-14 · 65816 accumulator loads and stores

- Added a standalone 65816 interpreter with all 29 LDA and STA
  encodings and one bus callback per CPU cycle.
- Built with Clang 22.1.8 using `-Wall -Wextra -Werror`. Ran
  `ctest --test-dir scratch/build-65816 --output-on-failure` with
  `CPU65816_SST` pointing to SingleStepTests/65816 v1 at `307c63f5`.
  The runner compares final registers and RAM, and checks each cycle's
  address, bus access type and data. All 580,000 cases passed across
  58 native and emulation files.
- The standalone suite also checks program-bank wrap, the address driven
  on an indexed store's idle cycle and the unsupported-opcode result.
  All three checks passed.
- The other opcodes, reset and interrupts, and SNES test ROMs remain
  unchecked.

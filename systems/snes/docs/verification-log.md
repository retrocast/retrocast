# SNES verification log

What was checked, how, and the result. Newest first.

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

# Nintendo 64 verification log

Newest first.

## 2026-12-22 · P3, part 2: the RSP

`systems/n64/runtime/rsp.c`: the scalar unit with its delay slots, the
vector unit (multiplies and the 48-bit accumulator, compares and clips,
the reciprocals and roots from computed tables, every load and store), and
BREAK. It runs beside the CPU, instruction by instruction, at 62.5 MHz.
The SP's DMA now takes time (8 bytes a cycle, row by row) and queues a
second transfer, as the busy and full flags show.

- n64-systemtest's base set: 4630 of 4689 pass (4334 before). No RSP or SP
  test fails. The 59 failures: 46 the caches, 7 the RDP (tests the suite
  could not reach before now run), 5 MI's repeat mode, 1 RDRAM register.
- Super Mario 64, Star Fox 64, Banjo-Kazooie, Ocarina of Time and Yoshi's
  Story, USA, 600 fields each: every one runs its tasks to BREAK.
  Banjo-Kazooie's sound comes out of its own microcode (395461 of 406272
  samples nonzero; not listened to or compared). None gets past waiting
  for the RDP.
- `n64_tests`: a small RSP program (vector add and multiply, a
  reciprocal, a delay slot, a load across DMEM's end, BREAK). All 9 CTests
  pass with MinGW GCC 16.2 and `-DWERROR=ON`; GCC 15 with ASan and UBSan in
  WSL: n64-systemtest and the five games (200 fields each) without reports.
- Timing not checked: every RSP instruction takes one cycle (roadmap).
  The suite's timing set has no RSP tests; it fails 946 of 1616 on the
  CPU's own timing (memory, the FPU, register stalls).
- Speed, interpreters only: 600 fields in 8 to 9.5 s with the five games
  run at once, about real time.

## 2026-12-22 · P3, part 1: the machine without the RSP and RDP

`systems/n64/runtime/`: the physical memory map, MI's interrupts, the PI
(its DMA in ares's blocks, the bus latch, a CPU write in flight), the SI
and the PIF's RAM with the joybus (one standard pad), the VI's lines,
interrupt and a plain scanout (no filters yet), the AI's two buffers, RI
and RDRAM's registers, SP memory and its DMA (the RSP stays halted), and
the ISViewer port. The boot leaves the console as IPL2 does and runs the
game's own IPL3; the CIC comes from IPL2's checksum of the boot code.

- Super Mario 64 (6102), Star Fox 64 (6101), Banjo-Kazooie (6103),
  Ocarina of Time (6105, its challenge through PIF RAM) and Yoshi's Story
  (6106), USA: each boots through its IPL3 into the game and starts the
  RSP within 200 fields (`n64_headless ROM --frames 200`).
- n64-systemtest's base set (`n64_headless n64-systemtest-base.z64
  --until "Slowest tests"`) runs to its end: 4334 of 4689 pass. The 355
  failures: 293 RSP, 5 SP and 5 RDP (the RSP and RDP are next), 46 the
  caches (roadmap), 5 MI's repeat mode and 1 RDRAM register read (IPL3's
  RDRAM setup, which the boot skips).
- Fixed in the VR4300 by the machine's tests: EntryLo keeps a 20-bit PFN
  in the TLB; Random runs through all 64 values when Wired is above 31;
  LWL/LWR/SWL/SWR faults name the address itself; a narrow store passes
  the whole register to the bus, which the RCP sees.
- The CPU runner no longer runs n64-systemtest: the suite needs the
  machine. `vr4300_tests` and dillonb's 26 ROMs still pass.
- `n64_tests` (CTest `n64_machine`): byte orders, refusals, the joybus.
  All 9 CTests pass with MinGW GCC 16.2 and `-DWERROR=ON`; GCC 15 with
  ASan and UBSan in WSL: n64-systemtest and the five games (60 fields
  each) without reports.
- Speed, interpreter only: Super Mario 64 waiting for the RSP runs 1.7
  times real time on one core.

## 2026-12-22 · P2: the VR4300

`cpu/vr4300/`: MIPS III with 64-bit registers, delay slots and likely
branches, COP0 (exceptions and their vectors, Count/Compare, Random, the
32-entry TLB with 32- and 64-bit addressing, the latch unused registers
read), COP1 (single and double, the integer conversions, the 16
comparisons, the FR modes, the flags, enables and the unimplemented
operation) and COP2's latch. The instructions are one inline function of
the instruction word (`vr4300_ops.h`); the rest is out of line
(`vr4300.c`).

- `vr4300_tests`: 5 of 5 built-in checks (delay slots and likely
  branches, an overflow in a delay slot, a TLB refill, the timer
  interrupt, FPU results and flags).
- dillonb's n64-tests (`tests/fetch_test_roms.py --n64`, the `latest`
  release pinned by SHA-256): 26 of 26 ROMs pass, each by its own `r30`.
  The runner boots them as the boot code leaves the console (1 MB of the
  cartridge copied to the entry point) on a bare bus with the PI's DMA.
- n64-systemtest's base set, project64's release `v3.0.0-1d87f63`
  (run by hand: `vr4300_tests systemtest n64-systemtest-base.z64`, booted
  as libdragon's IPL3 boots it: the ELF found in the cartridge, its
  segments copied to RDRAM, the RAM size and the ELF's offset left in
  DMEM). 771 tests run before it waits for the RSP to halt; 604 pass. The
  167 failures: 121 need the machine (the cartridge and its DMA, PIF RAM,
  MI, RDRAM's registers, the RSP and RDP: P3) and 46 the caches (roadmap).
  No other CPU test fails. Fixed on the way: a branch in a delay slot
  counts from the outer target and an exception in that slot gives the
  inner branch as EPC; COP0 functions the VR4300 lacks do nothing (only
  RFE is reserved); BC1 with a condition above 3 is unimplemented; CACHE
  checks the word alignment; 32-bit addressing takes the segment from the
  low half, checks the upper half only above 0x80000000 and matches the
  TLB on the rest; user mode's reverse endian.
- The cycle and timing set (`n64-systemtest-base-cycle-timing.z64`): 802
  run, 1119 failures, as expected before the machine and cycle counts.
- All three runs built with GCC 15 under AddressSanitizer and UBSan in
  WSL: the same results, no reports.
- Windows MinGW GCC 16.2 Release, `-DSYSTEMS=n64 -DWERROR=ON`: all 8
  CTests pass (`vr4300`, `vr4300_dillon` and the shared ones).
- The FPU uses the host's IEEE operations in the console's rounding mode
  and maps the host's flags to the VR4300's rules; the comparisons,
  conversions to integers and the flush of subnormal results are computed.

## 2026-12-22 · P1: the approach

- Read N64Recomp's documentation and the n64-systemtest and dillonb
  n64-tests sources: how the recompiler takes symbols, translates
  instructions, handles delay slots, jump tables, indirect calls and
  relocatable overlays; how each test ROM reports its result (`r30`; text
  through the ISViewer port at `0x13FF0020`).
- No code yet: the decisions are in [approach](approach.md).

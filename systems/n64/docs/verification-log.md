# Nintendo 64 verification log

Newest first.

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

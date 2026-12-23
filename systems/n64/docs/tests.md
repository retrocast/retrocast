# Nintendo 64 test suites

The latest totals and reference versions are recorded in the
[verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date |
|---|---|---|---|---|
| VR4300 | In-tree | 9 of 9 | Delay slots and likely branches, an overflow in a delay slot (EPC, BD, the vector), a TLB refill, pages kept from the TLB, data and code stale in the caches, the Count/Compare interrupt, idle loops skipped, FPU results and flags, the cycles of 13 pairs of instructions | 2026-12-23 |
| dillonb n64-tests | `latest` release, SHA-256 `28ee0af7` | 26 of 26 ROMs | Each ROM's own result in `r30` | 2026-12-22 |
| n64-systemtest, base set | project64 `v3.0.0-1d87f63`, SHA-256 `5f97a961` | 4683 of 4689 | Its own report through the ISViewer (`tests/n64/test_systemtest.py`, which names every failure); the 6 failures: 5 MI's repeat mode, 1 an RDRAM register | 2026-12-23 |
| n64-systemtest, timing and cycle sets | the same ROM | 1613 of 1616, and 0 of 9 cycle tests | Its own report; the failures: 3 loads with the VI on, the cycle tests' code changed as it is fetched | 2026-12-23 |
| Recompiled code | In-tree | 2,988,241 instructions, the same | Random code beside the interpreter (`n64_random_tests`): overlays, code that changes itself, also in a line not in the cache, stale lines and the CACHE operations, a TLB mapping that moves, faults in delay slots, interrupts; random RSP microcode with three overlays, COP0 in delay slots and halts | 2026-12-23 |
| A recompiled ROM | dillonb's `basic.z64` | 2 of 2 | `tests/n64/test_recomp.py`: traced and recompiled as `ROMS` does, 60 fields in lockstep with the interpreter with the ROM built in and given, a state across builds | 2026-12-22 |
| N64 GPU pass | In-tree | all checks | `n64_rdp_gpu_test`: random display lists in every mode, the largest image filled at once, and 20 pictures through the VI's filters, on the GPU here at 1x, 2x and 4x: the C pass's bytes; at 1x without the two-cycle primitives that need the pixel before. Skipped without a GPU. The page's WebGPU has no test here: the log says how it was compared | 2026-12-23 |
| N64 machine | In-tree | all checks | The three ROM byte orders, the refusals, the region letter, pads read through the joybus, which chip a game has, EEPROM, SRAM, both kinds of FlashRAM and the Controller Pak there and back, a ramp through the AI, a save state there and back and six altered ones refused, a field that ends with no picture coming, a small RSP program, random RSP instructions by the hash of their results, the cycles of 14 RSP sequences and 4 cartridge DMAs, the time IPL3 takes, 9 rectangles against a console's times, and 64 random display lists whose framebuffers and VI picture hash as angrylion's do; the scaled pass over the same lists: the same bytes at 1x, its hashes at 2x and 4x, RDRAM untouched, a picture the CPU writes shown, more pictures than may wait; rectangles at 2x as at 1x, in every mode; a graphics card that fails | 2026-12-23 |

# Nintendo 64 test suites

The latest totals and reference versions are recorded in the
[verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date |
|---|---|---|---|---|
| VR4300 | In-tree | 7 of 7 | Delay slots and likely branches, an overflow in a delay slot (EPC, BD, the vector), a TLB refill, pages kept from the TLB, the Count/Compare interrupt, idle loops skipped, FPU results and flags | 2026-12-23 |
| dillonb n64-tests | `latest` release, SHA-256 `28ee0af7` | 26 of 26 ROMs | Each ROM's own result in `r30` | 2026-12-22 |
| n64-systemtest, base set (local) | project64 `v3.0.0-1d87f63`, SHA-256 `7ad23b1f` | 4637 of 4689 | Its own report through the ISViewer, on the machine (`n64_headless`); the 52 failures: 46 the caches, 5 MI's repeat mode, 1 an RDRAM register | 2026-12-22 |
| Recompiled code | In-tree | 6,307,869 instructions, the same | Random code beside the interpreter (`n64_random_tests`): overlays, code that changes itself, a TLB mapping that moves, faults in delay slots, interrupts; random RSP microcode with three overlays, COP0 in delay slots and halts | 2026-12-23 |
| A recompiled ROM | dillonb's `basic.z64` | 2 of 2 | `tests/n64/test_recomp.py`: traced and recompiled as `ROMS` does, 60 fields in lockstep with the interpreter with the ROM built in and given, a state across builds | 2026-12-22 |
| N64 machine | In-tree | all checks | The three ROM byte orders, the refusals, pads read through the joybus, which chip a game has, EEPROM, SRAM, both kinds of FlashRAM and the Controller Pak there and back, a ramp through the AI, a save state there and back and six altered ones refused, a field that ends with no picture coming, a small RSP program, random RSP instructions by the hash of their results, and 64 random display lists whose framebuffers and VI picture hash as angrylion's do | 2026-12-22 |

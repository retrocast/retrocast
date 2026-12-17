# NES test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Kaijuu Monogatari title | Japanese cartridge and Namcot Collection | 6 of 6 pictures matched at frames 120, 300, and 600 | MesenCE 2.2.1 | 2026-12-17 | Kaijuu Monogatari's title logo |
| MesenCE library sweep | 4,026 files, frames 120 and 600 | 3,444 compared; compatibility page regenerated, Kaijuu Monogatari 82.7% → 100%, no other Match moved 1 point | MesenCE 2.2.1 | 2026-12-17 | Kaijuu Monogatari's title logo |
| Library, old against new | 4,026 archives at frames 600 and 800 | 3,446 same, 578 same refusals, 2 differ (both Kaijuu Monogatari) | Retrocast `c76b9db` | 2026-12-17 | Kaijuu Monogatari's title logo |
| NES Python tests | Windows Clang Release | all passed, four skipped | In-tree tests and supplied ROM suites | 2026-12-17 | Kaijuu Monogatari's title logo |
| nestest | the 2004 ROM and log | 8,991 of 8,991 log lines | its log (registers and cycles) | 2026-11-15 | M2: reference interpreter |
| SingleStepTests nes6502 | commit b9cfa8b | 244 of 244 non-KIL opcodes, 10,000 tests each | its own expected states | 2026-11-15 | M2: reference interpreter |
| blargg and others from nes-test-roms | christopherpow mirror, commit 95d8f62 | 97 of 99 ROMs | each ROM's own pass mark | 2026-12-08 | AccuracyCoin 105 → 123 of 147 |
| AccuracyCoin | commit a4807f1 | 147 of 147 (MesenCE 2.2.1: 141) | its own pass marks | 2026-12-08 | AccuracyCoin 140 → 147 of 147 |
| Game sweep, frame 120 | 4,026 .nes dumps | 3,367 of 3,441 at 99.9%+ of MesenCE's picture; 585 not run | MesenCE 2.2.1 | 2026-12-08 | Every game against MesenCE |
| Game sweep, frame 600 | same | 3,322 of 3,441 at 99.9%+ | MesenCE 2.2.1 | 2026-12-08 | same |

The 2 nes-test-roms not passing are `mmc3_test_2` 6-MMC3_alt (MMC3 rev A;
we emulate rev B) and `double_2007_read`. SingleStepTests' LXA ($AB) follows blargg's
hardware-checked instr_test instead (`tests/nes/test_cpu.py`).

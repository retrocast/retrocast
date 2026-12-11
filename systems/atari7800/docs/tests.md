# Atari 7800 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Unit tests (ctest) | `atari7800_state`, `_recompiler`, `_cart`, `_machine`, `_pokey` | 5 of 5 | | 2026-12-09 | The A7800 sweep again |
| Game sweep, frame 120 | 243 cartridges (126 official, 117 homebrew), through the BIOS | 232 of 238 at 99%+ of A7800's picture (the BIOS logo, its colour cycle a frame apart), 235 at 95%+ | A7800 v5.2 | 2026-12-11 | The RIOT at the CPU's clock |
| Game sweep, frame 600, official | 126 | 95 of 125 at 99.9%+, 114 at 99%+, 124 at 95%+; RAM identical in 13 | same | 2026-12-11 | same |
| Game sweep, frame 600, homebrew | 117 | 94 of 113 at 99.9%+, 103 at 99%+, 109 at 95%+; RAM identical in 5 | same | 2026-12-11 | same |

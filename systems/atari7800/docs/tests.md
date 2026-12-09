# Atari 7800 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Unit tests (ctest) | `atari7800_state`, `_recompiler`, `_cart`, `_machine`, `_pokey` | 5 of 5 | | 2026-12-09 | The A7800 sweep again |
| Game sweep, frame 120 | 123 No-Intro cartridges, through the BIOS | 119 at 99%+ of A7800's picture (the BIOS logo, its colour cycle a frame apart), 122 at 95%+ | A7800 v5.2 | 2026-12-09 | The A7800 sweep again |
| Game sweep, frame 600 | same | 93 at 99.9%+, 110 at 99%+, 122 at 95%+; RAM identical in 12 | same | 2026-12-09 | same |

# Atari 2600 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| NMOS 6502 vectors (decimal and bus-cycle opcodes) | shared with the NES, `tests/nes/test_cpu.py` | all | their expected states | 2026-11-22 | Atari 2600: interpreter, recompiler, release kit |
| Unit tests | `tests/atari2600` (18), including cartridge, bus, runtime, replay and frontend settings tests | 18 of 18 | | 2026-12-11 | Console switches |
| Game sweep, frame 120 | 838 No-Intro cartridges | 391 at 99.9%+ of Stella's picture, 829 at 95%+; RAM identical in 755 | Stella 7.0c | 2026-12-09 | The Stella sweep again |
| Game sweep, frame 600 | same | 370 at 99.9%+, 827 at 95%+; RAM identical in 745 | same | 2026-12-09 | same |

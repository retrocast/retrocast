# Atari 2600 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| NMOS 6502 vectors (decimal and bus-cycle opcodes) | shared with the NES, `tests/nes/test_cpu.py` | all | their expected states | 2026-11-22 | Atari 2600: interpreter, recompiler, release kit |
| Timer-aligned reference sample | five cartridge dumps, frames 120 and 600 | 10 of 10 RAM captures identical | Stella 7.0c | 2026-12-14 | Missing VSYNC in Garfield |
| Headless Python tests | `tests/atari2600` | 16 of 17 (SDL settings skipped) | | 2026-12-14 | Atari 2600 startup timer comparison |
| Unit tests | `tests/atari2600` (18), including cartridge, bus, runtime, replay and frontend settings tests | 18 of 18 | | 2026-12-11 | Console switches |
| Game sweep, frame 120 | 838 No-Intro cartridges, `--match-riot-timer` | 402 at 99.9%+ of Stella's picture, 832 at 95%+; RAM identical in 799 | Stella 7.0c | 2026-12-14 | Missing VSYNC in Garfield |
| Game sweep, frame 600 | same | 383 at 99.9%+, 832 at 95%+; RAM identical in 791 | same | 2026-12-14 | same |

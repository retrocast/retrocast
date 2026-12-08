# Genesis / Mega Drive test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| SingleStepTests z80 | commit ebe1875 | 1,604 of 1,604 files, 1,604,000 tests | its own expected states and bus cycles | 2026-11-22 | Z80 (C1) |
| SingleStepTests m68000 | commit 64b2531 | 127 of 127 families, 317,500 tests | its own expected states and bus transactions | 2026-11-23 | 68000 MOVE.L address errors (C2) |
| Nemesis' VDP test ROM | unknown | 122 of 122 checks (BlastEm 121) | its hardware-recorded results | 2026-12-05 | All Nemesis VDP checks |
| Game sweep, frame 120 | 2,614 dumps | 2,531 of 2,574 at 99.9%+ of BlastEm's picture; 40 not run | BlastEm (libretro nightly, commit unknown) | 2026-12-09 | HINT and the V counter at the line change |
| Game sweep, frame 600 | same | 2,414 of 2,574 at 99.9%+ | same | 2026-12-09 | same |

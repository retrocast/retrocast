# Atari 5200 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Acid5200 (Acid800 1.2) | full suite, `acid5200.rom`; `tests/atari5200/test_acid5200.py` in CI | 18 of 47 (28 fail, 1 skipped); Altirra 4.40 passes 46 | the suite's own checks | 2026-12-09 | Acid5200 |
| Unit tests (ctest) | the four `atari5200_` suites | 4 of 4 | | 2026-12-09 | The Altirra sweep again |
| Game sweep, frame 120 | 181 No-Intro cartridges, through the BIOS | 171 at 99.9%+ of Altirra's picture, 181 at 95%+; RAM identical in 14, 1-10 bytes in 154 | Altirra 4.40 | 2026-12-09 | The Altirra sweep again |
| Game sweep, frame 600 | same | 135 at 99.9%+, 151 at 99%+, 167 at 95%+; RAM identical in 39, 1-10 bytes in 67 | same | 2026-12-09 | same |

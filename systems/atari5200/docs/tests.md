# Atari 5200 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Acid5200 (Acid800 1.2) | full suite, `acid5200.rom`; `tests/atari5200/test_acid5200.py` in CI | 18 of 47 (28 fail, 1 skipped); Altirra 4.40 passes 46 | the suite's own checks | 2026-12-11 | KBCODE at power-on |
| Unit tests (ctest) | the four `atari5200_` suites | 4 of 4 | | 2026-12-11 | KBCODE at power-on |
| Game sweep, frame 120 | 181 No-Intro cartridges, through the BIOS | 171 at 99.9%+ of Altirra's picture, 181 at 95%+; RAM identical in 17, 1-10 bytes in 152 | Altirra 4.40 | 2026-12-11 | KBCODE at power-on |
| Game sweep, frame 600 | same | 142 at 99.9%+, 154 at 99%+, 167 at 95%+; RAM identical in 44, 1-10 bytes in 69 | same | 2026-12-11 | same |

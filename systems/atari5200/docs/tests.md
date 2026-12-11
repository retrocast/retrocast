# Atari 5200 test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Acid5200 (Acid800 1.2) | 48 standalone cartridges through `tests/atari5200/test_acid5200.py` | 47 of 48 stock cartridges pass. The VDELAY cartridge passes with its GTIA address corrected | standalone verdicts, Altirra 4.40 | 2026-12-11 | Acid5200 timing |
| Unit tests (ctest) | the four `atari5200_` suites | 4 of 4 | | 2026-12-11 | Acid5200 timing |
| Game sweep, frame 120 | 181 No-Intro cartridges, through the BIOS | 180 at 99.9%+ of Altirra's picture, 181 at 95%+. RAM identical in 170, within 10 bytes in 177 | Altirra 4.40 | 2026-12-11 | Acid5200 timing |
| Game sweep, frame 600 | same | 163 at 99.9%+, 165 at 99%+, 168 at 95%+. RAM identical in 123, within 10 bytes in 149 | same | 2026-12-11 | Acid5200 timing |

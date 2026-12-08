# Master System and Game Gear roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | The licensed games furthest from Emulicious: Chicago Syndicate, Rise of the Robots, CutThroat Island (Game Gear), Ecco (Master System) | below 80% of Emulicious's picture at frame 600 |
| 2 | Public test ROMs: FluBBa's VDP tests, the SMS Test Suite (SMS Power, behind a browser check) | the picture is checked by unit tests and games only |
| 3 | The FM sound unit | Japanese games have FM music |
| 4 | Game Gear stereo (port $06) | sound is mono |
| 5 | The 240-line mode | PAL only; few games |
| 6 | The light phaser, paddles | their games can't be played |
| 7 | Text and multicolour TMS9918 modes | not used by known SMS games |
| 8 | Other Korean mappers, multicart wiring | a few releases |
| 9 | The exact H counter, the BIOS | not modelled |
| 10 | A faster renderer | the only way recompiled games get faster |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| S1 · The machine | Z80, cartridges and mappers, RAM and I/O, VDP mode 4 and TMS9918 modes, PSG, timing | `sms_tests`; `tests/mastersystem/test_sms.py` (four games) |
| S2 · Window program | `retrocast`, pads and Pause, cartridge RAM saves, save states | `tests/test_detect.py` |
| S3 · Recompiler | `smsrecomp`, `--diff`, `--misses`, `--coverage` | `tests/mastersystem/test_recomp.py`; 10 games for 3,000 frames |
| S4 · Game Gear | LCD, 12-bit palette, ports $00-$06, 60 Hz | `sms_tests`; four Game Gear games boot; two recompiled for 3,000 frames |
| S5 · Picture | The 224-line mode, palette changes between lines; ZEXALL | the Emulicious sweep; ZEXDOC and ZEXALL pass |

How each was checked: [verification log](verification-log.md).

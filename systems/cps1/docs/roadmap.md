# CPS-1 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | The SF2 bootlegs and hacks (sf2m4, sf2koryu, sf2yyc, sf2m2, sf2rk and kin): MAME shows a warning screen ours skips, so ours runs 30-70 frames ahead (about 78% at frame 1800); also sf2v004, punisherbz, pang3b5 | the lowest scores of the [MAME sweep](tests.md) |
| 2 | DIP switch settings | each game keeps its defaults: no difficulty, lives or free play |
| 3 | Black background tiles in some bootlegs (sf2yyc, sf2accp2, sf2rb3) | unchecked |
| 4 | The sets left out of `games.c` (`cps1_gen_games.py --left`): bootlegs on their own memory maps, ganbare and pmonster (a clock chip, raster interrupts), sf2m8, cps1mult, 3wondersbi, gulunpa; the CPS Changer sets; 8 sets whose ROMs ours matches to another set (wofch, sf2re, sf2stt, the Mstreet-6 sets...) | not yet on the [compatibility](compatibility.md) page |
| 5 | The Q-Sound DSP instruction by instruction (MAME's low-level `qsound.cpp`) | MAME's CPS-1 driver uses the low-level one |
| 6 | Pang! 3's decrypted sets checked whole | the decryption is checked by its test only |
| 7 | A recompiled game played by hand in the window | lockstep only so far |
| 8 | The Z80 recompiled | small: it takes little time |

## Done

| Milestone | Content |
|---|---|
| P1 | `core/zip`: directory, inflate, CRC |
| P2 | The 68000 machine, CPS-A/CPS-B picture, the game table with Final Fight |
| P3 | Sound: Z80, YM2151, OKI MSM6295 |
| P4 | The window, CMake detection, save states |
| P5 | Every plain-board game; stars, flip screen, vertical monitors |
| P6 | The recompiler (`cps1recomp`, `-DROMS`, `--diff`) |
| P7 | The Q-Sound games: dino, punisher, wof, slammasu, mbombrd |
| P8 | The rest: pang3, megaman, pnickj, qad, qtono2, the bootlegs; 210 sets |
| Speed | Profiling pass |

How each was built: [milestones.md](milestones.md). How each was checked:
[verification-log.md](verification-log.md).

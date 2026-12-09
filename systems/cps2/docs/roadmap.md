# CPS-2 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | A few frames of drift by frame 1800 against MAME: the ddtod sets (93-95%), the decrypted ssf2tad, ssf2tbd, ssf2ud, ssf2xjr1d (81-86%) | the lowest scores of the [MAME sweep](tests.md) |
| 2 | `gigaman2` | its MCU was never dumped; nothing to do until it is |

## Done

| Milestone | Content |
|---|---|
| P1 | The game table from MAME's `cps2.cpp`, the loader, decryption checked against MAME's |
| P2 | The machine and video: games reach their titles |
| P3 | Sound: QSound as on the CPS-1 |
| P4 | Every set boots (boot test), the compatibility list |
| P5 | The recompiler (68000), lockstep `--diff` |
| P6 | The scheduled MAME check covers `cps2.cpp` |
| Window | `retrocast`, save states, the site |
| Speed | Profiling pass |

Planned in [issue #67](https://github.com/retrocast/retrocast/issues/67).
How each was checked: [verification-log.md](verification-log.md).

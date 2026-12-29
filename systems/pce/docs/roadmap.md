# PC Engine roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | The games furthest from Mednafen: Davis Cup Tennis (its menu some 100 frames late), Fantasy Zone (PC Engine Mini) | below 90% of Mednafen's picture |
| 2 | CD-ROM²: a sweep of the CD library against Mednafen | one game was tried |
| 3 | CD-ROM²: CHD images (`core/disc.c`, for every CD system) | how most CD collections are kept |
| 4 | CD-ROM²: recompiling the code a game loads from its disc | only the System Card's can be now |
| 5 | CD-ROM²: the Arcade Card's 2 MB | the games made for it |
| 6 | CD-ROM²: discs in the browser page | several files, too large to hold in memory |
| 7 | The mouse | the few games that use it |
| 8 | CD-ROM²: the Games Express card | a few unlicensed games |

## Done

| Milestone | Content |
|---|---|
| P1 | The HuC6280, checked against SingleStepTests |
| P2 | VDC and VCE: HuCard games reach their titles |
| P3 | The PSG |
| P4 | The recompiler |
| P5 | The window, input, sound, backup RAM, the detector |
| P6 | Save states |
| P7 | The build contract: `ROMS`, `AUTO_HINTS`, `EMBED_ROM`, `FRONTEND` |
| P8 | The release |
| P9 | SuperGrafx second VDC, priority controller and 32 KiB work RAM |
| Speed | Profiling pass |
| Sprite 0 collision | Status bit 0 when another sprite's opaque pixel lands on sprite 0's, with CR bit 0 enabled; `pce_vdc_test` and a synthetic Mednafen comparison |
| P10 | The CD-ROM² unit: `.cue` images, the drive, CD audio, ADPCM, the fader, the user's System Card, save states |

Planned in [issue #69](https://github.com/retrocast/retrocast/issues/69).
How each was checked: [verification-log.md](verification-log.md).

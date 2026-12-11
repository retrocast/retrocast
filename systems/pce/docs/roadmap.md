# PC Engine roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | A width or dot clock changed within a frame; games wider than 352 dots | those games draw wrong or lose columns |
| 2 | The games furthest from Mednafen: Davis Cup Tennis (its menu some 100 frames late), Fantasy Zone (PC Engine Mini) | below 90% of Mednafen's picture |
| 3 | SuperGrafx (P9): the second VDC, the priority controller, the larger RAM | its few games don't run |
| 4 | CD-ROM² (P10): disc images, the drive, ADPCM and CD audio, the user's own BIOS; planned with the Mega CD (#73) | the CD library |
| 5 | The mouse | the few games that use it |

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
| Speed | Profiling pass |
| Sprite 0 collision | Status bit 0 when another sprite's opaque pixel lands on sprite 0's, with CR bit 0 enabled; `pce_vdc_test` and a synthetic Mednafen comparison |

Planned in [issue #69](https://github.com/retrocast/retrocast/issues/69).
How each was checked: [verification-log.md](verification-log.md).

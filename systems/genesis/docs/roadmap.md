# Genesis / Mega Drive roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | Mid-line VDP changes | games that change scroll or colours within a line draw wrong |
| 2 | Phantasy Star Fukkokuban | the 68000 halts |
| 3 | Arcade Legends (black where BlastEm shows the Radica logo), The Lawnmower Man, X-Men, Side Pocket | licensed games far from BlastEm's picture early, or with RAM close to it |
| 4 | The TNN Bass games stay black with the six-button pad, `retrocast`'s default; they run with `pad=3` | find whether they misread the pad on the console too, or choose the pad per game |
| 5 | Public test ROMs: the 240p Test Suite, Nemesis' sprite tests, flamewing's 68k-bcd-verifier | more hardware coverage beyond Nemesis' VDP test ROM; licences to check first |
| 6 | Compare sound with a reference (Genesis Plus GX or a console recording) | FM matches ymfm through the shared core; the whole mix isn't compared |
| 7 | SSG-EG, CSM, the busy flag, the DAC's ladder effect | games that use them sound off |
| 8 | The VDP's exact slot timing: blanking and DMA access timing, per-byte VRAM writes, exact H counter positions, the sprite attribute cache | timing-sensitive games |
| 9 | The console's colour levels, CRAM dots, the low-pass filter | small picture and sound differences |
| 10 | Codemasters' J-Cart EEPROM | a few Codemasters games don't save |
| 11 | Mode 4 (Master System mode) | Master System games run in `retrocast` as Master System games |
| 12 | Recompiled speed | the sound chips and the Z80 take most of the time |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| C1 · Z80 | Templates and interpreter (`cpu/z80`), all opcodes | SingleStepTests z80, every file |
| C2 · 68000 | Templates and interpreter (`cpu/m68k`), exceptions | SingleStepTests m68000, all 127 families |
| D1 · The machine | Memory maps, I/O, pads, Z80 bus, cartridges, TMSS, EEPROM saves | `md_tests`; 1,556 of 1,566 games start |
| D2 · VDP | Planes, window, sprites, priorities, shadow/highlight, DMA, interrupts | `md_tests`; contact sheet of a sample |
| D3 · Window program | Picture, pads, battery saves, states, recordings | |
| D4 · Sound | PSG and YM2612, stereo | `md_tests` known answers; music on the A440 grid |
| D5 · Recompiler | 68000 to C, `--diff`, misses | 8 games in lockstep for 3,000 frames; a random-instruction ROM in CI |
| D6 · Interlace | Mode 2's 8×16 tiles and field lines, the current field drawn | Sonic 2 two-player against a player's recording |

How each was checked: [verification log](verification-log.md). The hardware
facts: [hardware.md](hardware.md).

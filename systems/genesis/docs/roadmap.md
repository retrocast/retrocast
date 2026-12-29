# Genesis / Mega Drive roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | Trace the remaining RAM differences in Arcade Legends, The Lawnmower Man, X-Men, and Side Pocket | game state can diverge even when the picture matches |
| 2 | Public test ROMs: the 240p Test Suite, Nemesis' sprite tests, flamewing's 68k-bcd-verifier | more hardware coverage beyond Nemesis' VDP test ROM; licences to check first |
| 3 | Compare sound with a reference (Genesis Plus GX or a console recording) | FM matches ymfm through the shared core; the whole mix isn't compared |
| 4 | VDP timing: verify the H32 blanking refresh slots and model the 68000 DMA source bus cycle by cycle | timing-sensitive games |
| 5 | Mode 4 (Master System mode) | Master System games run in `retrocast` as Master System games |
| 6 | Recompiled speed | the sound chips and the Z80 take most of the time |
| 7 | Mega CD: the RAM cartridge | more room for saves than the console's 8 KB |
| 8 | Mega CD: recompiling the code a game loads from its disc | both 68000s run interpreted; fast enough on a PC |
| 9 | Mega CD: the time its 68000 loses to the drive's DMA and to refresh | seeks and loads drift by some frames from Genesis Plus GX |
| 10 | Mega CD: the subcode (CD+G), de-emphasis, the error correction bytes in the CD controller | CD+G discs and hardly any game |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| Mega CD | The second 68000, word RAM, the gate array, rotation, the CD controller and drive on `core/disc.c`, CD audio, PCM, backup RAM, the user's BIOS, save states; in the browser page too | `md_tests`; 25 discs beside Genesis Plus GX |
| VDP slot timing | H counter positions, byte-wide FIFO writes, fills and VRAM copy on the slot schedule through blanking, the sprite attribute cache, CRAM dots, the 15-level colour DAC | `md_tests`; Arcade Legends, The Lawnmower Man, X-Men and Side Pocket match BlastEm's pictures at frames 120 and 600 |
| YM2612 details | SSG-EG, CSM key-on, the busy flag, the DAC ladder, the Model 1 low-pass filter | `md_tests` |
| Cartridge boards | Codemasters' serial EEPROM, Radica's bank latch | `md_tests` 24C16 round trip; Micro Machines 2, Military and Turbo Tournament 96 boot |
| Six-button pad polling | The handshake ends after its last TH phase and rearms after the timeout | Both TNN Bass games reach their titles and menus with the default six-button pad, matching BlastEm |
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

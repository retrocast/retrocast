# Atari 7800 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | Food Fight (Europe) leaves its title screen later than A7800's: at frame 600, 565 RAM bytes differ and A7800 is in the demo (the USA versions match) | the one game whose picture is wrong in the A7800 sweep |
| 2 | RAM drift from A7800: 40 of 123 games differ in more than 10 bytes at frame 600, 71 more in 1-10; our frames sit up to 7 from A7800's | most pictures still match, but a difference in timing or start state shows; find each one's first differing frame (`tools/reference/a7800.py`) |
| 3 | Compare with input | the sweep runs without input, past the BIOS into each title or demo |
| 4 | Light gun | Alien Brigade, Barnyard Blaster, Meltdown can't be played |
| 5 | Banked RAM, banksets and the other v4-header boards; the YM2151 at $460; the XM expansion | homebrew: Attack of the PETSCII Robots (banksets), 1942 and Pac-Man Collection 40th Anniversary (YM2151) don't load; Donkey Kong XM halts, and Plutos XM and Sirius XM stay blank |
| 6 | The high score cartridge | scores aren't kept; its prototype dump also shows stripes out of step with A7800's |
| 7 | POKEY two-tone mode and serial I/O | not emulated |
| 8 | Paddles, keypads | a few games |
| 9 | Pole Position II (Beta) | stays blank, with the BIOS too |
| 10 | Atari 7800 Development Card | stops on a jam opcode (MAME lists it as not working too) |
| 11 | Speed of recompiled games | no faster than the interpreter |

## Done

The system was built in the phases of [#71](https://github.com/retrocast/retrocast/issues/71).

| Phase | Content | Checked |
|---|---|---|
| P1-P3 | Cartridges, MARIA, TIA and POKEY sound | against MAME |
| P4 | 6502 recompiler | all 124 cartridges in lockstep for 900 frames |
| P5 | The window | |
| P6 | Save states | |
| P7, P8 | Build contract, release | |
| Later | Cartridge boards, headerless dumps, A7800's palettes | against A7800 |
| Sweep | All 124 cartridges against A7800 5.2 at frames 120 and 600 | `tools/reference/a7800_sweep.py` |

How each was checked: [verification log](verification-log.md).

# Atari 5200 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | CPU timing drift against Altirra: 76 of 181 cartridges' RAM differs by more than 10 bytes by frame 600, 13 of them by frame 120 (Astro Chase, Zone Ranger, Gyruss Rev 1); the Pac-Man kiosk demo stays on its "press start" screen where Altirra goes on to its copyright page | attract modes and random numbers drift; traced in Decathlon to its POTGO write coming ~40 lines later than Altirra's |
| 2 | H.E.R.O.: the power bar is all red; in Altirra it is yellow with a red end | a wrong colour in a common game |
| 3 | Beamrider: the title's horizon lines are spaced differently, with RAM identical to Altirra's | a drawing difference, likely a display-list interrupt's line |
| 4 | Compare with input: the Altirra harness runs without controllers | play, past the attract modes, is unchecked |
| 5 | The trackball | trackball games can't be played |
| 6 | Players 3 and 4 | four-player games play with two |
| 7 | POKEY two-tone mode and serial I/O | not emulated |
| 8 | Keypad digits in recordings | a replay loses them |
| 9 | Speed of recompiled games | no faster than the interpreter |

## Done

The system was built in the phases of [#71](https://github.com/retrocast/retrocast/issues/71).

| Phase | Content | Checked |
|---|---|---|
| P1-P3 | BIOS, cartridges, ANTIC, GTIA, POKEY | against MAME |
| P4 | 6502 recompiler | all 181 cartridges in lockstep for 900 frames |
| P5 | The window | |
| P6 | Save states | |
| P7, P8 | Build contract, release | |
| Later | Analog sticks, the keypad scan, ANTIC DMA cycles, GTIA mid-line writes, Altirra's palette | against Altirra |

How each was checked: [verification log](verification-log.md).

# Atari 5200 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | CPU timing drift against Altirra, including the Pac-Man kiosk demo staying on its "press start" screen | attract modes and random numbers drift; traced in Decathlon to its POTGO write coming ~40 lines later than Altirra's |
| 2 | Beamrider: the title's horizon lines are spaced differently, with RAM identical to Altirra's | a drawing difference, likely a display-list interrupt's line |
| 3 | Compare with input: the Altirra harness runs without controllers | play, past the attract modes, is unchecked |
| 4 | The trackball | trackball games can't be played |
| 5 | Players 3 and 4 | four-player games play with two |
| 6 | External POKEY serial I/O | peripheral input and external serial clocks are open |
| 7 | Keypad digits in recordings | a replay loses them |
| 8 | Speed of recompiled games | no faster than the interpreter |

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

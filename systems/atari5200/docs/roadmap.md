# Atari 5200 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | CPU timing drift against Altirra: 76 of 181 cartridges' RAM differs by more than 10 bytes by frame 600, 13 of them by frame 120 (Astro Chase, Zone Ranger, Gyruss Rev 1); the Pac-Man kiosk demo stays on its "press start" screen where Altirra goes on to its copyright page | attract modes and random numbers drift; traced in Decathlon to its POTGO write coming ~40 lines later than Altirra's |
| 2 | Acid5200: 29 of 47 tests fail (Altirra passes 46). POKEY: RANDOM and the polynomial counters in init mode (they should keep shifting in ones, not freeze), init and IRQ timing, two-tone. ANTIC: VCOUNT and WSYNC timing, DLI/NMI timing, playfield and P/M DMA timing, scrolling. GTIA: collisions, P/M resizing, retriggering, overlap, VDELAY, phantom DMA, pseudo mode E | exact hardware behaviour; RANDOM and the timings likely feed row 1's drift |
| 3 | H.E.R.O.: the power bar is all red; in Altirra it is yellow with a red end | a wrong colour in a common game |
| 4 | Beamrider: the title's horizon lines are spaced differently, with RAM identical to Altirra's | a drawing difference, likely a display-list interrupt's line |
| 5 | Compare with input: the Altirra harness runs without controllers | play, past the attract modes, is unchecked |
| 6 | The trackball | trackball games can't be played |
| 7 | Players 3 and 4 | four-player games play with two |
| 8 | POKEY two-tone mode and serial I/O | not emulated |
| 9 | Keypad digits in recordings | a replay loses them |
| 10 | Speed of recompiled games | no faster than the interpreter |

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

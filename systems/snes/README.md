# Super Nintendo / Super Famicom

`retrocast game.sfc` plays an SNES or Super Famicom cartridge;
`snes_headless game.sfc ipl.rom 600 out.ppm` runs one without a window,
for tests and scripts. Every game tested:
[compatibility](docs/compatibility.md).

## Status

| Part | State | Notes |
|---|---|---|
| CPU (65816) | ✅ works | `cpu/65816`; passes every SingleStepTests 65816 file, cycle by cycle |
| Sound CPU (SPC700) and S-DSP | ✅ works | `cpu/spc700`; SingleStepTests spc700, blargg's SPC tests; the DSP checked against bsnes's |
| Picture (PPU) | ✅ works | modes 0-7, windows, colour math, mosaic, hi-res and interlace, offset-per-tile |
| DMA and HDMA | ✅ works | with their timing on the line |
| Cartridges | ✅ works | LoROM and HiROM up to 4 MB, copier headers, battery RAM |
| DSP-1 | ✅ works | Pilotwings, Super Mario Kart and other DSP-1 games, with your firmware dump |
| Games | ✅ works | 2,194 of 2,363 titles boot, compared with bsnes 115 frame by frame: [tests.md](docs/tests.md) |
| Other coprocessors | ❌ missing | Super FX, SA-1, Cx4, S-DD1, SPC7110, DSP-2/3/4, ST01x, OBC-1, S-RTC |
| Recompiler | ✅ works | `snesrecomp`: the code a traced run executed to guarded C blocks, by address and M/X mode, checked in lockstep with the interpreter |
| Window | ✅ works | in `retrocast`: the picture, 32 kHz stereo, two pads, battery saves |
| Save states | ✅ works | in `retrocast`, the same bytes from every compiler |

The SNES needs the sound CPU's 64-byte IPL, and DSP-1 games the DSP-1
firmware (8 KB: the original for Pilotwings, the revised DSP-1B for the
rest). retrocast includes neither.

## Playing

```
cmake -S . -B build -DSYSTEMS=snes
cmake --build build --config Release
build/retrocast path/to/game.sfc
build/snes_headless path/to/game.sfc ipl.rom 600 frame600.ppm
```

`retrocast` finds the IPL by the `ipl` setting in `[snes]` in
`retrocast.ini` (`ipl.rom` next to the program or the game unless set),
or `SNES_IPL`; DSP-1 games use `dsp1` and `dsp1b` (`dsp1.rom`,
`dsp1b.rom`), or `SNES_DSP1` and `SNES_DSP1B`. Details:
[frontend](docs/frontend.md).

The pad's buttons are the frontend's: B and A are Z and X, Y and X are A
and S, L and R are Q and W, Start is Enter and Select Right Shift.

## Recompiling

See the [root guide](../../docs/recompiling.md). For the SNES:

- `snesrecomp` compiles the instructions a run executed: the 65816's M/X
  flags change how the same bytes decode, and a trace says which mode
  applies.
- `AUTO_HINTS` plays the game with scripted input and recompiles what ran;
  it needs the IPL (`SNES_IPL`, or `ipl.rom` beside the game), and a DSP-1
  game its firmware. Without them only the reset and interrupt entries are
  recompiled and the rest runs in the interpreter.
- `NAME_headless --diff` checks the recompiled game against the
  interpreter, instruction by instruction.

## Documents

- [Roadmap](docs/roadmap.md)
- [Tests](docs/tests.md) and the [verification log](docs/verification-log.md)
- [Compatibility](docs/compatibility.md)

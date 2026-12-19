# Sega SG-1000 and ColecoVision

`retrocast game.sg` plays an SG-1000 or SC-3000 cartridge, `retrocast
game.col` a ColecoVision one; `sg_headless` runs them without a window, for
tests and scripts. The MSX1 is its own system:
[systems/msx](../msx/README.md). Every game tested:
[SG-1000](docs/compatibility.md), [ColecoVision](docs/compatibility-coleco.md).

## Status

| Part | State | Notes |
|---|---|---|
| CPU (Z80) | ✅ works | the shared Z80; passes every SingleStepTests file |
| SG-1000 cartridges | ✅ works | up to 48 KB; the RAM of The Castle, Othello and the Taiwanese RAM adapters, by CRC |
| ColecoVision | ✅ works | its BIOS, cartridges up to 32 KB, Lord of the Dungeon's RAM, both controllers (keypad and joystick), the NMI |
| Picture (TMS9918A) | 🟡 partial | Graphics I and II, multicolour, text, 32 sprites 4 to a line, 4K and 16K addressing; VRAM access timing not modelled |
| Sound (SN76489) | 🟡 partial | 44,100 Hz, mono; Sega's noise register, not TI's |
| Games | 🟡 partial | checked against Emulicious (SG-1000) and Gearcoleco (ColecoVision): [tests.md](docs/tests.md) |
| SC-3000 keyboard, Terebi Oekaki tablet | ❌ missing | |
| ColecoVision MegaCart (over 32 KB), Super Game Module | ❌ missing | no cartridge of the No-Intro set needs them |
| Recompiler | ✅ works | `sgrecomp`: the cartridge's code to C, checked in lockstep with the interpreter; the ColecoVision's BIOS stays interpreted |
| Window | ✅ works | in `retrocast`: the picture, sound, both pads, the ColecoVision's keypad |
| Save states | ✅ works | in `retrocast`; a state belongs to its game, and to its BIOS's machine |

The SG-1000 needs no BIOS. The ColecoVision needs its own (8 KB);
retrocast doesn't include it.

## Playing

```
cmake -S . -B build -DSYSTEMS=sg1000
cmake --build build --config Release
build/retrocast path/to/game.sg
build/sg_headless path/to/game.sg --frames 600 --ppm out.ppm
```

`retrocast` finds a ColecoVision's BIOS by the `bios` setting in
`[colecovision]` in `retrocast.ini`: a file name next to the program or the
game (`coleco.rom` unless set), or a full path. `region` (in `[sg1000]` and
`[colecovision]`) is `auto`, `ntsc` or `pal`.

`sg_headless` takes `--frames N`, `--play` (scripted button presses),
`--ppm FILE` (the last frame), `--wav FILE`, `--pal` / `--ntsc` (PAL
when the file name has "(Europe"), `--bios FILE` (the ColecoVision's) and
`--ram FILE` (the RAM's bytes at power-on, for comparisons) and `--vram FILE`
(VRAM and the VDP's registers at the end). A `.col` file, or one starting
with $AA55 or $55AA, runs as a ColecoVision cartridge.

On the SG-1000, B and A are buttons 1 and 2, Start the console's Pause.
On the ColecoVision, the pad's B and A are the controller's left and right
buttons; Start, Select, X, Y, L and R are the keypad's 1, 2, 3, 4, * and #,
and the keyboard's digits are all ten of its digit keys.

## Recompiling

See the [root guide](../../docs/recompiling.md). For the SG-1000 and the
ColecoVision:

- `-DROMS="Game.sg;Other Game.col"` takes both. A ColecoVision game's
  trace of scripted play needs its BIOS, `-DCOLECO_BIOS=path/to/coleco.rom`;
  without it the build recompiles from the header and the window's
  `NAME.misses` alone. The program finds the BIOS as `retrocast` does:
  `coleco.rom` next to it, or `bios` in its `NAME.ini`.
- The build recompiles the code the trace reached, and the code in the
  window's `NAME.misses`.
- The ColecoVision's BIOS, and DD CB / FD CB instructions, stay
  interpreted.
- `NAME_headless --diff --coverage` (a ColecoVision game also needs
  `--bios BIOS`) compares the whole machine with the interpreter after every
  frame, and prints how much of the time recompiled code ran.

## Known gaps

- SC-3000 programs (BASIC, the Chuugaku series) wait for a keyboard that is
  not there.
- A game that writes VRAM faster than the chip allows draws cleanly here;
  on a console the bytes are lost (Arno Dash v1.00).
- A digit typed on the keyboard isn't kept in recordings (`--record`).

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [tests.md](docs/tests.md) | The test suites and their latest totals |

Tests: `python -m unittest discover -s tests/sg1000 -t .`. The boot tests
play four games from `roms/Sega - SG-1000` (or `SG1000_ROMS_DIR`) and three
from `roms/Coleco - ColecoVision` (or `COLECO_ROMS_DIR`, with the BIOS), and
skip without them.

# Sega SG-1000 and ColecoVision

`sg_headless game.sg` runs an SG-1000 or SC-3000 cartridge without a
window, for tests and scripts; `sg_headless game.col --bios coleco.rom` a
ColecoVision cartridge. The MSX1 is its own system:
[systems/msx](../msx/README.md). The system is built a phase at a time
([#70](https://github.com/retrocast/retrocast/issues/70)): there is no
window program or save state yet, and it is not in the default
`SYSTEMS`.

## Status

| Part | State | Notes |
|---|---|---|
| CPU (Z80) | ✅ works | the shared Z80; passes every SingleStepTests file |
| SG-1000 cartridges | ✅ works | up to 48 KB; the RAM of The Castle, Othello and the Taiwanese RAM adapters, by CRC |
| ColecoVision | ✅ works | its BIOS, cartridges up to 32 KB, Lord of the Dungeon's RAM, both controllers (keypad and joystick), the NMI |
| Picture (TMS9918A) | 🟡 partial | Graphics I and II, multicolour, text, 32 sprites 4 to a line; VRAM access timing not modelled |
| Sound (SN76489) | 🟡 partial | 44,100 Hz, mono; Sega's noise register, not TI's |
| Games | 🟡 partial | checked against Emulicious (SG-1000) and Gearcoleco (ColecoVision): [tests.md](docs/tests.md) |
| SC-3000 keyboard, Terebi Oekaki tablet | ❌ missing | |
| ColecoVision MegaCart (over 32 KB), Super Game Module | ❌ missing | no cartridge of the No-Intro set needs them |
| Recompiler | ✅ works | `sgrecomp`: the cartridge's code to C, checked in lockstep with the interpreter; the ColecoVision's BIOS stays interpreted |
| Window, save states | ❌ missing | P5-P6 |

The SG-1000 needs no BIOS. The ColecoVision needs its own (8 KB);
retrocast doesn't include it.

## Playing

```
cmake -S . -B build -DSYSTEMS=sg1000
cmake --build build --config Release
build/sg_headless path/to/game.sg --frames 600 --ppm out.ppm
```

`sg_headless` takes `--frames N`, `--play` (scripted button presses),
`--ppm FILE` (the last frame), `--wav FILE`, `--pal` / `--ntsc` (PAL
when the file name has "(Europe"), `--bios FILE` (the ColecoVision's) and
`--ram FILE` (the RAM's bytes at power-on, for comparisons) and `--vram FILE`
(VRAM and the VDP's registers at the end). A `.col` file, or one starting
with $AA55 or $55AA, runs as a ColecoVision cartridge.

On the ColecoVision, the pad's B and A are the controller's left and right
buttons; Start, Select, X, Y, L and R are the keypad's 1, 2, 3, 4, * and #.

## Recompiling

`sgrecomp game.sg -o game.c [--misses trace]` turns the cartridge's code
into C; `sg_headless game.sg --frames 1800 --play --misses trace` gives it
the addresses a play reached. CMake's `sg_recompile(NAME ROM)` does both
and builds `NAME_headless`; `NAME_headless game.sg --diff --coverage` runs
it beside the interpreter, comparing after every frame, and prints how much
of the time recompiled code ran. (`-DROMS` doesn't take SG-1000 games yet:
P7.)

## Known gaps

- SC-3000 programs (BASIC, the Chuugaku series) wait for a keyboard that is
  not there.
- A game that writes VRAM faster than the chip allows draws cleanly here;
  on a console the bytes are lost (Arno Dash v1.00).
- The ColecoVision's keypad keys 5 to 0 have no button yet (P5 brings the
  window and its input).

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

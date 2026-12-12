# Sega SG-1000 (with ColecoVision and MSX1 to come)

`sg_headless game.sg` runs an SG-1000 or SC-3000 cartridge without a
window, for tests and scripts. The system is built a phase at a time
([#70](https://github.com/retrocast/retrocast/issues/70)): there is no
window program, recompiler or save state yet, and it is not in the default
`SYSTEMS`.

## Status

| Part | State | Notes |
|---|---|---|
| CPU (Z80) | ✅ works | the shared Z80; passes every SingleStepTests file |
| Cartridges | ✅ works | up to 48 KB; the RAM of The Castle, Othello and the Taiwanese RAM adapters, by CRC |
| Picture (TMS9918A) | 🟡 partial | Graphics I and II, multicolour, text, 32 sprites 4 to a line; VRAM access timing not modelled |
| Sound (SN76489) | 🟡 partial | 44,100 Hz, mono; Sega's noise register, not TI's |
| Games | 🟡 partial | checked against Emulicious: [tests.md](docs/tests.md) |
| SC-3000 keyboard, Terebi Oekaki tablet | ❌ missing | |
| ColecoVision, MSX1 | ❌ missing | P2, P3 |
| Window, save states, recompiler | ❌ missing | P4-P6 |

No BIOS is needed.

## Playing

```
cmake -S . -B build -DSYSTEMS=sg1000
cmake --build build --config Release
build/sg_headless path/to/game.sg --frames 600 --ppm out.ppm
```

`sg_headless` takes `--frames N`, `--play` (scripted button presses),
`--ppm FILE` (the last frame), `--wav FILE` and `--pal` / `--ntsc` (PAL
when the file name has "(Europe").

## Known gaps

- SC-3000 programs (BASIC, the Chuugaku series) wait for a keyboard that is
  not there.
- A game that writes VRAM faster than the chip allows draws cleanly here;
  on a console the bytes are lost (Arno Dash v1.00).

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [tests.md](docs/tests.md) | The test suites and their latest totals |

Tests: `python -m unittest discover -s tests/sg1000 -t .`. The boot test
plays four games from `roms/Sega - SG-1000` (or `SG1000_ROMS_DIR`) and
skips without them.

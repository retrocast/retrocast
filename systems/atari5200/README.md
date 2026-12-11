# Atari 5200

`retrocast game.a52` plays a 5200 cartridge. `atari5200_headless` runs one
without a window, for tests. `atari5200recomp` turns one into a native
program ([recompiling](../../docs/recompiling.md)).

## Status

| Part | State | Notes |
|---|---|---|
| BIOS | ✅ needed | the console's own, which you supply (see [Playing](#playing)) |
| CPU (6502C) | ✅ works | the shared 6502 core |
| Cartridges | ✅ works | 4 to 32 KB, two-chip 16 KB, Bounty Bob 40 KB, Super Carts 64 to 512 KB; 180 of 181 No-Intro dumps show a picture |
| Picture (ANTIC, GTIA) | 🟡 partial | DMA, mid-line GTIA writes and font fetches as Altirra; some games differ ([roadmap](docs/roadmap.md)) |
| Sound (POKEY) | 🟡 partial | two-tone mode; no external serial I/O |
| Controllers | 🟡 partial | analog sticks and keypads; no trackball, no players 3 and 4 |
| Save states | ✅ works | F2, F4 |
| Recompiler | ✅ works | all 181 cartridges match the interpreter for 900 frames; the BIOS stays interpreted |

## Playing

```
cmake -S . -B build -DSYSTEMS=atari5200
cmake --build build --config Release
build/retrocast path/to/game.a52
```

The BIOS (2 KB, CRC `4248d3e3`, or the two-port console's `c2ba2613`) goes in
the game's folder or beside the program, under any name, also in a ZIP. A
recompiled game needs it too.

## Controls and settings

| 5200 | Pad | Keyboard |
|---|---|---|
| Stick | left stick (analog), D-pad | arrow keys |
| Upper, lower fire | A, B | X, Z |
| Start | Start | Enter |
| Pause | Select | Right Shift |
| `*`, `#` | L, R | Q, W |
| Reset | X or Y | S or A |
| Keypad digits | | the keyboard's digits |

**Games that need an analog stick** (Missile Command, Kaboom!, Super
Breakout, The Activision Decathlon) read where the stick is, not just its
direction. Play them with a gamepad's left stick: the D-pad and the keys can
only push it all the way.

`[atari5200]` in `retrocast.ini`:

| Key | Values |
|---|---|
| `stick_response` | `squared` (default: finer near the centre), `linear`, `cubed` |

`atari5200_headless BIOS GAME FRAMES` takes `--play`, `--script FILE`
(`FRAME LENGTH INPUT [VALUE]` lines, `snap F ...`) and `--ppm FILE`.

## Recompiling

See the [root guide](../../docs/recompiling.md). For the 5200: your own play
adds code too (`NAME.misses`), and `--diff` compares the whole machine after
every block and frame. Recompiled games run no faster than the interpreter
(about 40 times real time).

## Known gaps

Against Altirra, with no controller input:
- Many games' RAM drifts from Altirra's within 10 seconds (CPU timing): attract modes and random numbers come out different.
- H.E.R.O.'s power bar is the wrong colour; Beamrider's title draws its horizon lines at other heights.
- No trackball games; no players 3 and 4.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [compatibility.md](docs/compatibility.md) | Every cartridge: boots or not, and its match with Altirra |
| [tests.md](docs/tests.md) | The test suites' latest totals |
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |

Comparing with a reference: `tools/reference/a5200_altirra.py` (Altirra, the reference)
and `tools/reference/a5200_mame.py` (MAME) run a game in both and compare pictures.

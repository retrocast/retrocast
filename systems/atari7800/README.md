# Atari 7800

`retrocast game.a78` plays a 7800 cartridge. `atari7800_headless` runs one
without a window, for tests. `atari7800recomp` turns one into a native
program ([recompiling](../../docs/recompiling.md)).

## Status

| Part | State | Notes |
|---|---|---|
| CPU (6502C) | ✅ works | the shared 6502 core |
| Cartridges | 🟡 partial | up to 48 KB, SuperGame up to 4 MB, Absolute, Activision; with or without an A78 header; 121 of 124 No-Intro dumps show a picture. No banked RAM or other v4 boards |
| Picture (MARIA) | ✅ works | a line at a time, A7800's palette |
| Sound (TIA, POKEY) | 🟡 partial | up to two POKEYs; two-tone mode; no serial I/O |
| Controllers | 🟡 partial | two-button joysticks, two players; no light gun, paddles or keypads |
| TV standards | ✅ works | NTSC and PAL |
| Save states | ✅ works | F2, F4 |
| Recompiler | ✅ works | all 124 cartridges match the interpreter for 900 frames |

No BIOS is needed. The 7800's 2600 mode isn't emulated: `retrocast` plays
2600 games as a 2600.

## Playing

```
cmake -S . -B build -DSYSTEMS=atari7800
cmake --build build --config Release
build/retrocast path/to/game.a78
```

A dump without a header is recognised by its contents; name it `.a78` if
it isn't.

## Controls and settings

| 7800 | Pad | Keyboard |
|---|---|---|
| Joystick | D-pad | arrow keys |
| Button 1, 2 | B, A | Z, X |
| Reset | Start | Enter |
| Select | Select | Right Shift |
| Pause | X or Y | S or A |

`[atari7800]` in `retrocast.ini`:

| Key | Values |
|---|---|
| `region` | `auto` (the header, else "(Europe)" in the name), `ntsc`, `pal` |
| `left_difficulty`, `right_difficulty` | `a`, `b` |

`atari7800_headless game.a78` takes `--frames N`, `--play` and `--ppm FILE`.

## Recompiling

See the [root guide](../../docs/recompiling.md). For the 7800: your own play
adds code too (`NAME.misses`), and `--diff` compares the whole machine after
every block and frame. Recompiled games run no faster than the interpreter
(50 to 70 times real time): picture and sound take most of the time.

## Known gaps

- Light gun games (Alien Brigade, Barnyard Blaster, Meltdown) can't be played.
- The high score cartridge isn't there.
- Food Fight (Europe) runs its title screen out of step with A7800.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [compatibility.md](docs/compatibility.md) | Every cartridge, homebrew too: boots or not, and its match with A7800 |
| [tests.md](docs/tests.md) | The test suites' latest totals |
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |

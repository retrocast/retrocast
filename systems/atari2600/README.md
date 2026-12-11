# Atari 2600

`retrocast game.a26` plays a 2600 cartridge. `atari2600_headless` runs one
without a window, for tests. `atari2600recomp` turns one into a native
program ([recompiling](#recompiling)).

## Status

| Part | State | Notes |
|---|---|---|
| CPU (6507) | ✅ works | the shared 6502 core, NMOS decimal mode |
| Cartridges | 🟡 partial | 2K, 4K, F8, F6, F4, Superchip RAM, FA, E0, E7, 3F, FE, 3E, F0, UA, CV, DPC and Starpath Supercharger |
| RIOT | ✅ works | RAM, ports, timer |
| Picture (TIA) | ✅ works | matches Stella 7.0 on the games compared; a few motion quirks differ |
| Sound (TIA) | ✅ works | not compared with a reference recording |
| Controllers | 🟡 partial | joysticks, paddles and console switches; no driving controller or keypads |
| TV standards | 🟡 partial | NTSC and PAL; no SECAM |
| Recompiler | ✅ works | 2K to F4 cartridges; other schemes play in the emulator |

## Playing

```
cmake -S . -B build -DSYSTEMS=atari2600
cmake --build build --config Release
build/retrocast path/to/game.a26
```

The game's startup scanlines select NTSC or PAL. Use the region setting to force either standard.

## Controls and settings

| Key | Does |
|---|---|
| Arrow keys, X | Joystick and fire |
| Enter | Console reset |
| Right Shift | Console select |
| F5 | Reset |
| F2, F4 | Save state, load state |

Open the **Atari 2600** tab in the pause menu to change **Left difficulty**,
**Right difficulty**, or **TV type**. Changes apply when play resumes, and menu
choices are saved as startup preferences. A recording keeps each change at its
frame, so a replay flips the switches where the player did. The cartridge
decides how to respond to the TV-type switch.

Paddle games use the left stick or Left/Right to turn and the same fire
button as the joystick. A centred stick holds the last paddle position. The
cartridge's input reads select which ports use paddles. Use the controllers
setting if a cartridge needs a different setup. Each joystick takes one gamepad and each paddle port takes up to two,
assigned in console port order.

`[atari2600]` in `retrocast.ini`:

| Key | Values |
|---|---|
| `mapper` | `auto`, `2k`, `4k`, `f8`, `f6`, `f4`, `f8sc`, `f6sc`, `f4sc`, `fa`, `e0`, `e7`, `3f`, `fe`, `f0`, `ua`, `cv`, `dpc`, `3e`, `sc` |
| `controllers` | `auto`, `joysticks`, `left-paddles`, `right-paddles`, `paddles` |
| `region` | `auto`, `ntsc`, `pal` |
| `left_difficulty`, `right_difficulty` | `auto` (cartridge default), `a`, `b` |
| `tv_type` | `color`, `bw` |

`atari2600_headless game.a26` takes `--mapper`, `--region`, `--controllers`, `--frames N`,
`--play` (scripted input), `--record FILE`, `--replay FILE`,
`--state-at F FILE`, `--load-state FILE`, `--ppm FILE`, `--diff` and
`--coverage`.

## Recompiling

See the [root guide](../../docs/recompiling.md). For the 2600:

- `systems/atari2600/games/<target>.toml` may set `region` (`ntsc`, `pal`)
  and `mapper` (`2k`, `4k`, `f8`, `f6`, `f4`).
- A program refuses another ROM, mapper or region.
- Code the trace did not find, and fetches that touch a bank hotspot, run
  in the interpreter.

## Known gaps

- DPC+, CDF and multicarts are still unsupported.
- A game whose controllers are found wrong needs Controllers set by hand.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [compatibility.md](docs/compatibility.md) | Every cartridge: boots or not, and its match with Stella |
| [tests.md](docs/tests.md) | The test suites' latest totals |
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |

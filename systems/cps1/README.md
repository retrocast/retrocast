# Capcom Play System I (CPS-1)

`retrocast ffight.zip` plays a CPS-1 arcade game: the zip of its chip
dumps, as MAME and FBNeo sets have them. `cps1_headless` runs one without a
window, for tests. `cps1recomp` turns one into a native program
([recompiling](#recompiling)).

## Status

| Part | State | Notes |
|---|---|---|
| Games | ✅ works | 214 sets: the sets of MAME 0.289's `cps1.cpp` in `runtime/games.c`; [compatibility](docs/compatibility.md) lists each |
| CPUs | ✅ works | the shared 68000 and Z80; the Z80 runs line by line after the 68000 |
| Sound | ✅ works | YM2151 (same level and spectrum as ymfm) and OKI MSM6295 (bit-exact with MAME's), mono at 55,930 Hz |
| Q-Sound board | ✅ works | Kabuki decoding as MAME's, the Q-Sound chip sample for sample with MAME's high-level version, stereo at 24,038 Hz |
| Picture | ✅ works | palette, three scroll layers, sprites, priority masks, graphics ROM mapper, stars, flip screen, vertical monitors |
| Bootlegs | 🟡 partial | MAME's inits and video quirks; sets on their own memory maps aren't supported |
| Settings | 🟡 partial | difficulty, lives and free-play DIP switches where the board provides them |
| Saves | ✅ works | the 93C46 EEPROM in `GAME.eeprom`; save states F2, F4 in `GAME.state.png` |
| Recompiler | ✅ works | the 68000 as C; lockstep `--diff` clean on ffight, sf2, wof and dino; the Z80 is interpreted |

Which sets boot, and how: the [website](https://retrocast.github.io/cps1/).

## Playing

```
cmake -S . -B build -DSYSTEMS=cps1
cmake --build build --config Release
build/retrocast path/to/ffight.zip
```

Q-Sound games (Warriors of Fate, Cadillacs and Dinosaurs, The Punisher,
the Slam Masters games) also need `qsound.zip` (MAME's name; `dl-1425.bin`)
beside the game's zip.

### Loading a game

MAME's set list is the reference for which games exist and what each
chip's CRC is; its strictness is not. A dump that works keeps working,
whatever its zip is called and whichever MAME release it was made for:

1. **The zip's set** is found by the CRCs and sizes of the chips in it, not
   by names. A zip holding at least half of a set's own chips is that set;
   a whole set wins over a partial one, and where a zip holds several
   (a merged set), the set named like the zip.
2. **Only the chips the machine reads**: program, graphics, sound. PAL
   dumps and other files MAME lists but never reads are not asked for.
3. **A chip the zip lacks** is looked for by CRC: first in the parent's zip
   beside it (`sf2.zip` for `sf2ua.zip`), then in every other zip in the
   folder. The search stops at the first zip that completes the set.
4. **Still missing**: the game does not start, and the message names the
   first missing chip's CRC and the parent's zip.

| Tool | Does |
|---|---|
| `python tools/arcade/cps1_audit.py FOLDER` | lists which sets a folder holds whole, partly or not at all |
| `python tools/arcade/cps1_fix.py DIR... --to OUT` | copies zips into OUT under MAME 0.289's names, adding the chips each lacked; `--whole` adds the parent's chips too |
| `python tools/arcade/cps1_gen_games.py MAME_DIR runtime/games.c` | regenerates the game table from MAME's `cps1.cpp` and `cps1_v.cpp` |

Once a month a GitHub Action regenerates the table from MAME's latest
release and opens an issue when sets or chips changed
(`.github/workflows/mame-cps1.yml`).

`cps1_headless GAME.zip [--frames N] [--play] [--ppm FILE] [--wav FILE]
[--state-at N FILE] [--load-state FILE]`: `--play` drops a coin, presses
Start on the title (frame 1,300), then walks right.

## Controls and settings

| Input | Keyboard | Gamepad |
|---|---|---|
| Buttons 1, 2, 3 | Z, X, S | South, East, North |
| Buttons 4, 5, 6 (Street Fighter II's kicks) | A, Q, W | West, L, R |
| Coin | Right Shift | Back |
| Start | Enter | Start |

Forgotten Worlds' rotary dial turns with L and R. A third and fourth player
use the third and fourth gamepad, in the order they are connected.

The **CPS-1** tab in the pause menu lists difficulty, lives and free play
when the loaded set has those DIP switches. The menu uses the set's choice
names. Where a set has several independent switches, such as Three Wonders,
the numbered rows follow the order in MAME. Choose **Board default** to
restore the original switch position. Changes reach the emulated board
immediately. A game that checks its switches at startup needs a reset.

`[cps1]` in `retrocast.ini` keeps the choices; a set without one of
these switches ignores it. The game's own service menu still controls the
settings it keeps in its EEPROM.

| Key | Values |
|---|---|
| `difficulty`, `difficulty_2`, `difficulty_3` | `default` or the displayed choices in order, starting at `1` |
| `lives`, `lives_2`, `lives_3` | `default`, the number of lives, or a combined choice such as `start-4-continue-5` |
| `free_play` | `default`, `on`, `off` |
| `cpu_speed` | 100 to 400 percent: the 68000 faster than the real one, against slowdown; a game timed to the CPU may run wrong (`CPS1_CPU_SPEED` for `cps1_headless`) |

## Recompiling

See the [root guide](../../docs/recompiling.md). For the CPS-1:

- `-DROMS="path/ffight.zip"` makes `ffight` and `ffight_headless`. The game
  is built in as the loader leaves it (every region decrypted, the Q-Sound
  tables too), so it starts without a zip.
- Code the build's trace didn't reach is interpreted and written to
  `ffight.misses`; the next build recompiles it.
- `ffight_headless ZIP --diff` runs the interpreter in lockstep and stops
  at the first difference.

## Known gaps

- Other DIP settings, including coinage and bonus-life thresholds, use the board defaults.
- Bootlegs on their own memory maps, and a few other sets
  (`tools/arcade/cps1_gen_games.py --left` lists them, with the reason).
- The Q-Sound DSP isn't emulated instruction by instruction.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [compatibility.md](docs/compatibility.md) | Each game, whether it boots, and its match with MAME |
| [tests.md](docs/tests.md) | The latest total of each test suite |
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [milestones.md](docs/milestones.md) | How each milestone was built, P1 to P8, with its exit test |

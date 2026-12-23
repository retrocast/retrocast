# Sega Master System / Mark III and Game Gear

`retrocast game.sms` (or `game.gg`) plays a Master System or Game Gear
cartridge. `sms_headless` runs one without a window, for tests. `smsrecomp`
turns one into a native program ([recompiling](../../docs/recompiling.md)).

## Status

| Part | State | Notes |
|---|---|---|
| CPU (Z80) | ✅ works | the shared Z80; passes every SingleStepTests file |
| Cartridges | ✅ works | Sega and Codemasters mappers, cartridge RAM, copier headers; Korean $A000 and MSX mappers by CRC |
| Picture (VDP) | 🟡 partial | mode 4 at 192 and 224 lines, palette changes between lines, TMS9918 Graphics I and II; no text or multicolour modes, no 240-line mode |
| Sound (PSG) | 🟡 partial | 44,100 Hz; no FM sound unit |
| Game Gear | 🟡 partial | 160x144 LCD, 12-bit palette; stereo (port $06) |
| Games | 🟡 partial | 484 of 498 Master System and 411 of 425 Game Gear titles boot ([Master System](docs/compatibility.md), [Game Gear](docs/compatibility-gg.md)) |
| Save states | ✅ works | F2, F4; cartridge RAM in `game.sms.sav` |
| Recompiler | ✅ works | 10 games match the interpreter for 3,000 frames |

No BIOS is needed.

## Playing

```
cmake -S . -B build -DSYSTEMS=mastersystem
cmake --build build --config Release
build/retrocast path/to/game.sms
```

A cartridge is recognised by its "TMR SEGA" header; one without a header
needs the `.sms` or `.gg` extension, or `--system sms` / `gg`. A Game Gear
cartridge is told apart by the `.gg` name (a `.sms` is a Master System
one), or by its header's region for other names: some games carry the
other system's region. A Master System cartridge runs in Master System
mode, as on the console.

## Controls and settings

| Console | Pad | Keyboard |
|---|---|---|
| D-pad | D-pad | arrow keys |
| Button 1, 2 | B, A | Z, X |
| Pause (Master System), Start (Game Gear) | Start | Enter |

`[mastersystem]` in `retrocast.ini` (`[gamegear]` for the Game Gear):

| Key | Values |
|---|---|
| `region` | `auto` (PAL when the name has "(Europe)"), `ntsc`, `pal`; the Game Gear is always 60 Hz |

`sms_headless game.sms` takes `--frames N`, `--play`, `--ppm FILE`,
`--wav FILE`, `--diff`, `--misses` and `--coverage`.

## Recompiling

See the [root guide](../../docs/recompiling.md). For the Master System: your
own play adds code too (`NAME.misses`). Recompiled games run no faster than
the interpreter: drawing the picture costs far more than the Z80.

## Known gaps

- Games using the FM sound unit play its PSG music only.
- The light phaser and paddles aren't there.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [tests.md](docs/tests.md) | The test suites and their latest totals |
| [compatibility.md](docs/compatibility.md) | Which games run, with their match to Emulicious |
| [compatibility-gg.md](docs/compatibility-gg.md) | The same for the Game Gear |

Tests: `python -m unittest discover -s tests/mastersystem -t .`. The boot
tests play four games from `roms/Sega - Master System - Mark III` (or
`MASTER_SYSTEM_ROMS_DIR`) and four from `roms/Sega - Game Gear` (or
`GAME_GEAR_ROMS_DIR`), and skip without them.

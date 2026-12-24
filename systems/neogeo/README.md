# Neo Geo (MVS and AES)

`retrocast mslug.zip` plays a Neo Geo MVS arcade set from its MAME zip; with
`mode = aes` it runs on the AES home console instead. `neogeo_headless` runs
one without a window, for tests. `neogeorecomp` turns one into a native
program ([recompiling](#recompiling)).

## Status

| Part | State | Notes |
|---|---|---|
| Games | ✅ works | 289 sets from MAME 0.289's `neogeo.cpp`; 278 of 282 games boot, 270 match MAME's picture at frame 1800 at 99.9%+ ([compatibility](docs/compatibility.md)) |
| Protected cartridges | ✅ works | all 93 protected and encrypted sets (CMC42/50, NEO-PCM2, SMA, PVC, the bootlegs) reach their title |
| Special inputs | 🟡 partial | V-Liner controls work on MVS. `irrmaze`, `kizuna4p` and the mahjong panels are pending. |
| CPUs | ✅ works | the 12 MHz 68000 and 4 MHz Z80 |
| Picture | ✅ works | 320×224, the LSPC line by line: sprites with shrink, chaining and auto animation, the fix layer |
| Sound | ✅ works | the YM2610 (FM, SSG, ADPCM-A and B) sample for sample with MAME's ymfm, stereo at 55,555.6 Hz |
| AES | ✅ works | the AES BIOS and the memory card; 265 of 270 comparable sets match MAME's `aes` at frame 1800 at 99.9%+ ([AES compatibility](docs/compatibility-aes.md)) |
| Settings | ✅ works | the MVS's DIP switches by MAME's names (free play, freeze, setting mode for the BIOS's menu and each game's soft DIPs); the BIOS, the console, the 68000's speed |
| Saves | ✅ works | backup RAM in `SET.nv`; save states F2, F4 in `SET.state.png` (`SET.aes.state.png` on the AES) |
| Recompiler | 🟡 partial | the fixed P ROM as C, 61-89% of 68000 clocks, lockstep clean on 12 sets; no faster than the interpreter |

## Playing

```
cmake -S . -B build -G Ninja -DSYSTEMS=neogeo
cmake --build build
build/retrocast path/to/mslug.zip
```

`neogeo.zip` (the BIOS) and any parent zip must be in the same folder. A zip
is taken for Neo Geo when it holds any cartridge chip of a set in the table,
by CRC and size.

### Loading a set

The shared loader (`core/romset.c`, also used by CPS-2) reads `SET.zip`, then
each parent's zip, ending with `neogeo.zip` for the BIOS, the Z80 BIOS, the
fix-layer BIOS and the zoom table. Chips are matched by size and CRC, so
member names don't matter. Missing chips, and chips MAME lists as undumped,
are reported with their set and region. `neogeo_rom_check FOLDER SET [BIOS]`
prints each region's size and CRC.

### Auditing a folder

```
python tools/arcade/neogeo_rom_audit.py FOLDER [--verify] [--set mslug ...]
```

It counts complete, incomplete and absent sets, lists each incomplete set's
missing chips and where else they were found, reports which BIOS options
`neogeo.zip` and `aes.zip` hold, and names zips that aren't MAME Neo Geo
sets. A set is complete when its own chips and its default BIOS are there.
`--verify` checks every member's CRC.

Regenerate the table with `python tools/arcade/neogeo_table.py path/to/neogeo.cpp mame0289`.

### The AES

`mode = aes` needs `aes.zip` beside the set (not `neogeo.zip`). The AES has
no coin slots, calendar, backup RAM or watchdog, and uses the cartridge's own
fix layer and Z80 program. Games save to the memory card, `aes.card` beside
the sets: one 2 KiB card for every game, blank at first, as in MAME. The
window title ends in `(SET - AES)`.

### The headless runner

`neogeo_headless FOLDER SET FRAMES [BIOS]` prints the final 68000 PC and frame CRC.

| Variable | Does |
|---|---|
| `NEOGEO_FRAME` | writes the last frame as PPM; `NEOGEO_EVERY=N` every Nth frame too |
| `NEOGEO_STATE_AT=F` | saves a state at frame F, runs on, loads it, reruns and fails unless the machine ends the same |
| `NEOGEO_COIN=F` | inserts a coin at frame F and presses Start a second later |
| `NEOGEO_PCM` | writes the sound as raw signed 16-bit little-endian stereo at 55,555.6 Hz |
| `NEOGEO_YMLOG` | records every YM2610 write, for replaying through another implementation |
| `NEOGEO_MODE=aes` | runs on the AES; `NEOGEO_CARD=PATH` inserts a memory card |

`python tools/arcade/neogeo_boot.py` runs every set and writes the compatibility
list; `--mame` compares the last frame with MAME's, `--aes` runs on the AES.

## Controls and settings

The CPS-2 layout: Z, X, S and A are the A, B, C and D buttons, Enter is
Start, Right Shift inserts a coin. The frontend's reset key resets the 68000,
as the board's button does.

On V-Liner, Z is Big / View Payout Table, X is Small / Bet, S is
Stop / Double Up, and A or Enter is Start / Collect. On a fresh boot,
press S at GAME CONFIG to exit. Q opens the operator menu and W clears
credit. Player 2's right shoulder sends Hopper Out, and either player's
Coin button works.

The **Neo Geo** tab in the pause menu has the BIOS, the console and the CPU
speed, then, on the MVS, the board's **DIP switches** by MAME's names. **Setting
Mode** on, then a reset, opens the BIOS's menu: there each game's own settings
(difficulty, lives, time: its soft DIPs) are changed and kept in `SET.nv`.
**Free Play** and **Freeze** take effect at once. The AES has no switches.

`[neogeo]` in `retrocast.ini`:

| Key | Values |
|---|---|
| `bios` | `default` (MAME's, `euro`), or a set's BIOS option such as `unibios40`; a wrong name lists the options |
| `mode` | `mvs`, or `aes` for the home console |
| a switch's name in lower case, `_` between words (`setting_mode`, `free_play`, `freeze`, `cabinet`, `controller`, ...) | `default`, or a choice in lower case, `-` between words (`on`, `vs-mode`, `mahjong-panel`) |
| `cpu_speed` | 100 to 400 percent: the 68000 faster, against slowdown (Metal Slug's bosses); a game timed to the CPU may run wrong, and frames no longer match MAME's (`NEOGEO_CPU_SPEED` for `neogeo_headless`) |

## Recompiling

See the [root guide](../../docs/recompiling.md). For the Neo Geo:

```
cmake -S . -B build -G Ninja -DROMS=path/to/mslug.zip
cmake --build build --target mslug mslug_headless
build/mslug_headless FOLDER mslug 3000 --diff
```

- The fixed P ROM (its first MiB) becomes C; the banked P ROM and the BIOS
  run in the interpreter.
- `AUTO_HINTS` runs the set for `AUTO_HINTS_FRAMES` with a coin at frame
  1200; the window's `NAME.misses` feeds the next build.
- `EMBED_ROM` (the default) builds the set in, BIOS included, and the AES
  BIOS too when `aes.zip` was beside it. A folder with only `aes.zip` builds
  for the AES.
- `--diff` compares with an interpreter-only machine after every frame.

Keep code images, traces, built-in sets and generated C local.

## Known gaps

- The special inputs of `irrmaze`, `kizuna4p` and the mahjong sets.
- `kof98`, `sbp`, `kof10th`, `kf2k3bl` and `kf2k3upl` aren't recompiled:
  their cartridges change what the 68000 fetches.
- Recompiled sets run no faster than interpreted ones.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [compatibility.md](docs/compatibility.md) | Each MVS set, whether it boots, and its match with MAME |
| [tests.md](docs/tests.md) | The latest total of each test suite |
| [compatibility-aes.md](docs/compatibility-aes.md) | Every set on the AES against MAME's `aes` |

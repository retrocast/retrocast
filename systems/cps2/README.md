# Capcom Play System II (CPS-2)

`retrocast ssf2.zip` plays a CPS-2 arcade game from its MAME set zip.
`cps2_headless` runs one without a window, for tests. `cps2recomp` turns one
into a native program ([recompiling](#recompiling)).

## Status

| Part | State | Notes |
|---|---|---|
| Games | ✅ works | 324 sets from MAME 0.289; 323 boot ([compatibility](docs/compatibility.md)); `gigaman2`'s MCU is undumped |
| CPUs | ✅ works | the shared 68000 and Z80; the 68000 reads the ROM for data and the decrypted stream for opcodes |
| Sound | ✅ works | the 8 MHz Z80 and QSound, stereo at about 24,038 Hz |
| Picture | ✅ works | 384×224, three scroll layers, latched palette, banked object RAM, sprite priorities, raster interrupts |
| Saves | ✅ works | EEPROM beside the set; save states F2, F4 in `SET.state.png` |
| Recompiler | ✅ works | the 68000 as C; lockstep clean on `ssf2`, `ssf2u` and the Phoenix set `ssf2ud` |

## Playing

```
cmake -S . -B build -DSYSTEMS=cps2
cmake --build build --config Release
build/retrocast path/to/ssf2.zip
```

Keep each set zip under its MAME name, so the window can tell revisions
apart, and put `qsound.zip` (`dl-1425.bin`) in the same folder.

### Loading a game

1. The loader reads the named set zip, then its parents' zips. A clone can
   be a split zip or live inside a merged parent's.
2. Each chip is matched by size and CRC, whatever its name in the zip.
   Missing or undumped chips are reported with their set and region.

| Tool | Does |
|---|---|
| `python tools/arcade/cps2_rom_audit.py FOLDER --verify` | audits a folder (`--set ID`, repeatable, for some sets) |
| `python tools/arcade/cps2_table.py path/to/cps2.cpp mame0289` | regenerates `runtime/games.c` from MAME |
| `python tools/arcade/cps2_boot.py RUNNER FOLDER` | runs every set: the compatibility list |

A [monthly MAME check](../../.github/workflows/mame-cps2.yml) reports set and
region changes against MAME's latest release.

`cps2_headless FOLDER SET_ID CYCLES`: the last argument is the time budget
in 16 MHz clocks (262 × 1024 a frame; the 68000 runs at 0.7375 of that clock,
as in MAME); without it the runner prints the loaded regions' sizes and CRCs. It
starts with a fresh EEPROM.

| Variable | Does |
|---|---|
| `CPS2_FRAME` | writes the last frame as PPM |
| `CPS2_PCM` | writes the sound as raw signed 16-bit little-endian stereo |
| `CPS2_PLAY` | `fight`: coin, start, character select and in-round input; `idle`: the same without the last input |

## Controls and settings

The CPS-1 layout ([controls](../cps1/README.md#controls-and-settings)):
Z, X, S for buttons 1-3, A, Q, W for 4-6 on six-button sets, Right Shift
inserts a coin, Enter is Start.

`cps2.ini` next to `retrocast`:

| Key | Values |
|---|---|
| `cpu_speed` | 100 to 400 percent: the 68000 faster than the real one, against slowdown (Progear's); a game timed to the CPU may run wrong (`CPS2_CPU_SPEED` for `cps2_headless`) |

## Recompiling

See the [root guide](../../docs/recompiling.md). For the CPS-2:

```
cmake -S . -B build -DROMS=path/to/ssf2.zip
cmake --build build --target ssf2 ssf2_headless
build/ssf2_headless --frames 1600 --diff
```

- The loaded ROM regions and QSound data are built in (`EMBED_ROM`); with
  it off, pass the set zip to either program.
- `AUTO_HINTS` traces scripted play; the window's `NAME.misses` (with
  `record_misses = 1`, the default) feeds the next build too.
- `--diff` compares with an interpreter-only machine every 16 scanlines and
  at scripted input changes.
- By hand: run `cps2_headless` with `CPS2_OPCODE_IMAGE=ssf2.op`,
  `CPS2_EXECUTED_PCS=ssf2.pcs` and `CPS2_PLAY=fight`, then
  `cps2recomp ssf2.op ssf2.c ssf2.pcs`.

Keep ROM-derived images, traces and generated code local.

## Known gaps

- `gigaman2` stops at loading: its MCU was never dumped.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [compatibility.md](docs/compatibility.md) | Each set, whether it boots, and its match with MAME |
| [tests.md](docs/tests.md) | The latest total of each test suite |

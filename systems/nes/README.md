# NES and Famicom Disk System

`retrocast game.nes` plays an NES or Famicom cartridge, and `game.fds` a
Famicom Disk System disk. `nes_headless` runs one without a window, for
tests. `nesrecomp` turns one into a native program
([recompiling](#recompiling)).

## Status

| Part | State | Notes |
|---|---|---|
| CPU (2A03) | ✅ works | matches nestest and SingleStepTests, every opcode, cycle by cycle |
| Picture (PPU) | ✅ works | passes the test ROMs in the [log](docs/verification-log.md) |
| Sound (APU) | ✅ works | one DMA test ROM open (`double_2007_read`) |
| Expansion sound | ✅ works | VRC6, VRC7, Sunsoft 5B, Namco 163, MMC5, FDS |
| Cartridges | 🟡 partial | 77 mappers: every licensed game but one loads ([compatibility](docs/compatibility.md)) |
| Famicom Disk System | ✅ works | needs the FDS BIOS; disk sides swap by themselves |
| TV standards | ✅ works | NTSC, PAL, Dendy |
| Saves | ✅ works | battery saves (`ROM.sav`), save states F2, F4 |
| Recompiler | ✅ works | most games above 99.5% of CPU time recompiled, identical to the interpreter |

Speed: about 33 times real time interpreted, 35 recompiled, on one desktop
core. The picture and sound chips take most of the time, so recompiling
gains little here.

## Playing

```
cmake -S . -B build -DSYSTEMS=nes
cmake --build build --config Release
build/retrocast path/to/game.nes
```

**Famicom Disk System:** `.fds` images (with or without the 16-byte header)
need the FDS BIOS (8 KB, not included): put it next to the program as
`disksys.rom`, or set `fds_bios`. When a game asks for another disk side it
is put in by itself; F6 puts in the next side by hand. What a game writes to
its disk is kept in `ROM.sav`.

## Controls and settings

| Key | Does |
|---|---|
| F6 | next disk side (FDS) |

The NES pad is A, B, Select, Start and the D-pad ([controls](../../docs/controls.md)).

`[nes]` in `retrocast.ini` (or a recompiled game's own `.ini`):

| Key | Values |
|---|---|
| `region` | `auto` (from the header), `ntsc`, `pal`, `dendy` |
| `overscan` | `1` hides the top and bottom 8 lines, as a TV did; `0` shows them |
| `overscan_sides` | `1` hides the left and right 8 columns too |
| `sprite_limit` | `1` (8 a line, as the console); `0` draws every sprite: less flicker, a few games glitch |
| `aspect` | `tv` shows 8:7 pixels on NTSC, 1.39:1 on PAL |
| `fds_bios` | the FDS BIOS: next to the program or the disk, or a full path |
| `fds_auto_disk` | `1` swaps disk sides when a game asks |

NTSC games forced to `pal` run slower but usually work; PAL-only games on
`ntsc` often freeze, as on a real NTSC console.

`nes_headless game.nes` also takes `--bios FILE` and `--disk F:S` (swap
to side S at frame F).

## Recompiling

See the [root guide](../../docs/recompiling.md). For the NES:

- **Disk games** need the BIOS: `-DROMS="Disk Game.fds" -DFDS_BIOS=path/to/disksys.rom`;
  the program carries the BIOS too. `FDS_BIOS` alone builds `build/fds`,
  which plays any `.fds` with only the BIOS recompiled.
- **Code the build didn't find** runs in the interpreter. Three ways to
  recompile it too:
  1. **Automatically** (`AUTO_HINTS`, on): the build plays each game and
     recompiles what ran. Hints land in `build/gen/<name>.toml`; copy them
     to `systems/nes/games/` to keep them.
  2. **By playing:** with `record_misses` in its `.ini`, a recompiled game
     notes what it interpreted in `<name>.misses`; the next build picks
     it up.
  3. **By hand, from a recording:**
     ```
     build/retrocast game.nes --record run.rcin
     build/nes_headless game.nes --replay run.rcin --misses --out misses.txt
     build/nesrecomp game.nes --hints systems/nes/games/game.toml --misses misses.txt --save-hints systems/nes/games/game.toml
     ```
- Hints in `systems/nes/games/<name>.toml` record the hash of the dump they
  were made for.

## Known gaps

- Oeka Kids games boot, but can't be drawn in (no tablet).
- Datach games run, but cards can't be scanned (no barcode reader).
- Many unlicensed and pirate boards are refused.
- Family BASIC doesn't reach Mesen2's picture.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result (per mapper too) |
| [tests.md](docs/tests.md) | The test suites and their latest totals |
| [compatibility.md](docs/compatibility.md) | Which games run, with their match to MesenCE |
| [milestones.md](docs/milestones.md) | How each milestone was built, M0 to M11 and the speed passes |
| [architecture.md](docs/architecture.md) | Components, CPU and bus, banked and disk code, DMA |
| [6502-traps.md](docs/6502-traps.md) | 6502 and 2A03 details that are easy to get wrong |
| [timing-constants.md](docs/timing-constants.md) | NTSC, PAL and Dendy clock and frame timing |
| [first-prototype.md](docs/first-prototype.md) | The retired first prototype and why it failed |

Tests: nestest is downloaded on first run. Recompiled games of the build get
lockstep, save-state and frame-hash tests (`tests/nes/data/frame_hashes.json`);
after an intended output change, run
`RETROCAST_UPDATE_HASHES=1 python -m unittest tests.nes.test_regression`.

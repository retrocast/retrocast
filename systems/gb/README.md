# Game Boy and Game Boy Color

`retrocast game.gb` (or `game.gbc`) plays a Game Boy or Game Boy Color
cartridge. `gb_headless` runs one without a window, for tests. `gbrecomp`
turns one into a native program ([recompiling](#recompiling)).

## Status

| Part | State | Notes |
|---|---|---|
| CPU (SM83) | ✅ works | every opcode, cycle by cycle |
| System | ✅ works | timer, interrupts, DMA, serial (no partner), speed switch |
| Picture (PPU) | ✅ works | drawn a dot at a time, with mid-line register writes; some OAM DMA and sprite timing differs from hardware |
| Sound (APU) | ✅ works | ported from SameBoy; stereo, as the headphone output |
| Game Boy Color | ✅ works | double speed, HDMA, palettes; compatibility mode for Game Boy games |
| Cartridges | 🟡 partial | ROM only, MBC1 (and multicarts), MBC2, MBC3 with clock, MBC5, MBC6, MBC7, HuC1, HuC3, TAMA5, the Pocket Camera (a stand-in picture) |
| Games | ✅ works | nearly every licensed game runs; the ones that don't use the boards above |
| Saves | ✅ works | battery RAM, MBC7 EEPROM and the MBC3 clock in `ROM.sav`; save states F2, F4 |
| Recompiler | ✅ works | matches the interpreter; code in RAM stays interpreted |

Speed: about 40 times real time (23 for a double-speed Color game),
recompiled or not: the picture and sound hardware, stepped every cycle,
take most of the time.

## Playing

```
cmake -S . -B build -DSYSTEMS=gb
cmake --build build --config Release
build/retrocast path/to/game.gb
```

A game whose header asks for the Color runs as a Color game; any other runs
as on the original Game Boy. No Nintendo boot ROM is used.

- **MBC7** games (tilt): the arrow keys, D-pad or left stick tilt in four
  directions.
- **MBC3's clock** is saved with the RAM and moves on while the program is
  closed.

## Controls and settings

The Game Boy pad is A, B, Select, Start and the D-pad ([controls](../../docs/controls.md)).

`[gb]` in `retrocast.ini` (or a recompiled game's own `.ini`):

| Key | Values |
|---|---|
| `palette` | `green` (the original screen's tint), `gray`; Color games bring their own colours |
| `model` | `auto`, `dmg`, `cgb` (a Game Boy game in the Color's compatibility mode, with the palette its boot ROM would pick), `cgb-e` (the late CGB's timer edge) |

`gb_headless game.gb` takes `--frames N`, `--play` (scripted input),
`--pgm FILE` or `--ppm FILE` (the last frame), `--wav FILE`,
`--state-at F FILE`, `--load-state FILE`, `--misses FILE`, `--diff`,
`--coverage` and `--model dmg|cgb|cgb0|agb|dmg0|mgb|sgb|sgb2` (the boot state
of that model; no Super Game Boy features). Test ROMs that report on the
serial port or in cartridge RAM print `result: passed`.

## Recompiling

See the [root guide](../../docs/recompiling.md). For the Game Boy:

- Code in RAM (HRAM DMA routines, some games' WRAM code) always runs in the
  interpreter.
- **By playing:** with `record_misses` (on by default), a recompiled game
  notes the ROM code it interpreted in `<name>.misses` when you close it;
  the next build recompiles it.
- **By hand:** `systems/gb/games/<name>.toml`, read by the build:
  ```
  rom_fnv1a = "1A2B3C4D"        # the dump it was made for (warns if another)
  entries = [0x0150]            # code in bank 0, $0000-$3FFF
  banked = [[3, 0x4100]]        # [ROM bank, address $0000-$7FFF] of code
  data = [[3, 0x5000, 0x5100]]  # [ROM bank, first, end) never decoded as code
  ```
  A wrong hint costs coverage, never correctness.

## Known gaps

- In compatibility mode, the palettes picked by holding buttons at power-on
  aren't there.
- No link cable, infrared or Super Game Boy features.
- Net de Get (MBC6) runs in the interpreter. Flash operations complete immediately.
  The Mobile Adapter connection is unavailable.
- The Pocket Camera shows only a stand-in gradient.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [tests.md](docs/tests.md) | The test suites, their latest totals and references |
| [compatibility.md](docs/compatibility.md) | Which games run, with their match to SameBoy |
| [milestones.md](docs/milestones.md) | How each milestone was built, G1 to G6 |
| [architecture.md](docs/architecture.md) | Components, timing, models, recompiled regions |

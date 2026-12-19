# Sega Genesis / Mega Drive

`retrocast game.md` plays a Genesis cartridge. `genesis_headless` runs one
without a window, for tests. `genesisrecomp` turns one into a native program
([recompiling](../../docs/recompiling.md)).

## Status

| Part | State | Notes |
|---|---|---|
| 68000 | ✅ works | passes SingleStepTests m68000, all 127 families, bus clocks included |
| Z80 (sound CPU) | ✅ works | passes every SingleStepTests z80 file |
| Cartridges | ✅ works | battery RAM, serial EEPROM (Codemasters' included), SSF2 and Radica banking, TMSS; 1,556 of 1,566 licensed games start |
| Picture (VDP) | 🟡 partial | planes, window, sprites, shadow/highlight, DMA, mid-line palette, backdrop and scroll changes, interlace mode 2 (the current field only), slot-timed FIFO and DMA, the sprite attribute cache |
| Sound (YM2612, PSG) | 🟡 partial | stereo at 53,267 Hz with SSG-EG, CSM, the busy flag, the DAC ladder and the Model 1 filter; the mix isn't compared with a reference |
| Controllers | ✅ works | 3- and 6-button pads, two players |
| Saves | ✅ works | battery saves (`ROM.sav`), save states F2, F4 |
| Recompiler | ✅ works | 68000 only; 8 games match the interpreter for 3,000 frames |

No BIOS is needed. The region comes from the game's header: the Americas
when allowed, else Japan, else Europe at 50 Hz.

## Playing

```
cmake -S . -B build -DSYSTEMS=genesis
cmake --build build --config Release
build/retrocast path/to/game.md
```

## Controls and settings

| Genesis | Pad | Keyboard |
|---|---|---|
| D-pad | D-pad | arrow keys |
| A, B, C | West, South, East | A, Z, X |
| X, Y, Z | left shoulder, North, right shoulder | Q, S, W |
| Start | Start | Enter |
| Mode | Back | Right Shift |

`[genesis]` in `retrocast.ini`:

| Key | Values |
|---|---|
| `pad` | `6` (six-button, default), `3` (a few early games misread a six-button pad) |
| `cpu_speed` | `100` to `400`: the 68000 in percent of its 7.67 MHz. Above 100, less slowdown; a game timed to the CPU may run wrong |

`genesis_headless game.md` runs without a window (`GENESIS_CPU_SPEED` sets
the CPU speed); `tools/reference/genesis_sheet.py` makes a contact sheet of many games.

## Recompiling

See the [root guide](../../docs/recompiling.md). For the Genesis: only the
68000 code is recompiled; the Z80 runs its sound driver from RAM, so it stays
interpreted. Your own play adds code too (`NAME.misses`). The speed gain is
small for now: the sound chips and the Z80 take most of the time.

## Known gaps

- Whole-plane scroll and the sprites are read once per line, so a change to
  them in the middle of a line shows from the next one.
- No Sega CD or 32X.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [tests.md](docs/tests.md) | The test suites and their latest totals |
| [compatibility.md](docs/compatibility.md) | Which games run, with their match to BlastEm |
| [hardware.md](docs/hardware.md) | Clocks, memory maps, interrupts, the VDP: the facts the emulation builds on |

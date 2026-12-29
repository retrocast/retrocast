# Sega Genesis / Mega Drive

`retrocast game.md` plays a Genesis cartridge, `retrocast game.cue` or `game.chd` a
Mega CD (Sega CD) disc. `genesis_headless` runs one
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
| Mega CD / Sega CD | 🟡 partial | its 68000, word RAM in both modes, rotation and scaling, the drive, CD audio, the PCM chip, backup RAM; needs your BIOS; 25 discs tried, all start; its code runs interpreted |
| Recompiler | ✅ works | cartridges, 68000 only; 8 games match the interpreter for 3,000 frames |

Cartridges need no BIOS. Their region comes from the game's header: the Americas
when allowed, else Japan, else Europe at 50 Hz. A disc's region is its own.

## Playing

```
cmake -S . -B build -G Ninja -DSYSTEMS=genesis
cmake --build build
build/retrocast path/to/game.md
```

A Mega CD game is a `.cue` sheet with its `.bin` files beside it, or a `.chd` image (not in a ZIP). It starts from the
console's BIOS, which is not included: put your own dump, 128 KB, of a console of the disc's region beside the game or
`retrocast`, named as below, or set its path. Any model's works. At the BIOS's screen, press Start.

| The disc's region | BIOS file | Setting |
|---|---|---|
| USA | `bios_CD_U.bin` | `bios_us` |
| Europe | `bios_CD_E.bin` | `bios_eu` |
| Japan | `bios_CD_J.bin` | `bios_jp` |

Games save to the console's backup RAM, `game.cue.sav` or `game.chd.sav`. In the browser page, pick the `.cue` with all its
`.bin` files, or the `.chd`, and the BIOS (whatever its name) together.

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
| `bios_us`, `bios_eu`, `bios_jp` | the Mega CD BIOS of each region: a file beside the game or the program, or a full path |

`genesis_headless game.md` runs without a window (`GENESIS_CPU_SPEED` sets
the CPU speed); `tools/reference/genesis_sheet.py` makes a contact sheet of many games,
`tools/reference/genesis_cd_sheet.py` one of Mega CD discs beside Genesis Plus GX.

## Recompiling

See the [root guide](../../docs/recompiling.md). For the Genesis: only the
68000 code is recompiled; the Z80 runs its sound driver from RAM, so it stays
interpreted. Your own play adds code too (`NAME.misses`). The speed gain is
small for now: the sound chips and the Z80 take most of the time.

## Known gaps

- Whole-plane scroll and the sprites are read once per line, so a change to
  them in the middle of a line shows from the next one.
- Mega CD: no RAM cartridge, no CD+G graphics, no music CDs (a disc must be a game).
- No 32X, nor the Mega CD games that need one.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [tests.md](docs/tests.md) | The test suites and their latest totals |
| [compatibility.md](docs/compatibility.md) | Which games run, with their match to BlastEm |
| [hardware.md](docs/hardware.md) | Clocks, memory maps, interrupts, the VDP: the facts the emulation builds on |

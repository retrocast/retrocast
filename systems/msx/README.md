# MSX1

`retrocast game.rom` plays an MSX1 cartridge; `msx_headless game.rom
--bios msx.rom` runs one without a window, for tests and scripts. The
system is built a phase at a time
([#70](https://github.com/retrocast/retrocast/issues/70)): there are no
save states yet, and it is not in the default `SYSTEMS`.

## Status

| Part | State | Notes |
|---|---|---|
| CPU (Z80) | ✅ works | the shared Z80; passes every SingleStepTests file, ZEXDOC and ZEXALL |
| Memory | ✅ works | 64 KB RAM in slot 3, the BIOS in slot 0 (C-BIOS tested), the cartridge in slot 1 |
| Cartridges | ✅ works | plain (up to 64 KB), Konami, Konami SCC, ASCII 8 and ASCII 16, guessed as openMSX does |
| Picture (TMS9918A) | 🟡 partial | the shared chip (`core/devices`); the 4K VRAM mode's remap not modelled |
| Sound (AY-3-8910, SCC) | 🟡 partial | the PSG (`core/audio`) and Konami's SCC; no key click or SCC deformation |
| Input | 🟡 partial | two joysticks; pad 1 also presses the cursor keys and a few others |
| Games | 🟡 partial | checked against openMSX: [tests.md](docs/tests.md) |
| Special mappers, cartridge SRAM | ❌ missing | R-Type, Cross Blaim, Game Master 2, Koei and the ASCII boards' battery RAM |
| MSX2 | ❌ missing | |
| Recompiler | ✅ works | `msxrecomp`: the cartridge's code to C, by address and bank, checked in lockstep with the interpreter; the BIOS stays interpreted |
| Window | ✅ works | in `retrocast`: the picture, sound, two joysticks, keys typed from the keyboard |
| Save states | ❌ missing | P6 |

The MSX needs a BIOS of 32 KB, or C-BIOS (free: its main ROM, or main and
logo joined to 48 KB). retrocast includes none.

## Playing

```
cmake -S . -B build -DSYSTEMS=msx
cmake --build build --config Release
build/retrocast path/to/game.rom
build/msx_headless path/to/game.rom --bios cbios.rom --frames 600 --ppm out.ppm
```

`retrocast` finds the BIOS by the `bios` setting in `[msx]` in
`retrocast.ini`: a file name next to the program or the game (`msx.rom`
unless set), or a full path. `region` is `auto`, `ntsc` or `pal`.

`msx_headless` takes `--bios FILE`, `--frames N`, `--play` (scripted
button presses), `--ppm FILE` (the last frame), `--wav FILE`, `--pal` /
`--ntsc` (PAL when the file name has "(Europe"), `--ram FILE` (the RAM's
bytes at power-on, for comparisons), `--vram FILE` (VRAM and the VDP's
registers at the end) and `--cpm` (runs a CP/M `.COM` program, such as
ZEXALL, printing what it prints). A `.rom`, `.mx1` or `.mx2` file is an
MSX cartridge.

The pad is joystick 1 and also the cursor keys; B is Space and trigger A,
A is M and trigger B, Start F1, Select F5, X Return, Y Esc. Pad 2 is
joystick 2. In `retrocast`, the keyboard's letters, digits, Space, Return,
Esc, Backspace, `-`, `,` and `.` type on the MSX's, one key at a time.

## Recompiling

`msxrecomp game.rom -o game.c [--misses trace]` turns the cartridge's
code into C; `msx_headless game.rom --bios BIOS --frames 1800 --play
--misses trace` gives it the code a play reached, by address and bank.
CMake's `msx_recompile(NAME ROM)` does both (the trace with `MSX_BIOS`)
and builds `NAME_headless`; `NAME_headless game.rom --bios BIOS --diff
--coverage` runs it beside the interpreter, comparing after every frame.
(`-DROMS` doesn't take MSX games yet: P7.)

## Known gaps

- Shift, Ctrl, Graph and the other symbols can't be typed yet, nor two keys
  together; typed keys aren't kept in recordings (`--record`).

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [tests.md](docs/tests.md) | The test suites and their latest totals |

Tests: `python -m unittest discover -s tests/msx -t .`. The boot test plays
three games from `roms/Microsoft - MSX` (or `MSX_ROMS_DIR`) with the BIOS
in `MSX_BIOS`; ZEXDOC and ZEXALL run from `ZEXALL_DIR`; each skips without
its files.

# Sega SG-1000, ColecoVision and MSX1

`sg_headless game.sg` runs an SG-1000 or SC-3000 cartridge without a
window, for tests and scripts; `sg_headless game.col --bios coleco.rom` a
ColecoVision cartridge; `sg_headless game.rom --bios msx.rom` an MSX1
cartridge. The system is built a phase at a time
([#70](https://github.com/retrocast/retrocast/issues/70)): there is no
window program, recompiler or save state yet, and it is not in the default
`SYSTEMS`.

## Status

| Part | State | Notes |
|---|---|---|
| CPU (Z80) | ✅ works | the shared Z80; passes every SingleStepTests file |
| SG-1000 cartridges | ✅ works | up to 48 KB; the RAM of The Castle, Othello and the Taiwanese RAM adapters, by CRC |
| ColecoVision | ✅ works | its BIOS, cartridges up to 32 KB, Lord of the Dungeon's RAM, both controllers (keypad and joystick), the NMI |
| Picture (TMS9918A) | 🟡 partial | Graphics I and II, multicolour, text, 32 sprites 4 to a line; VRAM access timing not modelled |
| Sound (SN76489) | 🟡 partial | 44,100 Hz, mono; Sega's noise register, not TI's |
| Games | 🟡 partial | checked against Emulicious (SG-1000) and Gearcoleco (ColecoVision): [tests.md](docs/tests.md) |
| SC-3000 keyboard, Terebi Oekaki tablet | ❌ missing | |
| ColecoVision MegaCart (over 32 KB), Super Game Module | ❌ missing | no cartridge of the No-Intro set needs them |
| MSX1 | ✅ works | 64 KB RAM in slot 3, the BIOS in slot 0 (C-BIOS tested), cartridges in slot 1: plain, Konami, Konami SCC, ASCII 8 and 16 |
| Sound (AY-3-8910, SCC) | 🟡 partial | the MSX's PSG (`core/audio`) and Konami's SCC; no key click or SCC deformation |
| MSX special mappers, cartridge SRAM | ❌ missing | R-Type, Cross Blaim, Game Master 2, Koei and the ASCII boards' battery RAM |
| Window, save states, recompiler | ❌ missing | P4-P6 |

The SG-1000 needs no BIOS. The ColecoVision needs its own (8 KB), the MSX
one of 32 KB (or C-BIOS, free: its main ROM, or main and logo joined to
48 KB). retrocast includes none.

## Playing

```
cmake -S . -B build -DSYSTEMS=sg1000
cmake --build build --config Release
build/sg_headless path/to/game.sg --frames 600 --ppm out.ppm
```

`sg_headless` takes `--frames N`, `--play` (scripted button presses),
`--ppm FILE` (the last frame), `--wav FILE`, `--pal` / `--ntsc` (PAL
when the file name has "(Europe"), `--bios FILE` (the ColecoVision's) and
`--ram FILE` (the RAM's bytes at power-on, for comparisons), `--vram FILE`
(VRAM and the VDP's registers at the end) and `--cpm` (runs a CP/M `.COM`
program, such as ZEXALL, printing what it prints). A `.col` file,
or one starting with $AA55 or $55AA, runs as a ColecoVision cartridge; a `.rom`, `.mx1` or `.mx2` file as an MSX
one, its mapper guessed as openMSX does.

On the ColecoVision, the pad's B and A are the controller's left and right
buttons; Start, Select, X, Y, L and R are the keypad's 1, 2, 3, 4, * and #.

On the MSX, the pad is joystick 1 and also the cursor keys; B is Space and
trigger A, A is M and trigger B, Start F1, Select F5, X Return, Y Esc. Pad 2
is joystick 2.

## Known gaps

- SC-3000 programs (BASIC, the Chuugaku series) wait for a keyboard that is
  not there.
- A game that writes VRAM faster than the chip allows draws cleanly here;
  on a console the bytes are lost (Arno Dash v1.00).
- MSX games that use the keyboard beyond these keys can't be played yet (P5).
- The ColecoVision's keypad keys 5 to 0 have no button yet (P5 brings the
  window and its input).

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [tests.md](docs/tests.md) | The test suites and their latest totals |

Tests: `python -m unittest discover -s tests/sg1000 -t .`. The boot tests
play four games from `roms/Sega - SG-1000` (or `SG1000_ROMS_DIR`) and three
from `roms/Coleco - ColecoVision` (or `COLECO_ROMS_DIR`, with the BIOS), and
skip without them.

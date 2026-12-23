# Nintendo 64

Work in progress ([#75](https://github.com/retrocast/retrocast/issues/75)): not
in the default `SYSTEMS` or the release yet. How it will work:
[approach](docs/approach.md); what comes next: [roadmap](docs/roadmap.md).

## Status

| Part | State | Notes |
|---|---|---|
| CPU (VR4300) | ✅ interpreter | MIPS III, COP0 with the TLB, COP1, both caches, the pipeline's timing; [tests](docs/tests.md) |
| RSP | ✅ interpreter, recompiler | scalar and vector units, DMA, the pipeline's timing |
| RDP | ✅ software renderer | the same pixels as angrylion's renderer, a few rare cases aside; drawn on up to 8 threads; timed after a console's measured rectangles |
| Machine (PI, SI, VI, AI, boot) | 🟡 in progress | boots through the game's own IPL3, no PIF ROM; the VI's filters done; the save chips and player 1's Controller Pak |
| Recompiler | ✅ CPU code and RSP microcode | traced code, one C function per region, run only while RAM (or IMEM) holds the same words; `-DROMS` builds a game |
| Window | ✅ `retrocast` plays it | four pads, 48 kHz sound, saves beside the ROM; built only with `-DSYSTEMS=n64` for now |
| Save states | ✅ works | F2 and F4 in `retrocast`, the same bytes from every compiler; 13 MB each |

## Playing

`retrocast game.z64` (also `.v64` and `.n64`, any byte order).

| Pad | Keyboard | Is |
|---|---|---|
| Left stick, D-pad | Arrows | the stick (the D-pad with `arrows = dpad`) |
| South, West | Z, A | A, B |
| Left shoulder, right shoulder | Q, W | Z, R |
| Back, Start | Right Shift, Enter | L, Start |
| Right stick | I, K, J, L | C up, down, left, right |

- **Settings** (in the menu):
  - `arrows` (at once): `stick`, or `dpad` for games that play with the D-pad,
    such as Kirby 64. A gamepad's left stick is always the stick.
  - `resolution` (when the game is opened again): `1x`, the console's, or `2x`
    or `4x`, which draw edges and distant things finer. The game itself, its saves
    and its recordings are the same with all; 2D pictures and text keep the
    console's pixels. The graphics card does it (`gpu_driver` picks the API);
    `4x` wants one of its own, not one built into the processor. Without a card
    the processor does `2x`, and with four cores or fewer that slows heavier games down.
    In the browser page the card needs WebGPU.
- **Saves:** `ROM.sav` holds the cartridge's EEPROM, SRAM or FlashRAM, and
  `ROM.pak` player 1's Controller Pak, both written on quitting if the game
  changed them. The chip is known by the game's ID; homebrew names it in its
  header. A save state holds both too, so loading one brings them back as
  they were.

## Recompiling

See the [root guide](../../docs/recompiling.md). For the Nintendo 64:

- Games load their code into RAM, so it is not looked for in the ROM: the
  code comes from traces, with its words as RAM held them. `AUTO_HINTS`
  plays the game with scripted input and traces that; without it nothing is
  recompiled until you play.
- Your own play adds code (`NAME.misses` next to the program, written on
  quitting): build again to recompile it.
- The RSP's microcode is traced and recompiled with the CPU's code. The
  picture (the RDP and the VI) takes the same time as in the interpreter.

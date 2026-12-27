# Nintendo 64

`retrocast game.z64` plays a Nintendo 64 cartridge; `n64_headless game.z64
--frames 600 --ppm out.ppm` runs one without a window, for tests and scripts.
Every game tested: [compatibility](docs/compatibility.md).

## Status

| Part | State | Notes |
|---|---|---|
| CPU (VR4300) | ✅ works | `cpu/vr4300`: MIPS III, COP0 with the TLB, COP1, both caches, the pipeline's timing; [tests](docs/tests.md) |
| RSP | ✅ works | scalar and vector units, DMA, the pipeline's timing; any microcode |
| Picture (RDP and VI) | ✅ works | drawn on the processor, on up to 8 threads: the same pixels as angrylion's renderer, a few rare cases aside; the VI's filters |
| Cartridges | ✅ works | started by the game's own boot code, no BIOS; NTSC and PAL; EEPROM, SRAM, FlashRAM |
| Pads | 🟡 partial | four pads, a Controller Pak for player 1; no Rumble Pak or Transfer Pak |
| Recompiler | ✅ works | `n64recomp`: the CPU code and RSP microcode a traced run executed, one C function per region, run only while RAM (or IMEM) holds the same words, checked in lockstep with the interpreter |
| Window | ✅ works | in `retrocast`: 48 kHz stereo, saves beside the ROM, the picture at 1x, 2x or 4x |
| Save states | ✅ works | in `retrocast`, the same bytes from every compiler; 13 MB each |

## Playing

```
cmake -S . -B build -G Ninja -DSYSTEMS=n64
cmake --build build
build/retrocast path/to/game.z64
```

`.z64`, `.v64` and `.n64`, any byte order. It is the heaviest system here: on
a desktop computer it has room to spare. On a slow one, and in the browser page, the
heaviest scenes may need `graphics` set to `fast`.

## Controls and settings

| Pad | Keyboard | Is |
|---|---|---|
| Left stick, D-pad | Arrows | the stick; the D-pad in games that need it (`arrows`) |
| South, West | Z, A | A, B |
| Left shoulder, right shoulder | Q, W | Z, R |
| Back, Start | Right Shift, Enter | L, Start |
| Right stick | I, K, J, L | C up, down, left, right |

- **Settings** (in the menu):
  - `arrows` (at once): `auto`, the D-pad for the games known not to answer the
    stick, such as Kirby 64, and the stick for the rest; or always `stick` or
    `dpad`. A gamepad's left stick is always the stick.
  - `resolution` (when the game is opened again): `1x`, the console's, or `2x`
    or `4x`, which draw edges and distant things finer. The game itself, its saves
    and its recordings are the same with all; 2D pictures and text keep the
    console's pixels. The graphics card does it (`gpu_driver` picks the API);
    `4x` wants one of its own, not one built into the processor. Without a card
    the processor does `2x`, and with four cores or fewer that slows heavier games down.
    In the browser page the card needs WebGPU.
  - `graphics` (when the game is opened again): `accurate`, or `fast`, which lets the
    graphics card draw a game's triangles its own way. That is far less work for a phone
    or a slow computer, at `4x` too, but edges are sharper, thin rain and stars brighter,
    and in the browser page some lights have no halo. Over 390 games have it, those whose
    pictures were compared; the title then says `N64, fast`. Others stay accurate, and
    so does a computer without a graphics card for it (WebGL 2 in the browser page).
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

## Known gaps

- No Rumble Pak, Transfer Pak, mouse or 64DD, and only player 1 has a Controller Pak ([roadmap](docs/roadmap.md)).
- The browser page is slower than the program ([roadmap](docs/roadmap.md)).

## Docs

| File | Content |
|---|---|
| [approach](docs/approach.md) | how its code is found, recompiled and checked |
| [renderer](docs/renderer.md) | the picture at 2x and 4x, on the graphics card |
| [compatibility](docs/compatibility.md) | every game tested |
| [tests](docs/tests.md), [verification log](docs/verification-log.md) | the test suites, and how each change was checked |
| [roadmap](docs/roadmap.md) | what remains |

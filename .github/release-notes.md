retrocast is a static recompiler for retro consoles and arcade boards: it translates a game's machine code into C and builds it into a native program, with a small runtime per system and an SDL3 window, sound and gamepads. Recompiled games are checked cycle by cycle against a built-in reference interpreter.

Systems: NES and Famicom Disk System (6502), Game Boy and Game Boy Color (SM83), Genesis / Mega Drive (68000 and Z80), Atari 2600 (6507), Master System / Mark III and Game Gear (Z80), Capcom Play System I (68000 and Z80), Capcom Play System II (68000 and Z80), Neo Geo MVS and AES (68000 and Z80), PC Engine / TurboGrafx-16 HuCards (HuC6280), and Atari 7800 and 5200 (6502).

In the window, Esc (or Select+Start on a gamepad) pauses the game and opens a menu: save and load state, reset, quit, the system's and the window's settings, and the controls, saved to the `.ini` at once. The Controls tab sets each button's key and gamepad button for each player, with the console's pad and yours drawn and joined at the picked button.

No games are included: bring your own legally dumped ROMs and disk images (disk games also need the FDS BIOS, Atari 5200 games the console's BIOS; Game Boy games need no BIOS). CPS-1 games are MAME / FBNeo ZIPs matched by chip CRC. CPS-2 uses named MAME set ZIPs and any required parent ZIPs. QSound games on both boards need `qsound.zip`.

## Downloads

Windows (x64, arm64), Linux (x64, arm64; glibc 2.35+), macOS (Apple Silicon: `macos-arm64`; Intel: `macos-x64`). Each archive has:

- `retrocast` runs the systems with SDL support. It identifies the system from the file, with `--system` available for manual selection.
- `retrocast_headless` is `retrocast` without a window (and without SDL), for every system: frames to run, a recording to replay or the system's scripted play (`--play`, `--press`), the last picture (`--ppm`), the sound (`--wav`), settings (`--set`) and states (`--load`, `--save`).
- one headless program (`*_headless`: the game without a window, for scripts and checks) and one recompiler (`*recomp`: the game to C) per system; each prints its options when run without arguments:

| System | Headless | Recompiler |
|---|---|---|
| NES, Famicom Disk System | `nes_headless` | `nesrecomp` |
| Game Boy, Game Boy Color | `gb_headless` | `gbrecomp` |
| Genesis / Mega Drive | `genesis_headless` | `genesisrecomp` |
| Atari 2600 | `atari2600_headless` | `atari2600recomp` |
| Master System, Game Gear | `sms_headless` | `smsrecomp` |
| CPS-1 | `cps1_headless` | `cps1recomp` |
| CPS-2 | `cps2_headless` | `cps2recomp` |
| Neo Geo MVS and AES | `neogeo_headless` | `neogeorecomp` |
| PC Engine / TurboGrafx-16 | `pce_headless` | `pcerecomp` |
| Atari 7800 | `atari7800_headless` | `atari7800recomp` |
| Atari 5200 | `atari5200_headless` | `atari5200recomp` |

- `kit/`: recompiles your own ROMs into native programs with only CMake and a C compiler installed (SDL3 comes prebuilt)

`README.txt` in the archive explains how to play and how to recompile. macOS builds are unsigned: run `xattr -dr com.apple.quarantine retrocast-*` once after unpacking.

**Do not share recompiled programs: they contain the game.**

Supported games and known limitations: [NES](https://github.com/retrocast/retrocast/blob/main/systems/nes/docs/compatibility.md), [Game Boy](https://github.com/retrocast/retrocast/blob/main/systems/gb/README.md#known-gaps), [Genesis](https://github.com/retrocast/retrocast/blob/main/systems/genesis/README.md#status), [Atari 2600](https://github.com/retrocast/retrocast/blob/main/systems/atari2600/README.md#status), [Master System and Game Gear](https://github.com/retrocast/retrocast/blob/main/systems/mastersystem/README.md#status), [CPS-1](https://github.com/retrocast/retrocast/blob/main/systems/cps1/README.md#status), [CPS-2](https://github.com/retrocast/retrocast/blob/main/systems/cps2/README.md#status), [Neo Geo](https://github.com/retrocast/retrocast/blob/main/systems/neogeo/README.md#status), [PC Engine](https://github.com/retrocast/retrocast/blob/main/systems/pce/README.md#status), [Atari 7800](https://github.com/retrocast/retrocast/blob/main/systems/atari7800/README.md#status), [Atari 5200](https://github.com/retrocast/retrocast/blob/main/systems/atari5200/README.md#status).

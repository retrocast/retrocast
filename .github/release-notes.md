retrocast is a static recompiler for retro consoles and arcade boards: it translates a game's machine code into C and builds it into a native program, with a small runtime per system and an SDL3 window, sound and gamepads. Recompiled games are checked cycle by cycle against a built-in reference interpreter.

Systems: NES and Famicom Disk System (6502), Game Boy and Game Boy Color (SM83), Genesis / Mega Drive (68000 and Z80), Atari 2600 (6507), Master System / Mark III and Game Gear (Z80), Capcom Play System I (68000 and Z80), Capcom Play System II (68000 and Z80), Neo Geo MVS and AES (68000 and Z80), PC Engine / TurboGrafx-16 HuCards (HuC6280), Atari 7800 and 5200 (6502), SG-1000 / SC-3000 and ColecoVision (Z80), MSX1 (Z80), Super Nintendo / Super Famicom (65816 and SPC700), and Nintendo 64 (VR4300 and RSP).

Double-click `retrocast` to open the start screen: Open game..., your recent games, and Settings for every system. A game can also be dropped on the window, even while another plays, and when a file's bytes don't tell the system, retrocast asks which. In a game, Esc (or Select+Start on a gamepad) opens the menu: save and load state, reset, open another game, quit, the system's settings, the controls and the video settings, by keys, gamepad or mouse. A video setting there applies to that system only; "Global (…)" means it follows the start screen's Settings. Changes are saved to `retrocast.ini` at once.

No games are included: bring your own legally dumped ROMs and disk images (disk games also need the FDS BIOS, Atari 5200 and ColecoVision games the console's BIOS, MSX games an MSX BIOS such as the free C-BIOS, PC Engine CD games a System Card, Super Nintendo DSP-1 games the DSP-1 firmware; Game Boy games need no BIOS). CPS-1 games are MAME / FBNeo ZIPs matched by chip CRC. CPS-2 uses named MAME set ZIPs and any required parent ZIPs. QSound games on both boards need `qsound.zip`.

## Downloads

The `-web` archive is the browser page, for any web server (`README-web.txt`). The others: Windows (x64, arm64), Linux (x64, arm64; glibc 2.35+), macOS (Apple Silicon: `macos-arm64`; Intel: `macos-x64`). Each archive has:

- `retrocast` plays a game of any system. It identifies the system from the file, with `--system` available for manual selection.
- `retrocast --headless` runs it without a window, for scripts: frames to run, a recording to replay or the system's scripted play (`--play`, `--press`), the last picture (`--ppm`), the sound (`--wav`), settings (`--set`) and states (`--load`, `--save`).
- `recompilers/`: one recompiler per system (the game to C; the kit builds and runs its own, these are for running by hand); each prints its options when run without arguments:

| System | Recompiler |
|---|---|
| NES, Famicom Disk System | `nesrecomp` |
| Game Boy, Game Boy Color | `gbrecomp` |
| Genesis / Mega Drive | `genesisrecomp` |
| Atari 2600 | `atari2600recomp` |
| Master System, Game Gear | `smsrecomp` |
| CPS-1 | `cps1recomp` |
| CPS-2 | `cps2recomp` |
| Neo Geo MVS and AES | `neogeorecomp` |
| PC Engine / TurboGrafx-16 | `pcerecomp` |
| Atari 7800 | `atari7800recomp` |
| Atari 5200 | `atari5200recomp` |
| SG-1000, ColecoVision | `sgrecomp` |
| MSX | `msxrecomp` |
| Super Nintendo | `snesrecomp` |
| Nintendo 64 | `n64recomp` |

- `kit/`: recompiles your own ROMs into native programs with only CMake and a C compiler installed (SDL3 comes prebuilt)
- `portable.txt`: while it's beside `retrocast`, the settings (`retrocast.ini`) and recent games stay in that folder; delete it to keep them in your user folder instead (Windows `%APPDATA%\retrocast`, macOS `~/Library/Application Support/retrocast`, Linux `~/.local/share/retrocast`).

`README.txt` in the archive explains how to play and how to recompile. macOS builds are unsigned: run `xattr -dr com.apple.quarantine retrocast-*` once after unpacking.

**Save states may not load in a later version:** when what a system's state holds changes, older ones are refused. The game's own saves (battery, EEPROM, memory card) are separate files and are kept.

**Do not share recompiled programs: they contain the game.**

Supported games, each tested and compared with a reference emulator: [NES](https://github.com/retrocast/retrocast/blob/main/systems/nes/docs/compatibility.md), [Game Boy](https://github.com/retrocast/retrocast/blob/main/systems/gb/docs/compatibility.md), [Genesis](https://github.com/retrocast/retrocast/blob/main/systems/genesis/docs/compatibility.md), [Atari 2600](https://github.com/retrocast/retrocast/blob/main/systems/atari2600/docs/compatibility.md), [Master System](https://github.com/retrocast/retrocast/blob/main/systems/mastersystem/docs/compatibility.md), [Game Gear](https://github.com/retrocast/retrocast/blob/main/systems/mastersystem/docs/compatibility-gg.md), [CPS-1](https://github.com/retrocast/retrocast/blob/main/systems/cps1/docs/compatibility.md), [CPS-2](https://github.com/retrocast/retrocast/blob/main/systems/cps2/docs/compatibility.md), [Neo Geo](https://github.com/retrocast/retrocast/blob/main/systems/neogeo/docs/compatibility.md), [PC Engine](https://github.com/retrocast/retrocast/blob/main/systems/pce/docs/compatibility.md), [Atari 7800](https://github.com/retrocast/retrocast/blob/main/systems/atari7800/docs/compatibility.md), [Atari 5200](https://github.com/retrocast/retrocast/blob/main/systems/atari5200/docs/compatibility.md), [SG-1000](https://github.com/retrocast/retrocast/blob/main/systems/sg1000/docs/compatibility.md), [ColecoVision](https://github.com/retrocast/retrocast/blob/main/systems/sg1000/docs/compatibility-coleco.md), [MSX](https://github.com/retrocast/retrocast/blob/main/systems/msx/docs/compatibility.md), [Super Nintendo](https://github.com/retrocast/retrocast/blob/main/systems/snes/docs/compatibility.md), [Nintendo 64](https://github.com/retrocast/retrocast/blob/main/systems/n64/docs/compatibility.md). Also on the [site](https://retrocast.github.io/).

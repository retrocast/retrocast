<img src="core/frontend/icon/retrocast-256.png" alt="" width="96" align="right">

# retrocast

[![ci](https://github.com/retrocast/retrocast/actions/workflows/ci.yml/badge.svg)](https://github.com/retrocast/retrocast/actions/workflows/ci.yml)

<p align="center">
  <a href="https://retrocast.github.io/play/"><img src="https://img.shields.io/badge/%E2%96%B6%20%20Play%20retrocast%20in%20your%20browser-6a48f5?style=for-the-badge" alt="Play retrocast in your browser" height="44"></a><br>
  <sub>Nothing to install, works on phones too. Open your own game, or try the free one on the page.</sub>
</p>

retrocast plays retro console and arcade games, and can **recompile** a game
into a native program: its CPU code becomes C, compiled with the hardware
around it. A recompiled game can run side by side with the interpreter, and
every game tested that way so far matches it instruction for instruction.

A hobby, open-source project, built for the challenge. Bring your own games.

**Website:** [retrocast.github.io](https://retrocast.github.io/): downloads, and every game tested with its title screen.

**In a browser:** [retrocast.github.io/play](https://retrocast.github.io/play/) plays every system; your games stay on your device. To [build the page](docs/building.md#for-a-browser) yourself, or host it, see the guide.

## Systems

| System | Plays | Details |
|---|---|---|
| NES, Famicom Disk System | most mappers, FDS, NTSC, PAL, Dendy | [README](systems/nes/README.md) |
| Game Boy, Game Boy Color | MBC1 to MBC7, HuC1, HuC3, TAMA5, the Pocket Camera | [README](systems/gb/README.md) |
| Sega Genesis / Mega Drive, Mega CD | 3- and 6-button pads, battery and EEPROM saves; Mega CD / Sega CD games (`.cue` or `.chd`), which need your BIOS | [README](systems/genesis/README.md) |
| Master System, Game Gear | Sega and Codemasters cartridges, NTSC and PAL | [README](systems/mastersystem/README.md) |
| PC Engine / TurboGrafx-16 | HuCards, up to 4 players; CD-ROM² games (`.cue` or `.chd`), which need your System Card | [README](systems/pce/README.md) |
| Atari 2600 | most cartridge types (Pitfall II's DPC, Supercharger), joysticks and paddles, NTSC and PAL | [README](systems/atari2600/README.md) |
| Atari 7800 | SuperGame, Absolute, Activision cartridges, NTSC and PAL | [README](systems/atari7800/README.md) |
| Atari 5200 | 4 to 512 KB cartridges, sticks and keypads; needs your BIOS | [README](systems/atari5200/README.md) |
| SG-1000 / SC-3000, ColecoVision | SG-1000 cartridges and their RAM; ColecoVision cartridges, keypads; the ColecoVision needs your BIOS | [README](systems/sg1000/README.md) |
| MSX | MSX1 cartridges, Konami SCC sound; needs a BIOS (C-BIOS is free) | [README](systems/msx/README.md) |
| Super Nintendo / Super Famicom | LoROM and HiROM, SA-1, Super FX, Cx4, S-DD1 and DSP-1 games, NTSC and PAL, battery saves | [README](systems/snes/README.md) |
| Nintendo 64 | NTSC and PAL cartridges, up to 4 players, the games' saves and player 1's Controller Pak; 2x and 4x resolution | [README](systems/n64/README.md) |
| CPS-1 (arcade) | Capcom's CPS-1 boards, up to 4 players | [README](systems/cps1/README.md) |
| CPS-2 (arcade) | Capcom's CPS-2 boards | [README](systems/cps2/README.md) |
| Neo Geo MVS and AES | MVS and AES sets, memory card on the AES | [README](systems/neogeo/README.md) |

What each system lacks is in its README; every game tested is on the
[website](https://retrocast.github.io).

Every system can also be recompiled.

## Download

[Releases](https://github.com/retrocast/retrocast/releases) have builds
for Windows (x64, arm64), Linux (x64, arm64; glibc 2.35+) and macOS
(Apple Silicon, Intel). Each holds:

- **`retrocast`**, which plays a game of any system (with `--headless`,
  without a window, for scripts);
- the **recompilers**, one per system, in `recompilers/`;
- a **kit** that recompiles your games with only CMake and a C compiler
  installed.

The `-web` archive is the browser page, to put on a web server.

`README.txt` in the archive explains them.

## Quick start

```
build/retrocast path/to/game
```

`retrocast` works out the system from the file itself. Esc opens the menu;
the arrow keys, X and Z play. All keys, pads and settings:
[docs/controls.md](docs/controls.md).

To build it yourself:

```
cmake -S . -B build -G Ninja
cmake --build build
```

Requirements and options: [docs/building.md](docs/building.md). To turn a
game into its own program: [docs/recompiling.md](docs/recompiling.md).

## How it works

1. **The recompiler** finds a game's reachable code, first by playing it
   for a while in the interpreter, and writes one C function per block.
2. **Each CPU's instructions** are written once, as C templates; the
   interpreter and the recompiled code are both made from them, so they
   make the same bus accesses in the same cycles.
3. **Each system's runtime** provides the hardware around the CPU; one
   SDL3 frontend gives every system its window, sound, pads, settings,
   states and recordings.
4. **Code the recompiler didn't see** (jump tables, code in RAM) runs in
   the interpreter, which is checked against public test suites and against
   the recompiled code (`--diff`).

More: [docs/architecture.md](docs/architecture.md).

## Docs

| File | Content |
|---|---|
| [docs/controls.md](docs/controls.md) | Keys, pads, the menu, the settings file |
| [docs/building.md](docs/building.md) | Requirements, build options, how the system is recognised |
| [docs/recompiling.md](docs/recompiling.md) | Turning a game into a native program |
| [docs/architecture.md](docs/architecture.md) | How the parts fit: pipeline, templates, recompiled code, frontend |
| [cpu/README.md](cpu/README.md) | The shared CPUs: 6502 (and the 2600's 6507), SM83, Z80, 68000, HuC6280, 65816, SPC700 |
| [docs/roadmap.md](docs/roadmap.md) | The systems' order, and what comes later |
| [docs/verification-log.md](docs/verification-log.md) | Checks of the shared parts |
| [docs/templates.md](docs/templates.md) | The shape of each system's docs |
| [docs/sources.md](docs/sources.md) | Every outside source, with licence notes |
| [docs/prior-art.md](docs/prior-art.md) | Other recompilers and emulators |
| [site/README.md](site/README.md) | The website |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Building with tests, how a change lands, the rules |
| [AGENTS.md](AGENTS.md) | Notes for AI coding agents |

## ROMs

No ROMs, disk images or BIOS files are included, and none will ever be
committed. Bring your own legally dumped games; `roms/` is git-ignored.

## Credits

Written by the project author with Claude (Anthropic) as a coding partner;
commits carry `Co-Authored-By` lines. Outside knowledge used along the way
is listed in [docs/sources.md](docs/sources.md).

## License

GPL-3.0-or-later ([LICENSE](LICENSE)), so code can be reused from GPL
emulators such as Mesen2 as well as MIT, zlib and BSD projects. Code copied
or adapted from another project names its origin in the file header and in
[docs/sources.md](docs/sources.md).

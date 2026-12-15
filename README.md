<img src="core/frontend/icon/retrocast-256.png" alt="" width="96" align="right">

# retrocast

[![ci](https://github.com/retrocast/retrocast/actions/workflows/ci.yml/badge.svg)](https://github.com/retrocast/retrocast/actions/workflows/ci.yml)

retrocast plays retro console and arcade games, and can **recompile** a game
into a native program: its CPU code becomes C, compiled with the hardware
around it. A recompiled game can run side by side with the interpreter, and
every game tested that way so far matches it instruction for instruction.

A hobby, open-source project, built for the challenge. No games included:
bring your own.

**Website:** [retrocast.github.io](https://retrocast.github.io/): downloads, and every game tested with its title screen.

## Systems

| System | Plays | Not yet | Details |
|---|---|---|---|
| NES, Famicom Disk System | 74 mappers (99.7% of licensed games), FDS, NTSC, PAL, Dendy | a few rare mappers | [README](systems/nes/README.md) |
| Game Boy, Game Boy Color | MBC1, 2, 3 (with clock), 5 | boot-ROM palette choice, some mid-line picture tricks | [README](systems/gb/README.md) |
| Sega Genesis / Mega Drive | 3- and 6-button pads, battery saves | Sega CD, 32X | [README](systems/genesis/README.md) |
| Master System, Game Gear | Sega and Codemasters cartridges, NTSC and PAL | FM sound unit, Game Gear stereo | [README](systems/mastersystem/README.md) |
| PC Engine / TurboGrafx-16 | 378 of 379 HuCards boot, up to 4 players | CD-ROM², SuperGrafx | [README](systems/pce/README.md) |
| Atari 2600 | most cartridge types (Pitfall II's DPC, Supercharger), joysticks and paddles, NTSC and PAL | DPC+, CDF, driving controller, SECAM | [README](systems/atari2600/README.md) |
| Atari 7800 | SuperGame, Absolute, Activision cartridges, NTSC and PAL | light gun, paddles | [README](systems/atari7800/README.md) |
| Atari 5200 | 4 to 512 KB cartridges, sticks and keypads | needs your 5200 BIOS | [README](systems/atari5200/README.md) |
| SG-1000 / SC-3000, ColecoVision | SG-1000 cartridges and their RAM; ColecoVision cartridges up to 32 KB, keypads | SC-3000 keyboard, MegaCart; the ColecoVision needs your BIOS | [README](systems/sg1000/README.md) |
| MSX | MSX1 cartridges: plain, Konami, Konami SCC, ASCII 8 and 16 | MSX2, R-Type's and other special mappers; needs a BIOS (C-BIOS is free) | [README](systems/msx/README.md) |
| Super Nintendo / Super Famicom | LoROM and HiROM, DSP-1 games, NTSC and PAL, battery saves; 2,194 of 2,363 titles boot | Super FX, SA-1 and other chips; needs the sound IPL (and DSP-1 firmware) | [README](systems/snes/README.md) |
| CPS-1 (arcade) | 214 sets, up to 4 players | DIP switch settings | [README](systems/cps1/README.md) |
| CPS-2 (arcade) | 323 of 324 game sets boot | | [README](systems/cps2/README.md) |
| Neo Geo MVS and AES | 278 of 282 game sets boot, memory card on the AES | | [README](systems/neogeo/README.md) |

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
cmake -S . -B build
cmake --build build --config Release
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
| [cpu/README.md](cpu/README.md) | The shared CPUs: 6502 (and the 2600's 6507), SM83, Z80, 68000, HuC6280 |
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

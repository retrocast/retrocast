# Building

## What you need

| Tool | Version | Notes |
|---|---|---|
| CMake | 3.20 or newer | any generator: Visual Studio, Ninja, Makefiles |
| C compiler | C11 | GCC, Clang or MSVC |
| SDL3 | | downloaded and built by CMake, unless a prebuilt static SDL3 is in `sdl3/` (or `-DSDL3_PREFIX=...`) |
| Python | 3.11 or newer | only for the tests |

On Linux, install the audio headers first, or SDL3 is built without sound
(games still run, silently). Debian and Ubuntu:

```
sudo apt-get install libasound2-dev libpulse-dev libpipewire-0.3-dev
```

If you built before installing them, delete `build/CMakeCache.txt` and
build again.

## Build

```
cmake -S . -B build
cmake --build build --config Release
build/retrocast path/to/game
```

- Build **Release**: tests, timings and full-speed play assume it. With
  Visual Studio (the default generator with MSVC), keep `--config Release`,
  or you get a Debug build too slow to play. Ninja and Makefiles build
  Release anyway.
- Programs go straight into `build/`, with no `Release/` or `Debug/`
  subfolder, whatever the generator.
- On Windows the game programs open no console window; use the
  `_headless` programs for text output.

## Options

| Option | Default | Does |
|---|---|---|
| `SYSTEMS` | all | systems to build, e.g. `-DSYSTEMS=gb` or `"nes;gb"`. `mastersystem` includes the Game Gear |
| `FRONTEND` | `ON` | `OFF` builds only the headless programs, without SDL3 |
| `ROMS` | empty | games to recompile ([recompiling](recompiling.md)) |
| `AUTO_HINTS` | `ON` | trace each game in the interpreter before recompiling it |
| `AUTO_HINTS_FRAMES` | `6000` | frames of scripted play traced |
| `EMBED_ROM` | `ON` | build the ROM into recompiled programs |
| `TESTS` | `OFF` | build the test programs ([CONTRIBUTING](../CONTRIBUTING.md)) |
| `WERROR` | `OFF` | warnings as errors |

The systems' short names: `nes`, `gb`, `genesis`, `atari2600`,
`mastersystem`, `cps1`, `cps2`, `neogeo`, `pce`, `atari7800`, `atari5200`,
`sg1000` (with the ColecoVision), `msx`, `snes`.

The display shaders (`core/frontend/shaders/<name>/shader.hlsl`) are
compiled ahead of time and committed. After changing one, run
`python tools/gen/shaders.py`; `tests/test_shaders.py` fails until you do.
It takes only the DXC and SPIRV-Cross versions locked in it, which
`--get-tools` gets once (Windows); CI recompiles and compares. A new shader
is a new folder, named in `SHADER_LIST` (`core/frontend/shaders.h`), the
`foreach` in `CMakeLists.txt` and the `shader` option in `settings.c`.

`shaders_gpu_test` (a CTest) draws with every shader on this machine's GPU
API: in CI Metal, Direct3D 12 and Vulkan. A shader's own checks, such as its
scanlines, go in an optional `test.c` in its folder
(`core/frontend/shaders_gpu_test.h`); run CMake again after adding one.

## How `retrocast` knows the system

From the file's bytes, not its name:

| System | Recognised by |
|---|---|
| NES, FDS | their headers |
| Game Boy | the logo and the header checksum |
| Genesis | "SEGA" at $100 |
| Master System | "TMR SEGA" at $1FF0, $3FF0, $7FF0 or $1FFF0 |
| Atari 2600 | its size and reset vector, with `.a26` to confirm |
| PC Engine | its size and reset vector, with `.pce` |
| Atari 7800 | the A78 header, `.a78`, or the BIOS's check bytes |
| Atari 5200 | the CART header or `.a52` |
| SG-1000 | its size, with `.sg` or `.sc` |
| ColecoVision | $AA55 or $55AA at its start |
| MSX | "AB" at its start or at 16 KB |
| Super Nintendo | its LoROM or HiROM header (title, map mode, checksum), also after a copier header or in a ZIP |
| Arcade (CPS-1, CPS-2, Neo Geo) | the chips inside the ZIP |

When a file is unclear it says so; `--system nes|gb|md|a26|sms|gg|pce|a78|a52|sg|col|msx|snes`
picks one.

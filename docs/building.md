# Building

## What you need

| Tool | Version | Notes |
|---|---|---|
| CMake | 3.20 or newer | Ninja or Makefiles |
| C compiler | C11 | GCC or Clang; on Windows MinGW-w64 GCC (the releases' compiler; [WinLibs](https://winlibs.com) has GCC, CMake and Ninja in one zip) |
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
cmake -S . -B build -G Ninja
cmake --build build
build/retrocast path/to/game
```

- Build **Release**: tests, timings and full-speed play assume it. Ninja
  and Makefiles build Release unless told otherwise.
- On Windows, name the generator (`-G Ninja`, with MinGW-w64 GCC on
  `PATH`): without it CMake picks Visual Studio. MSVC still compiles the
  code, but its programs run 10-40% slower on most systems, so neither the
  releases nor CI use it.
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
| `SANITIZE` | `OFF` | `ON`: AddressSanitizer and UBSan; `thread`: ThreadSanitizer (GCC or Clang) |
| `FUZZ` | `OFF` | with `SANITIZE=ON`: the fuzz targets in `tests/fuzz/` |
| `SDL3_PREFIX` | `sdl3/` | a prebuilt static SDL3 |
| `FDS_BIOS`, `COLECO_BIOS`, `MSX_BIOS` | empty | BIOS files for recompiling those systems' games (their READMEs) |

The systems' short names: `nes`, `gb`, `genesis`, `atari2600`,
`mastersystem`, `cps1`, `cps2`, `neogeo`, `pce`, `atari7800`, `atari5200`,
`sg1000` (with the ColecoVision), `msx`, `snes`, `n64`.

The display shaders are compiled ahead of time and committed, so a build
needs no shader compiler. To change or add one:
[CONTRIBUTING](../CONTRIBUTING.md#display-shaders).

## For a browser

With [Emscripten](https://emscripten.org/docs/getting_started/downloads.html) and Ninja:

```
emcmake cmake -S . -B build-web -G Ninja
cmake --build build-web --target web
python -m http.server 8000 --directory build-web/web
```

Then open `http://localhost:8000` (a web server is needed: opened as a file, the page cannot load its program).
For other devices, serve it over **https**: over plain http Safari runs it about ten times slower (`localhost` is exempt).
The page (`core/frontend/web/`) plays every system, with the keyboard, gamepads or touch, the display shaders, and
each system's settings and controls. Games, also zipped, stay on the player's device; saves, states, settings and
BIOS files are kept in the browser's storage. A CD game's `.cue` and `.bin` files are picked together, or its `.chd`, and the tracks are read
in parts as the game asks for them (`onDemand` in `play.js`). It has no recordings, and recompiles nothing but the
Nintendo 64's RSP code, by itself while a game runs (`systems/n64/web/`).
On `retrocast.github.io` only, it counts visits and the systems played with GoatCounter (`count` in `play.js`), never a
game's name; a copy on another server counts nothing.
CI, the releases and the site build it with the version in `.github/actions/web-build`.

With the Nintendo 64 among the systems (the default), the build makes a second program that uses threads (`retrocast-threads.js`). A browser
allows threads only to a page sent with two headers (`Cross-Origin-Opener-Policy: same-origin` and
`Cross-Origin-Embedder-Policy: require-corp`). Where the server does not send them, `sw.js`, a service worker, adds them,
and the page loads itself again once on the first visit (https or `localhost` only). Without them, or with fewer than
4 processors, it runs the program without threads.

`node core/frontend/web/test.js build-web/web/retrocast.js GAME [BIOS...]` checks a build with one game.
The target `web_tests` builds `build-web/n64_web_test.js`; `node systems/n64/web/test.js build-web/n64_web_test.js` checks the
RSP's compiler.

## How `retrocast` knows the system

From the file's bytes, not its name:

| System | Recognised by |
|---|---|
| NES, FDS | their headers |
| Game Boy | the logo and the header checksum |
| Genesis | "SEGA" at $100; a Mega CD disc (`.cue`, `.chd`) by "SEGADISC" or "SEGABOOTDISC" at its start |
| Master System | "TMR SEGA" at $1FF0, $3FF0, $7FF0 or $1FFF0 |
| Atari 2600 | its size and reset vector, with `.a26` to confirm |
| PC Engine | its size and reset vector, with `.pce`; a CD (`.cue`, `.chd`) by the text at the start of its first data track |
| Atari 7800 | the A78 header, `.a78`, or the BIOS's check bytes |
| Atari 5200 | the CART header or `.a52` |
| SG-1000 | its size, with `.sg` or `.sc` |
| ColecoVision | $AA55 or $55AA at its start |
| MSX | "AB" at its start or at 16 KB |
| Super Nintendo | its LoROM or HiROM header (title, map mode, checksum), also after a copier header or in a ZIP |
| Nintendo 64 | the first word of its header, in any byte order |
| Arcade (CPS-1, CPS-2, Neo Geo) | the chips inside the ZIP |

When a file is unclear it says so; `--system nes|gb|md|a26|sms|gg|pce|a78|a52|sg|col|msx|snes|n64`
picks one.

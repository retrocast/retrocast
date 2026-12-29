# Architecture

How the project is built, for every system. Each system's own details:
[NES](../systems/nes/docs/architecture.md), [Game Boy](../systems/gb/docs/architecture.md).

## Goals
1. Run games as native executables built from their recompiled CPU code.
2. Be correct first: every layer is checked against an independent reference.
3. Keep the output readable: generated C, one function per basic block,
   named by bank and address (`b_07_C079`), so the binary also decompiles
   cleanly in IDA/Ghidra.

Non-goals for now: netplay.

## Layout
```
retrocast/
  CMakeLists.txt     build defaults, SDL3, retrocast, frontend(), ROMS / FDS_BIOS / COLECO_BIOS / MSX_BIOS / AUTO_HINTS / EMBED_ROM
  cmake/             SDL3 build options; detect_system.cmake: the system of a ROM, for ROMS
  core/              shared by every system
    input_log.c      input recordings, pad bits
    detect.c         which system a file is for, from its bytes; system_detect.c: the same as a program
    zip.c, romset.c  zips; MAME sets: chips found by size and CRC, wired into regions
    disc.c           CD images (.cue with .bin, or .chd), read a sector at a time; tracks and gaps
    chd.c, unpack.c  CHD files; the LZMA, FLAC and Zstandard decoders they need (deflate is zip.c's)
    state_file.c     a save state: a PNG of the picture, the state in a chunk
    capture.c, file.c  the headless programs' PPM and WAV; a whole file read
    audio/           sound chips used by two systems or more (fm, opn, qsound, pokey, sn76489, ay8910)
    devices/         other chips used by two systems or more (the 93C46 EEPROM, the TMS9918 video chip)
    frontend/        sdl3_main.c headless_main.c settings.c menu.c shaders.c; system.h: a system's interface (System)
                     web/: the browser page (web_main.c, play.js; sw.js: the headers threads need), no SDL
      shaders/<name>/  a display shader: its source, its compiled files, its own test (test.c)
    recomp/          template.c: instruction templates and their PC markers
  cpu/               CPUs, one folder each, shared by every system with that CPU
    README.md        what cpu/ holds and how a system uses a CPU
    6502/            e.g. the 6502: opcode table, templates, interpreter, switch generator
    ...              one folder per CPU (the table in cpu/README.md)
  systems/           one folder per system
    nes/               the NES and the Famicom Disk System
      README.md, docs/ its status, mappers, roadmap, verification log
      CMakeLists.txt   nes_recompile(), nes_headless, nesrecomp
      recomp/          nesrecomp: analysis, emitter
      runtime/         bus, PPU, APU, mappers, disk drive; recomp_rt.h
      frontend.c       the NES behind core/frontend/system.h
      tests/           C test runners (cpu_tests.c, nes_headless.c)
      games/           per-game hints (<name>.toml)
    gb/                the Game Boy and Game Boy Color, laid out the same way
      README.md, docs/
      CMakeLists.txt   gb_recompile(), gb_headless, gbrecomp
      recomp/          gbrecomp: recomp.c (regions, blocks), main.c
      runtime/         bus (gb.c), PPU, APU, cartridges; recomp_rt.h
      frontend.c, tests/
    ...                the other systems, laid out the same way
  tests/             Python unittest suite: one folder per system; fetch_test_roms.py, shared helpers
  tools/             arcade/ (MAME tables), reference/ (reference emulators, game sweeps),
                     release/ (archives, site, CI), gen/ (generators): tools/README.md
  site/              the website's templates
  dist/              README.txt for the release archives
  docs/              this: what is shared
```
A new system is a new folder in `systems/`, beside the others, with the same parts
and the same test layout ([CONTRIBUTING.md](../CONTRIBUTING.md#a-new-system-or-cpu)).
A new CPU is a new folder in `cpu/` (see [cpu/README.md](../cpu/README.md)).
`tools/release/ci_systems.py` has the table of which systems use each CPU, so a
change under `cpu/6502/` tests the NES. Code moves to `core/` once a
second system needs it.

## The pipeline
```
              build time (CMake)                                  run time
ROM ─► trace: <sys>_headless --play --misses (interpreter) ─┐
    └► <sys>recomp: decode, blocks, emit C, embed ROM ◄──────┘
                 └► gen/<game>*.c ─► cc + <sys>/runtime + core ─► <game>(.exe)
                                                                  │
               dispatch: (pc, bank mapped at pc) → block function ┤
                        none → the interpreter, one instruction   │
               core/frontend: SDL3 window, sound, gamepads,       │
                        settings, states, recordings              ┘
```

The recompiler writes `gen/<game>.c` (the lookup tables, the ROM built in)
and the blocks in 16 parts beside it, `<game>_00.c` to `<game>_15.c`, by
code address (`recomp_parts`, `core/recomp/template.h`). Smaller files
compile in parallel and in less memory, and a part is rewritten only when
it changes, so new misses rebuild only the parts they land in.

## Instruction templates
Each CPU's instructions are written once, as a few lines of C per opcode
(e.g. `cpu/6502/c6502.c`; see [cpu/README.md](../cpu/README.md)). The
generator in each CPU folder (e.g. `cpu6502_gen`) writes that CPU's
interpreter switch (the 68000: its handlers) from them, and the recompilers build the recompiled
blocks from the same lines, so bus traffic and cycle counts of both are
identical by construction. The templates never name the PC in C:
every use is a marker (`core/recomp/template.h`: operand fetch, read at the
PC, its value, step, jump, branch; for the 68000's prefetch queue also
the extension word, the refill and the queued word), which the interpreter
expands to run-time C and the recompiler to constants (the code bytes and
addresses it knows). A raw `c->pc` in a template stops the build, and so do operand
fetches that stop matching the instruction's size, so a template change
cannot silently read the wrong bytes.

## Recompiled code
- **Blocks**: one C function per basic block. A `switch (c->pc)` at the
  top makes every instruction an entry point (code resumes mid-block after
  an interrupt without falling back). After each instruction the block
  returns if the interpreter would do something else next (an interrupt
  is due, the frame is over), so recompiled and interpreted runs take the
  same steps.
- **Chaining**: a block continues in the next one when it is known at
  build time and in the same region (`RECOMP_CHAIN`, a guaranteed tail
  call with clang and gcc 15+; other compilers return to the dispatcher).
- **Banks**: code is compiled per region (a ROM bank in an address window)
  and looked up by the bank mapped at run time, so a wrong guess about
  banking costs coverage, never correctness. After a store that may switch
  banks, a block checks its own bank and returns if it changed.
- **Identity**: the generated code carries an FNV-1a hash of the ROM; the
  runtime uses it only if the loaded ROM matches.
- **Embedded ROM**: the generated C also holds the whole ROM, used when no
  ROM path is given. Data is read through pointers whose range no static
  analysis can bound, so leaving bytes out could break a game late. A build
  therefore contains the game and must not be shared.

## Missed code: the feedback loop
Static decoding cannot see every target (jump tables, returns used as
jumps, code in RAM). The interpreter runs what was missed, and
`<sys>_headless --misses` lists it; run without recompiled code it lists
every instruction executed, so one interpreter run is a complete trace of
that session. With `AUTO_HINTS` (on by default) the build traces each game
with scripted input before recompiling it. The NES also keeps hints per
game and the misses of your own play (`systems/nes/README.md`).

## The interpreter
Every system has a reference interpreter, sharing the CPU struct and the
bus with the recompiled code. It runs what the recompiler did not see and
interrupt entry; it runs whole games on its own (`build/retrocast`);
and it is the **oracle**: validated against independent tests (per-opcode
suites, test ROMs), then the recompiled code is diffed against it.

## What the lockstep diff proves, and what it does not
`<game>_headless --diff` runs an interpreter-only machine beside the
recompiled one and stops at the first difference. Since both share the
templates, a match proves that translation, block discovery and bank
handling are right: the recompiled program does what the interpreter
does. It cannot catch an instruction both get wrong. That rests on the
interpreter's own checks (rungs 2, 3 and 6 below).

## Save states
The whole machine is one struct per system, the same in interpreter and
recompiled builds (recompiled code keeps no state of its own), so a state
saved by one loads in the other. Every system writes it with
`core/state_file.c`: a PNG of the picture when it was saved (`GAME.state.png`,
so a file browser shows it), with the state in a private `rcSt` chunk that
image viewers skip: the system, the file format, its state version, the game's hash, the size,
the build's struct layout (Windows or not, pointer and `long` size, byte order),
then the struct and any buffers beside it (CHR RAM, battery RAM), checked by
the chunk's CRC. A state of another version is refused, not converted.
Pointers (ROM data, bus, linked code) are re-created on load, and each system
checks the values it loads (`tests/fuzz/fuzz_state.c`). Every 64-bit little-endian build saves the same bytes (CI compares
them across its compilers: `tests/state_hashes.py`); a 32-bit build's states are refused. Shortcut: the raw struct ties a state to one build layout; a
field-wise format is needed once states must survive program updates.

## Frontend
SDL3 window, audio and gamepads (`core/frontend/`), the same for every
system. A system plugs in through `core/frontend/system.h`: it loads the
game and its saves, runs a frame (input in, picture and sound out), saves
and loads states, says why a game halted, and takes the keys and settings
that are its own. The frontend does the rest.
- **One program, every system**: each `systems/<sys>/frontend.c` exports
  one `System` table (static functions behind it, no global names), and
  CMake writes the list of the systems a program links (`system_list`):
  `retrocast` gets every system in `SYSTEMS`, a recompiled game its own one.
- **Without a window**: `retrocast --headless` (`core/frontend/headless_main.c`,
  called by `main` before SDL starts) runs a game on the same `System` tables: frames from
  power-on, a recording or the system's scripted play (`System.play`, the
  same input as its own headless program's `--play`), the last picture and
  the sound to files, settings with `--set` (no `.ini`), states. The
  `frontend.c` files use no SDL (`core/file.h` for files and folders), so
  SDL never starts in this mode. The game sweeps run it
  (`site_data.py`, the MAME sweeps, `smoke_games.py`, `genesis_sheet.py`);
  the systems' own `<sys>_headless` programs stay for what is theirs
  (`--diff`, `--misses`, RAM logs, traces, the boot probes).
- **Which system** (`core/detect.h`): each system has a detector over the
  file's bytes, scoring it 0-100: 100 for a header the console itself
  checks (NES and FDS headers or a raw FDS disk side, the Game Boy's logo
  and header checksum, the Genesis "SEGA" at $100, the Sega 8-bit "TMR
  SEGA" whose region tells the Master System from the Game Gear), a guess for the Atari
  2600 (no header: a cartridge size and a reset vector into the cartridge
  window), too weak to decide alone: the `.a26` extension confirms it.
  Every other system has its own too (the table:
  [building.md](building.md#how-retrocast-knows-the-system)). The arcade boards are zips: the CPS-1, CPS-2 and Neo Geo
  detectors find a MAME set's chips by size and CRC (`core/romset.c`), and
  the loader picks the set by its name. The best score wins; the extension
  adds 20 (ties, and the Atari); two sure answers or none is an error, and
  `--system` decides. A CD image (`.cue`, `.chd`) is scored by the first 16 sectors of its
  first data track instead. The build's `ROMS` list uses
  `cmake/detect_system.cmake`. The `ROMS` build of a CPS-2 set generates
  its opcode image and compiles the window and headless targets from it.
- **Several systems on one CPU**: the 6502 runs the NES, the Atari 2600,
  7800 and 5200; the Z80 the Master System, SG-1000, ColecoVision and MSX, and the sound of the Genesis,
  CPS-1, CPS-2 and Neo Geo; the 68000 the Genesis and the three arcade
  boards. Each system has its own bus functions and its own copy of the
  interpreter (the table: `cpu/README.md`). The Game Gear is a mode of the Master System, not a
  system of its own in the build, with its own detector and `System`
  table.
- **Shared sound chips** (`core/audio/`): a chip lives in its system's
  folder while one system uses it, and moves here when a second needs it.
  Now: the FM operator of the Yamaha OPN / OPM chips (`fm.c`), under the
  Genesis' YM2612 and the CPS-1's YM2151; the OPN's six FM channels, LFO
  and timers (`opn.c`), shared by the YM2612 and the Neo Geo's YM2610; the
  Q-Sound chip (`qsound.c`), shared by CPS-1 and CPS-2; Atari POKEY
  (`pokey.c`), used by the Atari 7800 and Atari 5200; the SN76489
  (`sn76489.c`), shared by the Master System and the SG-1000 with the
  ColecoVision; and the MSX's AY-3-8910 (`ay8910.c`).
- **Shared chips that are not sound** (`core/devices/`), by the same rule:
  the 93C46 serial EEPROM (`eeprom93c46.c`; the CPS-1's Q-Sound board and
  Pang! 3, CPS-2, and the Game Boy's MBC7), and the TMS9918 video chip
  (`tms9918.c`; the SG-1000, ColecoVision and MSX).
- **Shared plumbing** (`core/`): a whole file read (`file.c`), the
  headless programs' pictures and sound (`capture.c`: PPM and WAV), zips
  (`zip.c`), recordings (`input_log.c`), detection (`detect.c`). A
  recompiled 68000 game's `NAME.misses` is written by
  `cpu/m68k/m68k_misses.c`, for the Genesis, CPS-1, CPS-2 and Neo Geo.
- **Picture**: a system whose frame buffer draws a game pixel as a block
  of texels in some modes (SNES 2x2, PC Engine up to 4 wide, Atari 7800
  2 wide) says how large it can be (`SysInfo.block`); the window's
  shaders then look for the block each frame and work on the game's own
  pixels. Any other system leaves it 0.
- **Sound**: the system names its rate and channels (`SysInfo`: the NES
  mono, the Game Boy stereo) and returns sample frames, interleaved.
- **Input**: one set of 16-bit buttons per player for every system (A, B,
  X, Y, L, R, Select, Start, the directions, the four C buttons), from the
  keyboard and up to four gamepads; each system reads the ones its pad has,
  and says how many players its game has (`SysInfo.players`). A system
  that reads analog sticks (the 5200, the Nintendo 64) says so (`SysInfo.analog`).
- **Recordings** (`core/input_log.c`): version 2 names the system and keeps
  16 bits per pad; version 3 the same for four pads (a game with more than
  two players); version 4 the sticks too; version 1 (NES, a byte per pad)
  still loads.

The emulator runs on its own
thread, so window moves and device changes do not stall the sound.
While the window is moved or resized, `SDL_PollEvent` does not return on
Windows; `poll_event()` draws from the event SDL sends meanwhile.
Settings come from an ini file (`settings.c`): a recompiled game's
`<program>.ini` next to it; `retrocast`'s `retrocast.ini`, with
`[retrocast]` for the window's settings and a section per system (`[nes]`,
`[gb]`, ...) for its own and its overrides of the window's, next to the
program while `portable.txt` is there, else in the user's folder
(`sdl3_main.c`: `settings_dir`). Each setting is
one entry in a table (`SettingOption`: the window's in `settings.c`, a
system's as `SETTINGS` in its `frontend.c`): its key, default, help and
values. The table writes the file's comments and defaults, and gives the
menu (`menu.c`, Esc) its line and description; a change in the menu is
written to the file at once.
Scaling is done by the frontend (fit, integer or stretch); a display
shader (`shaders.c`, `shaders/<name>/`) draws the scaled picture.
`shaders_gpu_test.c` tests them on the GPU without a window
([CONTRIBUTING.md](../CONTRIBUTING.md#display-shaders)).

## Verification ladder (each rung must pass before the next)
1. The opcode table matches an independent table.
2. The interpreter matches a reference log (NES: `nestest.log`).
3. The interpreter passes per-opcode tests cycle by cycle (SingleStepTests).
4. Recompiled test code matches the same references.
5. Lockstep diff: games run recompiled and interpreted side by side, the
   first divergence printed.
6. The system's test ROMs (blargg, mooneye, acid2 and others) pass in the
   interpreter build.
7. Frame-hash regression for the recompiled games in a build (NES:
   `tests/nes/test_regression.py`).
8. The game sweep: every game of a set (No-Intro, or MAME's sets for the
   arcade boards) run in a reference emulator and in ours, the pictures
   (and RAM, where the reference gives it) compared at fixed frames
   (`tools/reference/*_sweep.py`). Each system's `docs/tests.md` has the
   totals and its `compatibility.md` the match of each game.

## Adding a system
Every system issue ends with the same phases, after its own emulation
phases. The system is not done, and joins the default `SYSTEMS`, only when
all of them are:

1. **Frontend**: the window through `core/frontend/system.h`, input, sound,
   the game's own saves (EEPROM, NVRAM, memory cards) beside the game file,
   and a detector `systems/<id>/runtime/detect.c` for `retrocast`. Its
   settings are one `SettingOption` table (`SETTINGS` in its `frontend.c`),
   which writes the `.ini` and fills the menu's tab; values that depend on
   the game or the files beside it come from `choices_now`.
2. **Save states**: F2 and F4 (see [Save states](#save-states)), with a test
   that saves, loads and runs on to the same frame.
3. **Build contract**: the system uses only the shared build settings, as
   listed below.
4. **Release**: in the default `SYSTEMS`, `tools/release/ci_systems.py`, the release
   kit, the docs and the site's compatibility data.

The build contract:

- The system adds no `option()` or cache variable of its own. Everything goes
  through `SYSTEMS`, `ROMS`, `FRONTEND`, `TESTS`, `AUTO_HINTS`,
  `AUTO_HINTS_FRAMES`, `EMBED_ROM` and `WERROR`
  (`tests/test_build_contract.py` fails otherwise). To build a system CI
  leaves out, CI adds it to `SYSTEMS`.
- `ROMS` takes the game file. `cmake/detect_system.cmake` recognizes it by
  the same rule as the C detector (`tests/test_detect.py` checks they agree),
  and `<id>_recompile(name rom)` builds `NAME` (the window) and
  `NAME_headless`.
- `AUTO_HINTS` traces the game in the interpreter before recompiling it, and
  `EMBED_ROM` puts the ROM in the program; both are on by default.
- `NAME_headless --diff` runs the lockstep diff.
- The window is made only by `frontend()` / `frontend_window()` in the root
  `CMakeLists.txt`, so `retrocast` and every recompiled program get the same
  frontend: the menu, its font and the settings (`tests/test_build_contract.py`
  checks no system builds its own).

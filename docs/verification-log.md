# Verification log: shared parts

What was checked, how, and the result. Newest first. A claim without a
reproducible check is not "verified".

Checks of one system: [NES](../systems/nes/docs/verification-log.md),
[Game Boy](../systems/gb/docs/verification-log.md),
[Genesis](../systems/genesis/docs/verification-log.md),
[32X](../systems/32x/docs/verification-log.md),
[Atari 2600](../systems/atari2600/docs/verification-log.md),
[Master System and Game Gear](../systems/mastersystem/docs/verification-log.md),
[CPS-1](../systems/cps1/docs/verification-log.md),
[CPS-2](../systems/cps2/docs/verification-log.md),
[Neo Geo](../systems/neogeo/docs/verification-log.md),
[PC Engine](../systems/pce/docs/verification-log.md),
[Atari 7800](../systems/atari7800/docs/verification-log.md),
[Atari 5200](../systems/atari5200/docs/verification-log.md),
[SG-1000 and ColecoVision](../systems/sg1000/docs/verification-log.md),
[MSX](../systems/msx/docs/verification-log.md),
[Super Nintendo](../systems/snes/docs/verification-log.md),
[Nintendo 64](../systems/n64/docs/verification-log.md).

## 2026-12-31 · Expanded SH-2 vectors

- Pinned [SH-2 SST v1.2.0](https://github.com/retrocast/sh2-sst/releases/tag/v1.2.0)
  and extended the runner to check explicit exception vectors, register
  masks and the bus-lock callbacks around `TAS.B`.
- Ran `ctest -R '^sh2_sst$' -V` with `SST_REQUIRED=1` and the checksum-verified
  corpus packed in a scratch directory. All 4,515 cases passed on MinGW GCC
  16.2.0 and on Ubuntu WSL with Clang 21.1.8, ASan and UBSan. The new
  runner also passed all 1,748 cases from the previous packed corpus.
- Not checked: physical hardware, pipeline timing, dual-CPU contention,
  and cache coherency.

## 2026-12-31 · CUE file-count limit

- Check the file count before storing the byte-order flag. The disc test now
  opens a sheet at the 99-file limit and checks that one more entry fails
  with `too many files`.
- `ctest -R '^disc$' --output-on-failure` passed 1/1 on MinGW GCC 16.2.0
  and on Ubuntu WSL with Clang 21.1.8, ASan and UBSan.
- Not checked: full system suites and fuzzing.

## 2026-12-31 · SH-2 interpreter and independent vectors (#73 P1)

- Added the standalone SH-2 interpreter and the checksum-pinned
  [v1.1.0 corpus](https://github.com/retrocast/sh2-sst/releases/tag/v1.1.0)
  to the shared CTest and CI test-data workflow.
- Packed the published archive through `fetch_sst_sh2()` using a scratch data
  directory. Ran `ctest -R '^sh2_sst$' -V` with `SST_REQUIRED=1` and
  `RETROCAST_SH2_SST` pointing at the packed file. All 1,748 vectors passed
  on Windows with MinGW GCC 16.2.0 and in Ubuntu WSL with Clang 21.1.8
  and ASan/UBSan. The CI selection and build-contract suites passed 17 tests.
- Not checked: physical SH-2 hardware, timing, peripheral behavior, and
  console integration.


## 2026-12-29 · Separate 68000 address-error recovery for nested steps

- The interpreter can select a separate jump buffer while the main CPU's
  bus runs the Mega CD sub-CPU. A Genesis machine test raises a main-CPU
  address error whose stack writes run the sub-CPU and checks that the
  main CPU reaches its exception vector.
- The Windows GCC 16.2 Release checks are in the [Genesis verification log](../systems/genesis/docs/verification-log.md).
- A GCC Release `cps1;cps2;neogeo` test build passed all 9 CTest checks.
  The three Python suites passed 15 checks and skipped 15.

Not checked: arcade game checks skipped by the Python suites or other compilers.

## 2026-12-29 · Mega CD discs are recognised

The second system on `core/disc.c`; the machine itself is in the [Genesis log](../systems/genesis/docs/verification-log.md).

- `test_detect` has Mega CD discs as `.cue` and `.chd`, beside the PC Engine's and one of no known system.
- A setting without a description of its own (the Mega CD's second and third BIOS) crashed the window as it wrote a new
  `retrocast.ini`. It is now written under the one above it; `settings_test` has the case.
- All 15 systems build with GCC and warnings as errors; 41 of 42 CTests passed (one needs a firmware file that isn't
  there), and the shared, Genesis, Master System and PC Engine Python tests.

## 2026-12-29 · CHD images

`core/disc.c` reads `.chd` files (version 5), with its own decoders for the four CD codecs and for unpacked images.

- **Against the `.cue`**, every sector and the track list, the CHDs made with MAME's `chdman`: Prince of Persia (Japan) as
  `cdlz`, `cdzl`, `cdfl`, `cdzs`, unpacked and chdman's own mix, no difference in 192,803 sectors each; Mansion of
  Hidden Souls (USA, mostly data) as `cdlz`, `cdzl` and `cdzs`, none in 260,346 each. Unpacking 8 sectors takes 0.006 to 0.66 ms, 1.3 ms at worst.
- `disc_test` has four small images of made-up content (`tests/discs/`, one per codec) and damaged and cut copies of them, all refused or
  read without a crash. `test_detect` and `test_malformed` have CHDs too: a disc of another system, broken headers and maps.
- WSL, Clang with AddressSanitizer and UBSan: the disc and PC Engine CD tests pass; `fuzz_unpack` ran some 800,000 inputs and
  `fuzz_disc` 215,000, no finding.
- All 15 systems build with GCC and warnings as errors.

The game itself from a CHD: the [PC Engine's log](../systems/pce/docs/verification-log.md).
Not checked: images made by programs other than chdman 0.289, and a CHD with a parent (refused).

## 2026-12-29 · CD images are recognised

- A `.cue` is scored by the first 16 sectors of its first data track, and the
  window, `--headless` and `system_detect` share one function for it
  (`detect_file`). `test_detect` checks a PC Engine disc, another system's, one
  of audio only and one whose file is missing (the message names it);
  `test_malformed` gives the player eight broken sheets and a disc without its
  System Card. A real Mega CD disc is refused as no known system's.
- All 15 systems build with GCC and warnings as errors; 41 of 42 CTests
  passed (one needs a firmware file that isn't there), and the 320 Python tests
  (34 skipped, one expected failure).

## 2026-12-29 · CD images, the first part: `.cue` and `.bin`

`core/disc.c` reads a CD image a sector at a time, for every system that will have a CD drive. No system uses it yet.

- `disc_test`: a file per track and one for all, sectors of 2,048, 2,336 and 2,352 bytes, gaps in the file and gaps the
  sheet only states, swapped audio, and 13 sheets that must be refused with their reason. GCC, and Clang with
  AddressSanitizer and UBSan.
- `fuzz_disc` (libFuzzer, both sanitizers): 8.8 million sheets in four runs of 50 seconds, no finding. Each disc that
  opens must have its tracks in order, and the ends of every track are read.
- Two real discs, every sector read: Prince of Persia (Japan) for the PC Engine (19 tracks, 192,803 sectors) and
  Mansion of Hidden Souls (USA) for the Mega CD (2 tracks, 260,346). Each system's signature is at its place: the PC
  Engine's in the second sector of the data track, the Mega CD's in the first.

Not checked: the audio against another program's, a sheet from a program other than Redump's.

## 2026-12-28 · The open menu draws only when something happens

A player saw the graphics card at work while the game was paused: the window drew the same picture and the menu over it up to
the display's rate, with the shader. The menu over a game, the start screen and the question of which system now draw after an
event (but a stick at rest, a pad's sensors) and when a message goes.

- **Windows, RTX 4080**, Baku Bomberman 2 with `crt_geom`, 4 seconds each, the card's use and a core's: with the menu open 6.5 to 7.4% and
  2.5% before, 0.00% and up to 1% now; the start screen 4.9% and 4 to 6% before, 0.00% and up to 1% now. Playing is as before.
- **By eye**, Direct3D 12 and Vulkan: "state saved" goes after its 2 seconds with the menu open, and the menu is there after another window
  size and after minimising. With Direct3D 12 it also follows the arrow keys as before, over a game and on the start screen.
- The Nintendo 64's 12 CTest and its Python tests, `test_headless`, `test_detect` and `test_docs_facts` pass.
- A gamepad and the mouse in the menu: work, by the player. The browser page needs no change: paused, its loop neither runs nor draws (read, not measured).

Not checked: the file dialog, fullscreen, macOS and Linux.

## 2026-12-24 · The browser page's sound on slow devices

The page kept 3 frames of sound ahead and, when a scene took longer, was silent for 3 more: the crackle on phones. It
now keeps more ahead each time it runs dry, up to 8 (133 ms), and makes a frame's sound longer when it is about to, at the same pitch.

- **In Edge**, a Game Boy game with time added to each frame, silences in 5 s before and after: a 60 ms hiccup a second
  2 and 1, 100 ms 5 and 1, 19 ms a frame (88% speed) 13 and 0, 24 ms (69%) 29 and 0, 28 ms (59%) 36 and 0. At full
  speed none, and still 3 frames ahead.
- **On phones** by a player with Kirby 64: less crackle, at 2x and 4x most of all. An iPhone 16 never ran dry in 200 s
  at up to 21 ms a field, 57 times in a session with fields of over 20 ms; a Redmi at 51 ms a field (32%) keeps running dry: under
  about 55% there is too little sound to make longer.
- **Tried and taken out:** showing every frame when behind, not the last of up to 4. In Edge four times the pictures at the
  same speed; on the iPhone 54 a second for 14 at 1x but 90% speed for 95%, down to 52% in a session where drawing took 15 ms a
  picture. The player found it worse, and no different on the Redmi (18 pictures a second for 5).
- `core/frontend/web/test.js` checks the longer sound: a tone keeps its pitch and ends, with no jump.
- Not checked: other browsers on phones, the sound's delay by measurement.

## 2026-12-24 · The site on phones

The systems' cards never showed on a phone: they fade in once 15% of their section is on the screen, and there it is
over 6 screens tall. They now do once its top is a tenth of the screen up. The header's links wrapped or ran off the page
below 1,040 pixels: the menu button takes over there, 720 before.

- Edge, main's files and these on the same pages: the home page and the Nintendo 64's at every 20 pixels from 320 to 1,400,
  faults from 740 to 1,020 before and none after; scrolled through at 390x663, 360x560 and 844x390, the section never
  shown before and shown on all three after.
- Not checked: a phone itself, Safari.

## 2026-12-24 · The window opens Nintendo 64 games

The window program looked at the first 16 systems only when it worked out a game's system, and the Nintendo 64 is the
17th: "not a game of a known system". `--headless` has its own copy of that code, with room for 32, so no test saw it.
Not in v1.0.0, which has no Nintendo 64.

- Both use one limit now, 32. `tests/state_hashes.py`, which CI runs with every compiler, also opens each system's
  game in the window program, with SDL's `dummy` video driver: it fails on the program from before for the Nintendo
  64, and passes for all 17 games now. Banjo-Kazooie by hand in a real window on Windows.
- `WERROR` and `-ffp-contract=off` did not reach `core/`, whose library was defined before them: two GCC warnings
  there went unnoticed in CI. It is defined after them now, and the warnings are fixed (a path that could be cut short
  in a very long folder name; an allocation smaller than its type).
- Checked with GCC 16.2 on Windows, all systems, `WERROR=ON`: the build, CTest and the shared Python tests.

## 2026-12-23 · Release programs without the table of function names

- `retrocast.exe` grew from 7.67 MB (v1.0.0-rc.1, MSVC) to 10.59 MB (v1.0.0-rc.3, GCC). 1.76 MB of it was the symbol
  table GCC leaves in a program and MSVC writes to a file of its own; about 0.9 MB is machine code, the rest mostly
  unwind tables and GCC's runtime, linked in.
- Release programs on Windows (MinGW) and Linux are now linked with `-s`, recompiled games too; sanitizer builds are
  not. `retrocast.exe`, GCC 16.2: 10.62 to 8.85 MB, compressed 3.22 to 2.84 MB. In WSL the headless programs come out
  stripped, and a `SANITIZE` build does not.
- The same picture and sound before and after, 900 frames of a Game Boy, an SNES and a Genesis game; Tobu Tobu Girl
  recompiled, `--diff` for 300 frames: no difference. CTest and the Game Boy and Genesis Python tests passed (GCC, Windows).
- Not checked: Windows Arm64 beyond CI, the other systems' games, the window by eye. macOS programs keep the table.

## 2026-12-23 · Docs checked against the code before v1.0.0

- Read every page but the logs, `docs/sources.md`, the milestones and the
  generated lists, and compared their claims with the logs, the compatibility
  lists and the code. Every link and heading anchor in the Markdown files
  resolves; every setting is in its system's README.
- Fixed bugs still listed as open: the SNES speed lost to the timing work,
  H.E.R.O.'s power bar (Atari 5200), Food Fight (Europe) (Atari 7800), Ecco
  (Master System), `pbobbl2n` (Neo Geo).
- Old counts: the NES's mappers (77) and open DMA test ROMs (1), the Master
  System's and Game Gear's titles, the AES sets off MAME (5), the Atari 7800's
  RAM drift, the MSX's boot list; two replaced PC Engine sweeps removed.
- The roadmap's *Before v1* is gone: shaders and the browser page are done,
  cheats and speed on phones moved to *Later*. The Nintendo 64 is next.
- Not checked: the numbers again by running the sweeps; outside links.

## 2026-12-21 · Windows builds with MinGW-w64, not MSVC
- The interpreters of every system, one game each, built with MSVC (Release: /O2 /Ob2), MSVC /O2 /Ob3 /GL /LTCG, Clang 22 -O3 and GCC 16.2 (WinLibs, MinGW-w64 UCRT) -O3, all for plain x86-64; Ryzen 9 9950X, each run pinned to one core at high priority, median of 5, interleaved. Output byte for byte the same from every build.
- Against default MSVC, GCC: NES +6%, Game Boy +24%, Genesis +15 to +16% (Sonic 2, Streets of Rage 2, Gunstar Heroes), Master System -3%, Game Gear -3%, SG-1000 +27%, ColecoVision +12%, MSX +21%, PC Engine +5%, SNES +22%, 2600 +29%, 5200 +21%, 7800 +38%, CPS-1 +15%, CPS-2 +12%, Neo Geo +3%. Clang is close to GCC (PC Engine -8%, SNES +29%). MSVC with /GL /Ob3 gains 1-22%, nothing on SNES or NES.
- AVX2 (-march=x86-64-v3, /arch:AVX2) moves each build by -6% to +6%: kept off. Starting a program and loading its ROM takes 5-6 ms with every compiler.
- So the Windows releases build with MinGW-w64, linked statically (GCC on x64; on Arm64 llvm-mingw's Clang, as GCC has no Windows Arm64 target), and CI's MSVC job is gone; the frontend job builds with MinGW GCC. The kit's prebuilt SDL3 is MinGW's: Windows users recompile with MinGW (dist/README.txt).

## 2026-12-21 · Every recompiler writes its blocks in 16 parts
- Each recompiler writes a game's blocks into `NAME_00.c` to `NAME_15.c` beside `NAME.c` (`recomp_parts`, `core/recomp/template.h`): 64 KB of code each by address (4 KB for the 8-bit systems, wrapping round), rewritten only when they change. The main file keeps the lookup tables and the built-in ROM. Blocks are named by address in every recompiler (SMS, SG-1000, MSX and PC Engine numbered them), so a new miss renames nothing; NES's FDS RAM blocks stay in the main file with their bytes. SNES parts include the interpreter without its public functions (`CPU65816_BLOCKS_PART`). CPS-2's 64 parts became 16.
- Tests (MSVC): ctest and the Python suites for atari2600, atari5200, atari7800, cps2, mastersystem, sg1000, msx, pce, gb, nes, snes: passed (Game Boy: 1 expected failure, as before). `cpu6502_recomp_tests`, `tests/gb/test_recomp.py` and `tests/nes/nesrecomp.py` read the parts too.
- Lockstep to frame 3000, rebuilt with parts: River Raid (2600), Defender (5200), Joust (7800), Aladdin (Genesis), Final Fight (CPS-1), ddtod (CPS-2), Metal Slug (Neo Geo), R-Type (SMS), Zaxxon (SG-1000), Donkey Kong (ColecoVision), Antarctic Adventure (MSX), Blazing Lazers (PC Engine), Donkey Kong (Game Boy, 98.97%), Battletoads (NES), Super Mario World and Chrono Trigger (SNES). No difference.
- R-Type with one miss added: 19 s, `sms_r_type.c` and `sms_r_type_01.c` rewritten. Not measured: a whole game's build time before and after.

## 2026-12-21 · The 68000 recompiler: long blocks cut, output in parts
- `m68k_recomp_tests` (ctest `m68k_recomp`): 33,793 NOPs and an RTS become 34 blocks of at most 1,000 instructions, written into 2 parts by address. Passed.
- Rebuilt with the cut and still in lockstep to frame 3000: Aladdin (Genesis, 99.96% recompiled), Final Fight (CPS-1), Metal Slug (Neo Geo). Only CPS-2 writes parts; the other systems still write one file.

## 2026-12-21 · `--diff` on real games, every system
- 102 games built as recompiled programs (MSVC, Windows); each ran `--frames 3000 --play --diff --coverage`. No difference from the interpreter in: Atari 2600 (6), 5200 (6), 7800 (6), ColecoVision (6), CPS-1 (10), Game Boy (5), Genesis (7), Game Gear (4), MSX (5), Neo Geo (6), NES (8), PC Engine (7), SG-1000 (5), Master System (4), SNES (8), and CPS-2 (6) after its fix in that system's log.
- Not run: kof98 (refused by design: its cartridge changes the fixed P ROM), sfa and ddtod (their C runs MSVC out of heap).

## 2026-12-19 · The site's browser page counts visits and systems

- `play.js`'s `count`, run in Node with a stand-in page: the same request as
  GoatCounter's own `count.js` makes for a visit and for a system; nothing
  sent on `localhost`, another host or an automated browser. GoatCounter
  answers the request with 200.

## 2026-12-19 · Recompiled programs use the ROM inside them; a release candidate on the site

- `NAME_headless` without a path ran none of the Game Boy, Genesis, Master
  System, Game Gear, MSX, SG-1000 and ColecoVision games ("--diff: No such
  file or directory"). It now plays the built-in ROM. One game of each, with
  the path and without it: the same output and last picture, 1,500 frames,
  `--diff` clean. Without a game inside, the usage message and exit code 2
  as before. `test_built_in_rom` in those systems' `test_recomp.py`.
- The MSX, SG-1000, ColecoVision, Master System and Game Gear recompilers
  stored the ROM's full path as its name, so the first three's windows made
  a save state's path from two folders and couldn't write it. They store
  the file name now (read in the generated C).
- The Genesis `--diff` then found a late vertical interrupt in every
  recompiled game: [its log](../systems/genesis/docs/verification-log.md).
- The site links a pre-release while it is newer than the latest release
  (`test_release_candidate`, with a made-up list).

## 2026-12-19 · A test build of the release, and the site's pictures

- A tag with a dash makes a pre-release, so it isn't "Latest" (the shell
  condition run for v1.0.0-rc.1, v1.0.0 and v0.12.0).
- The release workflow on `release/v1-rc`: the six platform archives and,
  for the first time, the web one are built.
- The Windows x64 archive: `--headless` draws a picture in eight games of
  six systems (SNES with and without DSP-1, Genesis, Game Boy, SG-1000,
  ColecoVision, MSX); the window opens and closes on four; the kit builds
  Tobu Tobu Girl, whose `--diff` is clean for 3,000 frames of scripted
  play (98.2% of CPU cycles recompiled). `test.js` passes on the web one.
- The site's pictures made again with this build and uploaded, for the
  first time with the SNES, MSX, SG-1000 and ColecoVision: 164, and a
  local site build finds them.
- Found: the Game Boy's recompiled `_headless` program needs the ROM's path,
  though the ROM is built in.
- Not checked: the other five archives run, the `--prerelease` upload
  itself, a gamepad, the sound by ear.

## 2026-12-19 · Line breaks in CMake strings, and docs drift

- `CMakeLists.txt` had real line breaks where its strings meant `\n`.
  `system_list_retrocast.c` is generated byte for byte as before, and
  `detector_list.c` the same but for spaces. A scan of every tracked CMake
  and C file finds no other string broken across lines.
- The shared docs, the system READMEs and the release README compared with
  the code (buttons, settings, build options, shared chips, CPUs, file
  lists, links between the docs).
- `test_detect` and `test_build_contract` pass (15 tests, 6 skipped).
- Not checked: the older verification-log entries, and each number in the
  READMEs against a new run.

## 2026-12-19 · The browser page (`core/frontend/web`)

- `test.js` in Node, 18 games covering every system, with the Game Gear,
  ColecoVision and Famicom Disk System: the same pictures and sound with
  the saves flushed mid-game (`web_flush`) as without, and after a state
  is loaded (the sound from 30 frames on: the Game Boy's settles). Run
  before the settings were added; after, five of them and the free game.
- Headless Edge (Windows, Ryzen 9 9950X), the same 18 games: 99.7 to
  100.4% speed over 4 s each, the sound queue never dry. Headless Firefox
  162, five games (Game Boy, SNES, Genesis, CPS-1, Neo Geo): 99.7 to
  100.2%, never dry.
- In Edge: states, settings, controls and BIOS files are there after a
  reload; zipped console games open; a BIOS zip under its usual name is
  taken for the game that asked; a setting that needs a restart waits for
  it, also when the page is hidden meanwhile; a key is rebound.
- The seven display shaders compile and draw in Edge and Firefox, the
  SNES's doubled pixels shrunk to 256 x 238 first.
- Touch, with phone-sized screens emulated in Edge, upright and sideways:
  each button of five systems gives its bit together with the D-pad.
- An iPhone 16 (Safari 27.2), the free game, timings sent by the page:
  over plain http 38 to 64% speed, 25 to 42 ms of emulation a frame; the
  same page over https 99 to 102%, 2.3 to 3.4 ms. The likely reason is
  WebKit's Enhanced Security, which its source turns on for http pages
  except localhost; that it runs WebAssembly without the JIT is inferred
  from the timings. Safari 27.2 on an M1 Mac (GitHub's), localhost: 100%,
  about 1.6 ms. A Redmi Note 13 Pro 5G: 100% by the page's own display.
- A sound clock that lags or stands still no longer sets the game's speed.
  Edge with a faked clock: at 80% (60 Hz screen) the game ran at 80%, at
  50% (30 Hz) at 50%, stopped it froze; now 96 to 98% in each.
- The drawn D-pad lights up in the pressed directions (Edge, touch
  emulated): all four, a diagonal, the centre.
- Not checked: the heavier systems on a phone, a real gamepad, slower
  computers, sound by ear, how the shaders compare with the window's pixel by pixel.

## 2026-12-19 · Shaders drawn and recompiled in CI (`core/frontend/shaders`)

- `shaders_gpu_test` (CTest) draws with every shader through `shaders.c`
  without a window and checks that it loads and keeps four colours in
  their places; then the shader's own `test.c`: scanlines (the CRT ones),
  black corners (crt_geom), cells (lcd), smoothed diagonals (omniscale),
  blended edges (sharp).
- The shared checks pass on Metal (GitHub's macOS, Apple Paravirtual
  device: the first run of the Metal shaders), Direct3D 12 (its Windows,
  Microsoft Basic Render Driver; an RTX 4080) and Vulkan (its Linux,
  llvmpipe; the RTX 4080). The squares' mean colours are within 1 of 255
  of each other.
- They fail when they should: a Metal shader with a syntax error, one that
  draws white, and each shader's own checks with another shader's DXIL in
  its place.
- `tools/gen/shaders.py` takes only the DXC and SPIRV-Cross versions locked
  in it; CI's `shaders` job recompiles and compares. The 21 files came out
  the same on Windows (here and in CI) and on Linux (WSL, `--get-tools`).
- Not checked: how a shader looks (a person's job), the pixel-block
  shrinking (`grid`) on the GPU.

## 2026-12-19 · The picture goes on while the window is dragged (`core/frontend`)

- Windows holds `SDL_PollEvent` while the window is moved or resized, so
  the picture froze (no GPU use at all) while the game and its sound went
  on. SDL sends a live `SDL_EVENT_WINDOW_EXPOSED` on a timer meanwhile: an
  event watch now draws from it, for the game, its menu, the start screen
  and the question which system a game is.
- Windows, real moves and resizes (`SC_MOVE`, `SC_SIZE` with the arrow
  keys), a temporary counter of the frames drawn in them, A Link to the
  Past:

  | Driver, shader | While | Frames a second |
  |---|---|---|
  | direct3d12, none | moved | 36-47 |
  | vulkan, omniscale | moved | 35-51 |
  | direct3d12, omniscale | resized | 58-60 |
  | vulkan, none | resized | 56-59 |
  | direct3d12, crt, menu open | moved | 41-50 |
  | direct3d12 and vulkan, start screen | resized | 63-65 |

  Pictures captured during the resizes fill the new size and keep their
  proportions; every run then closed with exit code 0.
- Input is not read during a drag, as before: what was held stays held.
- Not checked: a drag by the mouse, the question which system, the OpenGL
  and Direct3D 11 fallbacks, Linux, macOS.

## 2026-12-19 · A system's own `gpu_driver` from the start screen (`core/frontend`)

- A game opened from the start screen, or after another game, kept the
  window's renderer, so `gpu_driver` in its own section was ignored: with
  `[snes] gpu_driver = vulkan` the on-screen stats rightly said
  direct3d12. Now a game whose driver setting differs gets a new window
  (still fullscreen if the last was); the same setting keeps the window.
- Windows, temporary hooks opening the games: start screen, Super Mario
  World (vulkan), Super Mario Land (auto), Super Mario World again ran on
  vulkan, direct3d12, vulkan, with the SNES's shader omniscale and none,
  the menu opened in each, exit code 0. With vulkan for all, one window
  served the three. From the command line the setting already worked.
- Not checked: the switch in fullscreen, Linux, macOS.

## 2026-12-18 · On-screen stats and messages (`core/frontend`)

- `osd = 1` (Video tab) or F10 shows over the picture's top left: frames
  per second, speed and the slowest frame's time in the last second, and
  the GPU driver. Messages (state saved, ...) show there for 2 seconds
  either way, as well as in the title bar, so they are seen in fullscreen.
- Windows, Direct3D 12, with the crt shader on: Super Mario Land showed
  "59.7 fps 100% 18 ms", "direct3d12" and an injected "State saved" (a
  temporary hook); Super Mario World "60.1 fps 100% 17 ms". The text sits
  in the menu's font (Roboto) on dark boxes, sized from the picture's
  height (a long line, such as a halt message, is drawn smaller to fit),
  and fits the Game Boy's 160-wide picture at 3x. The halt banner uses it
  too, in place of SDL's 8x8 debug font. It is drawn after the shader, so the shader never touches it. States,
  recordings and headless runs take the game's frame before it.
- F10 is the window's own key again (the Controls tab refuses it): menu
  test. ctest 23/23.
- Not checked: Vulkan, Linux, macOS; F10 pressed by hand.
## 2026-12-18 · Shaders freed at exit; tool versions recorded (`core/frontend`)

- `shaders_quit` frees the shader states, their shaders and the shrink
  texture before the renderer goes, where they used to be left to SDL.
  Super Mario World ran 300 frames to a normal exit (code 0) with
  omniscale, crt_geom and none.
- Each `shader.sha256` now also names the DXC and SPIRV-Cross versions.
  Regenerating with the same tools gave the same compiled files. ctest
  23/23; `test_shaders` OK.
- Each system now states the largest block a game pixel can be
  (`SysInfo.block`: SNES 2x2, PC Engine 4x1, Atari 7800 2x1; others none),
  and the window looks only up to it. Before this, Super Mario World's
  title screen at frame 300 was found as 4x2, its content happening to
  fall in 4-wide blocks, so the shaders would have drawn it at half its
  width. Now it is 2x2. Bonk's Adventure is still 4x1 and Food Fight 2x1.
  The other systems skip the check. `shaders_test` checks the limit.
- Cost, measured with a temporary benchmark on Windows, Direct3D 12.
  The check takes 0.18 ms per frame on the SNES's 512x478 picture,
  0.07 ms on the PC Engine's and 0.03 ms on the 7800's. One frame drawn
  into 720p / 1080p / 1440p / 4K targets from Super Mario World, in ms
  (104 draws, waiting for the GPU every 4: a 4K crt_lottes queued 100
  deep set off Windows' 2-second GPU watchdog on the integrated GPU).
  "plain" is a draw with no shader at all; none is SDL's pixel-art
  scaling, itself a shader. At 60 fps a frame has 16.7 ms.

  | shader | RTX 4080 | AMD Radeon integrated (Ryzen 9 9950X's 2 compute units, a worst case) |
  |---|---|---|
  | plain (nearest) | 0.08 / 0.08 / 0.09 / 0.28 | 0.14 / 0.23 / 0.35 / 0.70 |
  | none | 0.20 / 0.26 / 0.32 / 0.62 | 0.34 / 0.65 / 1.08 / 2.31 |
  | sharp | 0.20 / 0.45 / 0.32 / 0.80 | 0.27 / 0.49 / 0.79 / 1.60 |
  | crt | 0.15 / 0.28 / 0.40 / 0.62 | 0.65 / 1.32 / 2.26 / 4.93 |
  | lcd | 0.12 / 0.12 / 0.32 / 0.22 | 0.28 / 0.50 / 0.80 / 1.67 |
  | zfast_crt | 0.08 / 0.10 / 0.10 / 0.14 | 0.31 / 0.57 / 0.95 / 1.97 |
  | omniscale | 0.13 / 0.31 / 0.28 / 0.55 | 1.88 / 4.08 / 7.12 / 15.8 |
  | crt_geom | 0.32 / 0.28 / 0.47 / 1.05 | 2.83 / 6.20 / 10.9 / 24.4 |
  | crt_lottes | 0.41 / 0.81 / 0.89 / 1.66 | 4.46 / 9.77 / 17.2 / 38.4 |

  On the RTX every shader is near the fixed cost of a draw. On the
  integrated GPU everything fits a frame at 1080p. Above it, crt_lottes
  misses 60 fps from 1440p, and crt_geom and omniscale at 4K. The help
  text and docs/controls.md say so. In normal play (not the benchmark),
  crt_geom ran 300 frames on the integrated GPU with Direct3D 12 and
  Vulkan. Not measured: Metal, Linux.

## 2026-12-18 · Display shaders and SDL 3.4.22 (`core/frontend`)

- The window draws through SDL's GPU renderer and offers `shader = sharp`,
  `crt` and `lcd`. Each is compiled ahead of time to SPIR-V, DXIL and MSL
  and embedded.
- Windows 11, MSVC Release (`nes;gb`): with each shader, Super Mario Land
  ran 400 frames on Direct3D 12 and the window was captured; zoomed crops
  show sharp pixels, scanlines with an RGB mask, and a pixel grid. CRT
  also ran on Vulkan (`SDL_GPU_DRIVER=vulkan`). With
  `SDL_RENDER_DRIVER=direct3d11` or `opengl`, the game ran with plain
  pixels and no crash.
- A crash on Direct3D 12 came from releasing the shader after creating
  its render state. SDL keeps only a pointer and builds the pipeline at
  draw time, so the shaders now live as long as their states. The pixel
  inputs are named `TEXCOORD0`/`TEXCOORD1`, as SDL's vertex shader
  outputs them.
- `tests/test_shaders.py` checks that the committed outputs match the
  sources. ctest 6/6; build-contract, docs and release-docs tests OK.
- Three more, ported from libretro's slang shaders with their default
  parameters: crt-lottes, crt-geom and zfast-crt. Each ran 400 frames of
  Super Mario Land at 4x on Direct3D 12; captures show crt-lottes's curve,
  mask and bloom, crt-geom's curved tube with rounded corners, and
  zfast-crt's flat scanlines.
- OmniScale, ported from SameBoy (with its master shader's gamma and
  sampling, no frame blending): at 4x, Super Mario Land's outlines and
  Sonic the Hedgehog's title letters turned into smooth curves and
  diagonals, with flat areas kept flat (Direct3D 12).
- The window now finds the block each game pixel is drawn as, frame by
  frame, and shrinks the picture to it before the shader. Before, on the
  SNES (2x2 texels a pixel), OmniScale changed almost nothing and the CRTs
  drew two scanlines a line. Found 2x2 starting one line in on Super Mario
  World (its 224 doubled lines start at line 15 of 478), 4x1 on Bonk's
  Adventure (PC Engine) and 2x1 on Food Fight (Atari 7800). OmniScale then
  smooths all three. `shaders_test` checks the detection: block sizes,
  offsets, and a single hi-res texel keeping full detail. Not checked: a
  hi-res or interlaced SNES game.
- `gpu_driver`: with auto, direct3d12 and vulkan, the renderer reported
  the driver asked for (auto: Direct3D 12); metal on Windows logged that
  it is unsupported and fell back to Direct3D 12.
- The TV frame is gone (`tv_frame`, F10). Old files' `tv_frame` lines are
  skipped on import (settings test), and F10 can now be bound.
- Not checked: Linux and macOS (Metal), a machine without a GPU device,
  and the start screen's `gpu_driver` (it reads `[retrocast]`).

## 2026-12-18 · OPN SSG-EG and CSM key-on (`core/audio`)

- The shared FM operators gain SSG-EG: the accelerated envelope, hold,
  alternate and the inverted level, following ymfm. Timer A in CSM mode
  keys channel 3 for one sample and keeps the operators' own key bits.
  Both used to be shortcuts.
- `md_tests` checks the hold-high and alternating repeat modes, release
  from the inverted level, and the CSM pulse with manually keyed
  operators.
- This changes the Neo Geo's YM2610 too, so its save states go to
  version 3. The CPS-1's YM2151 has no SSG-EG: the new byte took what
  was padding, and its state fix clears it, so CPS-1 states still load.
- The Neo Geo machine, cartridge and YM2610 tests, the CPS-1 C and
  Python tests (CPS-1 set from the ROM library) and the Genesis tests
  passed. The sound itself was not compared with a reference.

## 2026-12-18 · Compatibility pages with region names

- `tools/release/site_data.py` regenerated the 11 non-arcade pages built
  before rows carried regions (2026-12-15): Atari 2600, 5200 and 7800,
  Game Boy, Genesis, Master System, Game Gear, MSX, PC Engine, SG-1000 and
  ColecoVision, with a full Release build of `main` (`c76b9db`) over the
  No-Intro sets in the ROM collection. No reference sweep was rerun: each
  game keeps its Match, and Status and Notes carry over by title.
- Compared each page with its previous version by title: no row lost, no
  Match changed, and the Atari 2600 (666 to 663) and Game Gear (426 to 425)
  merged titles that differ only in case. Status changes: the two TNN Bass
  games on the Genesis (partial to boots, the six-button pad fix) and
  Backgammon on the MSX (partial to boots, the VRAM addressing fix).
- The Game Gear list took only `.gg` since it was split from the Master
  System's (#245), and 22 Game Gear releases are `.sms` dumps (Master
  System mode). They showed as not yet; the Game Gear list now takes `.sms`
  too, and `retrocast` detects them as Game Gear games from the header.
- Four titles that were one row with their other system's version before
  the split now stand alone and read partial (a blank screen at every
  attempt): Land of Illusion, Mortal Kombat II and RoboCop Versus The
  Terminator on the Game Gear (Mortal Kombat II's frame 600 matches
  Emulicious), and The Excellent Dizzy Collection on the Master System,
  which shows its menu when left alone but goes black under `--play`.
- The MSX page stays the MSX1 set: MSX2 is not emulated yet.
- `test_site_data`, `test_site_build` and `test_docs_facts` passed. The
  arcade pages (names are MAME sets) and the SNES and NES pages (already
  regenerated) were not part of this.

## 2026-12-17 · TMS9918A VRAM addressing

- Register 1 bit 7 changes the DRAM address wiring on the shared VDP.
  The new machine test exercises both directions of the switch and checks
  the data port. OpenMSX 22.0 matched the updated MSX VRAM at 22 of 24
  checkpoints across eight affected dumps. [MSX verification](../systems/msx/docs/verification-log.md)
- All six CTests passed in a Windows Clang Release build with SDL for
  `msx;sg1000`. All six SG-1000 and ColecoVision Python tests passed,
  including game boot, save-state and SG-1000 recompiler checks.
  The malformed-game test `tests.test_malformed.Malformed.test_broken_games`
  passed on the same MSX, SG-1000 and ColecoVision build.
- All five headless CTests passed under Clang ASan and UBSan on WSL
  with leak detection disabled.
- `sg_headless` from `3f3db6b` and from this change (MSVC 19.51 Release)
  ran all 448 SG-1000 and ColecoVision archives to frames 120 and 1,200,
  comparing the picture, VRAM and VDP registers, the audio and the status
  line. 436 matched; 9 were skipped (BIOS or no single image). Three
  changed at frame 120 and matched again at 1,200:
  - The Castle and Magical Kid Wiz (Taiwan, Aaronix) now show brick pyramids
    around the publisher's logo; before, the logo stood on black. The game
    writes those tiles in 4K mode, then switches to 16K.
  - Smurfs Save the Day (ColecoVision demo): VRAM differs, the picture does not.
- No SG-1000 reference models the switch: MAME 0.289's TMS9928A stores
  register 1 bit 7 without using it (its source lists 4K address scrambling
  as to do) and shows the logo on black, and Emulicious runs `.sg` games on
  the Master System VDP, which always addresses 16K. Against Emulicious, both
  Taiwan games scored 1.0000 at frames 120 and 600 before and after: its
  colour mapping puts the new white bricks on black, so their status in the
  SG-1000 compatibility list is unchanged.

## 2026-12-12 · The SN76489 and the TMS9918A in core/
- The Master System's SN76489 moved from `systems/mastersystem/runtime/psg.c`
  to `core/audio/sn76489.c` (`Sn76489`, `sn76489_*`), unchanged, for the
  SG-1000 and later the ColecoVision; the TMS9918A is new in
  `core/devices/tms9918.c` (the SG-1000's log has its checks).
- How: `sms_tests` and `tests/mastersystem`; `sms_headless` from `main` and
  from this change on Flicky, Girl's Garden and Champion Boxing (SG-1000
  cartridges run as `.sms`), 900 frames with `--play`: the WAV and the
  picture are the same bytes.
- Not checked: the Master System's own games (no set here); the state file's
  layout is the same struct, its version is kept.

## 2026-12-11 · Live settings in recordings

- A setting marked live (`SettingOption.live`) that the pause menu changes is
  now recorded: the frame it comes before carries INPUT_SETTINGS and the
  changes as "key=value" (`core/input_log.h`), and a replay, in the window
  or `--headless`, calls the system's `setting()` before that frame. It
  serves every system: the Atari 2600's console switches, the 7800's
  difficulty switches, the Game Boy's palette and the rest. Files without
  changes are as before; a file with them is refused by older builds.
- While a recording plays, the menu refuses live settings ("not during a
  replay") and writes nothing: the recording alone drives the game. They
  are taken again after its last frame. `menu_test` checks both.
- `input_log_test` round-trips two changes on one frame and refuses a
  missing count, a cut-short entry and one without "="; `test_malformed`
  feeds the loader broken recordings. The Atari 2600 test replays changes
  and compares the picture with `--set`.
- Not checked: recording in the SDL window by hand.

## 2026-12-11 · Shared 6502 interrupt entry and POKEY timing

- The CPU exposes the IRQ/BRK status-push cycle to the bus. The Atari 5200
  uses it to reproduce a blocked ANTIC NMI, and Acid5200's Blocked NMIs
  cartridge passes. All 11 standalone Acid5200 POKEY cartridges pass with
  the updated timer and serial logic.
- MSVC Release passed the Atari 5200 and Atari 7800 CTest suites and all 16
  Atari 2600 Python tests. The NES Python suite ran 113 tests with four
  skips. The new `Cpu` field sits in padding (the struct's size is
  unchanged) and is 0 between instructions, so other systems' save states
  keep their layout.
- POKEY's IRQST bit 3 stays high while SKCTL holds the serial logic in
  reset: the 7800's Donkey Kong XM jammed otherwise. The A7800 sweep is
  then identical to main's.
- See the [Atari 5200](../systems/atari5200/docs/verification-log.md) and
  [Atari 7800](../systems/atari7800/docs/verification-log.md) logs.

## 2026-12-10 · Sanitizers in CI; broken files never crash
- `-DSANITIZE=ON` builds our code (not SDL) with AddressSanitizer and UndefinedBehaviorSanitizer, stopping at the first error; CI's compiler matrix gains `clang-asan`, which runs the same tests on it (leak reports off: memory left at exit is no error). `tests/test_malformed.py`, in every compiler's job, gives `retrocast --headless` broken files for every system (empty, one byte, noise, headers claiming more than the file holds, a cut header, broken ZIPs named as real sets) and a running game broken save states and recordings (empty, noise, cut, flipped bytes, extra bytes): each refused or played, never a crash or a sanitizer report.
- Found and fixed: an NES 2.0 header in exponent form gave a PRG of 1 byte, read past its end at the reset vector (ASan: heap-buffer-overflow in `cart_cpu_read`); PRG and CHR must now be whole 8 KB and 1 KB banks. `nesrecomp` sorted an empty hint list through a NULL pointer (UBSan; undefined in C). Clang's UBSan, stricter on pointer arithmetic than GCC's, found the Atari 7800's RAM page mapped as `ram + a - 0x1800` (a pointer past the array before the subtraction); now `ram + (a - 0x1800)`.
- Checked: every system built with GCC 15 and `-DSANITIZE=ON` (WSL, Ubuntu) and its Python and C tests passed there (without numpy: the picture tests skipped), with `test_headless` and `test_malformed`; on MSVC ctest 14/14, `test_malformed`, `test_headless`, `tests.nes.test_ines`.
- CI: every job green, `clang-asan` with the picture tests included in 13 minutes (the others 5 to 6).
- Not checked: fuzzing (a later change).

## 2026-12-10 · The site's lists from compatibility.md; showcase pictures only
- Each page's list is its committed `compatibility.md`, named in `site/systems.json` (`"list"`); `site-images.zip` holds only the showcase pictures, named after their title, and the merge drops every other picture (the zip was 61 MB: older lists had a picture for every game). The Game Gear has its own page (`compatibility-gg.md`, its rows taken from the Master System's list, Match kept); the Neo Geo's AES list is named as `"also"` (the same 282 games and statuses, Match against MAME's AES). `site_data.py` names the system (`--system`): the detector gives up on some unlicensed carts; a rerun keeps Match without a new sweep.
- Checked: the site built locally from the lists (NES 2,196 rows, CPS-1 233 by set, Master System); `test_site_build` and `test_site_data` (a list read with its reports, Match kept on a rerun, the zip keeping showcase pictures only, the Game Gear's list); all Python tests. Lists rerun: NES (the same statuses as before), Game Boy (175 more games; 96 that halt now "not yet": the old `gb_headless` reported a jammed CPU as a timeout, counted as boots; 12 of them boot or run with `--system`). The 170 new Game Boy games that boot had no Match (the 12-07 sweep lacked them): `gb_sameboy_sweep.py` on their 256 versions against SameBoy ea667ad (v1.0.5, the release's boot ROMs, checksum checked) gave all 170 one: 154 at 99-100%, 15 at 90-99%, 1 at 50-90% (one bad dump, `[b]`, did not run).
- Not checked: the Pages workflow on it (next release), the pictures run for every system (`--pictures --upload`, after this merges), the Game Gear list rerun on its own (its rows come from the combined run).

## 2026-12-10 · retrocast.ini, portable.txt and the recent games
- retrocast keeps its settings in one retrocast.ini: [retrocast] for the frontend's own (scale, tv_frame, fullscreen, aspect, window_scale), a section per system ([nes], [gb], ...) for each system's, where a frontend setting written there overrides [retrocast] for that system alone. The start screen's Settings tab changes [retrocast]; a game's Video tab changes its system's section, its first value Global ([retrocast]'s, shown: "Global (Fit)") dropping the override; and the games played last in recent.txt (a full path a line, 8, shown on the start screen). Beside the program while portable.txt is there (the release ships it) and the folder can be written; else the user's folder (SDL_GetPrefPath). A first run copies the old nes.ini, gb.ini, ... into their sections and leaves them: each frontend setting's most common value among them goes to [retrocast], and a system keeps it only where it differed. Recompiled games keep their own GAME.ini.
- Checked on Windows: with portable.txt, a game run made retrocast.ini beside the program from the 8 old files (the [nes] section the same as nes.ini, line for line) and recent.txt with the game's full path; without it, %APPDATA%\retrocast got both; the start screen listed the two recent games, and the second one clicked opened. Then with [retrocast]: a game run from 8 old files whose genesis.ini alone had tv_frame and fullscreen on gave [retrocast] the others' values and [genesis] those two keys alone, [nes] none. Screenshots: the start screen's Settings tab (the five, from [retrocast]); a NES game's Video tab with a migrated file, each row "Global (...)" with [retrocast]'s value. `settings_test` checks the sections: a frontend key read from [retrocast] or a system's override, an override written and dropped (Global), the import keeping only differing ones, each section its own values, a key a section lacks added at its end, a missing section added with its defaults, loading reads only its own. ctest 14/14, `test_headless` and `test_release_docs` pass; GCC `-Wall -Wextra -Werror` on the changed files.
- Not checked: macOS and Linux (SDL_GetPrefPath's folder, realpath), a folder retrocast cannot write to with portable.txt in it (the fallback), a full `make_release.py` run (portable.txt staged).

## 2026-12-10 · The start screen: retrocast double-clicked
- Started without a game, `retrocast` opens the menu on an empty window: Open game... (SDL's file dialog, the systems' extensions as its Games filter) and Quit; a game dropped on the window opens too. The game then runs in the same window, sized and titled for it. A file that is not a game shows why in a message box and returns to the start screen; from the command line a bad game still quits as before. The menu's rows light up under the mouse and can be clicked, and its tabs and arrows too (Q and E, the player's, the picked value's), in game as well; the wheel moves a row up or down.
- Checked on Windows (MSVC), by keys and clicks sent to the window: the start screen, the dialog with its filter, AccuracyCoin.nes opened through it, a text file refused and the start screen back, Quit clicked (exit 0). ctest 14/14, `test_headless` and `test_release_docs` pass; `sdl3_main.c` and `menu.c` compile with GCC `-Wall -Wextra -Werror` at `-O2` and `-O3`.
- Another game while one plays: dropped on the window, or Open game... in the menu (Esc, games from retrocast only). The game ends as Quit ends it (its saves written), the window and pads stay, and the next opens there; one that fails returns to the start screen. Each game starts from the default keys and pads before its settings file. Checked: a NES game to a Game Boy game through the menu (the window took its size and title; Quit after it, exit 0), and a text file from a playing game (the error, then the start screen).
- A file whose bytes do not tell the system (detect_system gives up): the menu asks which, with the systems tied at the best score, or every system when none fits, and Cancel (the start screen again). The one picked opens it; its own error when it cannot (`core/detect.c`'s `detect_scores` gives the frontend the scores). Checked: AGENTS.md opened, every system listed, NES picked, "not an iNES file", the start screen again; `test_detect` passes.
- Not checked: the dialog on Linux (desktop portal or zenity) and macOS, a tie between two systems (the list of two; only the list of all was seen), dropping a file during play (the same event the start screen takes, which works), a gamepad on the start screen, many switches in a row.

## 2026-12-10 · retrocast --headless replaces retrocast_headless
- `retrocast --headless` hands over to `headless_main.c` before SDL starts, with the options `retrocast_headless` had; the separate program is gone, and the release ships `retrocast` alone. On Windows, where `retrocast` is a window program, its output goes to the console it was started from (`AttachConsole`) unless it is redirected; redirected (as every script runs it) it was checked: the summary line and the exit codes (0, and 2 for a usage error).
- Moved to it: the tests, `site_data.py`, the MAME sweeps (their option to name the program is now `--retrocast PATH`), `smoke_games.py`, `genesis_sheet.py` and the release's tiny-ROM runs.
- Checks: `test_headless` (the same picture and `--play`/`--press` as `nes_headless`, the refusals, a state round trip), `test_site_data`, `test_release_docs` and `test_detect` pass on MSVC; the window still opens and quits after `--frames 120`. `sdl3_main.c`, `menu.c`, `headless_main.c`, `tv_frame.c` and `settings.c` compile with GCC at `-O2` and `-O3`, `-Wall -Wextra -Werror`, Linux headers; CI's build-and-test jobs now build SDL3 too (on Linux without a video backend, `SDL_UNIX_CONSOLE_BUILD`).
- Not checked: a console started by hand on Windows (not redirected), Clang on the window code before CI, macOS, a full `make_release.py` run.

## 2026-12-09 · retrocast_headless: every system, no SDL, the sweeps on it
- `retrocast_headless` (`core/frontend/headless_main.c`) runs any system through its `System` table, as the window does, with no window. It was compared with each system's own headless program on one game of each, 300 frames. The emulation is the same on all 11 systems. The NES, Game Boy, PC Engine, CPS-1 and Neo Geo pictures are byte for byte the same. The others differ only in framing, since ours is what the window shows: Genesis 240 lines against 224, Master System 224 against 192, Atari 2600 228 against 312, Atari 7800 3 lines lower. CPS-2 matched MAME directly.
- The systems' `frontend.c` use no SDL. Files, the program's folder and folder listings come from `core/file.h`, text from libc, and keys from `system.h`'s `KEY_F6` and `'0'`-`'9'`. The 5200's digit is a plain int: `key` and `frame` never run at the same time. `retrocast_headless` builds with `FRONTEND=OFF`. The window build still builds, opened a PC Engine game and ran it for 4 seconds, and `menu_test` passes.
- `--play [SEED]` is each system's own scripted input (`System.play`, ported from its headless program's `--play`). `--press F:BITS` holds pad 1's buttons for 6 frames. Ours against the system's own program, 2,500 frames of `--play` (Genesis: `--press`), two games per system: the same picture on all 20 runs (NES, Game Boy, Master System, Game Gear, 2600, 5200, 7800, PC Engine, CPS-1, Genesis). The 7800 and PC Engine needed their framing allowed for: 3 lines on the 7800, the border on the PC Engine.
- Moved to it: `site_data.py` (every console; the CPS-2 and Neo Geo pictures), the CPS-1, CPS-2 and Neo Geo MAME sweeps (the Neo Geo calendar as `--set rtc=...`, the AES as `--set mode=aes`), `smoke_games.py` and `genesis_sheet.py`. Checks:
  - `site_data.py` from `main` and from this change, on 10 games sampled from each of 8 consoles: the same status for all 77 games found.
  - The sweeps against the earlier sweeps' rows, with MAME's snapshots reused: CPS-2 (ssf2t, sfa3, ddsom, mvsc, xmvsf), Neo Geo MVS and AES (mslug, kof98, garou, samsho2), CPS-1 (ffight, sf2ce). Every set scored 1.0000 at frames 600 and 1800, as before.
  - `smoke_games.py` over the NES collection: 307 ok, 5 blank, 445 unsupported mappers, 1 jam.
- Stayed on the systems' own programs, which have what the unified one doesn't: the CPS-2 and Neo Geo boot probes (they read the machine), the reference diffs that need RAM logs, scripts or traces (Stella, Altirra, A7800, Mesen2, Gambatte, the VDP test, `pce_diff.py`), the release kit checks, and `pce_boot.py`. `pce_boot.py` compares the game's own width with MAME's, while the unified program writes the PC Engine's fixed buffer compacted by 4.
- Tests: `test_headless` has the same picture as `nes_headless`, `--play` and `--press` against `nes_headless` on an input-reading ROM, the refusals and a state round trip. It now runs in every build-and-test job too, which builds without the window. `test_site_data` passes. Every `frontend.c`, `headless_main.c` and `core/file.c` compile with GCC 15 at `-Wall -Wextra -Werror`, Linux headers.
- Not checked: macOS (`_NSGetExecutablePath`), a full sweep of any system through the new path (only samples), and the window's keys after the SDL removal (the NES's F6 disk swap, the 5200's digits).

Docs: [architecture.md](architecture.md)

## 2026-12-04 · The site on phones
- At 720 px and narrower the header shows a ☰ menu holding the links and the light / dark switch, in place of the round theme button. The download button reads "Download", and "Downloads" where the visitor's system isn't known (phones, tablets): before, it read "All downloads" there and took two lines.
- A system page's search bar sticks just under the header at its real height (measured in `app.js`), instead of 63 px, which slid it under a taller header. The search box takes the whole row on phones, and its 16 px text stops iPhones zooming in on it.
- Below 380 px the logo shows only its square, so the ☰ stays on screen.
- Checked: the site built from the `site-images` release, looked at in headless Edge in iframes 390 and 320 px wide: the home page, the menu open, a system page scrolled with the search bar under the header, and the header at 320 px. `test_site_build` and `test_site_data` pass.
- The header's logo is the icon (`favicon.svg`), seen on both pages at 390 and 320 px.
- Site-only changes no longer build and test every system. `ci_systems.py` had no rule for `site/`, so it took those files for shared code. Now `site/`, the site scripts, their tests and `pages.yml` select no system; `test_ci_systems` checks it. The site and docs tests, which need no build and never ran in CI, now run in the `changes` job, and pass locally against an empty build folder.
- Not checked: a real phone, Safari.

Docs: [site/](../site/)

## 2026-12-04 · The icon
- Brace Pad: curly braces around a gamepad, navy and red on a cream rounded tile, so it reads on light and dark backgrounds. The 16-pixel version is drawn by hand on a pixel grid (`GRID` in `tools/gen/icon.py`); 32 to 256 pixels come from `core/frontend/icon/retrocast.svg`.
- `tools/gen/icon.py` drew the SVG in headless Edge and wrote `retrocast.ico` (16, 32, 48, 64, 256), `retrocast-64.png` and `retrocast-256.png`. It checks that the ICO has the five sizes and that its 16-pixel picture is `GRID` exactly.
- Every size was looked at on light and dark backgrounds, the 16-pixel one also enlarged.
- `retrocast` built with MinGW GCC (windres for `retrocast.rc`). The icon Windows shows for `retrocast.exe` (`ExtractAssociatedIcon`) is the new one. A running window, playing `nestest.nes`, returned the new icon for `WM_GETICON`.
- The site build copies the icon as `favicon.svg` and `favicon.png`, and both page templates link it; `test_site_build` checks both.
- Not checked: an MSVC build's resource, Linux and macOS windows (the same SDL call), the deployed site.

Docs: [tools/README.md](../tools/README.md)

## 2026-12-04 · CI: one job per compiler
- The build-and-test matrix is one job per compiler. Each job builds every selected system in one build, then tests each system in its own log group.
- Full run on the PR (every system): 7.5 minutes wall time, the same as before (#196), and 20.6 runner-minutes against 53. The jobs took: gcc 5.2, clang 2.8, cl 4.0, mingw 5.7 minutes.
- The tests that ran are the same as before, compared from the gcc logs of both runs. NES 105 (4 skipped), Game Boy 23, Genesis 7 (1), Atari 2600 13, Master System 4 (2), CPS-1 14 (10), PC Engine 11 (4), and ctest 5 for the 7800 and 4 for the 5200.
- `test_ci_systems` checks the new job label: `all` for every system, otherwise the systems' names.

Docs: [ci.yml](../.github/workflows/ci.yml)

## 2026-12-04 · Tools in folders
- The 29 scripts in `tools/` moved into `arcade/`, `reference/`, `release/` and `gen/`; scripts that import each other stay in one folder. Paths to the repository root inside each script gained one level.
- Every reference in the repository (CI, docs, tests, scripts) was rewritten to the new paths; a search for `tools/<name>.py` outside the folders finds none (old plans in `docs/superpowers/` left as records).
- The Python tests that use the tools pass: `test_docs_facts`, `test_release_docs`, `test_ci_systems`, `test_site_build`, `test_site_data` and the CPS-1, CPS-2, Neo Geo and PC Engine tool tests (46 tests).
- Each script was started with `--help`: all import cleanly; four stop on their arguments or a missing test build, as before.

Docs: [tools/README.md](../tools/README.md)

## 2026-12-04 · Old names and test folders
- The `NES_*` CMake option aliases (from before the options lost their prefix) are gone; a fresh configure (`-DSYSTEMS=nes`) succeeds.
- The test variables are now `RETROCAST_BUILD`, `RETROCAST_GAMES_DIR` and `RETROCAST_UPDATE_HASHES`. With `RETROCAST_BUILD=build-all`, `test_zip`, `test_detect`, `test_build_contract`, `test_ci_systems`, the docs tests, `tests.cps1.test_cps1` and `tests.pce.test_machine` pass: 40 tests, 18 skipped only for systems not in that build or ROMs not present.
- The system tests at the top of `tests/` moved into `tests/cps1`, `tests/cps2`, `tests/neogeo` and `tests/pce`, and CI runs them by their new names; all 15 pass there.

Docs: [CONTRIBUTING](../CONTRIBUTING.md)

## 2026-12-04 · NES and Game Boy docs on the template
- Their READMEs follow `docs/templates.md`; settings are tables.
- The roadmaps' milestone write-ups (M0-M11 and the speed passes; G1-G6)
  moved word for word to `docs/milestones.md`; the roadmaps are now
  *Remaining*, built only from the open items those write-ups and the
  READMEs state, then *Done*, one row per milestone.
- The NES mapper table moved from the README to `docs/compatibility.md`.
  The release notes' links follow it (`nes/docs/compatibility.md`,
  `gb/README.md#known-gaps`).
- No link points to a removed anchor. `test_docs_facts` and
  `test_release_docs` pass.

## 2026-12-04 · Atari 5200, Atari 7800, Master System, Genesis docs on the template
- Their READMEs and roadmaps follow `docs/templates.md`: a status table,
  then Playing, Controls and settings, Recompiling, Known gaps, Docs; the
  roadmaps are *Remaining*, ordered by importance, then *Done*.
- The 5200 and 7800 logs had no dates and were partly oldest first. Each
  entry now carries the date of the commit that added its heading, and they
  are sorted newest first. The bodies are unchanged: the sorted lines of
  each file, headings left out, are the same as before.
- The 5200 roadmap listed analog sticks as open (done 2026-12-03); its
  *Remaining* now starts with the Pitfall!, Pole Position and flicker
  differences found by hand. The Genesis roadmap's hardware facts moved
  to `systems/genesis/docs/hardware.md`.
- No link points to an anchor the rewrite removed. `test_docs_facts` and
  `test_release_docs` pass.

## 2026-12-04 · The root README, split
- The README went from 260 lines to 116: what it is, a systems table with
  short cells (what plays, what doesn't yet), download, quick start, how it
  works, docs. The rest moved, with the same facts, to `docs/building.md`
  (requirements, options as a table, how the system is recognised),
  `docs/recompiling.md` and `docs/controls.md` (keys, pads, each system's
  buttons as a table, the menu, the settings file, states, recordings).
- The systems' links to the old README sections now point to the new pages;
  `git grep` finds none left.
- The "Not yet" cells were taken from each system's README.
- `test_docs_facts` (the CPS-1 set count, the CPU list) and
  `test_release_docs` pass.

## 2026-12-04 · CONTRIBUTING.md and AGENTS.md
- The README's Contributing section moved to `CONTRIBUTING.md`, with the
  rules that were only kept by habit: no ROMs in git or ROM folders, the
  reference emulator per system, a log entry per change, PR titles as
  release notes. `AGENTS.md` adds what an AI agent needs; `CLAUDE.md`
  includes it.
- `test_docs_facts` and `test_release_docs` pass.

## 2026-12-04 · Doc templates, the Atari 2600 first
- `docs/templates.md` sets one shape for each system's README, roadmap,
  verification log and compatibility list. The Atari 2600's README and
  roadmap now follow it; its log already did.
- The old 2600 roadmap listed Superchip, E0, E7 and 3F as both done and
  missing, and NUSIZ changes in mid-draw as not modelled (fixed in #188).
  The new one keeps a single list of what remains, ordered by importance.
- `test_docs_facts` and `test_release_docs` pass.

## The ROM before or after the options

`retrocast --system a78 game.bin` printed the usage: the ROM was only taken
from the first argument. Now it is the first argument that isn't an option or
an option's value. With the 7800 build: `--system a78 game.bin --frames 30`
and `game.bin --system a78 --frames 30` both run 30 frames; `--frames 30
--system a78` alone still prints the usage.

## 2026-12-03 · Atari 5200: the analog stick
- **What**: `InputFrame.stick`, each player's left stick (-127..127, a
  dead zone of 12); the window fills it when the game reads it
  (`SysInfo.analog`, the 5200 only), and recordings keep it (version 4,
  17 bytes a frame; versions 1-3 load as before). The 5200's pots follow
  the stick in proportion (1, 114, 228 at the ends and the centre); the
  D-pad and keys still give the ends.
- **`input_log_test`** (new, CI): versions 2, 3 and 4 written and read back,
  the sticks kept in 4 only.
- **Builds**: every target with `-DWERROR=ON` (gcc 15.2); NES and Atari
  2600 tests (their recordings) pass.
- **Stick response** (`stick_response`, live): linear, squared (the default)
  or cubed, the ends still reached; a pad's stick is short and the 5200's
  long, so linear is too quick near the centre.
- **Not checked**: the curves' feel in more games than Missile Command and
  Kaboom!.

## 2026-12-02 · Controls tab P5: docs (#163)
- **What**: README's Controls section as a short list (setting, gamepads
  by position, players, the settings file's names); `dist/README.txt` and
  the release notes name the Controls tab. The menu's help line was set in P4
  (`Left/Right: player   Enter: set`).
- **Checked**: the doc tests.

## 2026-12-02 · Controls tab P4: players and devices (#163)
- **What**: Left/Right on the Controls tab picks the player (the game's:
  `SysInfo.players`), a line names what plays it (keyboard, second keys, the
  pad's name). Player 2's own keys, `key2_<button>` (none until set); players
  3 and 4 on pads only. A button pressed on a free pad (in a place the game
  doesn't read) moves it to the shown player, swapping; `playerN = <GUID>`
  is written and a pad plugged in goes back to the player it was, when free.
  The gamepad map stays one for every pad.
- **`menu_test`**: Left/Right round the players; player 2's key set and
  written as `key2_a`, player 1's untouched; player 3 refusing a key.
- **Not checked**: by hand with pads (moving a free pad, unplug and plug
  back, a second key set in play); the multitap's fifth player (4 at most).

## 2026-12-02 · Controls tab P3: gamepads (#163)
- **What**: each button's gamepad button by position, `pad_<button> =
  south|east|west|north|leftshoulder|rightshoulder|lefttrigger|righttrigger|
  back|start|leftstick|rightstick|dpup|dpdown|dpleft|dpright` (the triggers
  held past halfway; the guide button refused); set in
  the Controls tab with Enter, then a key or a pad button; a swap as for keys.
  Every pad uses the one map (players: P4). A modern pad drawn under the
  console's, face buttons by the pad's own labels (`SDL_GetGamepadButtonLabel`),
  held buttons lit, a gold line from the picked console button to the pad
  button that plays it. The row shows key and pad button.
- **`menu_test`**: a pad button set and written, the swap, the guide refused,
  a button not taken when the tab isn't waiting, every name read back.
- **Looked at**: the tab rendered to images (scratch program).
- **Not checked**: real pads by hand (Xbox, PlayStation, Switch labels).

## 2026-12-02 · Controls tab P2: the drawn pad (#163)
- **What**: each system's pad drawn from rounded rectangles (`PadShape`,
  `System.pad`; no images): body, recesses, D-pad arms, sticks, buttons with
  their names. Beside the list in a wide window, under it in a narrow one.
  The picked row's button outlined in gold; buttons whose keys are held lit;
  a button's key (not one of the menu's own) picks its row. Game Gear has
  its own pad.
- **`menu_test`**: a button's key picks its row, Down still moves; the pad
  drawn in a software renderer has a gold outline for each picked button.
  With the outline taken out, it fails.
- **Looked at**: every system's tab rendered to images at 1280x720 and
  540x720 (a scratch program, not committed).
- **Not checked**: a real window by hand; the held-key light (needs a real
  keyboard state).

## 2026-12-02 · Controls tab P1: keys (#163)
- **What**: the window menu's Controls tab lists the pad's buttons by the
  console's names, each with its keyboard key; Enter, then a key sets it,
  saved as `key_<button>` in the system's settings file. From #139's
  prototype, without its pad photo. Every system names its buttons now
  (Atari 7800 and 5200, PC Engine, CPS-1, CPS-2 and Neo Geo added). Names
  become setting names in lower case, a space as `_`, `*` and `#` as
  `star` and `hash` (`#` starts a comment in the file). The window's own
  keys (Esc, F2, F4, F5, F10, F11) and keys whose name holds `#` are refused.
- **`menu_test`** (CI, with the window): drives `menu_key` as the window
  does. Setting names; a key set and written to the file; a key another
  button had swapped, both written; Esc keeping the old key; each of the
  window's keys refused; Q, which switches tabs, given to a button while
  the tab waits for a key. With the refusal or the swap taken out, it fails.
- **Builds**: `retrocast` with every system (gcc 15.2), no warning in the
  frontend files. `-DWERROR=ON` stops at `systems/cps1/runtime/load.c`
  (a format-truncation warning of gcc 15, on `main` as well).
- **Not checked**: the tab in a real window by hand; gamepads (P3).

## 2026-11-22 · One program for every system: retrocast, system detection
- **Same output**: every generated file of a build of all systems (the
  four CPU switches, recompiled nestest, cpu_instrs, the Genesis random
  ROM and the seven Atari fixtures, 21 files) is byte-identical to main's.
- **Same speed**: the NES interpreter on a real game, 20,000 frames with
  input, the same frame hash and 8.7-8.9 s before and after (3 runs each);
  the Atari 2600 interpreter (now its own copy of the 6502, prefixed) on a
  real cartridge, 20,000 frames, the same cycle count and 21.1-21.3 s
  before and after.
- **Detection** (`tests/test_detect.py`): made-up files for every rule
  (NES, FDS header and raw disk, Game Boy with and without a good header
  checksum, Genesis "SEGA" and " SEGA", Atari 2600 by size and vector, a
  file with two headers, an unknown file, a file too short): the C
  detectors (`system_detect`) and the CMake rules give the same answers.
- **Real games**: one licensed game per system, extracted from a local set:
  `retrocast` picks the right system with its extension and with the
  extension removed, and plays 120 frames; the same four given to the
  build's `ROMS` list are recompiled, open their window and run 600 frames
  in lockstep with no difference.
- **Builds and suite**: all systems with `-DWERROR=ON` (MinGW gcc), the
  strict suite (153 tests, then 155 with detection).

## 2026-11-22 · CPUs in cpu/
- **Same output**: the generated interpreter switches (`cpu6502_switch.inc`,
  `sm83_switch.inc`) and the recompiled nestest and cpu_instrs code are
  byte for byte the same as before the move; the only differences are the
  generator's name in the switch's header comment and the renamed CPU ops
  header in the recompiled game files.
- **Tests**: the strict suite (`RETROCAST_STRICT=1`) passes, 132 tests.
- **Builds**: each system with MinGW gcc and with Linux gcc, `-DWERROR=ON`;
  both systems with MSVC; the window programs build.

## 2026-11-19 · Frontend: sound channels, 16-bit buttons, recordings v2, 32-bit template addresses
- **Recordings**: `tests/nes/test_recording.py`, a made-up ROM reading pad 1
  through $4016: a version 1 and a version 2 recording of A + Start (with
  X, not on the NES pad) both read $90; `--record` writes `RCIN`, 2, `nes`
  and 5 bytes a frame; a `gb` recording is refused (exit 2, and by `nes`
  itself). `gb` records, replays its own recording.
- **Templates**: nesrecomp and gbrecomp output (nestest with its hints,
  cpu_instrs, both interpreter switches) byte for byte the same as before
  the address type changed.
- **Builds**: the suite passes with `RETROCAST_STRICT=1`; NES and Game Boy
  alone with gcc and `-Werror`; `nes` and `gb` (MSVC) run with a mono and a
  stereo audio device.

## 2026-11-18 · Layout: core/ and systems/nes/, the frontend behind system.h
- **What**: the NES code moved to `systems/nes/` (recomp/, runtime/, tests/,
  games/, its own CMakeLists.txt); `core/` holds what other systems will
  share: input recordings and pad bits, and the SDL3 frontend, which now
  reaches the console only through `core/frontend/system.h` (the NES:
  `systems/nes/frontend.c`: loading, saves, frame, palette, region and overscan,
  F6, the jam message, misses). Settings the frontend does not know go to
  the system (`sys_setting`).
- **Same output**: the old (before the PC markers, 978c5b6) and the new
  nesrecomp, run with the same arguments on every 50th archive of a
  ~4,000-ROM NES set and every 200th FDS disk: 72 programs byte-identical,
  11 games on unsupported boards refused alike; `cpu_switch.inc` identical.
- **Correction** (PC markers, below): its "9 programs byte-identical" compared
  only 4 fresh files (the interpreter switch, nestest, the FDS BIOS and one
  game); the other 6 in `build/gen/` were left from earlier
  configurations. The comparison above covers that change too.
- **Frontend**: `nes` with a game and `fds` with a disk run 120/300 frames
  and exit cleanly; without a game, the usage line and exit code 2; a fresh
  `nes.ini` has the same lines as before (the NES keys now grouped after
  the general ones).
- **Release kit**: `tools/release/make_release.py` (Windows x64) stages `core/` and
  `systems/nes/`; its kit check recompiles a generated ROM with the staged kit
  (window and headless program) and runs it: passes.
- **Tests**: as before (the 3 nestest tests could not download their log).

## 2026-11-18 · Instruction templates: PC markers instead of text matching
- **What**: c6502.c's templates name every use of the PC with a marker
  (`@F` operand fetch, `@R` read at the PC, `@P` its value, `@I` step,
  `@J` jump, `@B` taken branch); emit.c `expand` turns them into run-time
  C (interpreter switch, operands in the next window) or constants
  (recompiled blocks). Replaces `sub_pc`, which found `rd(c, c->pc++)` and
  `c->pc = ` by their text.
- **Same output**: `cpu_switch.inc` and the generated C of all 9 configured
  programs (8 games and the FDS BIOS) are byte-identical to before.
- **Mutations**: a literal `rd(c, c->pc++)` in a template stops nesrecomp
  ("c->pc in a template"); an absolute-mode template that skips its high
  byte fetch stops the build at the first such instruction. A high byte
  read with `@R` instead of `@F` is right in recompiled code (the PC is
  preset) and wrong in the interpreter, which the CPU tests catch.
- **Tests**: as before; the 3 nestest tests could not download their log
  (qmtpro.com's certificate has expired).


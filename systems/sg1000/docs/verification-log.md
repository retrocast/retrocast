# SG-1000 and ColecoVision verification log

What was checked, how, and the result. Newest first. A claim without a
reproducible check is not "verified".

Checks of shared parts (the TMS9918A, the SN76489): [docs/verification-log.md](../../../docs/verification-log.md).
The MSX1 was a mode of this system until it moved to [systems/msx](../../msx/docs/verification-log.md).

## 2026-12-13 · P8: release
- **What**: `sg1000` in the default `SYSTEMS`; `sgrecomp` in the release
  (`NAMES`), its notes and `dist/README.txt`; the kit check recompiles an
  SG-1000 and a ColecoVision cartridge (`tiny_z80_roms`); the site's
  SG-1000 and ColecoVision lists (`site_data.py`: the BIOS found by CRC,
  `--system sg|col`). The sweeps showed a TMS9918A bug on Windows: MSVC
  19.51 `/O2` drew pixel 7 of a pattern row set when it was clear (a
  stroke beside every letter), so most pictures differed by 1-3% while RAM
  matched; gcc, clang and `/Od` drew it right. The pattern loops now read
  each bit by its place instead of shifting (`core/devices/tms9918.c`), and
  `sg_tests` checks a whole row.
- **How**: the Emulicious and Gearcoleco sweeps again (Gearcoleco's core
  from the libretro nightly, in `.tools/gearcoleco`), on the No-Intro sets.
  Donkey Kong's picture against WSL gcc's `sg_headless`; `sg_tests` against
  the old loop. The kit check's new steps by hand (`tiny_z80_roms`, a build
  with those `ROMS`, each `--diff` and `retrocast --headless`).
  `site_data.py` on both sets for the compatibility pages.
- **Result**: SG-1000 213 of 240 at 99.9%+ at frame 120 and 212 at frame
  600; ColecoVision 194 of 199 at frame 900 and 188 at frame 1800 (before
  the fix: 21 and 16). Donkey Kong's picture equals gcc's; `sg_tests`
  fails on the old loop and passes now; the kit steps pass. The lists: 95
  SG-1000 titles of 100 boot (the SF-7000 disks don't load), 157
  ColecoVision titles of 171 (the 14 partial show two colours, 13 of them
  100% Gearcoleco's picture).
- **Not checked**: a release build (`make_release.py`) end to end; the site's
  pictures (uploading them is the maintainer's step); why P1's sweep gave
  216 at frame 120 and 195 at 900 (perhaps another Gearcoleco build).

## 2026-12-12 · P7: the build contract
- **What**: `cmake/detect_system.cmake` reads SG-1000, ColecoVision and
  MSX files as their C detectors do; the `ROMS` loop sends both machines to
  `sg_recompile(NAME ROM MACHINE)`, which with `FRONTEND` builds the window
  program (`colecovision_system` for a ColecoVision game, its settings in
  `NAME.ini`: `CV_APP`). `COLECO_BIOS` gives its trace the BIOS. The
  window keeps the ROM code it interpreted in `NAME.misses`
  (`sg_misses_save`, merged as the PC Engine's); a recompiled game's own
  ROM keeps its states next to the program.
- **How**: `tests/test_detect.py`'s CMake comparison with eight SG-1000,
  ColecoVision and MSX files. A build (MSVC) with `-DROMS` of Champion
  Baseball, Donkey Kong (ColecoVision) and Nemesis 2: each program against
  `retrocast` with `--play` at frame 1800, pictures compared byte for
  byte. Each window program 600 frames under SDL's dummy video driver, then
  a rebuild; with `AUTO_HINTS=OFF`, Champion Baseball's coverage before and
  after. The same `ROMS` built with gcc and `-DWERROR=ON` in WSL (GNU ld's
  one-pass link order).
- **Result**: the rules agree; gcc links all three programs; all three pictures identical; Champion
  Baseball wrote 143 misses and went from 96.8% to 99.3% recompiled. With
  `AUTO_HINTS` on, the misses written were DD CB / FD CB instructions only,
  which stay interpreted.
- **Not checked**: running the gcc-built programs; `EMBED_ROM=OFF`.

## 2026-12-12 · P6: save states
- **What**: `sg_save`/`sg_load` (`runtime/sg1000.c`), as the Master
  System's: the machine's struct with its pointers cleared; the game's CRC
  with the machine (a ColecoVision state is refused on an SG-1000 and the
  reverse); on loading, what the game fixes taken from it, the TMS9918A's
  registers (`tms9918_fix`, new) and the SN76489's cut to their bits, the
  clocks checked. `fuzz_state_sg1000` on a made-up game (`tests/fuzz`);
  `tests/state_hashes.py` has it. The detector: a `.sg` file with the MSX's
  "AB" header at 0 or 16 KB scores 45, over the MSX's 60 with the extension
  and under it without (the 16 Taiwanese MSX conversions went to the MSX).
- **How**: `scratch/rt/all.py` (not committed): every cartridge of the
  No-Intro sets through `retrocast --headless`: 600 frames, then 300 saved
  and 300 loaded; the last pictures and the joined sound compared byte for
  byte. A state of another game and of another system loaded. A
  libFuzzer run of `fuzz_state_sg1000`, 120 s under ASan and UBSan (WSL,
  clang). `state_hashes.py` twice.
- **Result**: 239 of 239 SG-1000 / SC-3000 cartridges and 199 of 199
  ColecoVision ones equal (the SF-7000 disks and the Monitor Test aren't
  opened); both wrong states refused with their reason; 68,825 fuzz runs,
  no crash; the same hash.
- **Not checked**: states with `--play` input (the sweep ran without
  input); loading in the window by hand.

## 2026-12-12 · P5: the window
- **What**: `systems/sg1000/frontend.c`: `sg1000_system` and
  `colecovision_system` in `retrocast` (settings in `[sg1000]` and
  `[colecovision]`), detectors (`runtime/detect.c`: `.sg`/`.sc` and a size
  up to 48 KB, scoring under a headerless Master System ROM; the
  ColecoVision's $AA55/$55AA), the ColecoVision BIOS by the `bios` setting
  (`file_read_beside`, new in `core/file.c`), the keypad's other digits from
  the keyboard (held 6 frames), `--play` as `sg_headless`'s. A failed open
  leaves the last game playing. The Z80's `Z80_PREFIX` now skips programs
  of several systems, as `CPU6502_PREFIX` does (two Z80 copies in one
  `retrocast` redefined it).
- **How**: `retrocast --headless` against `sg_headless`, 600 frames of
  Champion Baseball and 900 of Donkey Kong with `--play`: the last
  pictures compared byte for byte. A ColecoVision game without its BIOS.
  `tests/test_malformed.py` with the SG-1000 and the ColecoVision added
  (noise BIOS files beside the broken games).
- **Result**: both pictures identical; the missing BIOS is refused with its
  message; no broken file crashes.
- **Not checked**: the window itself (picture, sound, keys) by hand; the
  menu's Controls tab drawing of the two pads; `test_detect`'s C cases with
  every system built.

## 2026-12-12 · P4: the recompiler
- **What**: `sgrecomp` (`systems/sg1000/recomp`), smsrecomp without pages:
  the cartridge's code into C blocks keyed by address, only where its ROM
  always gives the byte (`sg_code_at`: not cartridge RAM, the ColecoVision's
  BIOS or open bus). A block returns at `SG_STOP`: the line's end, HALT, an
  interrupt the SG-1000's Z80 would take, or a change of the ColecoVision's
  NMI line. Entry points: the vectors, the ColecoVision header's start
  address and RST/NMI jumps, `sg_headless --misses` traces. The program
  records the ROM's hash and the machine; it runs only on both matching.
- **How**: `tests/sg1000/test_recomp.py`: the Master System's
  random-instruction ROM as an SG-1000 cartridge, 600 frames under
  `--diff` (CPU, RAM, VRAM, VDP, PSG, the picture and the frame position
  compared after every frame). Ten games traced for 1800 frames with
  `--play`, recompiled from the trace, then 1800 frames under `--diff`:
  Flicky, Girl's Garden, Champion Baseball, The Castle (RAM at $8000),
  King's Valley (Taiwan, RAM at $2000), Othello (RAM at $8000), Donkey Kong,
  Venture, Zaxxon, Lord of the Dungeon (RAM at $E000), on the ColecoVision
  BIOS. Champion Baseball's picture with no recompiled code linked is the
  same as before.
- **Result**: no difference in any. Recompiled share of the T-states: the
  random ROM 100%; SG-1000 games 79-100%; ColecoVision games 26-93% (the
  BIOS's routines run in the interpreter: roadmap 12).
- **Not checked**: a game recompiled through `-DROMS` (P7); speed against
  the interpreter; MSVC (built with Clang only).

## 2026-12-12 · P2: the ColecoVision
- **What**: the ColecoVision on the SG-1000's machine (`sg_init_coleco`),
  from MAME's `coleco.cpp`: the 8 KB BIOS at $0000, nothing at
  $2000-$5FFF, 1 KB of RAM mirrored over $6000-$7FFF, the cartridge at
  $8000 (up to 32 KB, $FF past its end); I/O decoded by A7-A5: $80 and $C0
  pick the controllers' keypad or joystick half, $A0 the TMS9918A, $E0 the
  SN76489 (writes) and the controllers (reads, A1 the pad); the VDP's
  interrupt on the NMI, taken on its rise; one wait state on every M1. Lord
  of the Dungeon's 2 KB of cartridge RAM, written at $E000-$E7FF and read at
  $E800-$EFFF, picked by CRC (the two in Gearcoleco's table). `sg_headless`
  gains `--bios` and `--ram`.
- **How**: `sg_tests` (the memory map and its mirrors, the refusals, the
  VDP and PSG ports, both controller halves and two keys together, the M1
  wait, one NMI a frame and none while the line stays up, Lord of the
  Dungeon's RAM). The No-Intro ColecoVision set (199 cartridges; the BIOS
  left out, and the Monitor Test, which Gearcoleco refuses for its missing
  header; ours runs it) through `tools/reference/coleco_gearcoleco_sweep.py`
  against Gearcoleco 1.8.2-11-gc6412a6 (its libretro core, the same BIOS),
  from power-on with no input, at frames 900 and 1800 (the BIOS screen
  lasts to about frame 770): RAM pairs the frames, then the picture is
  compared. `libretro_dump.c` now builds on Linux too (dlopen).
- **Result**: frame 900, 195 of 199 at 99.9%+ of Gearcoleco's picture (197
  at 99%+); frame 1800, 188 of 199 (193 at 99%+). RAM is equal in 60
  games at frame 900 and differs in 8 bytes or fewer in 153.
- **What the comparison needed**: Gearcoleco fills RAM with bytes of its
  own at power-on, and some games seed their random numbers from it
  (Artillery Duel sums all of RAM at $8071 while clearing it); ours now
  starts from Gearcoleco's RAM after its first frame (`--ram`): Steamroller,
  The Heist and Berenstain Bears then match. Gearcoleco runs NTSC whatever
  the name says (its timing option is not set): ours runs NTSC in the
  harness too, and with it Tank Wars (Europe) matches byte for byte to
  frame 700. Gearcoleco's frames seem to end at another line than ours
  (its RAM after frame 1 holds nothing the cartridge wrote, ours does):
  the few bytes that differ in most games are on the stack ($6380-$63FF).
- **Found and fixed**: Lord of the Dungeon drew code bytes in place of its
  logo: it writes its names at $E021 and reads them back at $E821, its
  cartridge's RAM; Gearcoleco's table flags it. Now 100%.
- **The differences, looked at**: Artillery Duel (81-83%), random terrain
  (its seed, the RAM sum, still differs: the RAM loaded is one partial frame
  in); Slurpy and Fraction Fever, the same screen with things elsewhere,
  their RAM apart from frames 15 and 21; Beamrider and Sector Alpha (92%
  at frame 1800), another moment of the same animation; Chuck Norris, the
  bottom line switching between two texts at another moment. None was
  traced further. Not looked at: Meteoric Shower, Jukebox, Video Hustler,
  Threshold and Alcazar (98-99.9%, frame 1800 only).
- **Not checked**: openMSX (the issue's reference for the ColecoVision; not
  installed); PAL against any reference; the sound; keypad keys 5 to 0
  (no button gives them yet); `libretro_dump.c` on Windows after the change
  (no compiler for it here); against a console.

## 2026-12-12 · P1: the SG-1000
- **What**: the SG-1000 and SC-3000 with a cartridge (`systems/sg1000/runtime`):
  the Z80 at 3.58 MHz, 1 KB of RAM mirrored over $C000-$FFFF, ROM up to
  48 KB (under 32 KB repeated to $7FFF), the cartridges with RAM of their own
  by CRC (Genesis Plus GX's table: The Castle 8 KB at $8000, Othello 2 KB at
  $8000, 14 Taiwanese MSX conversions with 8 KB at $2000, five with 8 KB at
  $C000, three with 2 KB at $C000), the TMS9918A on $BE/$BF, the SN76489 on
  $7F, the pads on $DC/$DD, Pause on the NMI, 262 or 313 lines of 228
  T-states. The TMS9918A is new in `core/devices/tms9918.c`: modes 0-3 and
  MAME's mixes, the register masks, the read-ahead, the fifth-sprite number,
  collisions of transparent sprites, the early clock bit, the data sheet's
  colours. `sg_headless` runs a cartridge; `sg_tests` checks the machine on a
  cartridge built in the test.
- **How**: `sg_tests` (memory map and cartridge RAM, ports, each mode's
  pixels, the fifth sprite and its number, collisions, the frame interrupt,
  Pause, pads). The No-Intro SG-1000 set (213 .sg, 27 .sc; the 7 SF-7000
  disks left out) through `tools/reference/sms_emulicious_sweep.py` against
  Emulicious (build of 2026-03-27), which runs these cartridges on its Master
  System: work RAM pairs the frames, then the picture is compared, from
  power-on with no input, at frames 120 and 600. Every cartridge also for 900
  frames with `--play`.
- **Result**: frame 120, 216 of 240 at 99.9%+ of Emulicious's picture (227 at
  99%+); frame 600, 212 of 240 (219 at 99%+). With `--play`, 218 of 240 end
  on a picture of three or more colours; the others are 17 SC-3000 programs
  waiting for the keyboard, Terebi Oekaki (its tablet), the M2 test
  cartridge, and Elevator Action and Bomberman Special (Taiwan) between two
  screens at that frame (all three match Emulicious at frame 600).
- **The differences, looked at**: The Castle (66.7% at frame 600) and Rally-X,
  Road Fighter (Chinese logos), Tank Battalion and Pippols (93%): Emulicious
  stays on garbage or the DahJee / Jumbo logo, as our Master System core does
  without their RAM; here they reach their titles. Arno Dash v1.00 (70%):
  Emulicious garbles its text, likely VRAM writes made faster than the chip
  takes them; v1.03 matches (roadmap 8). Congo Bongo (94%): the title shows
  "Congo" and "Bongo" in turn every 60 frames, the other one first; both
  emulators' work RAM is the same to frame 63 and differs at frame 64 at
  $C05E, which the game reads from no port (likely the R register, so the
  instruction timing around the interrupt; roadmap 9). C_So!, Champion
  Boxing, Champion Pro Wrestling and Hustle Chumy at frame 600: the same
  scene with the players elsewhere.
- **Tried and left out**, on the 74 cartridges below 99.9% in a first sweep: 8 sprites a line
  (one more match at frame 120, one fewer at 600), and one instruction run
  before the interrupt, as ours does on the Master System (4 more at frame
  120, 3 fewer at 600). Both stay as the TMS9918A does it in MAME.
- **Not checked**: the sound against a reference; PAL timing (no reference
  run); the SC-3000's keyboard and the SF-7000; against a console.

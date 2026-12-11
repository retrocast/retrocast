# Master System verification log

What was checked, how, and the result. Newest first. A claim without a
reproducible check is not "verified".

Checks of shared parts: [docs/verification-log.md](../../../docs/verification-log.md).

## 2026-12-11 · Game Gear stereo
- Port $06 (SMS Power, I/O Port Map) is kept by the PSG: bit n puts channel
  n on the right, bit n+4 on the left; $FF at power-on and always on a
  Master System. The PSG mixes the two sides apart, each with its own DC
  filter; the system outputs two channels. Save states are version 2.
- `sms_tests` test_stereo: with $06 = $01 a tone is heard on the right and
  the left is silent on a Game Gear; on a Master System port $06 is not
  written and both sides are equal. ctest 3 of 3; `tests/mastersystem`.
- The 819 Game Gear cartridges for 1,200 frames, the WAV's two sides
  compared: 120 differ in more than 1% of samples (James Bond 007 - The
  Duel 93%, Phantasy Star Gaiden 82%, Ninja Gaiden 80%); no cartridge in
  SMS mode does. The picture and RAM cannot change: $06 feeds only the mix.
- Not checked: the sound against a reference emulator or a console.

## 2026-12-09 · The BIOS's VDP state, the frame flag before its interrupt
- **What changed**: the VDP starts with the registers the BIOS leaves (R0 $36,
  R1 $80, R2-R5 $FF, R6 $FB, R10 $FF, as Genesis Plus GX) and the line counter
  at $FF; before, every register was 0. When the frame flag rises, one more
  instruction runs before the interrupt is taken, so a loop polling the status
  port can see the flag (it rises within an instruction on the console).
- **How**: the 30 titles `site_data.py` marked partial (a blank screen) were run
  in Emulicious with the console's BIOS (`SmsEmulicious.java` takes it as a
  fifth argument; Game Gear BIOS (USA), Master System BIOS v1.3). Eight showed a
  picture with it. Monster Truck Wars polls the status port at $11E8 with
  interrupts on; our interrupt always took the flag first. Then the Emulicious
  sweep (without the BIOS) over the 1,513 files again.
- **Result**: Sega Chess, Gangster Town, Honoo no Toukyuuji - Dodge Danpei and
  Monster Truck Wars now boot: 773 of 797 titles boot, 24 partial (was 767
  and 30). Frame 600 pictures at 99.9% or better: 1,269 to 1,279; below 90%:
  81 to 74. Chicago Syndicate and Rise of the Robots (Game Gear) to 100%.
  Lower than Emulicious without its BIOS, but the same as Emulicious with it:
  Speedball (63%) and Shooting Gallery (63%), whose title Emulicious without
  the BIOS draws garbled; Monster Truck Wars (Emulicious without the BIOS stays
  blank).
- **Not checked**: Empire Syndicate, Pac-Attack, Sonic's Edusoft and BreakThru!
  still stay blank here but show a picture in Emulicious with the BIOS; the
  sweep itself still runs Emulicious without the BIOS.

## 2026-12-09 · Palette per line, the 224-line mode, ZEXALL
- **What changed**: each line keeps the palette it was drawn with
  (`sms_pixel`), so palette changes between lines show. Mode 4's 224-line
  mode (M1 and M2): names at (reg 2 & $0C) << 10 | $700, vertical scroll
  over 256 lines, no $D0 end of the sprite list, vblank and the line
  counter at line 224, the V counter's jump after $EA (NTSC) or $102 (PAL).
  The Game Gear's LCD stays at the active area's centre (line 40 in 224-line
  mode); the window program shows the middle 192 lines of a 224-line picture.
  `sms_headless --sram FILE` writes the cartridge RAM at the end.
- **Harness**: `sms_emulicious.py` now runs Emulicious on a copy of the game in
  an empty folder: it keeps cartridge RAM in a .sav beside the game and loaded
  it on the next run, so a second sweep started those games from saved data.
  For a Game Gear game it also tries the 224-line LCD window (16 lines lower).
- **How**: the Emulicious sweep (`tools/reference/sms_emulicious_sweep.py`,
  Emulicious build of 2026-03-27) over 718 .sms and 795 .gg No-Intro dumps,
  then again with these changes. ZEXDOC and ZEXALL 0.21 (maxim-zhao/zexall-sms)
  run for 1,500,000 frames with `--sram`. `site_data.py` made the
  compatibility list: 797 titles, 767 boot, 30 partial.
- **Result**: ZEXDOC and ZEXALL: "Tests complete", 79 of 79 lines OK.
  Frame 600 pictures at 99.9% or better: 1,249 to 1,269 of 1,513; below 90%:
  94 to 81. Frame 120: 1,263 to 1,264. Fixed: World Cup Italia '90 (68% to
  100%, palette), Micro Machines and Micro Machines 2 (Game Gear), Cosmic
  Spacehead (Game Gear) (62-68% to 100%, 224-line mode), The Excellent Dizzy
  Collection (35% to 100%), GG Aleste II and Power Strike II (47% to 98% and
  96%). 130 files better, 111 worse, most of the worse by less than 1% (the
  frame the picture pairs with). Worse by more: Memoria Master and Sitio do
  Picapau Amarelo (Brazil), which Emulicious draws garbled.
- **Not checked**: Madou Monogatari A's fade by eye; the 240-line mode; the
  window program's picture in the 224-line mode.

## 2026-12-04 · Every game against Emulicious; .gg and .sms decide the mode
- **How**: `tools/reference/sms_emulicious_sweep.py` runs each `.sms` and `.gg`
  from power-on with no input in Emulicious (its core classes driven by
  `SmsEmulicious.java`, no BIOS) and in `sms_headless`, and compares frames
  120 and 600: work RAM byte for byte (each frame matched to the closest of
  ours by RAM, within 10) and the picture (Emulicious's active area at a fixed
  place in its 342 x 262 frame), scored after mapping each of our colours to
  Emulicious's it most often covers; our pictures from two frames before to
  two after are tried.
- **Fixed**: the header's region decided the Game Gear mode before the file
  name, so Star Wars, Wolfchild, James Pond II, Tesserae and Doraemon (.gg
  with a Master System region) ran as Master System games, with wrong colours
  or black, and OutRun Europa (.sms with a Game Gear region) as a Game Gear
  game. Now `.gg` and `.sms` decide, as Emulicious does; the region only for
  other names. Star Wars, Wolfchild and OutRun Europa then match Emulicious
  in RAM and every pixel. `sms_tests.c` checks the rule.
- **Result** (1,394 files, every one run by both; licensed games at frame 600):

  | | Master System | Game Gear |
  |---|---|---|
  | Compared | 435 | 439 |
  | RAM identical | 48 | 77 |
  | RAM 1-16 bytes off | 276 | 278 |
  | RAM more | 111 | 84 |
  | Picture 99.9% or better | 364 | 365 |
  | Picture below 90% | 32 | 17 |

- **Open**: Madou Monogatari A's fade changes colour within the frame in
  Emulicious, not in ours; Micro Machines 2 (Game Gear) is scrolled
  differently; Power Strike II and GG Aleste II drift far apart by frame
  600. The Brazilian Mega Drive 4 built-in games (Fabrica de Chocolate and
  others) score low because Emulicious draws them garbled; ours shows their
  title screens.

## 2026-11-23 · S4 · the Game Gear mode
- **Self-checks** (`sms_tests`): the mode from the header and the file
  name, two-byte palette writes to colours 3 and 31, ----BBBBGGGGRRRR
  colours, port $00 with and without Start (export and Japan), Start
  without an NMI, port $00 writes not reaching $3E, 60 Hz only.
- **Games** (900 frames of `--play`, `--ppm` checked by eye): Aladdin
  (beta), Columns, Defenders of Oasis (beta) and Micro Machines (beta, the
  Codemasters mapper) show their title or intro pictures in the right
  colours.
- **Boot test** (`TestGameGearBoot`, `--play` taps Start on a Game Gear
  during the title screens): Columns, Ecco - The Tides of Time, Defenders of
  Oasis and Micro Machines end on pictures of 4+ colours. Ax Battler was
  left out: its story text runs 70 s before the title, which Start does not
  skip (it reaches the title at 4,500 frames).
- **Recompiled** (`-DROMS`, 3,000 frames of `--play --diff --coverage`):
  Columns 99.1% and Micro Machines 94.5% of cycles recompiled, no
  difference.
- **Builds**: MinGW gcc with `-DWERROR=ON -DTESTS=ON`, every system;
  `test_detect` agrees between the C detectors and the CMake rules.
- **Not checked**: the window program by hand; stereo (not done).

## 2026-11-23 · S3 · the Z80 recompiler
- **Random instructions** (`smstest_random`, `tests/random_rom.c`): 6,391
  instructions from the base, CB, ED, DD and FD tables, memory writes
  through HL, BC, DE, IX, IY and (nn) pointed at RAM, conditional JR, DJNZ
  and JP over a few NOPs. All recompiled (100.00% of cycles); 600 frames,
  no difference. Mutation checks: without the jump end of a block after
  `@B` (conditional branches) the diff fails in frame 0; without `qprev`
  cleared after a DD/FD prefix it fails in frame 6.
- **Games** (built through `-DROMS` with the 6,000-frame trace, then 3,000
  frames of `--play --diff --coverage`): no difference in any of the ten.
  Recompiled share: Alex Kidd in Miracle World 89.3%, Captain Silver
  88.5%, Cosmic Spacehead 67.7%, Fantastic Dizzy 85.5%, Fantasy Zone
  92.6%, Hang On 85.7%, Micro Machines 82.8%, Phantasy Star 99.4%, R-Type
  99.9%, Wonder Boy in Monster Land 99.3% (the three Codemasters games on
  their own mapper).
- **Speed** (the same 3,000 frames, best of two): the recompiled programs
  take 0.9-1.0 times the interpreter's time (about 1 s each). Without
  drawing the picture, the interpreter needs 0.27 s of Phantasy Star's
  1.01 s: the CPU is a quarter of the work, and recompiling it does not
  make it cheaper here.
- **Builds**: MinGW gcc with `-DWERROR=ON`, every system with the frontend
  and two recompiled games (`NAME` and `NAME_headless`); the Python suite
  with `RETROCAST_STRICT=1`. MSVC with `-DWERROR=ON` for the Master System.
- **Not checked**: the window program's `NAME.misses` round trip by hand
  (the same functions as `--misses`, which the build uses); public Z80
  test ROMs against the recompiler.

## 2026-11-23 · S1-S2 · the machine, detection and window program
- **Self-checks** (`sms_tests`): the header and its region, the Sega
  mapper (power-on banks, the fixed first 1 KB, bank wrap, registers
  written through to RAM, cartridge RAM's two banks), the Codemasters
  mapper, pads and the TH lines, port decoding by A7/A6/A0, the V counter's
  jump, the VDP's read buffer, registers and CRAM, colour decoding, a
  4-bitplane tile plain, flipped and scrolled, a sprite from the split
  table, the hidden left column, the ninth sprite on a line, one frame
  interrupt a frame, the line interrupt's period, a frame's T-states (262
  and 313 lines of 228), 735-736 samples a frame, Pause as an NMI on the
  press only, a state saved and loaded. All pass.
- **Games** (`sms_headless --play`, every 5th game of the No-Intro set in
  `D:\roms\Sega - Master System - Mark III`, BIOS images left out, 137
  games; the most colours on screen at frames 300, 900, 1,500 and 3,000):
  124 reach a title screen or play, by the count or checked by eye (Great
  Golf, The Simpsons - Bart vs. The World). Not: 11 Korean unlicensed
  games (other mappers, or the VDP's older TMS9918 modes, not modelled), a
  prototype that never turns the display on (Sonic's Edusoft), and The
  Addams Family after the scripted button presses (its intro, attract mode
  and title play without input; with them the screen stays one colour,
  not yet investigated). Pictures looked at: Alex Kidd in Miracle World,
  Fantasy Zone, Hang On, R-Type, Wonder Boy in Monster Land, Phantasy Star
  (title, story, town), Cosmic Spacehead, Fantastic Dizzy, Micro Machines.
- **Sound**: Alex Kidd, 10 s: 735.9 samples a frame (44,100 Hz at 59.92
  frames a second), peak at a third of full scale, nothing clipped. Not
  compared with a recording of a console.
- **Detection** (`tests/test_detect.py`, `system_detect` and
  `cmake/detect_system.cmake` on the same files): headers with a Master
  System region, a headerless `.sms` (weak, the extension decides), the
  same file as `.bin` refused, a Game Gear header refused. All 137 sampled
  games are named `sms`.
- **Builds**: MinGW gcc with `-DWERROR=ON`: Genesis and Master System
  alone, and every system with the frontend (`retrocast` links the
  Genesis's Z80 and this system's prefixed copy). The whole Python suite
  passes with `RETROCAST_STRICT=1` (157 tests; the skips need game ROMs of
  other systems).
- **Not checked**: public test ROMs (ZEXALL on the console, VDP test
  ROMs); PAL timing and the picture against a console.

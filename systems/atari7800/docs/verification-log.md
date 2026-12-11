# Atari 7800 verification log

What was checked, how, and the result. Newest first.

## 2026-12-11 · Shared POKEY timing

- POKEY timer resets, IRQ status and serial timing changed during the Atari
  5200 Acid5200 work. The POKEY unit test checks the divider and reset
  boundaries. The Atari 7800 save-state format version increased.
- MSVC Release CTest passed all five `atari7800_` suites, including the
  two-POKEY interrupt test, save/load and interpreter/recompiler lockstep.
  The same suites passed with Clang 21 ASan/UBSan.
- The 243 cartridges against A7800, frames 120 and 600, compared with the
  last sweep from main: the first build jammed Donkey Kong XM (Demo, NTSC)
  at frame 158. It reads IRQST before setting SKCTL, and the new "serial
  output complete" bit (bit 3, low while idle) made it read $F7 where A7800
  gives $FF. The bit now stays high while SKCTL holds the serial logic in
  reset (a shortcut, in `pokey.c`); Acid5200 still passes all 47, and the
  sweep is then identical to main's in all 481 rows.
- Not checked: Atari 7800 audio against A7800 after this change, and what a
  console's IRQST reads in SKCTL's reset mode.

## 2026-12-11 · The RIOT at the CPU's clock
- **Food Fight (Europe)**: its title loop is paced by the RIOT timer (TIM1024T
  = $FF, then wait while INTIM >= $E4) and counts its 16-bit title timer
  ($7B/$7C) once per pass. A7800 made about 1.28 passes a PAL frame, ours
  0.86: ours clocked the RIOT once per 6 master clocks (1.19 MHz, the speed
  of a slow TIA/RIOT access), MAME's a7800 at the CPU's 1.79 MHz all the
  time (`MOS6532(config, m_riot, clock/8)`). Ours now ticks it every 4
  master clocks. The USA versions use another loop and matched either way.
- **Sweeps** (`a7800_sweep.py`, A7800 v5.2, both clocks with the same
  binary): the No-Intro set (123): 233 of 246 frames unchanged, 8 better, 5
  lower; the 243-cartridge set: 455 unchanged, 12 better, 9 lower. Better:
  Food Fight (Europe) at 600 (97.4%, 565 bytes → 99.8%, 19), Xevious (Europe)
  (98.2% → 99.3%), Boom! (99.6% → 100%), Super Huey (14-17 bytes → 6-9).
  Lower: Dragon's Cache 2021 (100% → 99.9%); the rest by RAM bytes only
  (Space Duel PAL 26 → 61, Asteroids Deluxe, Alien Brigade, Desert Falcon:
  1-13). compatibility.md regenerated from the second set: 140 boot (139),
  Pirate Cove partial → boots.
- The three ctest suites pass. Save state version 2 (the RIOT phase is
  now 0-3).
- **Not checked**: real hardware; whether the 6532 really keeps counting at
  1.79 MHz while MARIA halts the CPU (MAME's clock is continuous; so is ours).

## 2026-12-04 · Gaps redone against A7800, on 124 cartridges

- `tools/reference/a7800.py` runs a game in A7800 5.2 and in ours from
  power-on through the BIOS, with no input, and compares RAM ($1800-$27FF,
  `A78_RAM` logs ours after every frame) and the picture at given frames.
  A headerless dump gets an .a78 header with the board ours picks
  (`image.c`'s CRC table), so both run the same board. Each A7800 frame is
  matched to the closest of our frames by RAM, and the picture is scored with
  each of our colours mapped to A7800's. `a7800_sweep.py` ran the No-Intro set.
- 123 compared; the Development Card fails in ours (a jam opcode, as known).
- Frame 120 is still the BIOS logo in every game; its colour cycle is a
  frame or so apart, so scores there are 99.4%.
- Frame 600: RAM identical in 12 games, 1-10 bytes in 71, more in 40. Our
  matching frame is 5 before to 7 after A7800's. Pictures: 93 at 99.9% or
  more with colours mapped, 110 at 99% or more.
- Looked at the lowest: Food Fight (Europe) is on its title where A7800 is in
  the demo (565 bytes; the USA versions match). Tomcat, Joust, Sentinel,
  Xevious and the Monitor Cart show the same picture in other colours, and
  Pit Fighter is a few frames apart. The High Score Cartridge prototype's
  stripes are out of step.
- A7800 5.2's default NTSC palette isn't the "Hot" table ours takes from its
  source (every colour of the Monitor Cart's grid differs a little, e.g.
  $01 0x1e1e1e here, 0x0d0d0d there). Hot was chosen on purpose, so this is
  noted, not listed as a gap.
- PAL and NTSC drift alike (PAL: 9 of 49 identical, 13 over 10 bytes).
- Not checked: input, sound, frames past 600, the cause of each drift.

## 2026-12-03 · Headerless dumps

No-Intro's 7800 set is headerless `.bin`, which scored 10 (below the 30 a
file needs) and was refused. A dump whose last page has the bytes the BIOS
checks for 7800 mode ($FFF8 = $FF, $FFF9 = $47-$F7 by 16) now scores 60, in
`detect.c` and `cmake/detect_system.cmake`. `system_detect` over the set: 119
of 124 games found (before: none); Double Dragon (both), Rampage, the High
Score Cartridge and the Pole Position II beta don't carry those bytes and
still need `.a78`. The 848 2600 dumps detect as before (804 as 2600, 44
refused; none taken for a 7800). `tests/test_detect.py` (all systems) passes
with a headerless case and one signed below $4000.

## 2026-12-03 · A7800's palettes

The colours are now A7800's (the 7800 community's reference build of MAME's
driver), parsed from its source: NTSC "Hot" (Trebor's Pro Palettes v7, the
luma calibrated on the CPS 7800 diagnostic cartridge) and PAL "Cool", its
own table rather than the NTSC one shifted a hue. `atari7800_machine` checks
the first and last entries of three hues in both; all 9 tests pass. Not
checked: by eye in the window.

## 2026-12-02 · Lazy clock (#71)

The machine runs only at a point of the line (the DMA, its end) or when a
register is touched; accesses to plain memory only count their clocks. The TIA
runs its sound alone (its picture is never shown, so its collision latches stay
clear), and the RIOT skips to its next event. All 124 cartridges were run 600
frames of scripted play in the program before and after: every pixel of every
frame and every sound sample are the same. All pass `--state` at frames 97 and
900 and 900 frames of recompiled lockstep. Ninja Golf, 3,000 frames (gcc 15.2,
`-O3`): 3.6 s before, 0.68 s now; Ballblazer (POKEY, still run cycle by cycle)
4.4 s and 1.9 s. Recompiled code stays no faster than the interpreter (0.72 s):
the picture and the sound take most of the time. A table in place of the
blocks' `switch`, a shorter check before each block and shared bus helpers were
tried and gained nothing, so they are left out. States of older builds do not load.

## 2026-12-02 · P8 release (#71)

In the default `SYSTEMS`, the kit, the docs and the site. `make_release.py` with
MSVC built SDL3 and every program, recompiled a cartridge made in the check with
the staged kit, ran it with `--diff`, ran the headless program, and packed the
archive. `tools/release/site_data.py` over the No-Intro folder (no upload): 68 of 70 games
boot. Pole Position II's beta is in the
same entry as the release, which boots. The diagnostic cartridge counts as
partial (two colors or fewer) and the development card as not yet. Not checked: the release build on Linux and macOS.

## 2026-12-02 · P7 the build contract (#71)

`ROMS` with Ninja Golf (USA), copied as `Ninja #1 & 'Golf'! (USA).a78` was configured and
built (gcc 15.2, Ninja) with `AUTO_HINTS` and `EMBED_ROM` on and off, all four
ways, with `FRONTEND` where hints were on: `NAME`, `NAME_headless` and
`retrocast` build. Each `NAME_headless --diff` passed 600 frames, 99.8% of the
cycles recompiled with hints. The recompiled frontend was run as the window
runs it, without a file: its 900 pictures are the interpreter's, and its
`NAME.misses` took the next recompile from 5,782 to 6,456 instructions; a second
run with nothing new left the file alone. `AUTO_HINTS` now traces scripted play
(`--play`), and
`NAME.misses` beside the program is always read: it replaces the hand-made
`NAME.trace` the P4 section describes. Not checked: MSVC and the Makefile
generators with a game (CI builds the fixture with gcc, clang and MSVC).

## 2026-12-02 · P6 save states (#71)

`atari7800_headless --state` saves, runs 120 frames on, loads the state into a
machine just made, whose RAM holds other bytes, and runs that on; then into the
machine that saved it. The whole machines, written as states, must be the same
bytes. Then a state with one bit changed must be refused and change nothing.
All 124 cartridges of the No-Intro folder pass at frame 97 and at frame 900 of
scripted play (the interpreter). In CI the recompiled fixture does the same at
frame 20, its state loaded by the interpreter too (`atari7800_state`). Broken on
purpose, a state that loses one bit of the machine and a file whose CRC is not
checked both fail it. A state holds the raw struct, so it belongs to one
version of the program. The pointers, and the recompiled code's counts, are
not in it. Not checked: a state moved between compilers or systems.

## 2026-12-02 · Cartridge boards (#71)

Banked dumps without a header now load: 144 KB is the nine-bank SuperGame,
other sizes over 48 KB the SuperGame, and the boards a size does not tell (RAM
at $4000, with or without A8; POKEY at $4000; Absolute; Activision, in either
order of its halves) are found by CRC, from MAME 0.289's software list and
No-Intro's dumps of Double Dragon and Rampage. Headers (v1-v3 and v4) name the
same boards. Run as the window runs them, 121 of the 124 cartridges show a
picture (55 before, 66 refused): all that were refused were looked at. Left:
the development card jams (MAME lists it as not working), Pole Position II's beta
stays blank, with the BIOS too, and Donkey Kong (USA) was between two pictures.
All 124 recompiled (900 frames traced and played): none differs from the
interpreter, a median of 99.8% of the cycles recompiled, under 90% the High
Score Cartridge (0%) and Fatal Run (USA 23.8%, Europe 62.2%). Double Dragon and
Rampage, which ran no recompiled code as SuperGames, do. `atari7800_cart` checks
each board and both headers, `atari7800_machine` the code under the BIOS and
RAM. Not checked: hardware, the pictures against MAME, banked RAM and the other
boards of the v4 header (refused).

## 2026-12-02 · P5 the window (#71)

Every cartridge of the No-Intro folder was run for 1,200 frames as the window
runs it (`System.open`, `frame`, `close`, on copies named `.a78`), pressing
Start, both buttons and a direction: 55 of 124 show a picture, 66 are refused
(banked dumps without a header, 64, 128 and 144 KB, which need their mapper),
one stops on a jam opcode (the development card) and two are blank (Donkey
Kong (USA), whose picture had changed 150 times, and the beta of Pole Position
II, whose never changes). 48 pictures were looked at: the games started
and took the joystick. 44,100 samples a second in all. The PAL picture is now
whole (292 lines kept, 240 before). `atari7800_machine` checks the joystick,
both button modes and the console switches. The window needs no BIOS. Not
checked: hardware, the sound by ear, light guns, paddles and keypads (none is
supported).

## 2026-12-01 · Palette (#107)

RGB output uses MAME 0.289's `a7800` palette (read from the running program;
its `a7800p` palette is the same with the hues one place on), instead of the
Atari 2600's. With the real BIOS on both sides, 61 consecutive MAME frames of
each title screen were compared with `atari7800_headless --ppm` in RGB, over
192 lines: Food Fight (USA) from frame 900, Ninja Golf (USA) from frames 450,
600 and 700 and Ninja Golf (Europe) from frames 450 and 600 match 61 of 61.
Each MAME frame was searched for among ours of nearby frames, as the two start
out of step. Not compared: Food Fight (Europe)'s title, which the two reach at
different times, and real hardware, whose colors vary with the television.

## 2026-12-01 · P4 6502 recompiler

```sh
cmake -S . -B build-a78 -DSYSTEMS=atari7800 -DFRONTEND=OFF -DROMS=/path/game.a78
cmake --build build-a78 --target game_headless
build-a78/game_headless --embedded --bios BIOS --frames 240 --diff
```

Omit `--bios` for direct cartridge boot. With `EMBED_ROM=OFF`, pass the
matching ROM path in place of `--embedded`. `AUTO_HINTS` traces direct
cartridge boot. To trace a real BIOS session, use `atari7800_headless ROM
--bios BIOS --frames 240 --trace build-a78/game.trace` before configuring. Name the trace after the
game target.

The headless recompiler covers native 7800 mode. Blocks in the SuperGame
window stop when their bank changes, and cartridge dispatch takes the
BIOS overlay into account. The randomized CTest cartridge verifies the
two bank writes, mid-block POKEY timer IRQs and at least 70% compiled
CPU cycle coverage. The shared trace format and lockstep
checks are described in the
[Atari 5200 verification log](../../atari5200/docs/verification-log.md).

Food Fight and Ninja Golf each passed lockstep for 2,400 frames with the
real BIOS.

## 2026-12-01 · P2 POKEY

- MSVC Release with warnings as errors passed the cartridge, machine and POKEY CTest suites.
- The POKEY suite checks the exact output level after STIMER, channel polarity, the high-pass latch and completion of an in-flight borrow during SKCTL reset.
- The initial headless checks used 17 synthetic A78 cases covering legacy and v4 placement, dual-chip audio, mirrors, PAL and rejected headers.
- A synthetic cartridge produced a 779 Hz tone in Retrocast and MAME. This checks pitch for one tone.
- For Food Fight and Ninja Golf, 240 frames per title were byte-identical to the P1 Retrocast captures. Against the stored MAME captures, 164 of 240 Food Fight frames and 154 of 240 Ninja Golf frames matched.

SKCTL two-tone mode, paddle inputs, the keyboard and serial I/O remain pending. Real POKEY cartridges and physical hardware remain unverified.

## 2026-12-09 · The A7800 sweep again
- `a7800_sweep.py` against A7800 v5.2 on a second set of 243 cartridges: 126
  official dumps and 117 aftermarket homebrew (.a78, with headers). 238
  compared at frames 120 and 600.
- Official, frame 600: 95 of 125 at 99.9%+ of A7800's picture, 112 at 99%+,
  124 at 95%+, as on 2026-12-04 with the No-Intro set (123: 93, 110, 122).
- Homebrew, frame 600: 93 of 113 at 99.9%+, 103 at 99%+, 109 at 95%+; RAM
  identical in 5. RAM over all 238: identical in 18, 1-10 bytes in 134, more
  in 86.
- Homebrew that fails: 1942 and 1942 (Extended) and Pac-Man Collection 40th
  Anniversary declare a YM2151 at $460 (header bit 11); Attack of the PETSCII
  Robots declares banksets and halt banked RAM (bits 13, 14): ours refuses all
  four images ("unsupported A78 cartridge image"). Donkey Kong XM (XM
  expansion) 84-86%, Drelbs 88%. Space Invaders v2.01 (PAL) scores 37% with
  RAM identical: both pictures are the same stripes, out of phase.
- The five ctest suites pass. compatibility.md now comes from this set
  (`tools/release/site_data.py`): 148 titles, 139 boot, 5 partial, 4 not yet.

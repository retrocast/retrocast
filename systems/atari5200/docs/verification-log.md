# Atari 5200 verification log

What was checked, how, and the result. Newest first.

## 2026-12-11 · Bounty Bob Strikes Back!'s layout
- The game never ran: a raw 40K file loaded as the standard Bounty Bob
  layout (CAR type 7, the fixed 8K last), but the dump (crc 7873c6dd, sha1
  cfdd2f8d..., as in MAME 0.289's hash/a5200.xml) has the fixed 8K first,
  the alternate layout (type 159). Ours and the Altirra harness both read
  it as type 7, so both showed a blank or garbled screen and agreed 100%.
  A raw 40K file now loads as type 159.
- Altirra 4.40 refuses type 159 ("unsupported mapper mode"), so
  `a5200_altirra.py` rotates a 40K file by 8K into the standard layout and
  gives it type 7. In ours the rotated type-7 file and the raw file give
  the same picture at frame 1,800.
- Against Altirra: identical at frame 120, 99.1% at 600, 98.1% at 1,800;
  both show the title board, its birds eating different letters (RAM: 318
  and 594 bytes). After the Acid5200 timing merged: identical at 120, 99.2%
  at 600; compatibility.md: from partial to boots, 99.2%.
- `atari5200_machine_tests`: the 40K banking check now places its bytes at
  the alternate layout's offsets.
## 2026-12-11 · Acid5200 timing

- ANTIC now tracks WSYNC, NMIST and NMI timing, display-list replay, VSCROL
  termination, playfield DMA start and stop edges, and virtual character
  fetches. GTIA advances P/M shifters through register changes and collision
  reads, including phantom DMA, overlap, resizing and special-mode
  transitions. POKEY uses the reset divider phases and models timer IRQ
  timing, internally clocked serial output and two-tone mode. The Atari
  5200 and 7800 save-state format versions increased.
- `python -m unittest discover -s tests/atari5200 -t .` ran all 48 stock
  standalone cartridges with the test BIOS. The same 47 passed with the
  original 5200 BIOS. The stock VDELAY test initializes the sprite positions
  at $D000, the Atari computer's GTIA address, and fails in both Retrocast
  and Altirra 4.40. A scratch copy with that store redirected to $C000 passed
  in both. The machine tests exercise the DMA latches on even and odd lines.
  Altirra 4.40's standalone Blocked NMIs result also failed in a reference
  run. See the [Altirra Hardware Reference Manual](https://www.atari800xl.eu/docs/reference/altirra-hardware-reference-manual.pdf)
  for ANTIC, GTIA and POKEY timing.
- MSVC Release CTest passed all four Atari 5200 and five Atari 7800 suites,
  including save-state round trips and interpreter/recompiler lockstep.
  Clang 21 ASan/UBSan passed the same CTest suites and the Acid5200 Python
  suite with `ASAN_OPTIONS=detect_leaks=0`.
- The 181 No-Intro cartridges at frames 120 and 600 were compared against
  the saved Altirra 4.40 RAM and pictures using the reference harness's
  image alignment. The number with identical RAM rose from 17 to 170 at
  frame 120 and from 44 to 123 at frame 600. At frame 600, picture agreement
  reached 99.9% or better for 163 cartridges, up from 142. Both Galaxian
  dumps match the reference picture at frame 600. Their wide, scrolled
  mode E uses a virtual stop that must still clear its DMA clock phase.
  The machine tests check the 48-byte stride and the cleared phase.
- A second sweep, after IRQST bit 3 was kept high in SKCTL's reset mode
  (for the 7800's Donkey Kong XM): our RAM and pictures identical to the
  first in all 181 cartridges. Against the last sweep from main: 259 rows
  better, 16 worse, all by a few RAM bytes except Zone Ranger at frame 600
  (97.9% to 97.6%). compatibility.md regenerated: Bounty Bob Strikes Back!
  goes from boots to partial. It ran in neither build nor in Altirra (a black
  screen there, 10,000+ RAM bytes off); main's "boots" was a screen of
  stray dots, the branch's a single line.
- Not checked: retail play with controller input, audio by ear, and
  externally clocked serial peripherals.

## 2026-12-11 · KBCODE at power-on
- H.E.R.O.'s power bar was all red where Altirra's is yellow with a red end.
  The bar is drawn right: its cells are $1E (yellow) for each 4 units of power
  at $31, and ours held 0. At frame 26 the game polls KBCODE itself ($8177:
  a table of (KBCODE >> 1) & 15); ours read $FF before any key was scanned,
  which it takes as key 1, so it started a game ($823B) instead of its demo
  ($81F7), and the demo's power fill never ran. Altirra reads $00 until a key
  is scanned; ours now does too.
- Acid5200 before and after: the same 18 of 47.
- The 181 cartridges against Altirra, frames 120 and 600, the old build and the
  new: 14 rows better, none worse. Congo Bongo at frame 600 from 98.4% (4,628
  RAM bytes) to 100% (1); H.E.R.O. 96.3% to 96.9%, its RAM from 66 bytes to
  37; the rest by 1-2 RAM bytes. The picture still differs: Altirra's is
  wider at the right edge. compatibility.md regenerated from this sweep.

## 2026-12-09 · Acid5200
- Acid5200, the 5200 part of Altirra's Acid800 1.2 test suite
  (virtualdub.org), run as the full-suite cartridge `acid5200.rom` (3,600
  frames) and as its 48 standalone tests (each 1,200 frames, the result read
  from screen RAM).
- Altirra 4.40 passes 46 of 47. Ours passed 15 (31 failed, 1 skipped): every
  CPU test passes; ANTIC passed 3 of 20, GTIA 2 of 11, POKEY 3 of 11.
- Fixed: ANTIC's unused read registers read $FF (they returned the floating
  bus since commit a54b23f), and GTIA's $15-$1E read $0F like $14. Now 17 of 47.
  PAM Diagnostics v2.0 and Gorf, which that commit fixed, still run; the 181
  cartridges against Altirra, frames 120 and 600, give the same RAM and
  pictures as before the fix, every one.
- POKEY's RANDOM and 9/17-bit polynomials as Altirra's: XNOR, from zero when
  init mode ends, shifting ones in for 10 cycles after it starts. pokey_noise
  passes: 18 of 47. Against Altirra at frame 600: 141 pictures at 99.9%+
  (135), RAM identical in 43 (39), within 10 bytes in 112 (106); 18 games
  better, 4 a little worse (Galaxian, Frogger, two prototypes; 0.3% or less).
  The 7800 against A7800: no picture changed; RAM within 10 bytes in 148 of
  238 (152), the Pac-Man 320 homebrew.
- `tests/atari5200/test_acid5200.py` runs the 48 standalone test cartridges
  in CI (fetched by `tests/fetch_test_roms.py`) on a stand-in BIOS built in the
  test, reads each verdict from screen RAM and checks it against the list of
  the 18 that pass: a listed one failing, or an unlisted one passing, fails
  the test by name. With the real BIOS the results are the same; the stand-in
  first failed cpu_bugs, as it pushed registers before the VBI vector (the
  test reads the stack). Both failure messages checked by editing the list.
- The rest is roadmap row 2. Not checked: the standalone POKEY serial tests
  (asyncrecv, seroc, timergranularity) show no result line in screen RAM.

## 2026-12-09 · The Altirra sweep again
- `a5200_altirra_sweep.py` on the 181 No-Intro cartridges against Altirra 4.40,
  no input, frames 120 and 600. All 181 ran (the sweep hung once and was
  restarted; the games done were kept).
- Frame 600: 135 at 99.9%+ of Altirra's picture, 151 at 99%+, 167 at 95%+.
  RAM identical in 39, 1-10 bytes in 67, more in 75 (2026-12-04: 76 over
  10 bytes). Frame 120: 171 at 99.9%+; RAM over 10 bytes in 13.
- Lowest: Stargate (Proto 1) 63%, Countermeasure 80%, the Pac-Man kiosk demo
  86%, then prototypes of Moon Patrol, Xari Arena, BerZerk and Tempest at
  87-88%, all with RAM thousands of bytes apart: timing drift (roadmap row 1).
  The kiosk demo's RAM matches at frame 120; by frame 600 Altirra shows its
  copyright page and ours its "press start" screen, still there at 1,800.
  No fix in this round.
- `a5200_altirra.py` takes a relative `--headless` path. The four ctest
  suites pass. compatibility.md written by `tools/release/site_data.py`: 107
  titles, 105 boot, 2 partial (A.E. and Microgammon SB, two colours or
  fewer, matching Altirra).

## 2026-12-04 · All cartridges against Altirra
- Every one of the 181 No-Intro cartridges (`D:\roms`, unpacked to a copy) ran in Altirra 4.40 and in `atari5200_headless`, with no controller input, compared at frames 120 and 600: RAM byte for byte and the picture (`tools/reference/a5200_altirra_sweep.py`).
- Harness fixes found on the way: Altirra queues its own `g` after the debugger batch, so it ran on and the window was ~30 frames past the RAM; a `bx vpos=1` breakpoint now stops it one line on (three screenshots over 3.6 s identical). And an output path with spaces is refused, as Altirra's `.logopen`/`.batch` split it and hung.
- 43 cartridges match at both frames (RAM within one stack byte, picture 99.9%+); 62 differ by 10 bytes or fewer; 63 drift by more than 10 bytes by frame 600 only; 13 already by frame 120 (Astro Chase 2,596 bytes, Gyruss Rev 1 3,883, Zone Ranger 1,255).
- 125 cartridges' pictures agree 99.9%+ at both frames. Looked at the rest: H.E.R.O.'s power bar (ours red, Altirra yellow with a red end) and Beamrider's horizon lines (RAM identical at frame 120) are drawing differences; Space Shuttle and Keystone Kapers differ only at the right edge, which Altirra shows wider.
- Pitfall! (3 and 1 bytes, pictures 100%) and Pole Position (picture 99.7%, RAM drifts by 19 bytes by frame 600 like the others) no longer differ in the picture: their items, and "flicker", came from MAME and are dropped from the roadmap. Atari PAM Diagnostics v2.0 matches Altirra's picture too.
- Not checked: play with input (Altirra gets none), PAL, sound.

Docs: [roadmap](roadmap.md), [README](../README.md#known-gaps)

## 2026-12-03 · VCOUNT's timing and POKEY's pot scan

Found with the Altirra harness by comparing the CPU's state at every frame
start from power-on in The Activision Decathlon, then line by line in the
first frame that differed:
- **VCOUNT** (HRM 4.10) takes the next line's value from cycle 111, and on the
  last line reads $83 for that one cycle. Ours changed at cycle 0; the game
  waits for VCOUNT = 0 and then sets up its interrupts, so the whole frame
  ran a little off. The first difference moved from frame 29 to frame 36.
- **The pot scan** (HRM 5.9): POTGO starts a counter that goes up a line to
  228; a POT reads it until it reaches its stick, and ALLPOT has a bit for
  each still counting. Ours had the values at once and ALLPOT always 0.
  The counter steps at a line's end, not at the exact 15 kHz tick, and fast
  scan (SKCTL bit 2) isn't modelled.
- **The harness** now runs ours with players 2-4 unplugged (their sticks read
  228), as Altirra starts. Its stick shadows ($11-$18) then match.

`atari5200_machine` checks VCOUNT before and at cycle 111, on the last line,
and a scan's counting POTs and ALLPOT; each check fails with its fix undone.
All 181 cartridges against `main`: the same jams (2) and blank (1), 16 last
frames differ. Harness: Missile Command and Super Breakout 100% of pixels,
Pitfall! one RAM byte off. Decathlon still differs (89-90%): its CPU leaves
Altirra's in frame 34, where Altirra's POTGO lands about 40 lines before ours
(open). Save states are version 6.

## 2026-12-03 · Altirra's palette

The colours are now Altirra 4.40's "Default NTSC (XL)" palette, worked out
from the preset's parameters as its `palettegenerator.cpp` does. Every colour
in Altirra's frames of Pitfall!, Rescue on Fractalus!, Pole Position and The
Activision Decathlon (34 in Decathlon) is in the table exactly. With the same
colours the harness compares pixels exactly: Decathlon at frame 600 is 88%
the same, the rest being the scoreboard text two lines lower than Altirra's and
the bottom scroller 24 colour clocks to the right (open). `atari5200_machine`
and the other tests pass.

## 2026-12-03 · Altirra harness

`tools/reference/a5200_altirra.py` runs a game in Altirra 4.40 (the reference for the
5200, from `.tools/altirra`, which git ignores) and in ours with the same BIOS.
Altirra's debugger runs to scan line 0 once per frame, where our frames end, and
writes RAM; the picture comes from its window, point-filtered at 2x. Script:
snap lines only; Altirra's controllers are unplugged (POT shadows $13-$18 read
228 there).

On `main`, at frames 300 and 600 (120 for Pitfall!), RAM matches except those
shadows and a few stack bytes:
- Pitfall! (120): 99.2% of pixels; the rest is one brick colour split in two.
- Rescue on Fractalus! (300, 600): RAM equal, 100%.
- Pole Position (300, 600): 99.1% and 99.7%.
- The Activision Decathlon (300, 600): 90% and 89%. With the RAM the same,
  Altirra shows the scoreboard's second line scrolling in, the bottom text at
  another scroll position, other track colours and a strip at the crowd's left
  edge; ours draws these differently (open).

## 2026-12-03 · The floating bus and the sticks' power

From the Altirra Hardware Reference Manual, 13.2 and 13.3: a read where nothing
answers ($D000-D3FF, $D500-E7FF, $F000-F7FF and ANTIC's write-only registers)
returns the last value on the bus, not $FF; and with CONSOL bit 2 clear the
sticks have no power, so every POT reads 228.

- **`atari5200_machine`**: POT reads 228 until CONSOL bit 2 is set, then the
  stick; $D000, $F000 and $D400 read the byte read before them.
- **All 181 cartridges**, 1,200 frames of scripted play against `main`: jams
  from 4 to 2 (Atari PAM Diagnostics v2.0 and Gorf now run; Gorf's last frame
  is still blank), the same one blank picture. 26 last frames differ, all in
  attract or demo play (Centipede, Defender, Missile Command, Robotron 2084,
  Xevious, Galaxian kiosk and prototypes); none looked broken.

Not checked: these games played with a stick in the window.

## 2026-12-03 · GTIA writes and font fetches within a line

A line was drawn whole at cycle 8, with GTIA's registers and the font as they
were then: a write later in the line counted from the next one. Two artifacts
came of it. Rescue on Fractalus!: one row at the top of the dashboard in a
colour the display list interrupt changes around it. Pitfall!: blue dots along
the top of the trees: its interrupt sets CHBASE on cycle 11 of the trees' first
line, after our fetch; on the chip the font bytes of that line come from cycle
21 on (Altirra Hardware Reference Manual 4.14), so the line is the trees'.

Now `a52_antic_line` (cycle 8) prepares the line and `a52_antic_draw` draws it
as the beam goes: up to a GTIA write's pixel before it lands (Table 18: colours
from colour clock 2c-1, PRIOR 2c, sprite images 2c+1, positions and sizes 2c+3)
and to the end at the line's end. A character line's font bytes are fetched at
their cycles (3 after each name), before a write to CHBASE or CHACTL and as the
beam reaches them. Save states are version 5.

- **`atari5200_machine`**: a colour written on cycle 66 shows from pixel 198
  (fails with the colour delay changed); a CHBASE written on cycle 11 is the
  line's font (fails with the font fetched at cycle 8).
- **Fractalus**: the teal row gone. **Pitfall!**: the first row of the trees
  only the trees' colours; against MAME 99.3% of pixels (98.6%). Pole Position
  and Fractalus as before; Decathlon's band under the crowd one row nearer
  MAME's.
- **The 181 cartridges**, against main: 4 jams and 1 blank on both; 65 last
  frames differ.
- **Not checked**: Pitfall!'s third scene (a dot above the scorpion that hurts
  Harry, seen by hand): sprite positions written within a line now land at
  their pixel, which may be it; by hand in the window.

## 2026-12-03 · The keypad scan as POKEY's

Pitfall! would not start: it reads KBCODE and waits for $19 while SKSTAT says
no key is down. MAME's Start read $19; ours always $39, and SKSTAT said down
for as long as the key was held. The Altirra Hardware Reference Manual (5, Scan
algorithm; 13, Keypad): POKEY checks one code a line; a 5200 key drives KBCODE
bits 1-4 and, the K0 and K5 lines not wired, is down at four codes (Start
$18, $19, $38, $39); with debounce off, as the 5200 needs, the state machine
reports the second of each pair ($19, then $39 32 lines later), down for two
lines, then up. Now the scan is that state machine (counter, state, compare),
a code a line, the scan off (SKCTL bit 1) holding it; with debounce on a 5200
key is never reported. Save states are version 4.

- **`atari5200_machine`**: with debounce on, nothing; off, over three frames
  KBCODE only $19 and $39, an interrupt every 32 lines, down 2 lines of 16.
- **Pitfall!**: Start held 30 frames: the game reads $39, then $19, and starts
  (its Activision row at the bottom appears: it is drawn only in play, not a
  missing picture). Held 10 frames it may read only $39, as on the console.
- **The 181 cartridges**, 1,200 frames of scripted play, against main: 4 jams
  and 1 blank on both; 78 last frames differ (the keys held as POKEY reports
  them).
- **Not checked**: by hand in the window.

## 2026-12-03 · ANTIC's DMA cycles where the chip takes them

Pole Position stayed on its title, Start did nothing and its top panel was
blank. Traced against MAME (`tools/reference/a5200_mame.py`, the same input on both,
RAM and instruction traces): the game's colour kernel (a display list
interrupt that waits on WSYNC each line) lost lines, the next interrupt came
inside it, the game was still busy at vertical blank with its critical flag
set, so the BIOS left out its shadow colours and the game's tick: timers
behind, no demo, the panel in the last colours. ANTIC's DMA was one block from
cycle 8; on the console it is spread over the line, so a WSYNC write that
lands before cycle 104 there landed after it here and waited a line more.

Now `a52_antic_dma` plans each line's cycles from the Altirra Hardware
Reference Manual (4.14 Scan line timing; the reference for the Atari 8-bit
and 5200, not MAME, whose ANTIC is not cycle-exact): missiles at 0, the
display list at 1 (an address at 6 and 7), players at 2-5, playfield at its
rate from 10/18/26 (characters, data 3 cycles after each name) or 12/20/28
(bitmaps) by width and scroll, never past 105, and nine refresh cycles from
25 every 4, a blocked one moved to the next free cycle. The CPU waits only on
those cycles. Save states are version 3.

- **`atari5200_machine`**: a blank line takes the nine refreshes at 25-57; a
  normal mode 2 line's first scan line the instruction, 40 names, 40 data and
  one refresh (at 98); its next lines 40 data and nine refreshes; a wide line
  nothing after 106. Seen to fail with the refresh rule changed.
- **Against MAME** (pictures): Pole Position's demo and panel now as MAME's
  (mean difference 7 from 70); Pitfall! 98% of pixels, Rescue on Fractalus!
  99%, The Activision Decathlon 89%.
- **The 181 No-Intro cartridges**, 1,200 frames of scripted play, against
  main: no new jam (4, from 5: Dig Dug's 1983-04-07 beta runs on), the same
  blank one; 128 last frames differ, 16 looked at: the same scenes, the games
  further on.
- **Recompiled**: the CI fixture's lockstep passes, 83% of cycles recompiled
  (a block may now start on one of ANTIC's cycles: its read waits as the
  interpreter's does).
- **Not checked**: the library recompiled in lockstep; Pitfall!'s bottom
  Activision row (MAME draws it, ours not) and Decathlon's jumping logo.

## 2026-12-02 · Lazy clock (#71)

The machine runs only at a point of the line (the DMA, cycle 105, its end) or
when a register is touched; POKEY skips the cycles in which nothing but its
polynomials moves; GTIA's objects are placed once a line, and a dot's color is
worked out once per cell. All 181 cartridges were run 600 frames of scripted
play in the program before and after, every pixel of every frame the same, and
900 frames of another script with the pictures and every sound sample the same.
The first version differed in two (K-Razy Shoot-Out and Popeye): a key's
interrupt, raised at a line's end, was seen a few cycles late;
`atari5200_machine` checks it now. All pass `--state` at frames 97 and 900 and
900 frames of recompiled lockstep. Pac-Man, 3,000 frames (gcc 15.2, `-O3`):
4.8 s before, 1.27 s now; recompiled 1.35 s, so no faster than the interpreter.
States of older builds do not load.

## 2026-12-02 · P8 release (#71)

In the default `SYSTEMS`, the kit, the docs and the site. `make_release.py` with
MSVC built SDL3 and every program, recompiled a cartridge made in the check with
the staged kit, ran it with `--diff`, ran the headless program, and packed the
archive. `tools/release/site_data.py` over the No-Intro folder (no upload): 105 of 107 games
boot. A.E. and Microgammon (prototypes)
count as partial (two colors or fewer). Not checked: the release build on Linux and macOS.

## 2026-12-02 · P7 the build contract (#71)

`ROMS` with Pac-Man (USA) was configured and
built (gcc 15.2, Ninja) with `AUTO_HINTS` and `EMBED_ROM` on and off, all four
ways, with `FRONTEND` where hints were on: `NAME`, `NAME_headless` and
`retrocast` build. Each `NAME_headless --diff` passed 600 frames, 61.1% of the
cycles recompiled with hints. The recompiled frontend was run as the window
runs it, without a file: its 900 pictures are the interpreter's, and its
`NAME.misses` took the next recompile from 3,186 to 3,316 instructions; a second
run with nothing new left the file alone. `AUTO_HINTS` now traces scripted play
(`--play`), with the BIOS when a file beside the ROM has its SHA-1, and
`NAME.misses` beside the program is always read: it replaces the hand-made
`NAME.trace` the P4 section describes. Not checked: MSVC and the Makefile
generators with a game (CI builds the fixture with gcc, clang and MSVC).

## 2026-12-02 · P6 save states (#71)

`atari5200_headless --state` saves, runs 120 frames on, loads the state into a
machine just made, whose RAM holds other bytes, and runs that on; then into the
machine that saved it. The whole machines, written as states, must be the same
bytes. Then a state with one bit changed must be refused and change nothing.
All 181 cartridges of the No-Intro folder pass at frame 97 and at frame 900 of
scripted play (the interpreter). In CI the recompiled fixture does the same at
frame 20, its state loaded by the interpreter too (`atari5200_state`). Broken on
purpose, a state that loses one bit of the machine and a file whose CRC is not
checked both fail it. A state holds the raw struct, so it belongs to one
version of the program. The pointers, and the recompiled code's counts, are
not in it. Not checked: a state moved between compilers or systems.

## 2026-12-02 · Two-chip dumps (#71)

A 16 KB dump that starts below $8000 is a two-chip board, as the linear one has
nothing there. MAME's list does not know 23 such dumps; with the CRC of
RealSports Soccer's beta (which starts in the second chip) added, 180 of the 181
cartridges show a picture (163 before): 12 of the 13 that jammed and all 5 blank
ones were two-chip boards run as linear ones, and betas such as Moon Patrol's ran with
garbage. All 16 KB dumps were run both ways. Left: Atari PAM Diagnostics (v2.0)
jams either way; MAME lists it as not working. All 181 recompiled (900 frames
traced and played): none differs from the interpreter, a median of 75.3% of the
cycles recompiled (the BIOS is not), lowest Gorf (16.5%).

The three tests that were missing are in `atari5200_machine` (GTIA modes off
modes that are not high-resolution, blank rows 8-9, a JMP ending a scrolled
region); each was seen to fail with its rule broken.

## 2026-12-02 · P5 the window (#71)

The 181 cartridges of the No-Intro folder were run for 1,200 frames as the
window runs them, on copies beside a renamed BIOS, pressing Start, both fire
buttons and a direction: 163 show a picture, 13 stop on a jam opcode (the list
in #71) and 5 are blank (Black Belt (Proto 1), Buck Rogers (Alt), three
prototypes of Xari Arena). 48 pictures were looked at: the games started and
took the stick. 44,100 samples a second in all. The BIOS is found by its CRC, under any
name, also in a zip. `atari5200_machine` checks the sticks, triggers, keypad,
the lower fire button, their interrupts and the sound's rate. The colors were
MAME 0.289's `a5200` palette (Altirra's since; see the top). POKEY's pot scan is always done, and a scan of
the keyboard takes its result every 64 lines without debouncing. Not checked:
hardware, the sound by ear, the trackball, and the sticks' analog range (the
D-pad gives its ends and center).

## 2026-12-01 · P4 6502 recompiler

Pass cartridges through the shared `ROMS` setting. Raw cartridges need an
`.a52` or `.5200` extension. Atari 5200 CART files can keep `.car`.

```sh
cmake -S . -B build-a52 -DSYSTEMS=atari5200 -DFRONTEND=OFF -DROMS=/path/game.a52
cmake --build build-a52 --target game_headless
build-a52/game_headless --embedded BIOS 240 --diff
```

With `EMBED_ROM=OFF`, run `game_headless BIOS ROM 240 --diff`. The real
BIOS is supplied at runtime. `AUTO_HINTS` traces a direct cartridge boot
through the cartridge's entry vector, using a synthetic bootstrap. To
collect entries from the real BIOS or from a longer run, record a trace
in the build folder as `<game-target>.trace` before configuring. Trace files
are tied to the cartridge hash.

```sh
cmake --build build-a52 --target atari5200_headless
build-a52/atari5200_headless BIOS /path/game.a52 240 --trace build-a52/game.trace
```

The shared 6502 emitter builds blocks with constant cartridge bytes. Each
fetch preserves the machine bus cycle. The dispatcher checks the cartridge
hash at load and the current mapped bank at block entry. Blocks stop for
interrupts, frame boundaries and mapper changes. The interpreter handles
firmware, RAM code, unmapped entries and banked fetches that could overlap
ANTIC DMA.

`--diff` runs the interpreter for the same number of instructions as each
compiled block, checks CPU state after the block, and compares the machine
state at frame boundaries. The test cartridge executes randomized 6502
instructions, switches banks through both reads and writes, and checks
that POKEY timer IRQs stop a compiled block midstream. CTest requires at
least 70% of CPU cycles to run in generated code. The MAME comparison
script also accepts
`--diff` for a build of its synthetic cartridge.

The synthetic recompile matched MAME on all 15 steady-state frames. Pac-Man
passed lockstep for 3,000 frames. Centipede, Galaxian and Bounty Bob Strikes
Back! passed for 1,200 frames each. The retail MAME comparisons above
still apply.

## 2026-12-01 · Review notes (#138)

Independent static scenes (a display list and noise data in the cartridge)
were compared with MAME 0.289 on the shared 335 x 232 region. Modes 2-15 at
normal width, player DMA in both resolutions, and priorities 1, 2, 4, 8 and
`$11` in modes 4 and E match pixel for pixel. The 39 two-chip CRCs are exactly
those of MAME's software list.

Open against MAME:

- Vertical scrolling with `VSCROL` at or above the mode's height, or a region
  ended by a blank instruction. The four-bit row counter follows Altirra;
  MAME's picture differs, and neither was checked on hardware.
- Playfield collisions over lit high-resolution pixels (modes 2, 3 and F):
  MAME reports all four playfields, this machine only PF2, as the hardware is
  documented to do. Over unlit pixels both report none.
- Scrolled playfields at normal width sit 4 pixels from MAME's, which looks
  like MAME's error. Scrolled narrow edges, priority 0 with overlapping
  colors, priority `$21` (players over each other), priorities 2 and 4 in
  modes 2 and F, and GTIA modes `$80` and `$C0` in mode F also differ and are
  not settled. MAME does not apply GTIA modes to modes 2 and 3.
- CPU time: MAME 0.289 charges almost no playfield DMA, so it is no reference
  for it.

Missing tests, found by breaking the code on purpose: GTIA modes staying off
the modes that are not high-resolution, a JMP that ends a vertical scroll
region (its address is fetched on every line), and blank rows 8-9 in modes 2
and 3.

## 2026-12-01 · Running the headless machine

Configure with `-DSYSTEMS=atari5200 -DFRONTEND=OFF -DTESTS=ON` and build
`atari5200_headless` and `atari5200_machine_tests`. The headless runner takes
an external 2 KiB BIOS, a cartridge, a positive frame count and an optional
output path.

```text
atari5200_headless 5200-bios.bin game.a52 120 capture.raw
ctest --test-dir build --output-on-failure --no-tests=error -R ^atari5200_
```

A capture stores one byte per pixel in row order, 384 by 240 pixels per frame.
Each byte is a GTIA hue/luminance code. Use `-C Release` with CTest on
multi-config builds configured and built in Release.

Raw 4, 8, 16, 32 and 40 KiB cartridges are supported. Known two-chip 16 KiB
dumps are identified by CRC. Other raw 16 KiB dumps default to the linear
layout, and raw 40 KiB dumps default to the Bounty Bob layout with the fixed
bank last. A checksummed CART header can select either 16 KiB or 40 KiB wiring
explicitly, or select a 64–512 KiB Super Cart.

## 2026-12-01 · Reference comparisons

- The shared 6502 passed the Nintendulator nestest trace and the independent
  NMOS SingleStepTests for decimal arithmetic and bus accesses.
- The Atari 5200 machine tests check BIOS reset, cartridge reads and writes,
  mapper selection, playfield DMA, JMP, VBLANK NMI, WSYNC, POKEY mapping and
  GTIA collision and priority behavior. The Atari 7800 tests also passed.
- A generated BIOS exercises ANTIC mode E and a GTIA player without using
  commercial firmware. Against MAME 0.289, 15 of 15 steady-state frames matched
  pixel for pixel in the shared 335 × 232 capture region. Reproduce with
  `python systems/atari5200/tests/compare_mame.py MAME ATARI5200_HEADLESS`.
  MAME emits an expected BIOS checksum warning for this fixture.
- The original four-port BIOS (CRC `4248d3e3`) booted Pac-Man, Centipede,
  Galaxian and Bounty Bob Strikes Back! for 1,200 frames each with no CPU jam.
  A 236-frame steady-state sample from Pac-Man matched MAME in the common region
  after normalizing the unused low bit of ordinary GTIA colors. The samples
  from Centipede, Galaxian and Bounty Bob had pixel differences. The last two
  titles also carry partial or unsupported flags in the reference software list.

After the P3 review fixes, all four cartridges booted again for 1,200 frames.
The synthetic comparison remained 15/15, and Pac-Man remained 236/236 after
color normalization. The other three titles each had 0/236 matching frames
in this sample. Machine regressions exercise mode 3 descenders, replay of
bitmap DMA data, high-resolution playfield collisions, GTIA special modes
over text, vertical scroll wrap and blank termination, and DMA on CPU writes.

The machine groups DMA and renders by scanline. Mid-scanline GTIA register
changes, precise DMA contention, and retail frame parity remain open. POKEY
timer interrupts and sound generation reuse the common core. Analog controller
and keypad behavior are pending.

## 2026-12-01 · References

- [Altirra Hardware Reference Manual](https://www.atari800xl.eu/docs/reference/altirra-hardware-reference-manual.pdf)
  for ANTIC display lists and timing, GTIA priority and graphics latches.
- [MAME Atari driver](https://github.com/mamedev/mame/blob/mame0289/src/mame/atari/atari400.cpp)
  for the CPU map and BIOS placement.
- [MAME Atari 5200 software list](https://github.com/mamedev/mame/blob/mame0289/hash/a5200.xml)
  for known two-chip cartridge CRCs and the reference comparison.
- [Atari800 cartridge definitions](https://github.com/atari800/atari800/blob/master/src/cartridge_info.h)
  and [mapper behavior](https://github.com/atari800/atari800/blob/master/src/cartridge.c)
  for CART type IDs, bank addresses and layout.

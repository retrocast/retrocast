# PC Engine verification log

What was checked, how, and the result. Newest first.

## 2026-12-30 · CD-DA cue timing and end track

- CD-DA now begins on the next sector tick. Track-addressed $D9 accepts
  the track immediately after the final track as the end of the range.
  The CD register test checks both changes, the interrupt at the end of the
  range, and rejection of an address beyond it. All 11 CTest checks and 11
  Python checks passed. The Python CPU corpus check skipped.
- On both retail Emerald Dragon pressings, the first illustration appears
  at frame 1,387 in native GCC 16.2 Release, and audio begins at 1,392.5
  versus 1,504 before the patch. In Beetle PCE the illustration is at 1,352
  and audio starts at 1,357.25. The audio-to-picture timing now differs by
  a quarter of a frame, about 4 ms. Sampled waveform matches from 26 to 78
  seconds show a stable offset of 0.587 seconds on the boot timeline, in
  line with the 35-frame picture offset.
- The later landscape cue was sampled every two frames in Retrocast and
  every frame in Beetle PCE. The picture shifts by 124 frames and the
  waveform by 2.072 seconds, matching within the capture resolution.
- The Emerald Dragon demo passed its splash and played audio. The splash
  is seen by frame 434 and audio begins at 446.5. Beetle PCE shows it at 391
  and starts audio at 403.5. The same end-track handling also restored audio
  in Sotsugyou II, Tenshi no Uta II and Vasteel in the boot-only check.
- The native A/B compared 542 CUE images on `dda03c1` and the patched GCC
  16.2 Release for 3,600 frames each, with the original six Run presses.
  All pairs completed. 485 had identical pictures at all 30 checkpoints,
  including 104 with identical PCM. Seven gained audible output and none
  went silent. Nearby-frame comparisons against the earlier Beetle PCE
  captures found no new progression stall. Both ROM² Karaoke Volume 1 pressings
  reached their song menu, and Sotsugyou Rev 1 reached its start menu.
  These menus were also present in the 9,000-frame follow-ups.

Not checked: original hardware timing, full playthroughs, CHD variants,
or live desktop and browser audio.

## 2026-12-30 · PC Engine CD audio sweep

- Captured stereo PCM for 3,600 frames per CUE on `dda03c1` (Windows GCC
  16.2 Release) and Beetle PCE v1.29.0 (`974fe08`). Used the same cards and
  Run sequence as the video sweep. Measured the first above-threshold audio
  and compared one-second volume envelopes in emulated video time, searching
  up to two seconds on either side. The two cores' output sample rates differ.
  Offsets can include boot, loading and scene-progression differences.
- Of 542 discs, 480 produced audible output in both cores, 24 stayed silent
  in both, 29 produced audio only in the reference, and nine had no paired
  capture because Retrocast did not boot their Games Express card. Of the 480
  with output in both, 391 had at least three correlated windows and a timing
  difference to review. The remaining 89 had too few correlated windows.
  Of the 29 with reference-only audio, 15 were Arcade Card cases, eight
  had confirmed progression stalls, and six reached corresponding later
  screens in the video sweep.
- With only the initial Run press, both retail pressings of Emerald Dragon
  show the animated intro and start audio at frame 1,504 in Retrocast versus
  1,357.25 in Beetle PCE. For the original pressing, the first illustration
  appears at frames 1,387 and 1,352. The audio is therefore about 112 frames
  (1.87 seconds) later relative to the illustration in Retrocast. Correlating
  matching waveform segments finds a roughly 2.454-second offset on the shared
  boot timeline throughout the first track.
- A CD trace shows the play command issued as the illustration appears, with
  a 141-sector seek from LBA 8,056 to 192,015 delaying playback by 1.87 seconds.
  A scratch build with a six-sector audio seek brought the extra delay down
  to about 70 ms. That A/B is diagnostic.
- The Emerald Dragon demo stays silent in Retrocast through frame 10,800
  while Beetle PCE begins audio around frame 404 and advances past the splash.
  Retrocast repeatedly rejects the demo's track-addressed $D9 command for
  track 21 on a 20-track disc. Using the disc end for that request in a
  scratch build starts audio around frame 560 and reaches the title screen.
- Reran the six reference-only cases whose later screens had matched for
  7,200 frames with only the BIOS Run press. Baby Jo, Cyber City Oedo 808,
  and Tengai Makyou II produced audio on both cores in that run. Sotsugyou II,
  Tenshi no Uta II, and Vasteel stayed silent in Retrocast and made the same
  end-track request as the Emerald Dragon demo. The scratch end-track change
  restored audio in all three.

Not checked: hardware timing, full-game waveform or mix parity, and live audio
output on a desktop or in a browser.

## 2026-12-29 · PC Engine CD library sweep

- Compared `dda03c1` (Windows MinGW GCC 16.2 Release, `SYSTEMS=pce`) with
  Beetle PCE v1.29.0 (`974fe08`) on 542 local archives, one CUE image each.
  Each worker extracted one image at a time into a temporary scratch folder. Both cores
  used the Japanese or US Super System Card 3.0 and took the same six-frame
  Run presses at frames 180, 850, 1500, 2150, 2750 and 3300.
- Ran `pce_headless` with `PCE_EVERY=120` and `libretro_dump` with the same
  checkpoints, through frame 3,600. Compared non-BIOS screens across nearby
  checkpoints with crop and position alignment, then inspected flagged pairs
  by eye. Repeated 38 discs through frame 9,000. These are boot and sampled
  progression checks rather than full playthroughs.
- 497 discs showed corresponding later screens, and two reached the same
  accessory or backup-memory prompt. Five advanced on both cores but took
  different paths or reached different stages of play under the scripted input.
- 26 discs hit hardware gaps: 15 displayed an Arcade Card requirement, two
  Ryuuko no Ken pressings also went black with Arcade Card disabled in the
  reference, and nine ran with Games Express in Beetle PCE while Retrocast
  refused that card.
- 12 discs stalled through the extended check while the reference progressed:
  De-Ja, Emerald Dragon (demo), Lemmings, Mad Stalker (retail and demo),
  ROM² Karaoke Volume 1 (two pressings), Ryuuko no Ken (FABT and demo),
  Sotsugyou (Rev 1), Space Invaders, and YaWaRa! 2. De-Ja, Lemmings, both
  Mad Stalker releases and the two stalled Ryuuko editions also progress in
  Beetle PCE with Arcade Card disabled.
- All 11 CTest checks and 11 of 12 Python checks passed. The Python CPU
  corpus check skipped.

Not checked: full playthroughs, frame-by-frame or audio parity, CHD variants,
or the browser.

## 2026-12-29 · CD games from CHD images

- Prince of Persia (Japan) over 9,000 frames of scripted play gives the same picture, sound and save state from a
  `.chd` as from its `.cue`, in the same time (6.5 seconds); a state saved with the `.cue` goes on the same in the `.chd`.
- The browser page, headless Edge and Firefox: over 1,500 frames the same picture and sound as Node with the `.cue`; the slowest
  frame took 8 ms and 4 ms, the page's memory stays at 64 MB. Played live for 7 seconds, the sound never ran dry. The page
  asks for the System Card when the `.chd` comes alone, and keeps it.
- Not checked: a CHD on a phone, other games.

## 2026-12-29 · Discs in the browser page

- The page reads a disc's tracks in parts of 128 KB as the game asks for
  them. Prince of Persia (Japan) over 5,000 frames gives the same picture and
  sound in headless Edge and Firefox as in Node with the whole disc in
  memory; the page's memory stays at 64 MB. The program with threads gives the
  same over 1,500 frames.
- Played live for 7 seconds in both, the sound never ran dry; the slowest frame took 2 ms.
  Run without pacing, one frame in Edge once took 566 ms (a part read from
  the disk while the game waited).
- Also in both: a missing track is named, and adding it alone goes on; the
  System Card is found whatever its name and is kept for the next time; a
  `.bin` alone says to pick the `.cue`; another game opens while a disc waits.
- `core/frontend/web/test.js` checks the reader against 5 MB of random bytes:
  reading on waits only for the first part.
- A System Card is now told by its text: six real cards (1.0 to 3.0, Japan and USA)
  are taken, and the two Games Express cards and a data file are refused.
- On two phones, the program with threads, the disc copied into the browser's storage, about four
  minutes each: an iPhone (Safari 27.2) and a Redmi (Chrome 159) kept full speed
  apart from pauses, start-up and single 2-second readings of 97-98%. A frame took 1.3 ms and 5.1 ms on average. Each waited for the
  disc 10 times, at most 7 ms and 61 ms at once; the sound ran dry never and
  twice (one of them around a pause).
- Not checked: files picked from a phone's own folders or from cloud storage.

## 2026-12-29 · The CD-ROM² unit

- `pce_cd_test` drives the unit by its registers on a disc it writes: the
  table of contents, reads and their time, DMA, CD audio and its position,
  the fade, ADPCM, the interrupts, and a save state in the middle of a read
  and of a tune. It passes with GCC, and with Clang's ASan and UBSan.
- One game, Prince of Persia (Japan), with the Super System Card 3.0,
  against Mednafen (libretro): the logo, the title and the story show the
  same pictures by eye, up to 100 frames apart, because our seeks take the time
  ares measured on a TurboDuo. With `--play` it goes on for 9,000 frames. A
  state after 5,000 frames goes on the same for 120.
- Its CD audio correlates 0.995-0.999 with Mednafen's, at the same level
  within 1%, outside fades. ADPCM: a small program in the System Card's slot plays
  the same samples on both; the end comes within 0.25% of the same moment, and
  its level is set to Mednafen's.
- The same kind of program logs the bus and the interrupts of a read. Both
  raise "ready" with each sector's first byte and "done" with the status, and both
  refuse a read that starts in an audio track. They differ in two places:
  Mednafen starts a read after a fixed short time, and it keeps the ADPCM's
  "half" flag at the end, where ours follows ares.
- The 490 HuCards (with the five SuperGrafx games) give the same picture,
  sound and state file at frame 900 as v1.1.0, and v1.1.0's states load.
- Not checked: any other CD game, a real console, a disc in the window.

## 2026-12-14 · Horizontal placement by HDS

- Mednafen does not centre a narrow picture. Its window opens 32 dots
  after hblank at 5.37 MHz and 46 at 7.16 MHz, and the picture starts
  (HDS + 2) * 8 dots after hblank, whatever HSW. Measured offsets agree:
  Galaga '88 and 1941 (HDS 4) sit 16 dots in, Image Fight (HDS 2) at 0,
  and Andre Panza and Maria (HDS 6, 7.16 MHz) at 18.
- The frontend centred every line. It now places each line by HDS, with
  HDS 2 at 5.37 MHz where it was before. `vdc_test` checks both
  placements.
- Our headless capture holds only the displayed dots, so the comparator
  now also searches near the centred alignment, where a narrow
  5.37 MHz picture lands, instead of only near the left edge.
- Swept all 485 HuCards and the five SuperGrafx games again. 958 of
  970 HuCard checkpoints were unchanged and 12 rose, none fell. Galaga
  '88 and '90 rose from 84–87% to 98.5–99.9%, Andre Panza from 81% to
  100%, Maria from 87% to 100%. On the SuperGrafx core, Daimakaimura
  reached 100% at both frames and 1941 reached 100% and 99.25%.
- The comparator still does not score placement itself, and the
  residual 1941 differences and timing on hardware remain unchecked.

## 2026-12-14 · SuperGrafx

- Added 32 KiB of work RAM, two independently addressed VDCs that
  share IRQ1, and HuC6202 priority windows. The VPC register also
  routes ST0, ST1 and ST2. SuperGrafx is selected by `.sgx` or the
  checksum of an exclusive dump. Save states retain both VDCs, the
  priority registers and all four work RAM banks.
- Compared five exclusive dumps with `tools/reference/pce_mednafen.py`
  and the Mednafen SuperGrafx libretro core. At frames 120 and 600,
  Aldynes, Battle Ace and Madou King Granzort each scored 100%.
  Daimakaimura scored 100% and 82.82%. 1941 scored 87.24% and 43.68%.
  All five ran through `retrocast --headless` for 600 scripted frames.
- Built Battle Ace through `-DROMS`. Its embedded recompile matched the
  interpreter for 600 scripted frames and across three state resumes.
  Darius Plus ran in SuperGrafx mode and passed the state round trip.
  Morita Shougi PC version 1 and version 2 states resumed to
  byte-identical captures.
- Bus tests check distinct RAM banks, ST routing, shared IRQ1,
  window selection and persistence. All six CTest checks passed.
  Eleven Python tests passed with the optional CPU corpus skipped.
- Captured frame 600 of all 485 HuCards with `pce_headless` from main
  and from this branch: all 485 were byte-identical, so the HuCard
  Mednafen scores are unchanged. Repeated the SuperGrafx sweep with
  `tools/reference/pce_mednafen_sweep.py` and got the same ten scores.
  The five games were added to `compatibility.md`, and no other row changed.
- Exact VDC timing on hardware and the remaining 1941 and Daimakaimura
  picture differences remain unchecked.

## 2026-12-13 · The scroll latch

- **Before**: Cratermaze's line under the score bar flickered in play. Its
  raster handler writes BYR's high byte 198-204 clocks into the line, and
  each line was drawn with the scroll as it stood at clock 200.
- **What changed**: BXR and BYR are latched per line at Mednafen's
  HDS_PART2 point (`vdc.cpp`: 4 dots after the raster interrupt, then HDE,
  HSW and 1 dot of HDS, at the line's dot clock), measured from our raster
  point and at most the display point; writes after it wait for the next
  line. For Cratermaze that is 39 clocks into the line.
- **Checked**: a player's Cratermaze recording replayed in ours and in
  Mednafen (`libretro_dump --replay`, new): the split line is steady and
  matches Mednafen's. Full Mednafen sweep, main's build against this one:
  31 scores changed, all up; 99.9%+ at frame 120 from 457 to 470 and at
  frame 600 from 448 to 461 (Neutopia II 95% to 100%). `pce_vdc_test`
  covers the latch point and a late BYR write.
- **Not checked**: games whose latch would come after the display point
  (clamped to it), physical hardware.

## 2026-12-13 · Wide and mixed video modes

- The renderer takes width from HDR at each display point, consistent with
  [MAME's horizontal display latch](https://github.com/mamedev/mame/blob/mame0289/src/devices/video/huc6270.cpp).
  It records the width, dot clock and border colour for that line. The frame
  buffer spans 1,368 master-clock columns; the window shows the middle 1,128
  (376 dots at 7.16 MHz, the widest game known), up from 1,056, so 256-dot
  games keep their size. Native headless
  captures stay in dots for uniform frames and use the same clocked canvas
  for mixed frames.
- In scripted play, verified the output past the old crop on Morita Shougi
  PC (360 dots) and Shougi Shoshinsha Muyou (376 dots), and verified
  Yo' Bro's 368-dot title screen at frame 240. Yo' Bro switches modes in
  gameplay and used the mixed canvas at frame 600 with `--play`. Its
  title and attract comparisons without input mapped 100% against
  Mednafen at frames 120 and 600.
- At frame 600 without input, all 485 HuCard dumps had byte-identical
  native captures against the previous build. All six CTest checks
  passed, including a VDC test that changes width, dot clock and border
  between adjacent scanlines. The Python suite passed 11 tests with the
  optional CPU corpus skipped.
- Yo' Bro's new-format state resumed identically across three loads.
  Morita Shougi PC's version 1 state, created by the previous executable,
  produced a byte-identical capture when resumed in either build.
- Horizontal sync placement, changes within a scanline and physical
  hardware remain unchecked.

## 2026-12-11 · Sprite 0 collision
- **What changed**: the VDC's status bit 0 (CR) is now set when an opaque
  pixel from another SATB entry lands on one from entry 0, with the
  collision IRQ enabled in CR bit 0. `draw()` tracks sprite 0's opaque
  pixels for the line; the flag clears on a status read and raises IRQ1
  like the other status bits. No machine state was added, so save states
  are unchanged. MAME 0.289's `huc6270.cpp` and Mesen2's `PceVdc.cpp`
  agree on the rule: sprite 0 against another sprite, gated by CR bit 0;
  the background does not count and the sprites' priority bits do not
  change it.
- **How**: `pce_vdc_test` (17 C checks, no ROM): sprite 0 alone; a second
  sprite on and off its pixel; transparent pixels on either sprite; two
  sprites with no sprite 0; sprite 0 in front; CR bit 0 clear; an opaque
  background pixel under sprite 0; the status read clearing the flag and
  IRQ1; and the flag still set on the next line. `ctest` in `build-pce`.
  Then `tools/reference/pce_sprite0_rom.py` built a HuCard whose IRQ1
  handler counts collisions in RAM at $2000, run for 120 frames in ours
  and in Mednafen (libretro nightly, commit unknown) through
  `tools/reference/pce_mednafen.py`.
- **Result**: all 17 checks pass; ctest 5 of 5; the PCE Python suite 11 of
  12 (one SingleStepTests corpus skipped, not downloaded). With sprite 1
  40 dots clear of sprite 0, both emulators count 0 collisions and the
  pictures map 99.95%. With the sprites overlapping on one row, both see
  a collision every frame and the pictures map 99.97%, but Mednafen
  counts two IRQs a frame where ours counts one; with two opaque rows it
  counts four where ours counts two. Which pixels collide therefore
  agrees, but the reference raises the flag twice as often, likely once
  during its extra pre-display sprite evaluation as well as on the drawn
  line. Our one-line-at-a-time renderer has no such pass.
- **Regressions**: the 485 HuCards in the old build and the new, frames
  120, 600 and 1,800: every picture identical. Eight games enable CR bit 0
  (Dodge Danpei, Kattobi! Takuhai-kun, Keith Courage, Mashin Eiyuuden
  Wataru, Pro Tennis World Court, Racing Damashii, Shiryou Sensen,
  Tatsunoko Fighter); only Dodge Danpei raises a collision within 1,800
  frames. Against Mednafen at frames 120 and 600 all eight pictures map
  100% in both builds; RAM is unchanged except Dodge Danpei at 600, one
  more byte off (29 to 30).
- **Not checked**: play past the attract modes in those eight games; the
  cycle within the line at which IRQ1 rises, CR bit 0 clear on real
  hardware, SuperGrafx's second VDC, and whether Mednafen's extra flag
  happens on a console.

## 2026-12-09 · The CD-ROM signal; the Mednafen comparison's columns
- **What changed**: bit 7 of the I/O port reads 1 (no CD-ROM unit), as in
  Mednafen; it read 0, and the 240p Test Suite reported a Duo (TG-16+CD).
  Kore ga Pro Yakyuu '89 and '90, the reason it read 0, match Mednafen with 1.
- **Harness**: `pce_mednafen.py` moved ours up to 12 lines either way, but
  compared columns from the left. Mednafen's core shows 343 columns of a
  wider line, so a 320- or 352-dot game was compared a few columns off
  (Legend of Hero Tonma 69%, 6 columns: 99.6%). It now tries 12 columns
  either way too. Genpei Toumaden (44%, 240 dots placed in a 256-dot line)
  is 100%.
- **How**: the Mednafen sweep over the 485 HuCard dumps of the user's
  library, before and after; `site_data.py` for the compatibility list.
- **Result**: frame 600 pictures at 99.9% or better: 448 of 485 (410 with
  the old comparison), below 90%: 7 (44). Frame 120: 457 (420), below 90%: 4.
  The CD-ROM bit alone moved only the 240p Test Suite. Of the 7 below 90%,
  Galaga '88/'90 (stars), Maria and Andre Panza Kick Boxing differ in
  animation; Davis Cup Tennis reaches its menu some 100 frames after Mednafen;
  Fantasy Zone (PC Engine Mini) is 82%. 378 of 379 titles boot.
- **Not checked**: Davis Cup Tennis's delay; Fantasy Zone; the picture's
  horizontal placement in the window program (HSR is not modelled).

## 2026-12-04 · Every HuCard against Mednafen
- **How**: `tools/reference/pce_mednafen_sweep.py` runs each `.pce` from
  power-on with no input in Mednafen's libretro core (mednafen_pce, nightly
  build, through `tools/reference/libretro_dump.c`) and in `pce_headless`
  (a Japanese name runs ours as a PC Engine, the rest as a TurboGrafx-16),
  and compares frames 120 and 600: the 8 KB of work RAM byte for byte (each
  frame matched to the closest of ours by RAM, within 10) and the picture,
  scored after mapping each of our colours to Mednafen's it most often
  covers, over the lines both show (ours moved up to 12 lines either way:
  the two show different ranges of lines; which matches the console isn't
  checked).
- **Result** (415 files, every one run by both; 401 licensed at frame 600):
  RAM identical in 4, 1-16 bytes off in 163 (mostly the stack, $1E5-$1F0),
  more in 234; pictures 99.9% or better in 343, below 90% in 31. In the
  256-dot mode 338 of 364 games reach 99.9%. Mednafen's core resamples the
  wider modes to 343 dots, so 32 of the 37 games using them (Jack Nicklaus,
  the TV Sports games, Legend of Hero Tonma) can't be compared pixel for
  pixel and score low.
- **Open** (roadmap): Genpei Toumaden, Saigo no Nindou, Battle Royale,
  Populous and Champions Forever Boxing are the 256-dot games furthest from
  Mednafen's picture.

## 2026-12-04 · Docs on the template
- README rewritten to the system template (status table, playing, controls, recompiling, known gaps); roadmap added with *Remaining* in order of importance and *Done*.
- Remaining holds only the open items the docs already stated; to be redone against MAME.
- Every relative link in the README and roadmap checked to resolve to a file and heading.

Docs: [README](../README.md), [roadmap](roadmap.md)

## 2026-12-02 · Speed
- The PSG adds each channel's level for whole runs of clocks between changes of its wave or noise counter, instead of stepping all six channels on every PSG clock (the LFO stays clock by clock); the background is drawn a tile row at a time, its name table entry and planes read once a tile instead of once a dot.
- All 455 HuCards of the folder (SuperGrafx included) ran 1,500 frames of scripted play on `main` and on this change, every frame and the whole sound hashed: all 455 are the same.
- The median game runs 2.11 times as fast (1.01 to 3.51);
- Bonk's Adventure from 10.2 to 17.2 times real time.
- The PC Engine tests pass.

Docs: [runtime/psg.c](../runtime/psg.c)

## 2026-12-01 · P8
- Release: in the default `SYSTEMS`, the kit, the docs and the site.
- `make_release.py` with MSVC built the programs, checked the kit by recompiling a HuCard made in the check, and packed the archive (before the CPU change below).
- `tools/release/site_data.py` over the user's library (no upload) found 357 of 359 games booting; the two others (Busou Keiji - Cyber Cross, Maniac Pro Wres) hung, and run in MAME.
- The P2-P3 sweep had missed them: it counted black pixels as matches.
- `pce_boot.py` now also counts the pixels not black in both ("lit").
- Both were traced instruction by instruction beside MAME.
- (1)
- RTI restored P before its last cycles, so an interrupt could follow at once;
- MAME runs one instruction first.
- Maniac Pro Wres' timer handler, nested, re-entered forever.
- P is now set after the last sample, as CLI does.
- (2)
- An interrupt took 8 cycles to enter, MAME's 7:
- Cyber Cross polls the vblank flag with interrupts on, and 8 made its loop miss it on every frame.
- Now 7.
- Scored on all 411 HuCards at frames 1200 and 2400, at least 50% / 95% / 100% of the lit pixels: before 409 / 397 / 326 and 396 / 379 / 301;
- RTI alone 410 / 398 / 327 and 397 / 380 / 302; entry alone 410 / 397 / 328 and 402 / 384 / 306; both, taken, 411 / 398 / 329 and 403 / 385 / 307.
- With both, two frames at 1200 and eleven at 2400 gain more than 5% and one and three lose it (F1 Circus '91 100% to 92%;
- Sonic Spike 99.5% to 21%, its Japanese version 22% to 97%;
- Moto Roader (USA);
- TV Sports Football); no picture is blank where MAME's is not.
- Under 50% at 2400:
- Moto Roader (both), New Adventure Island (both), Paranoia, Psychosis, Shougi Shoshinsha Muyou, Sonic Spike; not traced.
- With the final code: the 640,000 SingleStepTests, the self-check (entry and RTI's delay added), the PC Engine tests, `--state` at frames 97 and 900 on all 411, and all 411 recompiled in lockstep for 1,800 frames without a difference; the site run boots 359 of 359.
- Not checked: hardware (both rules are MAME's; the corpus does not cover interrupts), the release build on Linux and macOS.

Docs: [README](../README.md), [cpu/huc6280](../../../cpu/huc6280/)

## 2026-12-01 · P7
- The build contract, with gcc 15.2 (Ninja) on Windows.
- `ROMS` with Bonk's Adventure, the same with a copier's 512 bytes before it and with its bits reversed, and Street Fighter II' (21 MB of C with the ROM embedded, no warning with `-Wall -Wextra`): each builds its window and `NAME_headless`, plays 900 frames without a ROM given (SDL's dummy drivers), and `--diff` finds no difference in 1,800 frames (99.998% recompiled, Street Fighter II' 81.9%, as in P4).
- `EMBED_ROM=OFF`: started without a ROM the program stops with its usage, with one it plays.
- `AUTO_HINTS=OFF`:
- 73.7% recompiled;
- 900 frames in the window wrote 2,511 instructions to `NAME.misses`, the same again left the file as it was, and the next build from it recompiled 89.6% (the trace's play differs from the window's, where no button was pressed); played again, one instruction is left for the interpreter.
- `record_misses = 0` writes none, nor does another game played in the program.
- `FRONTEND=OFF` builds no window.
- A HuCard in `ROMS` without `pce` in `SYSTEMS` stops the build with a message.
- The system adds no option of its own (`test_build_contract`).
- In CI `pcetest_random_headless -` runs the embedded ROM in lockstep and gives the file's picture, and `pce_machine_test` checks what `.misses` keeps.
- Not checked: the release kit (P8); the window of a recompiled game on Linux.

Docs: [CMakeLists.txt](../CMakeLists.txt), [recomp](../recomp/)

## 2026-12-01 · P6
- Save states (`state.c`):
- `pce_headless --state` saves, runs 120 frames on, loads the state into a machine just made, whose RAM and VRAM hold other bytes, and runs that on; then into the machine that saved it, and a state of the second machine into the first.
- The whole machine (CPU, RAM, VRAM, picture, PSG and samples) must be the same each time.
- All 411 HuCards pass, with the state taken at frame 97 and at frame 900 of scripted play (interpreted).
- In CI the recompiled `pcetest_random` does the same at frame 100, its states loaded by the interpreter and the other way round; an empty file, a wrong magic number, size or game, a byte missing, added or changed, and a field out of range behind a right checksum are refused.
- `pce_machine_test` checks that Street Fighter II's bank, the backup RAM and the multitap come back and that the region and six-button settings stay as they are.
- Through the window's own functions, a state saved in one process and loaded in another gave the same picture 200 frames later in Bonk's Adventure, R-Type, Street Fighter II', Soldier Blade and Populous.
- Fourteen faults put in `state.c` are each caught, the lost bank and settings only by `pce_machine_test`.
- Not checked:
- F2 and F4 pressed in a real window; states from another compiler or version (refused when the struct's size differs, docs/architecture.md).

Docs: [runtime/state.c](../runtime/state.c), [tests/headless.c](../tests/headless.c)

## 2026-12-01 · P5
- The window (`frontend.c`), run as the window runs it (`System.open`, `frame`, `close`) on copies of all 411 HuCards for 1,200 frames: every one opens and runs (47,727 samples a second in the ten looked at), and the pictures are 224 to 376 dots wide at two dot clocks.
- The picture's columns are quarters of a 5.37 MHz dot (4, 3 or 2 to a dot), so every width keeps its proportions;
- 360 dots and up (Morita Shougi PC, Yo, Bro, Shougi Shoshinsha Muyou) lose the columns past 352, as Yo, Bro does in MAME.
- Looked at:
- Bonk's Adventure (256), R-Type (336), Yo, Bro (368).
- `retrocast` and a recompiled Bonk (`ROMS`) ran 300 frames with SDL's dummy drivers; the recompiled one ran 1,800 frames in lockstep (99.998% recompiled).
- Backup RAM:
- 30 games wrote theirs to `ROM.sav` in those 1,200 frames;
- Soldier Blade's file came back unchanged on a second run, and a byte changed in it was kept.
- The port has a multitap: against the build before it, 1,800 frames of scripted play, all 411 games give the same pictures (13 a game) and sound when every read is answered as pad 1; with pads 2-5 absent 87 differ, as they read them (the old build gave every player pad 1's buttons).
- The first version lost player 1's pad in Youkai Douchuuki, which never raises CLR, the multitap's reset; until a game does, only pad 1 is read.
- 335 games read all five pads.
- Player 2's pad changed Bomberman '93's path, and in Street Fighter II' (six-button pads)
- III, IV and I gave three different attacks.
- The detector and the CMake rule name all 411 `pce`, and `test_detect` has ten made-up cases.
- `pce_machine_test` checks the multitap's and six-button scans: eight faults put in the port are each caught.
- All of `retrocast`'s systems are in one program, so the PSG and video functions got a `pce_` prefix (`psg_write` was also the Genesis's).
- Not checked: a real gamepad, a screen, hardware; the sound by ear; a width or dot clock changed in mid-frame (drawn with one a frame);
- `.7z` and `.zip` files (not read); save states (P6);
- `EMBED_ROM` and the `.misses` file written while playing (P7).

Docs: [frontend.c](../frontend.c), [runtime/detect.c](../runtime/detect.c)

## 2026-12-01 · P4
- `pcerecomp` makes C from the interpreter's own templates, keyed by the 8 KB ROM page and the address.
- `tools/reference/pce_diff.py` traced, recompiled and compiled all 411 HuCards of the P2-P3 sweep and ran each for 1,800 frames of scripted play with the interpreter beside it (gcc 15.2, `-O1`): no difference in any, the whole machine compared byte by byte after every frame (CPU, RAM, VRAM, picture, PSG and samples; pointers and the coverage counters left out).
- Share of CPU cycles run recompiled, on the same play that was traced: median 99.999%, at least 99% in 372 games, at least 90% in 406; lowest Street Fighter II' (81.9%) and Andre Panza Kick Boxing (87.9%).
- In Street Fighter II' no ROM code was interpreted: the rest is code in RAM, which is not recompiled.
- The machine now runs only when a point of the line or the timer is due, or the I/O page is accessed, instead of on every CPU cycle.
- Against the build before that change, all 411 games gave the same pictures (one every 60 frames) and the same sound over 1,800 frames, so the comparison with MAME above stands; the first run of that check found 8 games one sample short, as a frame ending inside an instruction left its last clocks unrun.
- The 640,000 SingleStepTests and the CPU's self-check pass.
- CI (gcc, clang, MSVC) runs `pcetest_random`: four pages of random instructions switched by TAM, loops, block transfers, calls and interrupts, 300 frames in lockstep with over 99.9% recompiled.
- Eleven deliberate faults were tried in the generated code and its runtime: ten make it fail (the TAM page check, either stop condition, T set or cleared, a free opcode or operand fetch, the PC, an unchecked goto, the page ignored in the lookup); chaining to the wrong block does not, as that block does not know the address and returns.
- Speed (Bonk's Adventure, 1,800 frames, gcc 15.2 `-O2`):
- 3.36 s with the per-cycle clock, 2.22 s interpreted and 2.02 s recompiled with the new one; with the sound left out 1.05 s and 0.84 s.
- The PSG and the video take most of the time, so recompiling gains 9%.
- Compiling a game takes up to 90 s and 1 GB (2.5 MB of ROM:
- 8 MB of C).
- Not checked: hardware; code reached only by play the trace did not see (it runs in the interpreter);
- `ROMS`, which needs P5's detector.

Docs: [recomp](../recomp/), [tools/reference/pce_diff.py](../../../tools/reference/pce_diff.py)

## 2026-12-01 · P2-P3 sweep
- `tools/reference/pce_boot.py` ran all 411 HuCards of the No-Intro folder (the Wii U Virtual Console copies left out), unpacked from their `.7z`, to frame 1200 in `pce_headless` and in MAME 0.289 (`pce`, or `tg16` for US dumps;
- `tools/reference/pce_mame_snap.lua`), and compared the pictures (MAME's columns 4, 3 or 2 to ours by the dot clock, the best offset, an edge MAME clips allowed up to 5% of the width; a pixel matches within 12 of MAME's per channel, as MAME's 3-to-8-bit colour levels differ; shares counted before rounding).
- Result:
- 326 frames match every compared pixel, 408 at least 95%, all 411 at least 90% (corrected in P8: two of them were a black picture, hung, against a dark one).
- Under 95%:
- Battle Royale (90.6%), Barunba (92.8%) and Paranoia (93.6%: its demo draws random numbers from the count of video interrupts, which still differs on some frames).
- The sweep found twelve faults, each traced against MAME (Lua taps on the VDC ports and RAM, `trace` logs compared instruction by instruction, RAM compared at the same frame):
- (1) the picture kept 8 lines lower than MAME's screen (MAME's frame starts 4 lines into vsync, its screen 18 lines after;
- `PCE_FIRST_LINE` 22);
- (2) the raster counter counted only displayed lines, so compare values past the display never fired (Yo, Bro waited forever);
- (3) raster and vblank flags were raised together, so a raster handler's status read cleared the vblank (Power Tennis stuck); each now has its own point of the line, as in MAME;
- (4) the SAT DMA flag came with the vblank flag, MAME's 4 lines later (Kore ga Pro Yakyuu '90 kept the status it read);
- (5) the I/O port's bit 7 read 1;
- MAME always reads 0 (the CD-ROM signal), and Kore ga Pro Yakyuu '89 and '90 stop on 1;
- (6) no backup RAM:
- MAME's PC Engine has the CD-ROM interface's 2 KB at bank $F7 (and 64 KB at $80-$87), with its lock at $1803/$1807, starting formatted (`HUBM`);
- Boxyboy, Soukoban World and Lady Sword said none was connected;
- (7)
- Populous' 32 KB of card RAM at banks $40-$43 (by CRC, as MAME's software list);
- (8) a block transfer took X, A and Y back from the stack it had overwritten;
- MAME keeps them (Battle Royale clears all RAM with TAI); the 640,000 SingleStepTests still pass, none moving over the stack;
- (9) the timer: a counter at 0 reads $7F in the last 5 cycles before it expires (Mesen2's rule;
- Battle Royale waits for it with a reload of 0);
- (10) a write to the interrupt mask ($1402) took effect before the CPU sampled the interrupts of that cycle:
- After Burner II's timer handler unmasks the timer just before acknowledging it, re-entered and froze at frame 99 (14.4% to 100%);
- (11) the raster counter is now latched to 64 one line before the display, as MAME notes, lines are drawn early in the line (with the vblank point) rather than at its end, and a BYR write sets the next background line itself (Paranoia 8.7% to 93.6%;
- Stratego 98.0% to 96.9%, the largest drop);
- (12) the comparator missed MAME clipping the last 16 of Yo, Bro's 368 columns (86.2% to 100%).
- Tried and left out:
- CLI taking effect at once, as MAME does, lowered the matches (379 at 95%, from 398), so CLI keeps the one-instruction delay.
- `test_pce_boot` and `pce_machine_test` check the comparison, the mask write and the counter's latch; the PC Engine tests, the CPU corpus and its self-check pass.

Docs: [tools/reference/pce_boot.py](../../../tools/reference/pce_boot.py)

## 2026-12-01 · P3
- The PSG follows MAME 0.289's `c6280` and was compared with MAME's own build in two ways.
- (1)
- The model alone: a Lua tap logged every PSG write MAME made in 30 s of Street Fighter II' (`pce`, 401,671 writes, music with direct D/A samples and noise), and the writes were replayed through `psg.c` at the same times.
- Against MAME's WAV of the same run, each second (best offset within 1 s) correlated at a median of 0.9985 (minimum 0.98), at the same loudness (0.998).
- (2)
- The whole machine:
- 30 s from power-on in `pce_headless` and in MAME (`tg16` or `pce`, `-wavwrite`).
- Bonk's Adventure: median 0.996, minimum 0.936, loudness within 1% every second.
- Street Fighter II': the same loudness every half second and the music starting at 5 s in both, but correlation falls from 0.99 to about 0.85 after the first seconds.
- Its samples are written at times the machine's timing sets, which differs from MAME's; the replay shows the PSG itself matches.
- Splatterhouse's attract mode is silent in both.
- The remaining offset between the WAVs grows 5 ppm: the WAV header holds 47,727 Hz for 47,727.27.
- `pce_psg_test` (CI) checks a square wave's pitch (437 Hz) and peak level, a balance of 0 muting a side, volume 0, direct D/A and noise.
- 30 s of Bonk with sound ran in 3.4 s (gcc).

Docs: [runtime](../runtime/)

## 2026-12-01 · P2
- `pce_headless` ran 56 HuCards (9 picked, 48 taken evenly from the No-Intro folder, Bonk's Adventure in both;
- US and Japanese) for 1,200 frames each.
- All 56 reached a title, a menu or the attract mode.
- Four that were black or mid-fade at frame 1,200 were run to 2,400 frames with a picture every 150-300 frames:
- Blazing Lazers (intro, then title at 1,050, Run starts Area 1 with scrolling and sprites), Andre Panza Kick Boxing (title, then menu, 320 pixels wide), Susanoou Densetsu (title, story scenes).
- Street Fighter II' (2.5 MB) reached its title through the $1FF0 mapper.
- The US dumps were all stored unreversed; with the region bit set (PC Engine), the US Hudson games stopped at one loop ($4DBC) before setting up the display, and with it clear (TurboGrafx-16) all 56 ran, Japanese ones included.
- Frames were checked by eye, not against MAME or Mesen2.
- `pce_machine_test` (CI, no game) runs a HuCard made in the test: the VCE colours, a tile at the display's first line (2 + 1 + 15 + 2 lines after vsync), the backdrop beside it, the black border above, two vblank interrupts in two frames, and 110-117 timer interrupts in two frames (116.9 expected).
- 3,600 frames of Bonk's Adventure ran in 2.5 s (gcc, about 24 times real time).
- Not checked: sprite collision and overflow interrupts, HSR's horizontal position, mid-frame scroll splits against a reference.

Docs: [runtime](../runtime/)

## 2026-12-01 · P1
- `huc6280_tests` ran SingleStepTests huc6280 (`v1`, commit `4ce378e0`, generated from Mesen2): all 640,000 tests passed (2,500 for each of the 256 opcodes).
- Each test compared A, X, Y, S, P, PC, the eight MPRs, the RAM listed, the cycle count and the bus access of every cycle (read or write, physical address, data; the dummy pin not modelled).
- The first run failed 10 opcodes.
- TSB and TRB: the corpus takes Z from A AND the byte and N and V from the byte before the change, so the core follows it (Mesen2's current code takes Z from the result).
- TMA #0 reads the last value TAM wrote, which the corpus does not record, so the runner takes it from the expected A.
- Block transfers longer than 500 cycles: the corpus keeps at most 500 cycles and 500 RAM bytes, so those tests replay their recorded reads and are checked on the cycle count and recorded cycles only.
- ST0-2 write the VDC, which the corpus logs as idle cycles.
- `huc6280_tests self` checks what the corpus does not: reset (MPR7 = 0, slow, I set, D and T clear), the interrupt entry (8 cycles, B clear, T and D pushed), timer before IRQ1, a timer request dropped since the sample, and CLI's one-instruction delay. gcc, clang and MSVC pass in CI.
- Not checked against hardware: the corpus is Mesen2's behaviour.

Docs: [cpu/huc6280](../../../cpu/huc6280/)

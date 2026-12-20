# Atari 2600 verification log

What was checked, how, and the result. Newest first. A claim without a
reproducible check is not "verified".

Checks of shared parts: [docs/verification-log.md](../../../docs/verification-log.md).

## 2026-12-21 · Recompiled programs build once
- A recompiled game's generated C was a source of both its window program and its headless one, so Visual Studio ran the rule twice at once ("Permission denied" on Pac-Man). The game's code is now one library both link. Pac-Man (USA): `--diff` matched to frame 3000, 100% recompiled. ctest 8/8, `tests/atari2600` OK.

## 2026-12-14 · Missing VSYNC in Garfield

- Garfield stopped issuing VSYNC after Retrocast's frame 512. The CPU
  kept running and the video buffer stopped updating. The TIA now
  completes a frame after 310 NTSC or 360 PAL scanlines without a
  completed VSYNC once the display has started. The region probe uses
  PAL timing so the fallback allows a full PAL frame during detection.
- Compared against Stella 7.0c at frames 480, 510, 520, 540 and 600
  with the startup timer aligned. All RAM bytes matched. At frame 600
  the picture match rose from 86.17% to 99.96%. A repeat five-dump
  comparison matched all 10 RAM captures at frames 120 and 600.
- The runtime test checks the timeout boundary and recovery when VSYNC
  returns. The Atari 2600 Python suite passed 16 tests with the SDL
  settings test skipped.
- Full Stella sweep, 838 cartridges, main's build and this one: our RAM
  logs are byte-identical in 820; of the 18 that differ, Garfield (86.2%
  to 99.96%) and Raft Rider (21 RAM bytes to 0, 98.2% to 99.6%) improved
  at frame 600 and the rest score the same. With `--match-riot-timer`,
  RAM identical rose from 757 to 799 games at frame 120 and from 746 to
  791 at frame 600; over 10 bytes apart from 55 to 21 at frame 600. The
  compatibility page was regenerated from that sweep: 29 Match values
  moved, 4 down (Jr. Pac-Man 91.0% to 85.3%, three by 0.1-0.2%) in games
  whose emulation is unchanged: Stella's timer, now matched, not ours.
- Physical hardware remains unchecked.

## 2026-12-14 · Atari 2600 startup timer comparison

- Cross Force reads INTIM on startup and saves it in RAM at $BE and $BF.
  Those were the only differing bytes at frame 1 in the unaligned run.
  Stella 7.0c randomizes the timer on reset. The reference harness now
  offers `--match-riot-timer`, which captures INTIM before the first
  frame and passes it to `atari2600_headless --riot-timer`. It applies
  the same initial value to RAM and picture runs.
- Ran `a2600_stella_sweep.py --match-riot-timer --jobs 2` in a fresh
  output directory on five dumps. Both regional versions of Cross Force
  and China Syndrome matched all 128 RAM bytes at frames 120 and 600.
  Garfield matched at frame 120 and had one RAM byte different and an
  86.17% colour-mapped picture match at frame 600.
- MSVC Release with tests passed 16 of 17 Atari 2600 Python tests,
  including the cartridge, runtime and bus checks. The SDL settings
  test was skipped in this headless build. CTest passed all three checks.
- Garfield's rendering drift, the full cartridge sweep with timer
  alignment and physical hardware remain unchecked.

## 2026-12-11 · Console switches in the pause menu

- The Atari 2600 settings tab sets the left and right difficulty and TV-type
  switches, live: `setting()` writes them into SWCHB (`a26_set_switches`)
  between frames, and they survive a reset. The menu is their one control;
  no key or pad button toggles them. A choice is also saved as a startup
  preference. [Stella Programmer's Guide](https://www.ataricompendium.com/archives/documents/tech_docs/2600_Stella_Guide_12-3-79_reformatted.pdf)
- Recordings and replays use the shared mechanism for live settings
  (`core/input_log.h`): a change is stored as "key=value" with the frame it
  came before, and a replay calls `setting()` there. Nothing about the
  switches is specific to the recording format.
- Save states are version 2 (SWCHB holds the switch positions); a version 1
  state loads with the cartridge's default positions.
- `atari2600_runtime_tests` sets the switches and checks them across a
  reset and a state load. `tests/atari2600` checks that `--set` and a
  recording of the same changes draw the same picture, the recording winning
  over the startup settings.
- Stella 7.0c returned the same switch bytes for a synthetic cartridge;
  `a2600_stella.py` on Combat at frames 60 and 300: RAM identical, 99.56% of
  the picture.
- Not checked: changing the settings by hand in the SDL window, and a
  recording made there.

## 2026-12-04 · Atari 2600 cartridge hardware and attract-mode timing
- Compared RAM and frames with Stella 7.0c using the Atari 2600 reference
  harness. Kool-Aid Man first diverged at Stella frame 249, when HMOVE
  overflow caused a false player collision. Frames 248, 249, 250, 300 and
  600 now match all 128 RAM bytes and all pixels. River Raid also matched
  exactly at frames 60, 300 and 900. With Berzerk Enhanced Edition's two RNG
  seed bytes aligned in Stella at frame 3, frames 7, 30, 120, 240 and 600
  matched all RAM bytes and pixels.
- Added DPC fetchers, music timing and RNG. Pitfall II matched 127 of 128 RAM
  bytes and 99.25% of pixels at aligned Stella frames 60, 120 and 600.
  Saving at iteration 100 and resuming to 200 reproduced the uninterrupted
  state counters and PPM.
- Added Supercharger tape loads and timed writes with Stella's replacement
  loader source. All 17 local images completed 120 headless frame iterations
  without a CPU jam. At Stella frames 60 and 120, Official Frogger matched all
  RAM bytes and pixels and Phaser Patrol matched all RAM bytes and 99.46%
  of pixels. Dragonstomper matched 99.05-99.97% of pixels and its saved run
  resumed to the same picture. Stella timed out on Escape from the Mindmaster.
- FE Decathlon and Robot Tank matched all RAM bytes and 99.95% and 99.47%
  of pixels, respectively, at Stella frames 30 and 120. F0 MegaBoy matched
  all RAM bytes and pixels at frame 120. UA Funky Fish matched all RAM bytes
  and pixels at frames 30 and 120. CV MagiCard reached 98.46% with colours
  mapped at frame 120. Synthetic tests cover FE bus cycles, UA mirrors,
  F0 bank wrap, CV RAM windows and 3E RAM and ROM selection.
- PAL blanking uses palette entry zero. Adventure (Europe) improved from
  70.45% to 99.63% exact pixels at Stella frame 120.
- MSVC Release with TESTS=ON, Atari 2600 Python suite (16 tests), the
  cartridge, runtime and bus C suites, and Atari 7800 CTest (8 tests).
- Full sweep, `a2600_stella_sweep.py --jobs 6` (six Stella copies at once:
  about 15 minutes for the set) at frames 120 and 600: 838 of 841 compared
  (before: 820); fail the 32 in 1 multicart, a bad dump and Escape from the
  Mindmaster (Stella times out). RAM identical at both frames in 738 games
  (before: 502), within 10 bytes in 43, more in 57. Pictures with colours
  mapped: 361 at 99.9% or more, 771 at 99% or more (before: 308, 710).
- The sweep showed 9 games #203 had made worse: it started every game's
  difficulty switches in B, where Stella's DefProps.hxx starts some in A
  (Amidar, Berenstain Bears, Masters of the Universe, Mission Survive, Omega
  Race, Steeplechase (Europe), Stone Age, Treasure Below). A CRC table now
  starts those in A: all 9 match Stella's RAM at frame 600.
- Still worse than before #203, not looked into: Cross Force (USA) 9 to 63
  RAM bytes, China Syndrome (Europe), MagiCard (now CV; was run as 2K),
  Stellar Track, Berzerk (Europe), all with pictures still 96% or more alike;
  Garfield (prototype) went from 100% to 86% of pixels.
- Save states round-trip (600 frames straight against 300, saved, loaded,
  300 more: the same picture) on Pitfall II, Phaser Patrol, Robot Tank and
  MegaBoy. `cmake/detect_system.cmake` takes the new sizes as detect.c does.
- Not checked: DPC audio waveform, 3E retail software, or a full Supercharger
  playthrough spanning multiple loads.

## 2026-12-04 · Atari 2600 paddles, picture regressions and automatic region
- Paddles use VBLANK discharge, INPT0-3 charge timing and SWCHA fire pins.
  Synthetic tests check the resistance endpoints, button pin mapping, and
  saved paddle position. Replaying opposite stick positions in Breakout,
  Kaboom!, and Warlords changed 128, 495, and 104 pixels respectively at frame
  120. Re-recording the inputs reproduced each version 4 RCIN file exactly.
- The region probe samples up to 61 startup frames and discards the probe
  state. Headless output in auto mode matched forced NTSC for Artillery Duel
  and River Raid (Europe), and forced PAL for Angriff der Luftflotten (Germany)
  and BMX Air Master (Australia). Stella 7.0c snapshots had the corresponding
  228- or 274-line window. The recompiler also passed a renamed-ROM test.
- Compared baseline and revised headless captures with Stella 7.0c using
  `tools/reference/a2600_stella.py`. The first material baseline differences
  appeared at Stella frame 7 in Venture, and frame 3 in Video Checkers,
  Kool-Aid Man and Berzerk Enhanced Edition. The TIA input reads and difficulty
  defaults fix the early RAM divergence on the three 4K cartridges.
  Booting F4 from bank 0 fixes Berzerk Enhanced's startup loop.
- At Stella frame 600, Venture was 100% exact. Video Checkers was 99.56%
  exact and the pieces matched, with the difference confined to the last
  line. Kool-Aid Man reached 99.61% exact with frame alignment. Berzerk
  Enhanced matched at Stella frame 3 after skipping startup-only frames,
  and reached 96.62% with colours mapped at frame 600. Two runs of Stella
  itself scored 95.84% exact against one another at Berzerk's frame 600.
- MSVC Release `cmake -S . -B build-headless -DTESTS=ON -DSYSTEMS=atari2600 -DFRONTEND=OFF`
  and `cmake --build build-headless --config Release` passed. The Atari 2600
  Python suite and the cartridge, bus, and runtime C tests passed. The SDL
  frontend recorded 30 Breakout frames. The Atari 7800 build and CTest passed
  all 8 tests for the shared TIA code.
- Detection over the 820 cartridges of the No-Intro set that load (a probe
  calling `a26_init` with region -1): 46 found as paddle games, most of them
  right (Breakout, Kaboom!, Warlords, Night Driver, Street Racer, Circus
  Atari). Missed: Casino (both), Bachelor Party, Bachelorette Party, Warplock.
  Probably wrong: Activision Decathlon, Action Man (joystick), Big Bird's Egg
  Catch, Oscar's Trash Race (Kids keypad); not played to confirm. The region
  differs from the file name on 33 cartridges; the ones checked against the
  height of Stella's frames agree with Stella (Phantom UFO, Raumpatrouille,
  Star Voyager and Super Baseball are PAL; River Raid, Parachute, Vogel Flieh
  and Buck Rogers "(Europe)" are NTSC), except Decathlon (FE, unsupported).
- Fixed after that: a CRC table in `paddle_ports()` takes the controllers
  of 20 cartridges from Stella 7.0's DefProps.hxx (Casino, Black Jack,
  Bachelor Party, Bachelorette Party, Astroblast, Bumper Bash paddles; Action
  Man, See Saw joysticks; Big Bird's Egg Catch, Oscar's Trash Race keypads;
  Bionic Breakthrough MindLink), plus Warplock's paddles. Rerun over the set:
  every cartridge that DefProps gives controllers for now agrees with it,
  except Decathlon (Europe), left out (FE, unsupported). Not played to check.
- Not checked: the full cartridge sweep, physical paddles, or audio against
  Stella. The paddle model assumes full discharge and fixed resistance between
  reads. Attract-mode drift remains tracked on the roadmap.

## 2026-12-04 · Atari 2600: gaps redone against Stella, on 841 cartridges
- `tools/reference/a2600_stella_sweep.py` ran every cartridge of a No-Intro
  set (830 `.a26`, 11 `.bin`) through `a2600_stella.py` at Stella 7.0c's
  frames 120 and 600, with no input. Each Stella frame is matched to the
  closest of our frames by RAM.
- The harness now also scores the picture with each of our colours mapped to
  the Stella colour it most often sits on, so a palette difference no longer
  counts as a wrong picture (`tests/atari2600/test_stella_agree.py`).
- 820 compared, 21 failed: 17 Supercharger tapes, Pitfall II (DPC), MegaBoy
  (F0), the 32 in 1 multicart and a bad dump.
- RAM: 502 games identical at both frames, 202 more within 10 bytes; 75 drift
  by frame 120, 41 more by frame 600.
- Pictures with colours mapped: 308 at 99.9% or more, 710 at 99% or more,
  34 below 95%. Looking at those 34: FE games (Decathlon, Robot Tank,
  Thwocker), drift with the same scene (Jr. Pac-Man, Star Strike, Xevious),
  and real differences on 4K cartridges (Kool-Aid Man, Venture, Video
  Checkers' missing pieces) plus Berzerk Enhanced Edition.
- PAL palette: Stella's snapshots showed our PAL greys 0x08-0x0E too light
  (0x8f8f8e where Stella shows 0x818180) and row 1 a copy of row 0.
  `tools/gen/a2600_palette.py` now makes both tables from Stella 7.0's
  PaletteHandler.cxx: it reproduces our NTSC table exactly and changes 12 PAL
  entries, each to the value Stella's snapshots show. Adventure (Europe)
  went from 17% to 70% of pixels in the exact same colour; the rest is the
  blank PAL lines.
- 16 "(Europe)" cartridges run 262 lines and Stella shows them in NTSC
  colours (Artillery Duel, River Raid): we choose PAL from the file name.
- Not checked: input, sound, games past frame 600, the cause of each drift.

## 2026-12-03 · Atari 2600: a double or quad player's extra pixel
- A double- or quad-width player starts drawing 1 pixel later. We added that
  pixel to the position at RESP, using the NUSIZ in force then. The chip adds it
  while drawing, using the NUSIZ in force then.
- River Raid sets RESP1 for its fuel gauge while NUSIZ1 is still double width,
  then changes NUSIZ1 to normal. P1 landed 1 pixel right of where it belongs
  and overlapped P0. The game read that gauge overlap as the plane hitting
  something: phantom crashes, and a tank that kept filling.
- A River Raid play recording (1239 frames) was fed to Stella 7.0 through its
  debugger's joy0 and swchb commands. Before the fix, our gauge stayed full and
  the plane exploded at frame 961; Stella's gauge was at half and the plane
  lived. After the fix, frames 945 and 961 match Stella.
- River Raid frame 900 without input: the ship deck that was 1 pixel left now
  matches Stella. Only the helicopter rotor's animation phase differs (lines 25–26).
- The 2600 runtime, bus and cartridge tests pass.

## 2026-12-03 · Atari 2600: Stella's window and pixel shape
- The window was NTSC lines 37–228 (192) and PAL 45–272 (228), which cut off
  what games draw lower down, such as River Raid's Activision logo. It is now
  Stella 7.0's: NTSC 228 lines from line 23, PAL 274 from line 32 (FrameManager.hxx).
- The pixel shape was 1.2 wide per line, which squeezed the picture sideways. It is
  now Stella's tia.correct_aspect, which fits the window into 320×240 (4:3):
  1.9 on NTSC, about 2.28 on PAL.
- River Raid frame 300, cropped this way, shows the full logo in a 4:3
  picture. The app ran River Raid for 120 frames.
- Not checked: PAL games by eye.

## 2026-12-03 · Stella 7.0's colours, and a Stella harness
- `tools/reference/a2600_stella.py` runs a game in Stella 7.0 (its debugger's
  `autoexec.script`: `frame #N`, a RAM dump and a snapshot) and in
  `atari2600_headless` (`A26_RAM` logs the RAM after every frame), with Stella's
  power-on RAM and registers not randomised, and compares RAM and picture.
- Our palette was Stella's Standard table as written, but Stella shows it
  through `adjustedPalette()`, which with every setting neutral still applies a
  1.1333 gamma and its hue/saturation transform: Stella's colours were darker
  (green $6E9C42 shows as $639336). The tables are now the shown values,
  worked out in float as Stella does; the snapshot colours match exactly.
- Combat, H.E.R.O., Pac-Man, Pitfall! and River Raid (USA) at Stella frames
  60, 300 and 900: RAM equal but for one stack byte in H.E.R.O. and Pac-Man;
  pixels agree 99.56 to 100%. Left: River Raid's ship deck drawn a pixel to the
  left, and H.E.R.O.'s "POWER" missing two pixels of its O (to investigate);
  Combat's last line is grey in Stella's snapshot.

## 2026-11-22 · Atari 2600: interpreter, recompiler, release kit
- The Atari tests cover cartridge banking, bus and RIOT behavior, save states,
  recording and replay, and recompiler lockstep and fallback.
- Adventure (USA and Europe), Combat (Europe), and Asteroids matched the
  interpreter over 600 scripted frames each.
- The shared NMOS 6502 instruction and bus-cycle vectors were checked,
  including decimal arithmetic. NES CPU and recompiler regressions passed.
- A Windows release kit was built and its packaged interpreter and recompiler
  were smoke-tested.

## 2026-12-02 · The shared 6502 recompiler (#71)
- `atari2600recomp` uses `cpu/6502/cpu6502_recomp`, as the 5200 and 7800 do:
  blocks of up to twelve instructions with constant operands, where its own
  emitter made one function an instruction. A block stops at a frame's end and
  when the bank changes; hotspots and RAM stay with the interpreter.
- All 841 cartridges of the No-Intro folder were traced for 600 frames of
  scripted play with the program before and after, recompiled, and run in
  lockstep: the 762 the recompiler takes match the interpreter with both, and
  end on the same picture and CPU state (58 use bankswitching it refuses, 18 are
  cartridges the machine does not take, 3 have no cartridge's size, with both
  too). Share of cycles recompiled: median 99.94% (100% before, as instructions
  at a page's end are now interpreted).
- Pitfall! (USA), 1,500 frames: recompiled 1.65 s (1.65 s before), interpreted
  1.62 s: the TIA, run dot by dot, takes the time.
- `cpu6502_recomp_tests` checks what the recompiler leaves to the interpreter: an
  instruction next to a page's edge and next to a byte that is not plain ROM.
  Each check was taken out, and the test failed.

## 2026-12-09 · The Stella sweep again
- All 841 No-Intro cartridges through `tools/reference/a2600_stella_sweep.py`
  against Stella 7.0c, at frames 120 and 600, without input; 838 ran (32 in 1,
  Escape from the Mindmaster and Pursuit of the Pink Panther did not).
- Frame 600: 827 match Stella's picture at 95% or more; 370 at 99.9%+ and
  773 at 99%+ (last sweep: 361, 771). RAM identical in 745, over 10 bytes
  apart in 52 (last sweep: 57). Frame 120: 829 at 95%+, 391 at 99.9%+; RAM
  identical in 755.
- Below 90%: Base Attack (Europe) 68%, Maze Craze 85%, Garfield 86%, all with
  RAM apart. Base Attack's RAM differs already at frame 120 and by frame 600
  Stella's sky flashes grey while ours doesn't: attract-mode drift (roadmap
  row 1). No fix in this round.
- `a2600_stella.py` takes a relative `--headless` path (it ran it from another
  folder). The 16 tests of `tests/atari2600`, `atari2600_bus_tests` and
  `atari2600_cart_tests` pass.
- compatibility.md written by `tools/release/site_data.py`: 666 titles, 659
  boot, 4 partial, 3 not yet.

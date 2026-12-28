# SNES verification log

What was checked, how, and the result. Newest first.

## 2026-12-29 · The library with the three new chips

Main eccc60a against the branch with Super FX, Cx4 and S-DD1, MinGW GCC
16.2.

- A hash of the picture, the stereo samples, WRAM, cartridge RAM and APU RAM
  over 600 frames, with Start held on frames 300 to 309: all 3,845 games
  that main plays are identical. 75 images are new; both refuse the other
  203.
- Speed, best of four runs of 2,000 frames: Super Mario World 966 to 984
  FPS, Super Metroid 1,154 to 1,189, Super Mario RPG 600 to 598, Donkey Kong
  Country 1,085 to 1,097.
- Compatibility page: 2,266 of 2,363 titles boot, 17 are partial, 80 not yet
  (2,244, 17 and 102 before). The 22 new ones are the three chips' titles.
  Their match is from the sweeps below; the other titles keep theirs, as
  their pictures did not change.
- GCC's ASan and UBSan in WSL: the C tests, 400 frames of `--play` in
  eleven games of the three chips, and 40 frames of 450 cartridges with
  random chip programs and registers. No finding.
- One zipped game of each chip opened in `retrocast --headless`.

## 2026-12-29 · S-DD1

- Added the S-DD1 (`runtime/sdd1.c`): fixed DMA from the channels it is
  told to watch gets decompressed bytes, and the four megabytes at $C0-$FF
  can show any part of the ROM. Cartridges up to 6 MB are accepted for this
  board only (Star Ocean), in the C and the CMake detector.
- The decompressor and ares's original, compiled beside it, gave the same
  12,899,121 bytes for 400 random streams of every layout.
- Star Ocean and Street Fighter Alpha 2 (three regions) against bsnes 115
  at frames 120, 600, 1,200, 1,800, 2,400 and 3,000: 23 of 24 pictures are
  identical. The other, Street Fighter Zero 2 at 3,000, is a flash of the
  intro's lightning shown a little apart, after a loading screen.
- `snes_machine_tests` decompresses a short stream of each layout by DMA;
  `snes_state_tests` saves and loads in the middle of one.
- Star Ocean and Street Fighter Alpha 2 (USA): 900 frames recompiled, in
  lockstep with the interpreter, identical. Interpreter speed over 3,600
  frames: 857 and 926 FPS.
- Not checked: any game to its end, sound against bsnes, a cartridge.

## 2026-12-29 · Cx4

- Added the Cx4 (`runtime/cx4.c`): the HG51B169's instructions, its two
  pages of program cache filled a byte at a time beside the S-CPU, its DMA,
  registers, vectors and interrupt.
- Its data ROM (1,024 numbers) is six tables of mathematics, each number
  rounded down. `tools/gen/snes_cx4_rom.py` computes them; the result is
  byte for byte the dump of the chip. No dump is needed or included.
- All 15 Cx4 images in the library start. Against bsnes 115 with the
  chip's own program at frames 120, 600, 1,200 and 1,800, 56 of 60 pictures
  are identical. The other four are frames 1,200 and 1,800 of two Rockman
  X2 betas whose header names a DSP: bsnes gives them no Cx4, and their
  logo never completes there. Here they reach the first stage.
- `snes_machine_tests` runs a program with products, the data ROM, a wait
  for the cartridge, a call to the other page and a halt with its interrupt,
  and a DMA during which the S-CPU finds only the vectors.
  `snes_state_tests` has the chip too.
- Mega Man X2 and X3 (USA) and a Rockman X2 beta: 900 frames recompiled, in
  lockstep with the interpreter, identical. Interpreter speed over 3,600
  frames: 775 and 817 FPS.
- Not checked: any game to its end, sound against bsnes, a cartridge.

## 2026-12-29 · Super FX

- Added the Super FX (`runtime/superfx.c`): the GSU's instructions with
  their clocks, the 512-byte cache, the ROM and RAM buffers, the two pixel
  caches, its registers and the S-CPU's map of the board. An instruction
  that needs memory the S-CPU holds waits and starts again. The first chip
  (Star Fox and other cartridges without the longer header) runs on the
  console's clock, the later ones at 21.44 MHz; bsnes runs all at 21.44.
- All 56 Super FX images in the library start. Against bsnes 115 at frames
  120, 600, 1,200 and 1,800, 134 of 224 pictures match (99.95% or more of
  the pixels) and 19 images match at all four. By eye the others show the
  same scene a few frames apart, except:
  - Several Star Fox 2 betas are black or broken in bsnes only: their size is
    not a power of two, and its ROM mask misses that.
  - Doom and Dirt Trax FX lose one line (99.62%): the game turns the screen
    off at clock 1,060 of the line, after its last pixel, and our picture
    unit draws a line whole at clock 1,096. In the roadmap.
- Dirt Trax FX showed garbage behind its logo. Its S-CPU copied a picture
  from the wrong place, told by a byte in the chip's RAM which had stayed
  in the chip's RAM buffer: the program had stopped, and a stopped chip did
  not finish its last store. Found by logging register accesses, chip RAM,
  every chip instruction and then the byte in both emulators. Stunt Race FX
  at frame 1,800 now matches too.
- Star Fox (USA) traced for 602 frames with bsnes's clock: the chip's 2,783
  starts and stops have the same registers and the same chip RAM in both.
  A program's length differs by at most 12 clocks, as whole instructions
  run here. The S-CPU polls for the end, so it sometimes sees it a turn
  earlier or later, and an animation drifts by a frame.
- Dirt Racer reads work RAM it never set and freezes at its title on some
  values. Its RAM starts as $FF, as in bsnes.
- `snes_machine_tests` runs a program on the chip that plots, reads the
  pixel back, stores and stops, with the RAM free and with the S-CPU
  holding it. Without the fix above it fails.
- `snes_state_tests`: a running chip goes on identically after a load, and
  an impossible register number is refused. Save states made before this
  version are refused.
- Yoshi's Island, Doom, Star Fox, Stunt Race FX, Dirt Trax FX and Star Fox
  2: 900 frames recompiled, in lockstep with the interpreter, identical.
- Interpreter speed over 3,600 frames: Yoshi's Island 713 FPS, Stunt Race
  FX 565, Star Fox 553, Dirt Trax FX 510, Star Fox 2 466, Doom 399.
- Not checked: any game to its end, sound against bsnes, a cartridge.

## 2026-12-22 · Both speed changes with GCC, over the whole library

Main d36b485 against the branch with both speed changes, built with MinGW
GCC 16.2, the compiler releases ship with.

- A per-frame hash of the picture, the stereo samples, the CPU state,
  WRAM, cartridge RAM and APU RAM, over 600 frames with Start held on
  frames 300 to 309, matched for every game in the library: 3,845 games
  ran, DSP-1 games with their firmware, SA-1 games and PAL games among
  them; both builds refused the other 278.
- `snes_headless ROM 3000 -`, each run pinned to one logical CPU at high
  priority, three runs per build, median FPS:

| Game | Main GCC | New GCC |
|---|---:|---:|
| Super Mario World | 658 | 835 |
| Super Metroid | 743 | 973 |
| Final Fantasy III | 623 | 771 |
| Super Mario Kart | 615 | 872 |
| Donkey Kong Country | 706 | 944 |
| F-Zero | 722 | 902 |
| Super Mario RPG | 426 | 535 |
| Kirby Super Star | 383 | 495 |
| Overall | 577.3 | 745.8 |

- Overall divides 24,000 frames by the summed times: 29.2% faster.
- All 14 SNES CTests (the DSP-1 firmware test with both dumps), both SNES
  Python tests and the malformed-game test passed with the GCC build.

## 2026-12-22 · SA-1 polling loops and timer cost

- Temporary instruction and bus counters over 600 frames showed 12.90
  million LDA direct and 12.88 million BEQ instructions in Super Mario
  RPG. All four games below spent less than 0.01% of SA-1 cycles halted,
  with timer compares off. The interpreter now dispatches short branches
  directly. Timer increments that cannot wrap or trigger a compare skip
  the per-cycle loop. In-range ROM reads skip the mirroring calculation.
- Windows Clang 23 Release interpreter on Ryzen 9 9950X logical CPU 6,
  US versions, 600 frames from reset, neutral input. Three rotating
  runs per game using `snes_headless ROM 600 -` and bsnes 115 libretro
  with `libretro_dump --bench`. FPS uses median wall times including
  startup. Overall divides 2,400 by the sum of game medians.

| Game | a6da37e FPS | Optimized FPS | bsnes FPS |
|---|---:|---:|---:|
| Super Mario RPG | 541.7 | 606.5 | 468.9 |
| Kirby Super Star | 490.5 | 543.3 | 334.3 |
| Kirby's Dream Land 3 | 598.1 | 673.1 | 398.4 |
| PGA Tour 96 | 492.6 | 562.2 | 460.2 |
| Overall | 527.2 | 592.3 | 407.9 |

- Compared hashes against a6da37e every frame for 600 frames in 75
  runs, including the 51 SA-1 images and the four named games. All
  matched for picture dimensions and pixels, stereo samples and count,
  CPU and SA-1 state, cartridge RAM, WRAM and APU RAM. Both builds
  refused the DSP-1 tech demo, excluded from the count.
- All 14 Clang SDL CTests, both SNES Python tests and the malformed-game
  test passed. The new timer test covers raster and linear wrap with
  compares off. Later gameplay and hardware captures were unchecked.

## 2026-12-22 · Recovering speed after the timing changes

Windows Clang 23 Release, interpreter, Ryzen 9 9950X logical CPU 6.
Each game ran for 600 frames with neutral input, three runs per build
in rotating order. Median wall time includes startup. Overall FPS divides
3,600 frames by the sum of the six medians. The earlier build is f27af1e
before #339, main is d36b485 after #341. Used `snes_headless ROM 600 -`
and bsnes 115 libretro with the discard callbacks in `libretro_dump --bench`.

| Game | Before #339 | Main | Optimized | bsnes |
|---|---:|---:|---:|---:|
| Super Mario World | 1061 | 799 | 1098 | 771 |
| Super Metroid | 1234 | 880 | 1277 | 911 |
| Final Fantasy III | 1207 | 888 | 1139 | 849 |
| Super Mario Kart | 873 | 673 | 928 | 733 |
| Donkey Kong Country | 1068 | 802 | 1096 | 779 |
| F-Zero | 998 | 784 | 1006 | 869 |
| Overall | 1059.2 | 797.8 | 1080.0 | 813.9 |

- Clocking the APU at port accesses and scanline boundaries, batching WAI
  cycles up to events, and reducing opcode and ROM lookup work recovered
  most of the loss. Batching DSP-1 clocks until register accesses raised
  Super Mario Kart from 826 to 928 FPS in successive runs.
- Compared main and optimized hashes at every frame through 600 for
  69 runs, including the 51 SA-1 images, NTSC and PAL games, Pilotwings
  and Super Mario Kart. Frame dimensions and pixels, stereo sample counts
  and values, WRAM and APU RAM all matched. Both builds refused the DSP-1
  tech demo, excluded from the count.
- The machine test compares frame execution with single stepping across
  four H timer positions, with WAI, sound port traffic and NMI enabled.
  All 14 SDL build CTests, both SNES Python tests and the malformed-game
  test passed. The full library and other compilers were unchecked.

## 2026-12-22 · Reset, DMA and interrupt timing

- The machine now takes bsnes's clocks where it was simplified:
  - Reset is 140 clocks longer.
  - DMA and HDMA wait for the eight-clock grid, have their start-up clocks, and
    give the CPU back after a whole number of its cycles. HDMA runs during a
    DMA (it was skipped), stops a DMA on its own channel, and starts at clocks
    12 and 1104, not 0 and 1096.
  - The VBlank and timer flags rise first, and the CPU's NMI and IRQ follow four
    clocks later; a read of `$4210` or `$4211` in between leaves the flag set.
  - The sound CPU runs an instruction once all its cycles have passed. It used
    to finish the one under way at a port read, and missed a write just after.
- Every access to `$2140-$2143`, `$4016-$4017` and `$4200-$421F` was compared
  with bsnes for 620 frames: its value, line and clock. No difference in Gangan
  Gan-chan, N-Warp Daisakusen, ActRaiser, Rocketeer, Street Fighter II (Europe) and
  Rushing Beat Shura (0.2 to 2.6 million accesses each). Joushou Mahjong Tenpai
  differs from frame 316: its sound program is 16 cycles behind there. The
  cause is not known; the game matches 83% at frame 600 (74% before).
- Library sweep against bsnes 115, 4,123 archives: exact in 3,765 of 3,845 at
  frame 120 and 3,676 of 3,844 at frame 600 (3,728 and 3,501 before). At frame
  600, 167 archives gained and 6 lost 0.3 points or more: Miracle Casino Paradise
  (100% to 89%), The Lawnmower Man (Europe), Rushing Beat Shura, Ball Bullet Gun
  (100% to 95%) and two SD Gundam Gaiden. Rushing Beat Shura's accesses are
  bsnes's, so its difference is in the drawing.
- 825 of the archives at frame 1,800: 713 exact of 770 (645 before), 72 up and
  3 down. An early version froze Rocketeer on its logo; the page's check does not see
  that, as the screen is not blank. No drop in this run is a freeze.
- The page: 2,244 titles boot, 17 are partial, 102 not yet, as before.
- SA-1 Speed Test 5.1: the S-CPU's HDMA rows equal bsnes's (0.8 to 0.9% off
  before), the DMA rows are 0.2% and 0.01% off (2.3% and 2.2%), "HDMA ROM" 0.4%
  (0.2%).
- Six games ran 1,800 frames of `snes_diff.py` identical to the interpreter.
  About 10% slower (N-Warp Daisakusen, interpreted, pinned to one core). Save
  states made before are refused.
- Known limit: a DMA's bytes move one CPU cycle early, in the same total time,
  as the 65816 core cannot pause inside an instruction.

## 2026-12-21 · The sound CPU's clock and its ports

- Looked for why Gangan Gan-chan, Joushou Mahjong Tenpai and N-Warp Daisakusen
  lost their match with bsnes to the pad read's fix. That fix was right; it only
  tipped games that were already off. Traces of every register access in both,
  aligned from reset, agree until the game uploads its sound program, and there
  ours fell behind. Three faults, fixed for every cartridge:
  - The sound CPU ran at the nominal 32,000 Hz x 768. Consoles measure about
    32,040, which bsnes uses. The sample rate is 32,040 Hz too.
  - It ran whole instructions at their first cycle, so it saw a port write up
    to an instruction late and its own showed as early. This could hang a game:
    Slap Stick (Japan) hung on a blank screen, and with the start moved in 24
    small steps, Hiouden, Robotrek and Slap Stick (Japan and its beta) hung in
    30 of 96 runs. With each port change on its own cycle: 0 of 96, at either clock.
  - The CPU read a register at the end of its bus cycle, not four clocks before
    it. Fireteam Rogue needs this: with the ports fixed alone it hung in 40 of
    48 runs, with both in 0.
- Library sweep against bsnes 115, 4,123 archives: exact in 3,728 of 3,845 at
  frame 120 and 3,501 of 3,844 at frame 600 (3,571 and 3,118 before). At frame
  600, 442 archives gained and 46 lost 0.3 points or more. Of the 46, 37 show
  bsnes's exact picture within 12 frames. Not explained: Super Professional
  Baseball II (100% to 69%), Kawasaki Superbike Challenge (100% to 94%), Pro
  Football, Goal! and Shichuusuimeigaku Nyuumon. Super 20 Hab (a pirate, one
  colour in both) can no longer be compared: its picture is 478 lines high.
- Gangan Gan-chan and N-Warp Daisakusen are at 100%. Joushou Mahjong Tenpai stays
  at 74%: in a trial it reached 100% with the sound clock and bsnes's timing of reset (140
  clocks longer) and of DMA (aligned to eight clocks, with its overhead), which
  ours does not have yet (added in the next entry, 2026-12-22).
- Compatibility page: 2,244 of 2,363 titles boot, 17 are partial, 102 not yet
  (2,234, 27 and 102 before). Ten titles now boot; none went down.
- Six games ran 1,800 frames of `snes_diff.py` identical to the interpreter.
  About 5% slower (N-Warp Daisakusen, interpreted, pinned to one core). Save
  states made before are refused.

## 2026-12-21 · SA-1

- Added the SA-1 (`runtime/sa1.c`): the second 65816, its memory map, bus
  conflicts, DMA, character conversion, timers, interrupts and arithmetic,
  adapted from ares. It runs whole instructions behind the S-CPU and is
  interpreted; the S-CPU's own code is recompiled.
- All 51 SA-1 images in the library boot. Against bsnes 115 at frames 120,
  600, 1,200 and 1,800, 35 match on 99.95% or more of the pixels at all
  four. The others were looked at next to bsnes: the same screens, a fade
  or an animation at another phase. Marvelous scores 57-64% because bsnes
  draws it 512 pixels wide; MesenCE 2.2.1 agrees with ours.
- SA-1 Speed Test 5.1: the CPU rows are within 0.03% of bsnes, the DMA and
  HDMA rows 0.3 to 2.2% off (measured before the pad read's fix below).
- The games showed three faults of the machine, fixed for every cartridge:
  - An HDMA channel enabled in mid-frame did not run until the next frame.
  - The automatic pad read had no clock: `$4212` said busy for three whole
    lines, a manual read after it returned zeros instead of a pad's ones,
    and `$4200` could neither cancel it nor start it too late. It now takes
    bsnes's steps. A ROM that latches the beam position when the flag
    changes gave the same position in 80 of 80 cases, NTSC and PAL (0 of 80
    before).
  - Cartridge RAM without a save read as zeros; it is `$FF` now.
- **The reference was not repeatable:** bsnes fills memory with random
  values at power-on by default, so Pachinko Monogatari 2 showed another
  picture in 2 of 6 runs. `snes_bsnes_sweep.py` now sets
  `bsnes_entropy=None`, and `bsnes_coprocessor_delayed_sync=OFF`, without
  which bsnes ignores the SA-1's bus conflicts.
- Library sweep, 4,123 archives, 3,845 compared: 3,571 exact at frame 120
  and 3,118 at frame 600 (3,478 and 2,999 of 3,790 before, with bsnes's
  random memory). On the compatibility page (frame 600), 50 titles gained
  and 11 lost 0.3 points or more. NHL '94, Bushi Seiryuuden and Koushien 4 went from 0-1% to 100%.
  The losses:
  - Rushing Beat Shura (54% to 7%) is in a white fade, a frame apart.
  - Soccer Shootout (Europe) and Capcom's Soccer Shootout pick another team.
  - Gangan Gan-chan (100% to 74%) shows its sprites at other positions.
  - Shin Nihon Pro Wrestling '94 flickers at the other phase.
  - Bahamut Lagoon (69%), Kunio no Oden (41%) and Astrohawk (4%, its beta)
    score the same with the build before the SA-1, so only the reference changed (bsnes's random
    memory in the sweep before).
  - Joushou Mahjong Tenpai (83% to 74%), Gangan Gan-chan and N-Warp Daisakusen
    (100% to 79%) change with the pad read's busy flag: with the old flag
    alone they score as before.
  - F1 Pole Position (99.9% to 97%) shows the same screens some frames apart,
    from cartridge RAM's `$FF`. bsnes starts there too: a save full of `$FF`
    gives its pictures without a save, one full of zeros does not.
- Regenerated the compatibility page: of 2,363 titles 2,234 boot, 27 are
  partial, 102 not yet (2,195, 28 and 140 of 2,363 before). 39 titles now
  boot; none went down.
- Eight SA-1 games ran 600 frames of `snes_diff.py` identical to the
  interpreter. The tool now takes the normal build with `SYSTEMS=snes`;
  the standalone one (`cmake -S systems/snes`), broken since #335 and used by
  nothing else, is gone.
- An NMI message to the SA-1 interrupts it even when its handler did not
  clear the one before, as in ares; `snes_machine_tests` checks it. The 51 images' pictures at frames
  300, 600, 1,200 and 1,800 are the same with and without this.
- Six SA-1 games ran 900 frames of `--play` under GCC's ASan and UBSan
  without a report.
- Speed, 2,400 frames, median of five: Super Mario World 4.85 s (4.67
  before), F-Zero 4.71 s (4.55): 3 to 4% slower for the pad read's clock.
  Kirby Super Star and Super Mario RPG run at about 290 frames/s.
- Save states are version 2; older SNES states are refused.
- Not checked: any game to its end, the SA-1's sound output against bsnes,
  and the SingleStepTests data (`cpu/65816` is unchanged).

## 2026-12-17 · Contra III boots with its original header

- The US title occupies 22 bytes and overwrites the map mode with `$53`.
  The runtime and CMake resolve that specific ROM-only header to SlowROM
  LoROM. The bytes read from the cartridge are preserved.
- The US retail, beta, Virtual Console, and Contra Anniversary Collection
  dumps all returned an unsupported-cartridge error on `b7e49ce`. All
  four ran after the fix. For the retail dump, an unlabelled raw image,
  a copier-header copy, and a ZIP produced identical frontend captures
  at frame 600. Both the C and CMake detectors identified all three.
- `snes_bsnes_sweep.py` with bsnes 115 compared frames 120, 600, 1,200,
  and 1,800. For all four dumps the palette-adjusted pixel matches were
  100%, 100%, 94.89%, and 98.77%. The Japanese and PAL control dumps
  produced identical frame-1,800 pictures before and after the change.
- In the US retail game, Start pulses every 90 frames from frame 940
  reached stage 1. `retrocast --headless --press FRAME:08` and
  `libretro_dump --press FRAME` produced matching visible pictures at
  frames 1,400, 1,750, and 2,150 after viewport and palette normalization.
- Configured the retail ZIP via `-DROMS` with `-DAUTO_HINTS_FRAMES=1800`.
  The resulting `contra3_headless --diff --frames 1800` matched the
  interpreter for all 1,800 frames, executing 19,193,638 recompiled
  instructions and 504,574 interpreted instructions.
- All 14 Windows Clang Release CTests and all 11 WSL Clang ASan/UBSan
  headless CTests passed. The Python SNES detector, CMake detection
  agreement, and malformed-game tests passed.
- Regenerated the compatibility page with `site_data.py` over 2,363 games:
  2,195 boot, 28 partial, 140 not yet. Contra III moved from not yet to
  boots; no other row changed. Its Match, 100.0%, is from the sweep above
  at frame 600, merged into the library sweep of 2026-12-16 (sound IPL).
- Work RAM lockstep against bsnes and gameplay beyond early stage 1 were
  unchecked.

## 2026-12-17 · Faster SNES scanlines and bus timing

- The PPU now expands bitplanes through a 2 KiB lookup table, uses shifts
  for tile map coordinates, and rejects vertically out-of-range sprites before
  decoding their OAM high bits. A bus cycle that stays between scanline
  events skips scanline boundary processing while still advancing the APU,
  DSP-1, and IRQ timer.
- Windows x64, Ryzen 9 9950X, Clang 22.1.8 Release. Retrocast `8b2bbff` and
  the updated build ran `snes_headless ROM 2400 -`. The reference ran
  `libretro_dump bsnes_libretro.dll ROM 2400 OUT --bench` with bsnes 115
  libretro defaults. This runs 2,400 unpaced frames from power-on without
  input. Both runners discard the output while emulating video and audio.
  Retrocast used the DSP-1B firmware for Super Mario Kart. The reference
  runner was built with `clang -O2 tools/reference/libretro_dump.c`.
- Each batch interleaved three runs of each executable per cartridge and
  used the median elapsed time. The first batch gave Retrocast five wins,
  at 896.5 frames/s across the set versus 837.7 before and 909.6 for bsnes.
  Super Mario Kart varied the most, with updated runs from 2.945 to 4.348 s.
- The repeat also measured process CPU time with Windows `GetProcessTimes`.
  The updated build consumed 16.500 s of CPU time across the six games,
  down from 17.953 s. bsnes consumed 31.032 s across its threads. The repeat
  came to 869.5 frames/s for updated Retrocast, 801.1 before, and 774.5 for
  bsnes. The table gives the repeat's median elapsed times.

  | Cartridge | Retrocast `8b2bbff` | Updated Retrocast | bsnes 115 |
  |---|---:|---:|---:|
  | Super Mario World | 3.212 s | 2.870 s | 3.004 s |
  | Super Metroid | 2.784 s | 2.559 s | 3.121 s |
  | Final Fantasy III | 2.667 s | 2.379 s | 2.906 s |
  | Super Mario Kart | 3.549 s | 3.265 s | 3.382 s |
  | Donkey Kong Country | 2.963 s | 2.681 s | 3.126 s |
  | F-Zero | 2.800 s | 2.808 s | 3.053 s |

- All 11 headless CTest targets passed with both SingleStepTests corpora
  required and both DSP firmware revisions supplied. The machine test now
  checks an IRQ inside a short bus span and spans ending exactly at refresh
  and visible HBlank. The scanline comparison matched all 8,000 randomized
  cases across modes 0–7 against `8b2bbff`. At frame 120 of Super Mario
  World, normal libretro capture mode produced identical PPM and RAM
  files before and after the harness change. Benchmark mode wrote neither.
- The six benchmark games, Pilotwings, Chrono Trigger, Mega Man X and PAL
  copies of Super Mario World and F-Zero matched `8b2bbff` over 1,800
  frames each. The check hashed all video frames and stereo PCM samples,
  with WRAM and SPC RAM hashes at frames 120, 600, and 1,800.
- Across the 4,123-archive library, `snes_headless` from `8b2bbff` and from
  this change (MSVC 19.51 Release, both DSP-1 firmware revisions supplied)
  wrote identical pictures at frames 120, 600 and 1,800 and the same final
  CPU and APU program counters for all 3,789 accepted cartridges. The other
  323 images were refused the same way by both, and 11 archives held no
  single cartridge image.
- Both Windows frontend CTests and the SNES cases in
  `python -m unittest tests.test_malformed.Malformed.test_broken_games`
  passed. All 11 headless CTest targets also passed on WSL with Clang
  21.1.8 AddressSanitizer and UndefinedBehaviorSanitizer.
- Paced frontend throughput, input-driven gameplay throughput, and
  frame-by-frame or sample-by-sample accuracy against bsnes were unchecked.

## 2026-12-17 · The CPU tests in C, run by CI

- The 65816 and SPC700 SingleStepTests runners moved from Python (which loaded
  a test build of the core as a shared library) to C, like every other CPU's.
  `tests/fetch_test_roms.py --sst-snes` downloads both corpora and packs them.
  CI fetches them and runs every CTest with every compiler, sanitizers included;
  until now it ran these suites without data, so they skipped.
- With MSVC 19.51 (Release) and Clang 22.1.8 at `-Wall -Wextra -Werror`:
  5,080,400 of 5,080,400 65816 cases across 26,144,846 cycles, and 256,000 of
  256,000 SPC700 cases across 1,182,940 cycles, the same counts the Python
  runners reported on the same data. Also passed under Clang's AddressSanitizer
  and UndefinedBehaviorSanitizer. The eight hand-written 65816 checks passed.
- To check that the runners fail: one changed register byte, one changed
  cycle value and one changed RAM byte in the packed files were each reported.
- Not checked locally: GCC, macOS and Linux; CI runs them there.

## 2026-12-16 · Rendering and runtime speed

- A GCC Release profile of 3,600 Super Mario World frames attributed 62%
  of CPU time to scanline rendering and another 6% to window checks.
  The renderer now decodes eight palette indices together, walks each
  tile in spans bounded by mosaic and offset-per-tile changes, and
  evaluates the windows between their endpoints. It skips unused
  subscreen layers and handles RGB555 color math in parallel lanes.
- The runtime also fast-paths common ROM mirrors, uses the fixed regional
  clock divisors for APU and DSP-1 scheduling, and dispatches S-DSP voice
  stages directly from the phase while preserving their order.
- A seed-driven differential test matched all 8,000 scanlines against
  Retrocast `7787115` across modes 0–7. The test varied VRAM, CGRAM, OAM,
  windows, mosaic, offset-per-tile, interlace, hires, and color math, and
  compared rendered pixels, dimensions, and sprite overflow flags.
  The in-tree machine test also exercises flipped tile rows, overlapping
  windows, and subtraction with a per-channel clamp and halving.
- Windows x64, Clang Release, unpaced headless execution. Each time is the
  median of three runs of 2,400 frames from power-on without input. Both
  Retrocast builds discard the picture after rendering. The bsnes 115
  libretro runner writes its final frame and RAM at the end of each run.
  Super Mario Kart used DSP-1B firmware.

  | Cartridge | Retrocast `7787115` | Updated Retrocast | bsnes 115 |
  |---|---:|---:|---:|
  | Super Mario World | 5.014 s | 3.423 s | 3.171 s |
  | Super Metroid | 3.726 s | 2.856 s | 3.218 s |
  | Final Fantasy III | 4.565 s | 2.912 s | 3.019 s |
  | Super Mario Kart | 5.234 s | 3.232 s | 2.821 s |
  | Donkey Kong Country | 4.332 s | 2.944 s | 2.948 s |
  | F-Zero | 3.670 s | 2.947 s | 2.853 s |

- The 4,123-archive library sweep matched all 3,790 accepted cartridges
  for the first 120 frames, including PAL and NTSC. The other 322 images
  returned the same refusal and 11 archives held only enhancement-chip
  dumps. The comparison hashed every rendered frame and every stereo
  PCM sample and checked WRAM and SPC RAM hashes at the checkpoint.
  The six benchmark cartridges plus Pilotwings, Chrono Trigger, and
  Mega Man 7 also matched for 1,800 frames, with RAM checkpoints at
  frames 120, 600, and 1,800.
- CTest passed all seven SNES targets with MSVC Release and again with
  Clang ASan/UBSan, including the frontend and save states. The SNES
  malformed-cartridge checks passed under Clang ASan/UBSan. Standalone
  GCC ASan/UBSan passed all four SNES targets. Windows Clang passed
  5,080,400 65816 cases (26,144,846 cycles) and 256,000 archived SPC700
  cases (1,182,940 cycles).
- Unchecked: paced frontend throughput and interactive gameplay timing
  against bsnes. The library comparison used the previous Retrocast
  build as the correctness reference.

## 2026-12-15 · Release (issue #72 P9)

- SNES joined the default `SYSTEMS`, the release kit, the docs and the
  site. The kit check recompiles a made-up LoROM game and runs it in lockstep, then plays it in `retrocast`: both passed when
  run by hand with MSVC.
- `snesrecomp` (C) replaced `recomp/generate.py` and `build.py`, and the
  `ROMS` rule moved from `cartridge.py` into `cmake/detect_system.cmake`,
  so building a game needs no Python. For Super Mario World's 6,000-frame
  hint trace, `snesrecomp` wrote the same 11,472 entries and the same code
  as the Python scripts (only a blank line moved). Through `ROMS`,
  `smw_headless --diff` matched for 1,800 frames with the same counts.
  `snes_diff.py`, now using `snesrecomp`, gave the same results as before
  for five games, 0 instructions interpreted in each.
- The CMake rule and the C detector agreed on the six synthetic cases and
  on Super Mario World raw and with a copier header, Chrono Trigger and
  Super Mario Kart zipped, and Contra III (both refuse it).
- MSVC 12 of 12 and GCC standalone 6 of 6 CTest targets passed;
  `fuzz_snes` and `fuzz_state_snes` ran 20 seconds each, without a finding.
- The sound CPU's 64-byte IPL is now built in (Nintendo's, as bsnes, ares
  and snes9x carry it), and every IPL option, argument and file was
  removed. A boot program of our own, written from the protocol, was
  tried first: games booted, but its different timing per uploaded byte
  shifted them against bsnes, and the full sweep lost 880 exact frames, so
  it was dropped. With the built-in IPL the sweep of 4,123 games gave
  6,487 exact frames of 7,913 (6,475 before) and no game changed status.
  Bubsy (Steam) and Bastard!! changed in the sweep, but our frames were
  byte-identical to the P8 build's and repeated runs were stable: the
  difference is on bsnes's side. `snes_diff.py` matched the interpreter
  on all 35 supported sample games. A new APU test uploads two blocks
  through the IPL and runs them.
- MSVC 7 of 7 SNES CTest targets, GCC standalone `-Werror` 6 of 6, and
  Clang ASan 7 of 7 passed.
- The full release script, the SNES showcase pictures and the site deploy
  were not run.

## 2026-12-15 · Build contract (issue #72 P8)

- `-DSYSTEMS=snes -DROMS=smw.sfc` with `AUTO_HINTS` and `EMBED_ROM` on
  built `smw` and `smw_headless` under MSVC with `WERROR`. From the
  embedded cartridge, `smw_headless --diff` matched the interpreter for
  1,800 frames (95.5% of instructions compiled), and frame 600 was
  byte-identical to `snes_headless`. Another game (ActRaiser) and an
  empty file were refused.
- With `EMBED_ROM`, `AUTO_HINTS` and `FRONTEND` off, `smw_headless`
  built, needed the game file, and matched for 1,800 frames; only the
  vector entries were compiled.
- `tests/test_detect.py` gained six SNES cases (LoROM, HiROM, copier
  header, no checksum, ZIP, blank). The CMake rule and the C detector
  agree on all of them. 12 of 12 CTest targets and the contract tests
  passed.
- The window programs were built but not opened.

## 2026-12-15 · SNES save states (issue #72 P7)

- Wired F2 and F4 and the corresponding menu actions to version 1 SNES
  states in the shared PNG container. Saves include cartridge RAM, CPU
  and APU state, PPU fields, DMA, controllers and DSP-1 progress. Firmware
  and cartridge contents are matched to the open game. A failed load
  leaves the live machine untouched.
- The machine fixture saved during a two-byte DSP-1 exchange and
  restored both that exchange and SRAM. It rejected invalid Boolean
  encodings, frame dimensions and S-DSP phase. The frontend CLI fixture
  compared uninterrupted and resumed PPM/WAV output and checked game,
  firmware, version and checksum rejection.
- Compared uninterrupted and resumed video and nonzero PCM for
  Super Mario World (USA), Pilotwings (USA) and Super Mario Kart (USA).
  All three matched byte for byte. A recorded-input PAL Super Mario
  World run also matched across a split at frame 600. Clang and MSVC
  generated identical Super Mario Kart state PNGs and loaded each
  other's states with identical video and audio on resume.
- Reran the full 65816 and archived SPC700 SingleStepTests. All
  5,080,400 and 256,000 cases passed, respectively. All 12 CTest targets
  passed under Windows Clang, MSVC and Linux Clang ASan/UBSan.
- CI's same-bytes check now saves an SNES state too: a made-up LoROM
  game and a stand-in IPL in `tests/fuzz/seeds.py`. MSVC, Clang ASan/UBSan
  and GCC wrote the same state.
- The save and load callbacks were exercised through Retrocast headless.
  Physical F2/F4 input and the library-wide bsnes sweep were not retested.

## 2026-12-15 · Retrocast frontend (issue #72 P6)

- Built `retrocast` with `-DSYSTEMS=snes -DTESTS=ON`. The frontend runs
  both pads through the SNES serial and auto-read ports, presents the
  active PPU frame, and sends 32 kHz stereo samples from the S-DSP to SDL.
  Battery RAM is flushed on close and restored on the next open. F5
  preserves cartridge RAM. ROM, IPL and DSP firmware loading share the
  same machine code as the standalone runner.
- The frontend CTest checks verified raw ROMs, copier headers, ZIPs,
  trimmed dumps and refusal of ambiguous or truncated archives. The
  tests also cover PAL and NTSC sample counts, the 512×478 framebuffer,
  both controller ports, reset and `.sav` persistence. All 11 CTest
  targets passed under Clang and MSVC. The Clang 22 build left the
  pre-existing `core/input_log.c` allocation-size warning nonfatal.
- Verified a 12-frame SDL window-loop run with dummy video and audio
  drivers. Its RCIN recording carried the `snes` system identifier.
  Retrocast's captured active frames matched the standalone runner
  pixel for pixel in Super Mario World, Super Metroid, Pilotwings,
  Zelda: A Link to the Past, Final Fantasy III and Super Mario Kart.
  All six produced nonzero stereo WAV output during their runs.
- The complete 65816 and archived SPC700 suites passed, with 5,080,400
  and 256,000 cases respectively. All 11 CTest targets also passed in the
  Linux Clang ASan and UBSan build, preloading the sanitizer runtime for
  the two Python-driven shared libraries. Pilotwings and Super Mario Kart
  repeated their 1,800-frame interpreter/recompiler lockstep runs.
- Ran the [bsnes sweep](../../../tools/reference/snes_bsnes_sweep.py) on
  all 4,123 archives. The run matched 3,478 of 3,790 measured captures at
  frame 120 and 2,999 of 3,790 at frame 600. Load and comparison statuses
  matched P5. For all 80 checkpoints whose bsnes scores changed, the P5
  and P6 Retrocast captures were byte identical. The CSV is
  `scratch/snes-frontend/sweep/sweep.csv`.
- The detector audit identified 3,699 of 3,790 archives from the P5
  comparable set. Explicit SNES selection opened all 91 inconclusive
  archives, including two trimmed dumps after removing the ZIP entry's
  bank-size restriction.
- Physical controllers, display and speaker output, and sample-for-sample
  audio parity with bsnes remain unverified.

## 2026-12-15 · DSP-1 and DSP-1B cartridges (issue #72 P5)

- Added the µPD7725 cartridge processor at 7.6 MHz, with the original
  DSP-1 and revised DSP-1B mask ROMs supplied by the user. Both LoROM
  register layouts and the HiROM register window are wired into the
  cartridge bus. The runtime keeps the DSP state with the machine so both
  CPU execution paths access the same registers and timing.
- Ran a synthetic LoROM and HiROM cartridge against bsnes 115 and
  compared the response bytes in WRAM. Thirteen commands matched for
  each revision, including signed multiply, inverse, rotation, camera
  projection, and a continuous three-scanline raster response. The
  `snes_dsp1_firmware` test retains the expected response words. The
  firmware-free machine tests also exercise word and byte handshakes,
  mirrored registers, and concurrent DSP execution.
- With the matching mask ROM supplied, Pilotwings (USA) matched bsnes
  exactly at frames 120, 600, 900 and 1200. Super Mario Kart (USA) matched
  frame 120 exactly and scored 93.20% exact at frame 600. Their later
  attract sequences still differ at some checkpoints. Four Pilotwings
  runs at frame 1800 gave identical Retrocast captures and three distinct
  default bsnes captures. With the bsnes entropy option set to `None`,
  Pilotwings matched frame 1800 exactly in both repeats.
- Ran `snes_recompiled_headless --diff` for 1,800 frames per game after
  tracing the first 600. Pilotwings matched for 24,616,285 compiled
  instructions and Super Mario Kart for 26,147,241. The interpreter and
  recompiler also agreed across all fallback instructions and frame states.
- Ran the complete 65816 and archived SPC700 SingleStepTests. All
  5,080,400 and 256,000 cases passed, respectively. All six CTest targets
  passed with Clang Release, Clang UBSan and MSVC Release with both DSP
  firmware dumps supplied. All three Gilyon and four blargg ROMs passed.
- Swept 4,123 archives with both firmware dumps. Reran the Rockman X2
  variants after excluding the Cx4 prototypes whose headers use the
  generic coprocessor type. The final CSV at
  `scratch/snes-dsp1/final/sweep.csv` has 3,790 comparable archives,
  with 3,476 exact frames at 120 and 2,999 at 600. Of the 34 newly
  comparable versions, 23 matched exactly at frame 600.
- Regenerated the compatibility page from the sweep. The generator
  ran fresh boot probes for the 34 newly comparable versions and used
  the existing boot probes for unaffected versions. The page lists
  2,363 titles, with 2,194 boots, 28 partial and 141 not yet supported.
- Interactive play, audio parity, and DSP timing against physical
  cartridges remain unchecked.

## 2026-12-15 · 65816 recompiler, lockstep against the interpreter

- `snes_headless --trace` records each executed (address, mode, opcode),
  RAM code in banks 7E/7F, low WRAM and SRAM included. `recomp/generate.py`
  turns traces into guarded blocks; a changed byte or mode falls back to
  the interpreter.
- `snes_headless --diff` runs compiled and interpreted machines side by
  side, comparing every instruction's bus trace and CPU state and the
  whole machine each frame.
- Super Mario World, 1,800 frames: every instruction compiled, no
  difference, frame 1,800 identical in all three modes. Over 3,600
  frames the compiled build took 9.9 s against the interpreter's 9.5 s:
  no speedup yet.
- `tools/reference/snes_diff.py` on 39 sample games, 1,800 frames each:
  35 identical, 4 refused (coprocessor carts). Tracing RAM code raised
  Secret of Mana, Final Fantasy III and Chrono Trigger from 5-25% to
  over 99% compiled. Zombies Ate My Neighbors (14%) and both Donkey Kong
  Country games (73-76%) only looked low: the counter took each `WAI`
  wait cycle and interrupt entry as an interpreted instruction. Counting
  instructions only, those, Mortal Kombat II and Super Mario World run
  0 instructions interpreted in 1,800 frames.
- Recompiler check passes in ctest with MSVC `-W4 -WX` and GCC (5 of 5).

## 2026-12-15 · SNES drift review, line length and region rows

- Checked the sweep's palette against bsnes's `updateVideoPalette` at
  `11fa5e76`: gamma 1.5 on 16-bit levels up to 32767, then the top
  8 bits. The sweep's table reproduces it exactly.
- The line end tested `clock == length`. A `$2133` write on line 240
  after dot 1360 shortens the line below the clock, which then ran for
  2^32 master clocks: a 7.6 s stall with the APU far ahead. The line now
  ends at `clock >= length`. A machine check fails on the old code and
  passes now (6 of 6).
- Reran the full sweep from that build (`scratch/snes-sw3/sweep.csv`).
  3,452 and 2,983 of 3,756 were exact at frames 120 and 600. 83
  checkpoints moved by fractions of a percent in both directions. Three
  identical runs of Apocalypse II gave three different bsnes scores,
  while our captures are byte-identical, so bsnes runs vary.
- `site_data.py` grouped titles by case-sensitive name, so ActRaiser and
  ActRaiser 2 each had two rows. Titles now group regardless of case,
  and each console row names its regions, e.g. `ActRaiser (USA, Europe,
  Japan, France, Germany)`. The site shows the regions beside the title.
  The NES, Game Gear and Atari 2600 pages have such pairs too. They merge
  the next time their pages are made.
- Regenerated `compatibility.md`: 2,363 titles, 2,173 boot, 28 partial,
  162 not yet; 1,789 of 2,197 Match values at 99.9% or above.

## 2026-12-15 · SNES frame drift against bsnes

- The sweep now applies the default viewport and palette of
  [bsnes 115 libretro](https://github.com/bsnes-emu/bsnes/blob/11fa5e7608b6cc887d900541feef38a5947a8c6f/bsnes/target-libretro/program.cpp).
  Final Fantasy III (USA), Super Metroid (Japan, USA), F-Zero (USA), and
  Mega Man X (USA) matched pixel for pixel at frames 600, 660, 720, 900,
  1200, and 1800 after palette normalization. Bazooka Blitzkrieg (USA)
  matched at frames 120 and 600 after overscan cropping.
- Zelda: A Link to the Past (USA) matched at all six extended checkpoints
  after correcting [WRAM refresh timing](https://snes.nesdev.org/wiki/Timing).
  An isolated build with only that change matched the same checkpoints.
  At frame 900 the normalized match rose from 51.79% to 100% exact.
- Super Mario World (USA) first differed at frame 303 in the sampled
  sequence. Retrocast frame 600 matched bsnes frame 599 pixel for pixel.
  RAM snapshots at VBlank showed the game's frame counter one update
  behind by frame 302. The sweep still scores same-numbered frames.
  Both European releases matched at frames 120 and 600. Donkey Kong
  Country and Chrono Trigger retained differences at some checkpoints.
- All four CTest targets passed under Clang Release, Clang UBSan, and
  MSVC Release. The machine checks cover the refresh phase across the
  short NTSC scanline, mixed horizontal and vertical PPU writes, and
  color math on both wide-output pixels. All three Gilyon v1.4 test ROMs
  displayed success at frame 1800. All four archived blargg SPC ROMs
  displayed `PASSED TESTS` at their previous checkpoints.
- Swept all 4,123 archives at frames 120 and 600
  (`scratch/snes-drift/full/sweep.csv`). Of 3,756 archives with both
  frames scored, 3,451 and 2,981 matched exactly, respectively. All 326
  checkpoints previously excluded for overscan geometry were comparable.
  The remaining archive statuses were 336 unsupported cartridges, 18
  headless load errors, and 13 unusable archives.
- Regenerated [the compatibility page](compatibility.md) with
  `tools/release/site_data.py` using 4,066 current-build boot probes.
  The page lists 2,365 titles: 2,174 boot, 29 are partial, and 162 are
  not yet supported. It displays frame 600 scores for 2,203 titles.

## 2026-12-15 · SNES machine review and compatibility

- Rebuilt with MSVC at `-W4 -WX` and GCC at `-Wall -Wextra -Werror`
  (WSL); both built without warnings and passed all four CTest checks.
- Reran the full library sweep from a fresh build. Totals matched the
  earlier report except one more exact match at frame 600 (644). 71
  checkpoints scored differently from the earlier report, which may
  have started before the last PPU change. Three runs of one of those
  games gave byte-identical captures. The report is
  `scratch/snes-sw2/sweep.csv`.
- Wrote `compatibility.md` with `tools/release/site_data.py snes`, which
  runs `snes_headless` with `$SNES_IPL` (CRC 44bb3a40) because SNES has
  no frontend yet. The page is not on the site. Of 2,365 titles, 2,175
  boot, 28 are partial and 162 are not yet supported. 2,106 titles have
  a Match, and 440 of them are at 99.9% or above.
- A BG scroll write takes its low three bits from the previous scroll
  write rather than the layer's own value. The low-then-high order
  games use gives the same result.


- Added the standalone 5A22 machine with LoROM and HiROM mapping, WRAM
  and SRAM, scanline timing, controllers, IRQ/NMI, DMA and HDMA. It drives
  the SPC700, S-DSP and the PPU. The headless runner captures video with
  tiled backgrounds in modes 0–6, Mode 7, sprites, windows and color math.
- Ran Gilyon's three v1.4 ROMs with `snes_headless` and bsnes 115.
  At frame 1800, the basic and full 65816 ROMs and the SPC700 ROM all
  displayed success. The full ROM's test 0027 identified a pointer wrap
  in 5A22 emulation mode. The machine selects that behavior and the
  CPU's standalone bus test checks the wrapped read.
- Verified the Super Mario World and F-Zero title screens on LoROM and
  the Final Fantasy III title on HiROM. Donkey Kong Country and
  Super Metroid also progressed into their attract sequences.
- Four standalone tests cover LoROM, HiROM, DMA/HDMA and frame NMI.
  The APU and machine checks passed in Clang Release, Clang UBSan and
  MSVC Release builds.
- Reran both CPU corpora in the standalone machine build. All 5,080,400
  65816 cases and all 256,000 archived SPC700 cases passed, as did eight
  standalone 65816 checks.
- All four ROMs in the archived blargg SPC suite displayed `PASSED TESTS`.
  `spc_mem_access_times` and `spc_timer` passed by frame 1800,
  `spc_smp` by frame 7200, and `spc_dsp6` by frame 30000.
- Swept all 4,123 archives in the local SNES library with
  `tools/reference/snes_bsnes_sweep.py`, comparing frames 120 and 600
  against bsnes libretro 115 (core SHA-256 `be84b8fb3befe13e9d24649d5ae91f14761ad63cdba375b05c7033c0cc96f973`).
  The report is `scratch/snes-p3/final-sweep/sweep.csv`. It includes
  7,186 measured checkpoints, 326 geometry differences, 336 rejected
  headers or coprocessors, 18 images over 4 MiB and 13 archives with
  no matching cartridge member.
- The 3,604 measured frame-120 captures had 1,702 exact matches.
  The 3,582 measured frame-600 captures had 643 exact matches. Median
  agreement within eight RGB levels per channel was 99.88% at frame
  120 and 91.52% at frame 600. For the 3,050 nonuniform reference
  captures at frame 600 it was 85.80%.
- Exact PPU, DMA contention, main CPU and APU clock alignment,
  and timing on physical hardware remain unchecked.

## 2026-12-15 · SPC700 and S-DSP review

- Rebuilt with MSVC at `-W4 -WX` and with GCC at `-Wall -Wextra -Werror`
  (WSL); both built without warnings and passed both CTest checks. On
  the MSVC build the SPC700 suite passed 256,000 of 256,000 cases
  across 1,182,940 bus cycles.
- Rebuilt the bsnes `SPC_DSP` comparison against the current `sdsp.c`:
  0 mismatches over 96,000 phases. Its hashes are the ones
  `apu_tests` checks.
- `sdsp_gaussian.inc`, built from ares's Gaussian construction, now
  carries ares's ISC notice, as `spc700.c` and `sdsp.c` already did.

## 2026-12-15 · SPC700 and S-DSP

- Added all SPC700 opcodes and a standalone SNES APU. The SPC700 and S-DSP
  share 64 KiB of audio RAM. The APU handles the I/O ports, three timers,
  optional caller-supplied IPL overlay, clock division, and a stereo
  sample callback. The DSP clocks its voice and echo stages in 32 phases.
- Built with Clang 22.1.8 using warnings as errors and ran
  `ctest --test-dir scratch/build-snes-apu --output-on-failure --verbose`
  with `SPC700_SST` set to the pinned v1 directory. All 256,000
  SingleStepTests passed across 1,182,940 bus cycles in each corpus
  (`67d15f49` and archived ProcessorTests `bb117564`). Both sets of 256
  files matched their pinned Git object IDs.
- Compared 96,000 DSP phases with bsnes's `SPC_DSP` at `11fa5e76`
  in Gaussian mode. All 3,000 stereo frames matched, as did the register
  snapshots and final audio RAM. The fixture exercises BRR filters,
  modulation, noise, ADSR, GAIN, key transitions and echo feedback.
- All three in-tree APU checks also passed under UndefinedBehaviorSanitizer.
  The CI changes job builds the standalone APU and runs these checks.
- GCC 15.2 and MSVC 19.51 built with warnings as errors and passed the
  APU checks and full SPC700 suite.
- SNES test ROMs, full machine synchronization, and timing against a
  physical S-SMP/S-DSP remain unchecked.

## 2026-12-15 · 65816 review

- Rebuilt with MSVC at `-W4 -WX` and with GCC at `-Wall -Wextra -Werror`
  (WSL); both built without warnings. Reran the corpus against the
  MSVC build: 5,080,400 of 5,080,400 cases passed across 26,144,846
  cycles, and the seven standalone tests passed.
- `cpu65816.c` now carries ares's ISC copyright and permission notice,
  which the licence requires in copies. `LICENSE` did not hold it.
- CI's changes job builds `cpu/65816` and runs its standalone tests. A
  change there no longer selects every system, because none uses the
  65816 yet. The 3.1 GB corpus is not fetched in CI.

## 2026-12-15 · 65816 instruction set and interrupt handling

- Implemented the remaining opcodes with shared addressing and ALU paths.
  The bus distinguishes operand and opcode fetches, vector reads,
  memory-locked cycles and unqualified bus activity. Block moves return
  after each byte so the machine can service interrupts between bytes.
- Added reset, IRQ and NMI entry, interrupt polling before the final
  instruction cycle, and WAI wake-up. The standalone tests check bank
  wrapping, reset from STP, CLI and RTI timing, simultaneous IRQ/NMI,
  a last-cycle IRQ assertion and a masked IRQ waking WAI.
- Built with Clang 22.1.8 using warnings as errors. All seven standalone
  tests passed in Release and under UndefinedBehaviorSanitizer.
- Ran `ctest --test-dir scratch/build-65816-full --output-on-failure --verbose`
  with `CPU65816_SST` pointing to the 512 files from SingleStepTests/65816
  v1 at `307c63f5`. All 5,080,400 cases passed across 26,144,846 cycles.
  The runner compares final registers and RAM, each cycle's address and
  data, VDA, VPA, VPB, RWB, E, M, X and MLB, and the WAI/STP halt marker.
- Console reset and interrupt timing, the SNES test ROMs, and full machine
  integration remain unchecked.

## 2026-12-14 · 65816 accumulator loads and stores

- Added a standalone 65816 interpreter with all 29 LDA and STA
  encodings and one bus callback per CPU cycle.
- Built with Clang 22.1.8 using `-Wall -Wextra -Werror`. Ran
  `ctest --test-dir scratch/build-65816 --output-on-failure` with
  `CPU65816_SST` pointing to SingleStepTests/65816 v1 at `307c63f5`.
  The runner compares final registers and RAM, and checks each cycle's
  address, bus access type and data. All 580,000 cases passed across
  58 native and emulation files.
- The standalone suite also checks program-bank wrap, the address driven
  on an indexed store's idle cycle and the unsupported-opcode result.
  All three checks passed.
- The other opcodes, reset and interrupts, and SNES test ROMs remain
  unchecked.

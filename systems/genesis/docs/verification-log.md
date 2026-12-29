# Genesis / Mega Drive verification log

What was checked, how, and the result. Newest first. A claim without a
reproducible check is not "verified".

Checks of shared parts: [docs/verification-log.md](../../../docs/verification-log.md).

## 2026-12-29 · Native library sweep after the shared 68000 and bus changes

Windows MinGW GCC 16.2 Release, default systems. Compared the current
`mega-cd` build with `ea10ed2` (two interpreters). Both ran through
`retrocast --headless GAME --system md --frames N --save STATE`.

- All 2,614 local cartridge dumps reached both checkpoints. Save files,
  including the frame thumbnails, were byte-identical at frame 120 with
  neutral input and at frame 600 with six-frame button presses at
  `120:8`, `200:40`, `275:8`, `360:88`, `480:81` and `540:42` (hex buttons).
- All 25 local Mega CD `.cue` images reached frame 7,000 with Start pressed
  every 700 frames from frame 600. Save files were byte-identical.
- All 5,253 pairs completed with matching exit status and console output.

Not checked: per-frame equality between checkpoints, separate audio captures,
or play beyond the tested frame counts.

## 2026-12-29 · WebAssembly bus access with the shared 68000

Emscripten 7.0.5 Release, default systems, `WERROR=ON`. Compared with
`ea10ed2` and with the initial shared interpreter. In a pinned Node 24.19
Sonic 2 rerun, applying just the jump-buffer change to `ea10ed2` cost 0.24%
throughput. The initial shared build cost 6.58%. Giving the WebAssembly
linker visibility into the Genesis bus hooks and CPU recovered most of the
loss (2.53% below baseline); the direct ROM path brought Sonic 2 within
1.13% and Sonic CD to 1.06% above baseline in Node.

The fast range ends before cartridge SRAM and EEPROM, stays off for banked
cartridges, and falls back to the gate array for the BIOS H-interrupt vector.
It is computed when the game opens and preserved across state loads.
Only the Genesis build enables nested-step recovery, for the Mega CD. The
WebAssembly 68000 object files for CPS-1, CPS-2, and Neo Geo match those
from `ea10ed2` byte for byte in both modules.

| Module | `ea10ed2` | Initial shared | Optimized shared |
|---|---:|---:|---:|
| `retrocast.wasm` | 5,456,821 B | 4,808,122 B | 5,032,415 B |
| `retrocast-threads.wasm` | 5,625,416 B | 4,978,197 B | 5,202,560 B |

Headless Microsoft Edge 159 on Windows ran both modules from a local HTTP
server with cross-origin isolation. Each build warmed up for 3,000 frames,
then timed four runs of the same 1,500-frame segment (`web_frame` and
`web_draw`), alternating build order. The noisy first Sonic 2 measurement
was repeated with one more warm-up segment and six measured runs.

| Game | Single-threaded FPS change | Threaded FPS change |
|---|---:|---:|
| Sonic the Hedgehog 2 | -0.03% | -0.92% |
| Streets of Rage 2 | -0.60% | -1.36% |
| Sonic CD | +0.88% | -0.17% |
| Mortal Kombat | +0.85% | +1.29% |

All four games wrote byte-identical save files at both checkpoints in both
Edge modules. Node checks matched all eight cartridge and disc inputs at
4,300 frames and after 400 more frames loaded from the baseline save. Both
modules passed the `tobu.gb` web smoke test. The native GCC Release check
still matched all 29 save-state comparisons and passed 5 CTest and 9 Python
checks, including the BIOS H-interrupt vector regression.

Windows MinGW GCC 16.2 Release, four alternating 1,200-frame A/B runs
per arcade title against `ea10ed2`: Final Fight (CPS-1) -0.16%, Street
Fighter Alpha 2 (CPS-2) +0.54%, Metal Slug (Neo Geo) -1.22% median
throughput. All twelve pairs of save files were byte-identical.
The single-threaded WebAssembly runs for the same three arcade titles also
matched at 1,200 frames and 400 more frames after loading the baseline save.

Not checked: other browser engines, mobile performance, or unlisted arcade titles.

## 2026-12-29 · Shared Genesis and Mega CD 68000 interpreter

Windows MinGW GCC 16.2 Release, compared with the two-interpreter Mega CD
build (`ea10ed2`). The interpreter selects the bus from the CPU's context
and keeps separate address-error recovery when a console access runs the sub-CPU.
`md_tests` checks the sub-CPU after a console reset and a main-CPU address
error that runs the sub-CPU while stacking its exception frame.

- With the default systems and the same SDL3, `retrocast.exe` shrank by
  474,624 bytes, `genesisrecomp.exe` by 474,112, and `genesis_headless.exe`
  by 474,624, for 1,423,360 bytes saved across the three.
- `retrocast --headless GAME --frames 4300 --save STATE`, pressing Start
  every 700 frames from frame 600, wrote byte-identical states for all four
  benchmark cartridges and 25 Mega CD `.cue` images. Loading the baseline
  states in both builds for 400 more frames matched on all eight benchmark
  titles.
- The GCC Release Genesis test build passed all 5 CTest checks and all 9
  Python checks in `tests/genesis`, including the 39-cartridge boot sample.

`genesis_headless GAME --frames 3600` used the same Start presses as the
state checks. The two builds alternated order across four runs per game on
logical CPU 6. The table shows median wall time per run and the corresponding
change in frames per second.

| Game | Two interpreters | Shared interpreter | FPS change |
|---|---:|---:|---:|
| Sonic the Hedgehog 2 | 2.0045 s | 2.0040 s | +0.02% |
| Streets of Rage 2 | 1.8177 s | 1.8251 s | -0.40% |
| Gunstar Heroes | 1.8692 s | 1.8699 s | -0.04% |
| X-Men | 2.0328 s | 2.0327 s | +0.00% |
| Sonic CD | 2.7727 s | 2.7724 s | +0.01% |
| Mortal Kombat | 2.8060 s | 2.8131 s | -0.26% |
| Road Avenger | 3.2554 s | 3.2366 s | +0.58% |
| Final Fight CD | 2.5603 s | 2.5556 s | +0.18% |

The WebAssembly release targets were rebuilt before and after the change
with Emscripten 7.0.5, `Release`, `WERROR=ON` and the default systems.
`retrocast.wasm` went from 5,456,821 to 4,808,122 bytes and
`retrocast-threads.wasm` from 5,625,416 to 4,978,197 bytes.
In Node 24.19.0, both variants wrote byte-identical save files for the eight
games above after 4,300 frames and after 400 more frames loaded from the old
build's save. The web smoke test with `tobu.gb` passed for both variants.

For timing in Node, each build and game ran 3,000 warm-up frames, then ran
the same saved 1,500-frame segment four times with alternating build order
on logical CPU 6. Each timed frame ran `web_frame` and `web_draw`.

| Game | Single-threaded median, before → after | FPS change | Threaded median, before → after | FPS change |
|---|---:|---:|---:|---:|
| Sonic the Hedgehog 2 | 1.111 → 1.196 s | -7.16% | 1.523 → 1.510 s | +0.85% |
| Streets of Rage 2 | 1.186 → 1.310 s | -9.45% | 1.586 → 1.669 s | -4.97% |
| Sonic CD | 2.034 → 2.184 s | -6.89% | 2.632 → 2.558 s | +2.88% |
| Mortal Kombat | 1.808 → 1.937 s | -6.65% | 1.783 → 1.798 s | -0.87% |

All four games lost throughput on the single-threaded module. Threaded
measurements varied more between runs and showed no consistent direction.

Not checked: live browser timing, other platforms, or titles outside these samples.

## 2026-12-29 · Mega CD

Windows, MinGW GCC 16.2, Release. The reference is Genesis Plus GX (libretro nightly, commit unknown), its RAM cartridge unplugged.

- **25 discs** (12 games, by region) for 7,000 frames with Start pressed eight times (`tools/reference/genesis_cd_sheet.py`): all
  start, and by eye show what the reference shows, some frames earlier or later, as the seek times are estimates in both. No CPU halted. With other
  presses to frame 24,000: the same, and Road Avenger (USA) reaches its driving.
- **BIOS**: the eight dumps of the US, European and Japanese models 1 and 2 and the CDX each start Sonic CD.
- **A hang found and fixed**: Mortal Kombat (both regions) went black for good after some rounds, as its second 68000 reads
  word RAM a moment before the console hands it over. Such a read now waits, as a write did.
- **Sound**: the level of CD audio, PCM and FM, each against the reference's: 2.2 to 2.7 dB lower, so the same balance.
- **Save states**: 25 discs, saved at frames 2,900 and 4,300: 400 frames on, the picture and the next state are byte for byte those
  of a run without. A state of another disc is refused.
- **CHD**: Sonic CD (USA) over 3,500 frames, the same picture and sound as its `.cue`.
- **Cartridges are unchanged**: 125 games spread over the library, 2,400 frames, picture, sound and clocks as on main (297fe8a); two games
  over 9,000 frames, three runs each, take the same time (means within 2%).
- `md_tests` has a made-up BIOS and disc: word RAM's hand-over, its waits and its two modes, a stamp drawn whole and at half size, a
  sector through the controller to program RAM, CD audio, a PCM voice, a state while the disc plays. Three faults put in on purpose each failed it.
- WSL, Clang with AddressSanitizer and UBSan: `md_tests` and 2,600 frames of Sonic CD pass; `fuzz_state_genesis` with that disc, from
  states at five of its moments, ran 23,600 inputs in 12 runs, no finding. `test_malformed` has discs with no, noise, cut and
  other regions' BIOSes.
- **Browser page**, headless Edge and Firefox: Sonic CD over 2,500 frames gives the picture and sound of Node with the whole disc in memory; the
  page's memory stays at 64 MB. Live for 7 seconds, the sound never ran dry. A BIOS under its dump's name is found and kept.
  `core/frontend/web/test.js` passes with the CHD.
- **The window**, Windows, with a new settings file: Sonic CD from its `.chd` opens, runs and closes; no save file for a game that saved
  nothing. Its first run crashed: see the settings in the [shared log](../../../docs/verification-log.md).

Not checked: a real console, a phone, games past their first minutes, saving in a game and loading that save, a stereo recording against a console's.

## 2026-12-22 · Plane rendering and FM envelope speed

Windows Release headless builds. Main was d691064.

MinGW GCC 16.2, the compiler releases ship with: each run pinned to one
logical CPU at high priority, 6,000 frames with neutral input, best of
three, old and new alternating.

| Game | Main GCC | New GCC | Gain |
|---|---:|---:|---:|
| Sonic 2 | 1188 | 1355 | +14.1% |
| Streets of Rage 2 | 1591 | 1684 | +5.8% |
| Gunstar Heroes | 1648 | 1740 | +5.6% |
| X-Men | 1583 | 1689 | +6.7% |
| Mean | 1502.6 | 1616.6 | +7.6% |

Clang 23 on logical CPU 6: three rotating runs of 2,400 frames per game,
median wall times including startup; overall FPS divides 9,600 by the sum
of the four medians. Earlier Clang was the saved Dec 18 build after the
EEPROM change, before the VDP and sound changes. X-Men replaces Arcade
Legends because the earlier build halted on Radica.

| Game | Earlier Clang | Main Clang | New Clang |
|---|---:|---:|---:|
| Sonic 2 | 1571 | 1617 | 1717 |
| Streets of Rage 2 | 1729 | 1811 | 1925 |
| Gunstar Heroes | 1680 | 1727 | 1854 |
| X-Men | 1546 | 1600 | 1721 |
| Overall | 1627.9 | 1684.7 | 1800.0 |

- Clang gained 6.8% over main; a repeat run gave 1798.9 FPS.
- Compared Clang builds before and after with `GEN_RAM`, `--frames 600`,
  `--press 300:08`, `--wav` and `--ppm`. RAM logs, stereo recordings and
  final pictures matched byte for byte for all four games above, both
  Arcade Legends editions, Side Pocket, The Lawnmower Man and the
  Micro Machines 2, Military and Turbo Tournament 96 J-Carts.
- Compared GCC builds before and after on the whole Genesis library,
  2,613 games, 900 frames each with `--press 300:80`, `--wav` and
  `--ppm`: recordings, pictures and output matched byte for byte for
  2,612. Both builds refuse the other, Phantasy Star Fukkokuban, a
  Master System game.
- `core/audio/opn.c` is shared with the Neo Geo's YM2610, so all 282 Neo
  Geo sets ran 1,200 frames with a coin at frame 400 (`NEOGEO_PCM`,
  `NEOGEO_FRAME`): sound, last frame and frame CRC matched byte for
  byte for 279. Both builds refuse the other three (dragonsh, lbowling,
  trally) for chips MAME has no dump of.
- All nine Genesis Python tests, four frontend-off CTests and the
  three Neo Geo machine, cartridge and YM2610 CTests passed.

## 2026-12-19 · Recompiled games take the vertical interrupt on time

- Since the interrupt comes 28 clocks after the F flag (2026-12-09, in
  v0.12.0), a recompiled block could run past it: the interrupt came up to a
  block late. `NAME_headless --diff` stopped at the first one in Sonic 2
  (frame 116), Gunstar Heroes (112), Streets of Rage 2 (152) and X-Men (21).
  The interpreter, and so the compatibility list, never had it.
- While the interrupt is on its way the 68000 is now single-stepped. The
  same four, 3,000 frames with A and Start pressed: no difference; 93.57,
  90.88, 94.70 and 98.05% of the 68000's clocks recompiled.
- CI missed it because its random ROM never let an interrupt in. It now
  turns the vertical interrupt on: without the fix `test_lockstep` stops at
  frame 5, with it 120 frames match, 99.92% recompiled.

## 2026-12-18 · VDP slot timing, YM2612 details and two cartridge boards

**Cartridges**
- Codemasters' serial EEPROM boards are recognised by product code, or by
  the reset vector and checksum for Military and Turbo Tournament 96. The
  68000 drives the serial lines at `$300000` and reads SDA on bit 7 at
  `$380000` ([Genesis Plus GX](https://github.com/libretro/Genesis-Plus-GX/blob/master/core/cart_hw/eeprom_i2c.c)).
  `md_tests` passed a 24C16 round trip, including a mirrored word write,
  a high address and a repeated START. Micro Machines 2, Military and
  Turbo Tournament 96 booted and ran 600 frames. In-game saves and the
  J-Cart's extra controller ports were not checked.
- Both Radica Arcade Legends editions get their bank latch (Genesis Plus
  GX and MAME cartridge maps) and run interpreted.

**Sound**
- The YM2612's busy flag is set for 1,344 master clocks after each valid
  data write. FM output passes through the nine-bit DAC with ymfm's ladder
  offset, and the low DAC bit comes from the test register. BlastEm's
  3,390 Hz Model 1 low-pass filter follows the mix. `md_tests` checks the
  busy period, the DAC's step across zero and the ninth bit. The full mix
  was not compared with a reference. Other board revisions' filters were
  not modelled.

**Picture**
- H counter positions follow BlastEm's Mode 5 schedule, including H40's
  slower sync clock. Colours use the 15-level DAC: normal, shadow and
  highlight pick from it as in BlastEm.
- VRAM writes from the FIFO commit a byte per slot, low byte first. FIFO
  writes, fills and VRAM copy all follow the slot schedule, through
  blanking too, skipping refresh slots as BlastEm does. VRAM copy now reads
  and writes in separate slots instead of in one go. H32 blanking refresh
  positions are BlastEm's estimates.
- The sprite attribute cache keeps Y, size and link from VRAM port writes.
  It is kept when the table base moves, and internal copies bypass it.
  A CRAM write during display shows its colour for one dot.
- The window layer draws whole tile rows and skips columns outside the
  window.
- `md_tests` checks the H counter jumps and wrap, byte order for odd and
  even addresses, copy slots and the busy flag, the cache's behaviour and
  the CRAM dot.

**Results**
- Against BlastEm 1.0.1-pre (libretro) at frames 120 and 600: both Radica
  editions, The Lawnmower Man, X-Men and Side Pocket match every mapped
  pixel. RAM differs by 5/1, 1/1, 5/8, 3/3 and 1/9 bytes.
- Speed: 2,400 frames per game with no input, headless, three interleaved
  runs each, Ryzen 9 9950X; median wall time, startup included. Retrocast
  built with Clang (rechecked 2026-12-21: Clang 22 gives these figures
  within 2%; an MSVC Release build runs 10-14% slower, 1,440, 1,628 and
  1,531 FPS on the first three games, behind BlastEm).

  | Game | Retrocast FPS | BlastEm FPS |
  |---|---:|---:|
  | Sonic the Hedgehog 2 | 1,625.2 | 1,559.0 |
  | Streets of Rage 2 | 1,811.5 | 1,895.7 |
  | Gunstar Heroes | 1,752.9 | 1,515.3 |
  | Arcade Legends Sega Mega Drive | 1,833.9 | 1,947.8 |
  | Overall | 1,752.0 | 1,707.8 |

  The window change kept each game's 600-frame RAM log and picture byte
  for byte. Before it, Retrocast ran 4.0% behind BlastEm; after it, 2.6%
  ahead.
- Full sweep against BlastEm 1.0.1-pre (libretro), 2,614 dumps at frames
  120 and 600, and the compatibility page regenerated from it: 1,315
  games, 1,289 boot and 26 are partial. Match went up for 27 games and
  down for 7; games at 100% went from 1,219 to 1,228. Both Arcade
  Legends editions went from partial to boots (48.2% and 65.1% to 100%).
- Micro Machines 2 dropped from 90.8% to 35.1%: with its EEPROM present
  and blank, the game writes to it before showing the menu, so at frame
  600 it is still black (menu by frame 900). Hiding the EEPROM brings
  the menu back by frame 600, as in BlastEm, which runs this game
  without the chip. X-Men 2 dropped from 97.9% to 61.5% on its falling
  snow only; the scene is the same.
- Super Mario World 64 (Taiwan) went from boots to partial: at frame
  1200 both builds show a blank screen. The new colour levels merge its
  two blues into one, leaving 2 colours, under the 3 that "boots" needs.
- Save states go to version 4 (they hold the new VDP, sound and cartridge
  state); older Genesis states are refused.
- `md_tests`, all Genesis Python tests (library ROMs), the CTests and the
  malformed-game test passed.

## 2026-12-17 · Six-button pad polling in both TNN Bass games

- The extended handshake used to repeat after every four TH rises during
  continuous polling. After the last phase, reads now return ordinary
  button values until the timeout rearms the handshake. `md_tests`
  checks 20 extra transitions and a new handshake after a quiet frame.
- Compared Windows Clang Release builds before and after the change with
  `retrocast --headless ROM --frames 1800 --ppm TITLE`. Both TNN Bass
  Tournament of Champions (USA, Rev 1) and TNN Outdoors Bass Tournament '96
  (USA) were black on `067910e` with the default six-button pad. Both
  reached their titles after the fix and opened their menus in a
  2,200-frame run with `--press 1850:08`. The updated pictures were
  byte-identical across the default, `--set pad=6`, and `--set pad=3`.
- BlastEm 1.0.1-pre libretro reported six-button pads on ports 1 and 2.
  At frame 1,800 the titles matched 100% and 99.74% of the reference
  pixels after palette mapping. Both menus matched 100% at frame 2,200
  after the same Start press, sent by `libretro_dump --press 1850`.
- In a 37-ROM sample of other USA Genesis dumps, every frame-800 picture
  matched `067910e` byte for byte with Start held from frame 550 for six
  frames. All eight Python Genesis tests, all four SDL build CTests, and
  the malformed-game check passed.
- Over the whole library (2,613 archives), old against new `retrocast
  --headless` at frame 600 with no input and at frame 800 after Start:
  2,495 same, 35 same refusals, 1 skipped, 82 differ. 74 of them differ in
  sound only. Eight differ in pictures. Against BlastEm (libretro_dump, same
  frames and press), the two TNN games rose from 79.76% and 87.63% to 100%.
  Bloodshot, Lobo (two dumps), The Ottifants and two X-Men 2 betas moved by
  0.05 points or less. `genesis_headless`, which the compatibility sweep
  uses, keeps the three-button pad, so the BlastEm sweep of the 82 scored
  the same before and after, and the compatibility page is unchanged.
- Physical controller and console timing, work RAM lockstep against
  BlastEm, and full fishing sessions were unchecked.

## 2026-12-13 · Mid-line VDP changes

- The raster emits the elapsed pixels before a visual register write
  or a FIFO or DMA-fill commit changes video memory. Plane and window
  pixels are fetched by two-cell column. Whole-plane scroll and the
  sprite row are sampled once per line. Mode 5 uses the current palette
  and backdrop at output time. VDP writes through the Z80 use its
  access timestamp.
- The bus checks in `md_tests` split H32 and H40 lines with a CRAM FIFO
  commit and an R7 write, check a VSRAM change across a column boundary,
  and save and resume a partially drawn line. Version 3 states keep
  the in-flight raster. A version 2 state from the previous frontend
  resumed to the same image as an uninterrupted run of the new build.
- Ran scratch H32 and H40 ROMs in BlastEm's libretro core and Retrocast
  for 12 frames. Each polls V counter 100, waits for HBLANK to end,
  waits for H counter `$45` and switches R7 from red to green, then
  writes blue into the green CRAM entry. Both render red, green and
  blue within the same line. The R7 boundaries differ by 30 pixels in
  H32 and six in H40. Both CRAM boundaries differ by one pixel.
- Compared 12 cartridge dumps at frames 120 and 600 with BlastEm's
  frame and the closest Retrocast frame within two frames either way,
  before and after the change. The scores were unchanged for all 24
  samples. These included The Adventures of Batman & Robin, Ranger X,
  Road Rash, Road Rash II and Thunder Force IV.
- All eight Genesis Python tests passed, including 39 sample boots
  and 122 of 122 Nemesis VDP checks. All three CTest checks passed.
- Full BlastEm sweep, main's build against this one (2,614 dumps): the
  first version, fetching each line's scroll, sprites and tiles lazily,
  lost 42 scores (Sword of Sodan 100% to 82%, Vectorman and OutRun to
  95%): VRAM and scroll writes made after the V counter step reached the
  line, which main's drawing there kept out. Now the next line is fetched
  whole at the V step, as before; writes while it is drawn fetch its
  remaining columns again, and palette and backdrop are read as pixels
  are emitted. Then 8 scores changed, all up (Gauntlet IV 99.2% to 99.9%,
  Gouketsuji Ichizoku and Gauntlet (Japan) to 100%); 99.9%+ at frame 600
  from 2,414 to 2,418, frame 120 unchanged. Compatibility page regenerated.
- The R7 split of the scratch ROMs lands 30 pixels (H32) and 6 (H40)
  before BlastEm's while the CRAM split agrees within a pixel: the H
  counter's position in the line (roadmap: exact H counter positions),
  not the raster.
- Exact fetch and DMA slot timing, CRAM dots and physical hardware
  remain unchecked.

## 2026-12-11 · Phantasy Star Fukkokuban: the Mark III mode
- **Why it halted**: the file is the Master System Phantasy Star (Z80 code,
  "TMR SEGA" at $7FF0, nothing at $100); the cartridge puts the Mega Drive
  in its Mark III mode, and ours ran the Z80 bytes on the 68000.
- **Fixed**: retrocast already picked the Master System from the file's
  bytes; `--system md` (the compatibility run passes it) now does too when
  the file has a Master System header and no Mega Drive one
  (`system_hardware_mode`, core/frontend/system.h). `genesis_headless`
  refuses such a file with that reason instead of running it.
- **Checked**: the game reaches its title screen at frame 600 with `--system
  genesis`; of the 2,614 files in the Mega Drive set, it is the only one
  the rule or the refusal touch. Test: `test_mark_iii_cartridge_as_md` in
  `tests/test_headless.py`.
- **Not checked**: the Mega Drive's Mark III mode differences from a Master
  System (no FM, the VDP's Mode 4 only); the Master System core runs it as
  a Master System.

## 2026-12-11 · Triple Play 96 and Triple Play Gold
- **What changed**: a dump whose byte pairs are swapped ("ESAG" at $100: the
  No-Intro dumps of both games) is detected and swapped back on load; on
  their board (T-172026, T-172116) the third megabyte of ROM is also at
  $300000, with battery RAM at $200000 as the header says.
- **How**: both games, swapped back and with the third megabyte copied to
  $300000, in BlastEm and ours (`tools/reference/genesis_blastem.py`, frames
  300, 900, 1800): Triple Play 96 100%, 99.2%, 92.7% of the picture; Gold
  100%, 99.2%, 91.5%, both title screens a few frames apart by 1800 (RAM as
  far as other games'). Unchanged, BlastEm and ours both stayed black. The
  original dumps run in `retrocast` to the same title screens. `md_tests`:
  a swapped 4 MB ROM reads "SE" at $100 and its third megabyte at $300000.
  Every other game: `main`'s `genesis_headless` and this one over the
  2,614 files of the sweep, 68000 RAM at frames 120 and 600 and the picture
  at 600: 2,612 the same, the two Triple Play dumps not. The BlastEm sweep
  (`tools/reference/genesis_blastem_sweep.py`) again: 2,531 of 2,574 at
  99.9%+ at frame 120 and 2,414 at 600, as before. `docs/compatibility.md`
  made again (`tools/release/site_data.py genesis scratch/mdroms --match
  ... --reference "BlastEm (libretro nightly, commit unknown)"`).
- **Result**: both games run; no other game changes. The list now has
  1,285 boot, 29 partial, 1 not yet. Both TNN Bass games went from boots to
  partial, with `main`'s `retrocast` too: with the six-button pad,
  `retrocast`'s default, they stay black (with `pad=3`, as BlastEm and
  `genesis_headless`, they run); the list was made before that default.

## 2026-12-09 · HINT and the V counter at the line change
- **What changed**: the line counter counts on the moves into lines 0 to 224
  (BlastEm's `vdp_advance_line`), not at the ends of lines 0 to 224, so HINT
  comes one line earlier. HINT, the V counter's step and the drawing now
  happen 720 master clocks (about 44 slots, H $A5) before the line boundary,
  so a line interrupt comes before the VINT on the same line. Each line is drawn as V steps
  to it, before its HINT is taken: a handler's writes reach the next line.
- **How**: Lemmings 2's HINT handler waits for V = $CF with HINT every
  other line; ours only gave even values, so it never left its first
  handler (a black screen). OutRun and Comix Zone, compared frame by frame
  with `tools/reference/genesis_blastem.py`, showed that drawing after the
  handler put its writes on the wrong line. Then the BlastEm sweep over
  2,574 files, compared with the sweep before.
- **Result**: frame 120, pictures at 99.9% or better: 2,503 to 2,531,
  below 90%: 14 to 8. Frame 600: 2,385 to 2,414, below 90%: 77 to 66.
  79 files got better and 10 got worse. Fixed: Lemmings 2 (83% to 100%),
  every Comix Zone file (back to 100%), Golden Axe III (52% to 100%),
  X-Men 2 (62% to 98%), Vectorman (80% to 100% at frame 120), Sword of
  Sodan (82% to 100%), Krusty's Super Fun House Rev A (79% to 100%).
  Worse: four Crystal's Pony Tale betas (from 97-100% to 89-92%),
  Gauntlet IV (99.9% to 99.2%), Spot Goes to Hollywood (100% to 98.8%).
- **Not checked**: the worse files beyond their numbers; mid-line writes
  other than HINT handlers; `md_tests` and the Python tests pass, Nemesis'
  122 checks among them.

## 2026-12-09 · Compatibility list and test suites page
- **What**: `docs/compatibility.md` and `docs/tests.md`, as
  [docs/templates.md](../../../docs/templates.md) asks; the site reads the list.
- **How**: `python tools/release/site_data.py genesis scratch/mdroms --match
  scratch/mdnew/sweep.csv --reference "BlastEm (libretro nightly, commit unknown)"`
  over the 2,614 files of the sweep, grouped into 1,315 titles.
- **Result**: 1,283 boot, 30 partial (blank screen), 2 not yet.
- **Not checked**: the titles by hand; versions outside the sweep's set.

## 2026-12-09 · VINT flag timing, interlace mode 2
- **How**: the BlastEm sweep (`tools/reference/genesis_blastem_sweep.py`)
  over 2,574 files with reference frames at 120 and 600, compared with a
  sweep of the previous build. Delays of 28, 56 and 112 master clocks were
  first tried on a 436-file subset; 28 and 56 gave the same results.
- **VINT**: the F flag is set at vblank and the interrupt follows 28 master
  clocks later, so games that poll F (Tyrants, Mega-lo-Mania) see it.
  Fixed at frame 600: Ex-Mutants (47.8% to 100%), Mega-lo-Mania (71.8% to
  100%), Tyrants (71.7% to 97.0%), Krusty's Super Fun House (78.7% to
  96.0%), Mazin Saga USA (53.0% to 71.8%), two Crystal's Pony Tale betas
  and a Dynamite Headdy beta (to 100%).
- **Sweep result**: at frame 120, pictures at 99.9% or better rose from
  2,496 to 2,503. At frame 600 they fell from 2,393 to 2,385; files below
  90% stayed at 77. 39 files got better and 65 got worse. The largest
  losses are the 12 Comix Zone files (100% to 90.4% or 86.0%): the
  SEGA logo's slide is a few frames out of step with BlastEm. A Dynamite
  Headdy Japan beta fell from 100% to 81.8%. Not explained yet.
- **Interlace mode 2**: 8x16 tiles, field lines for planes, window and
  sprites, a 10-bit sprite Y. Only the current field is drawn. Sonic 2's
  two-player mode matched against a player's recording
  (`genesis_headless --replay`); before, it was garbled.

## 2026-12-05 · Follow-up sweep for the VDP changes
- **How**: compared the same 2,272 Genesis files with the cached BlastEm
  frames at 120 and 600, using the reference harness's RAM alignment and
  five-frame picture window in one headless run per ROM. Rebuilt PR 213
  and BlastEm (`1935a96`) for separate Eternal Champions traces.
- **Sweep result**: the 2,241 files with reference comparisons reproduced
  the earlier 122/122 results. Against PR 213, frame 600 pictures at
  99.9% or better rose from 2,079 to 2,086 and pictures below 90% fell
  from 71 to 64. Frame 120 pictures at 99.9% or better rose from 2,163
  to 2,167. Exact RAM matches at frames 120 and 600 were 604 and 231,
  compared with 629 and 226 on PR 213.
- **Eternal Champions (Japan, Korea)**: reproduces at frame 600 (94.32%,
  1,746 RAM bytes off, versus 100% and five bytes on PR 213). The game
  adds the live HV counter to its RNG before selecting the attract
  sequence. It samples around scanline 48 in the VDP build and around
  scanline 80 in BlastEm. The resulting fighter-data pointers differ.
  The sprite table and referenced tiles are populated in both local
  builds. The 448-word active VRAM DMA takes about 50 lines here and
  in BlastEm, versus about 25 lines on PR 213.
- **Timing experiments**: a three-slot 68000 DMA startup delay and
  source fetches that wait for FIFO space restored the Crack Down USA
  frame-600 picture (89.41% to 100%, 43 RAM bytes off to one). A 376-file
  candidate sweep showed a shift in the released Dynamite Headdy title
  animation. A separate Bubble and Squeak USA check showed a different
  boot screen at frame 600. The candidate still passed Nemesis' suite.
  The attract mismatch remained, so the experimental runtime changes
  were reverted.
- **Largest picture losses at frame 600** (against PR 213's `out-vdp`):
  X-Men 2 - Clone Wars betas 1994-12-07 to 12-09 (-38.2 points; the
  12-10 beta gained 40.3), Dynamite Headdy beta 1994-06-22 (-14.7),
  Crack Down USA (-10.6), Mazin Saga USA (-7.1), Eternal Champions Japan
  and its beta (-5.7). Largest gains: MUSHA and Musha Aleste (+33.9 and
  +32.1), Ninja Burai Densetsu (+33.2), Ichidanto-R (+32.5).
- **Frame-120 RAM**: 93 former exact matches became inexact, and 68
  became exact. All 93 retained at least 99.9% picture agreement,
  and 69 differed by just one RAM byte.
- **Tests**: the retained Release build passed `md_tests` and seven
  Genesis Python tests, including all 122 Nemesis checks. The licensed
  boot sample skipped because the configured archive or 7z was unavailable.
- **Not checked**: physical hardware or input-driven playthroughs.

## 2026-12-05 · All Nemesis VDP checks
- **What changed**: FIFO writes use the active-display external slots in
  H32 and H40, 68000 DMA feeds the FIFO and releases the CPU when its source
  reads finish, and fills give queued writes priority and use the latest FIFO
  contents. The HV counter latches on the register 0 enable edge.
  Genesis save states are now version 6. Fill and blanking slots still
  use average spacing, and 68000 source pacing is rounded to CPU cycles.
- **How**: Release Genesis build with tests, `build-gen/md_tests.exe`,
  `RETROCAST_BUILD=build-gen python -m unittest discover -s tests/genesis -t .`
  and `tools/reference/genesis_vdptest.py` with the local BlastEm libretro
  core (source reference `1935a96`). Compared frames near 120 and 600
  with `tools/reference/genesis_blastem.py` for Monster World IV (Japan),
  Fatal Rewind (USA, Europe), and Gunstar Heroes (USA).
- **Result**: Nemesis' hardware-recorded checks improved from 113/122 to
  122/122 (BlastEm 121/122). The C machine tests and seven Python tests passed. The Python boot
  sample skipped because the configured archive or 7z was unavailable. All six game picture comparisons matched
  at the harness-selected frames. Fatal Rewind's RAM matched at both points.
- **Not checked**: the full licensed game sweep, physical hardware, or the
  other public ROMs in the roadmap.

## 2026-12-05 · The VDP FIFO's contents, against Nemesis' VDP test ROM
- **What changed**, each from the test ROM's expected values (recorded on
  consoles) and BlastEm's `vdp.c`: a data port write waits in a 4-entry
  FIFO with its own address and code until its access slot (VRAM: two, a
  byte each); reads wait for it to empty, and CRAM, VSRAM and 8-bit VRAM
  reads take the bits memory lacks from the next entry; a DMA fill to CRAM
  or VSRAM writes that entry, not the data; the status shows FIFO empty and
  full, and its bits 15-10 are the 68000's last prefetched word; a DMA copy
  moves byte `src ^ 1` to `addr ^ 1`; a fill advances the source registers;
  register writes also set the address and code, bits 15-14 come from a
  latch, CD5 changes only with DMA enabled, and mode 4 takes one-word
  commands and registers 0-10 only. Save states: version 5.
- **How**: `tools/reference/genesis_vdptest.py` runs the ROM through its 22
  pages (Start pressed every 300 frames) and reads its counters, in ours
  and in BlastEm's libretro core; `genesis_blastem_sweep.py` over the same
  2,272 files as before; `md_tests`, `tests/genesis`.
- **Result**: the ROM: 48 → 113 of 122 (BlastEm 121). All files, picture
  99.9% or better: frame 120 2,135 → 2,163, frame 600 1,984 → 2,079; below
  90%: 14 → 14 and 112 → 71; RAM identical: 577 → 629 and 181 → 226.
  Monster World IV's title now matches. Lower by over 5 points at frame
  600: MUSHA (Switch Online, 100% → 66%) and Musha Aleste (Switch Online),
  the same picture with the parallax at another phase; Super Fantasy Zone
  and two Castlevania betas, a few points.
- **Open**: 9 of the ROM's checks: DMA fills running while the 68000
  writes (31-33, 36, 38), 68000 DMA through the FIFO (3, 16), the H
  counter latch (17), DMA source wrapping (20).

## 2026-12-04 · Interrupt acknowledge, IPL latency, the VDP FIFO
- **What changed**, each from BlastEm's source: the interrupt acknowledge
  clears whichever VDP interrupt is asserted then (V before H), not the
  level the 68000 took (`vdp_int_ack`); a level raised by a VDP register
  write is seen by the 68000 one instruction later; data port writes go
  through a 4-entry FIFO that empties one word per access slot (the DMA
  rates), the 68000 waiting while it is full. Save states: version 4.
- **Why**: Fatal Rewind enables H then V interrupts with a stale V pending
  and a null V handler; on hardware the H acknowledge clears the V. Without
  the FIFO it reached that code about 7 lines before vertical blank instead
  of after it, and the next V interrupt came before its handler was set.
- **How**: `genesis_blastem_sweep.py` over the same 2,272 files as the
  entry below; `md_tests`, `tests/genesis`, the 68000 SingleStepTests
  corpus (TAS and TRAPV by state).
- **Result**: Fatal Rewind (both revisions) runs, RAM identical to
  BlastEm's at frames 120 and 600. All files, picture 99.9% or better:
  frame 120 2,133 → 2,135, frame 600 1,943 → 1,984; below 90%: 15 → 14
  and 120 → 112; RAM identical: 551 → 577 and 169 → 181. Lower by over 5
  points: Musha Aleste (Switch Online), Bonkers, International Rugby, LHX
  Attack Chopper (Japan), all with RAM hundreds of bytes from BlastEm's.
- **Open**: Monster World IV's title (frames 450 and 600 at 30%, 300 and
  900 identical): the game writes VSRAM $780 to both planes at frame 386;
  BlastEm shows plane B unscrolled. Not found.

## 2026-12-04 · Every game against BlastEm
- **How**: `tools/reference/genesis_blastem_sweep.py` runs each `.md` and
  `.bin` from power-on with no input in BlastEm's libretro core (nightly
  build, `tools/reference/libretro_dump.c` loading it) and in
  `genesis_headless`, and compares frames 120 and 600: 68000 RAM byte for
  byte (each frame matched to the closest of ours by RAM, within 10; ours
  usually 1-4 frames behind in numbering) and the picture, scored after
  mapping each of our colours to BlastEm's it most often covers. The core's
  picture and RAM are up to two frames apart, so our pictures from two
  frames before to two after are tried; with one, Alisia Dragoon, Desert
  Strike and Puyo Puyo scored 47-64% with identical pictures.
- **Result** (2,272 files; 32 not run, 18 licensed: BlastEm stops on Virtua
  Racing (SVP), Triple Play 96 and Gold, the Sega Channel programs, Game no
  Kanzume, Madden NFL 98, Dungeons & Dragons, Carmen Sandiego (Brazil) and
  the Sonic & Knuckles lock-on file; ours halts on Phantasy Star Fukkokuban
  and Fatal Rewind). Licensed games, 1,473 compared:

  | | Frame 120 | Frame 600 |
  |---|---|---|
  | RAM identical | 402 | 120 |
  | RAM 1-16 bytes off | 677 | 567 |
  | RAM more | 394 | 786 |
  | Picture 99.9% or better | 1,420 | 1,313 |
  | Picture below 90% | 6 | 59 |

- **Open**: below 90% at frame 120: Marble Madness (Japan) (RAM apart),
  Vectorman (its background wave at another phase), Arcade Legends (black
  where BlastEm shows the Radica logo), Brian Lara Cricket. At frame 600 with
  RAM within 16 bytes: The Lawnmower Man, Alisia Dragoon (Europe), X-Men,
  Side Pocket, Mega Turrican. Monster World IV's title shows a stripe
  BlastEm doesn't (29%).

## 2026-12-02 · Speed
- **What changed**: the planes are drawn a run of pixels at a time, each
  tile row decoded once from its 4 bytes (it was read again for every
  pixel, with its name table entry); window and sprite rows are kept
  while the next pixel is in the same one; colours come from a table of
  the 512 colours in each shade, and a line without shadow or highlight
  looks up its 64 once.
- **Same output**: 300 random games of the folder ran 1,500 frames on
  `main` and on this change, every frame and the whole sound hashed: all
  300 are the same.
- **Speed**: the median game runs 1.61 times as fast. Sonic 2 from 11.9
  to 19.1 times real time, Streets of Rage 2 from 12.4 to 20.2; drawing
  went from 60% of the time to 35%, the rest is mostly the 68000 and Z80.
- **Not checked**: MSVC, the window.

## 2026-11-23 · 68000 MOVE.L address errors (C2)
- **SingleStepTests m68000** (`cpu/m68k/m68k_tests.c`, the same pinned
  corpus as below): MOVE.l now passes 2,500 of 2,500, and no other family
  regressed — all 127 families pass, 317,500 tests on state, every bus
  transaction with its clocks and strobes (TAS and TRAPV by state only).
- **Two causes**: the address-error frame pushed the queue's IR after the
  last refill instead of the opcode (`c->op`, as `m68k_cpu.h` says it is
  for), which cost MOVE.l 294 tests on the frame's IR and status word; and
  a long MOVE's flags at a write fault were set from the full long too
  early. The flags the microcode has reached depend on the source and
  destination: register or immediate source, no flags yet to (An)/(An)+
  and only N/Z of the first word to d(An)/d(An,Xn); memory source, the low
  word's to (An)/(An)+ and absolute long, the full long's elsewhere. The
  final long's flags are set after the write.
- **The one exception**: a word MOVE to -(An) that faults on its write
  reports the shifted queue IR in the frame, as the corpus records; the
  generic case uses the opcode. Checked by comparing every address-error
  frame's IR against both the opcode and the queue IR at the fault, across
  all families.
- **Builds**: gcc with `-Wall` and MSVC with `-DWERROR=ON`, no warnings;
  the generated copy in `build/gen` is remade by `m68k_gen` from the
  edited template. The Genesis suite passes with `RETROCAST_STRICT=1` and
  `GENESIS_SST_REQUIRED=1`, the recompiler's lockstep test included.

## 2026-11-22 · The recompiler (D5)
- **Lengths**: `m68k_ext_words` against every template without a branch,
  at build time (`m68k_gen` stops on a mismatch): 39,853 opcodes agree;
  15 spot checks by hand (MOVE.L #,abs.L, JSR abs.L, DBcc, MOVEM, CMPI.W
  #,abs.L, BTST #,abs.L...).
- **Lockstep** (`NAME_headless --diff`: the CPUs, the Z80, work and Z80 RAM
  after every line, the whole machine after every frame): every 200th game
  of the licensed set, 3,000 frames each with Start and A pressed now and
  then, traced first for 3,000 frames (AUTO_HINTS): 007 Shitou, Championship
  Bowling, FIFA 98, Jungle Strike, Mystical Fighter, R.B.I. Baseball 3,
  Splatterhouse 3, Turbo OutRun: no difference; 94.33, 98.81, 97.59, 96.71,
  99.88, 99.97, 99.97 and 95.87% (007 Shitou) of the 68000's clocks in
  recompiled code. Sonic & Knuckles: 2,000 frames, no difference, 98.53%.
- **CI** (`tests/genesis/test_recomp.py`): a ROM of random legal
  instructions with random extension words, conditional skips and
  checkpoints (every exception resumes at the next one); the interpreter
  runs 12,927 distinct instructions of it in 120 frames; lockstep with no
  difference, 100% recompiled. A planted bug (the address-error PC
  adjustment not reset per instruction) is caught at frame 0, line 14.
- **The program**: `mdtest_random` plays its embedded ROM without a path.
- **Speed**: Sonic & Knuckles, 3,000 frames: 3.30 s recompiled, 3.47 s
  interpreted (gcc -O2). The profile: sound 32%, the Z80 17%, the VDP 8%;
  the 68000 was not the bottleneck.
- **Build**: the 8 games recompile and build with `-DWERROR=ON` (gcc 15,
  `musttail` chaining) in 2 min 46 s on 8 jobs; generated files 3-18 MB
  (the embedded ROM is most of it). Not built here: clang, MSVC (CI).

## 2026-11-22 · Sound (D4)
- **Self-checks** (`systems/genesis/tests/md_tests.c`, known answers): a PSG tone
  of period $100 measures within 0.5 Hz of master / 15 / 32 / 256
  (436.96 Hz); a lone YM2612 operator (algorithm 7, block 4, F-number
  1000) within 0.5 Hz of 1000 x 2^3 x 53,267 / 2^20 (406.4 Hz), its peak a
  third of full scale (one channel at full); after key off with release
  rate 15 the envelope reaches 1023 and the output is silent; timer A
  ($27 = $05, TA = 924) sets its flag on the 100th sample, not the 99th,
  and $27 bit 4 clears it; the status reads through $A04000; the DAC at
  $FF gives +1/3.
- **Games** (`genesis_headless --wav`, 1,500 frames): Sonic & Knuckles,
  Phantasy Star II, Ghouls'n Ghosts make sound from their Z80 or 68000
  drivers, nothing clipped. Their music against the A440 grid (4 s FFT
  windows, the 6 strongest peaks, 84 per game): Sonic & Knuckles a median
  of +2.3 cents off its nearest note; Phantasy Star II +25.9 and Ghouls'n
  Ghosts +25.7, both with a spread (IQR) of 2.5 cents: one offset for
  every note, so the games' own tuning, not this code (a wrong clock would
  move Sonic & Knuckles too; wrong F-number or block handling would
  scatter the notes). Before the DC block, Phantasy Star II gave a flat
  -1/3 for 5 s: its DAC is on at 0 before the driver writes $80.
- **The whole set** (`--boot`): still 1,556 of 1,566 with the Z80's
  window wait.
- **Speed**: 3,000 frames of Sonic & Knuckles with sound in 3.5 s (gcc
  -O2), about 14 times real time.
- **Not checked**: against a console recording (none at hand), SSG-EG
  games, the PSG's loudness against the FM, the DAC's pitch in games
  (the window wait is Genesis Plus GX's figure).

## 2026-11-22 · The window program (D3)
- **Self-checks** (`systems/genesis/tests/md_tests.c`): a state saved, two frames
  run, the state loaded and the two frames run again give the same work
  RAM, picture and 68000 clocks; a state does not load into another game;
  the reset button restarts the 68000 from its vectors with work RAM kept
  and the Z80 held.
- **The program** (`build/genesis`, Linux, SDL's offscreen video and dummy
  audio drivers): Sonic & Knuckles for 300 frames with `--record`, 5.1 s
  (59.9 frames a second, the NTSC rate); the recording ("RCIN" version 2,
  system "md") replays; Phantasy Star II writes its 16 KB battery save
  (`ROM.sav`); `genesis.ini` gets the `pad` setting.
- **Not checked**: a real window and gamepad on this machine (no look at
  the program's own window: the pictures were checked through
  `genesis_headless --ppm`), Windows and macOS builds, PAL games' aspect.

## 2026-11-22 · The VDP (D2)
- **Self-checks** (`systems/genesis/tests/md_tests.c`): VRAM through the data
  port with the increment, CRAM's 9 bits, a DMA from work RAM to VRAM
  (and the 68000's wait), a plane A tile and a sprite on screen at the
  right pixels in H40 V28, 2 vertical and 450 horizontal interrupts in 2
  frames (one every line, 0-224), the 68000 resuming after STOP, the
  status' FIFO and PAL bits. They check the code against the facts it was
  written from, not against a console.
- **Contact sheets** (`tools/reference/genesis_sheet.py`, 1,200 frames, Start
  pressed now and then; every 40th and every 37th game of the licensed
  set; and 13 picked for shadow/highlight, the window and line scrolling:
  Sonic 2 and 3, Gunstar Heroes, Vectorman, Castlevania Bloodlines,
  Thunder Force IV, Streets of Rage 2, Shining Force II, Phantasy Star IV,
  Mortal Kombat II, Golden Axe, Altered Beast, Kid Chameleon): looked at
  one by one. Every game shows its title, a menu, its intro or play, with
  the right colours, text, sprites and layers; the few black frames were
  fades (checked at other frames: Castlevania, Mortal Kombat II, Bonanza
  Bros., Power Rangers). Not a pixel check: no reference pictures.
- **The whole set** (`genesis_headless --boot`): 1,556 of 1,566 reach
  their first VDP write (one more than in D1).
- **Found on the way**: an interrupt that ends a STOP pushed the STOP's
  own address, so the 68000 went back to STOP for ever (Thunder Force IV
  waited with its display off). STOP leaves its immediate word in the
  queue, so the return address is pc, not pc - 4 (`cpu/m68k/m68k_cpu.c`);
  checked by `md_tests` (the count stays 0 without the fix). Interrupts
  are not in SingleStepTests m68000, so its results cannot change.
- **Builds**: Linux gcc, all systems, `-DWERROR=ON`. Not built here:
  clang, MSVC (CI builds both).
- **Not checked**: public VDP test ROMs (none with a licence we could
  check; roadmap D2), mid-line changes, DMA and FIFO timing, the H counter,
  colour levels, interlace.

## 2026-11-22 · The machine (D1)
- **Self-checks** (`systems/genesis/tests/md_tests.c`, `tests/genesis/test_machine.py`):
  a ROM made by the test, the 68000 looping on BRA.S, the 68000's bus
  poked directly. Version register per header region (letters and hex
  digit), work RAM and its mirror, Z80 RAM and its mirror, bus request
  and its grant bit, Z80 reset; a Z80 program reads ROM through bank 0
  and work RAM through bank $1FE (nine bit writes to $6000) and counts its
  vertical blank interrupts (3 in 3 frames); 3-button reads for TH 1 and
  0; the 6-button sequence (the mark on the third TH low, X Y Z after it,
  back to 3 buttons after the fourth rise, reset after the timeout);
  battery RAM from the header and its write protect; TMSS: no lock on a
  version 0 console, a lock before "SEGA" and none after on a version 1
  one. These check the code against the hardware facts in roadmap.md,
  not against a console: the Z80's INT length (BlastEm's measured 171.5
  Z80 clocks) and the 6-button timeout (~1.5 ms) are from memory.
- **The licensed set** (No-Intro, 1,566 files after leaving out
  prototypes, betas, demos, pirate and unlicensed dumps; `genesis_headless
  --frames 300`): 1,555 reach their first VDP port write, most in the
  first frame; Ghouls'n Ghosts in frame 64 and Phantasy Star II in 76
  (they checksum the ROM first). Not reached: six Game no Kanzume dumps
  (Mega-CD software: they wait on `TST.W $100000`), two Arcade Legends
  plug-and-play dumps (end in an exception handler), Triple Play 96 and
  Triple Play Gold (their own ROM mapping), Phantasy Star Fukkokuban
  (double fault). With TMSS enforced (version 1), 14 more lock: launch
  carts, After Burner II, Super Daisenryaku, the Mega-CD BIOS dumps and
  Micro Machines; so the default console is version 0.
- **Found on the way**: an address error whose own frame faults (an odd
  vector 3) recursed in `m68k_address_error` until the stack overflowed;
  it is now a double fault and the 68000 halts, as the 68000 manual
  says. The SingleStepTests m68000 corpus has no such test (it would have
  crashed the runner), so its results cannot change; not re-run here
  (the corpus is not on this machine).
- **Builds**: Linux gcc, all systems, `-DWERROR=ON`. Not built here:
  clang, MSVC (CI builds both).
- **Not checked**: public test ROMs (none found that report without a
  picture; roadmap D1), timing of the Z80's window into the 68000's
  space, H counter, open bus values.

## 2026-11-22 · 68000 (C2)
- **SingleStepTests m68000** (`python tests/fetch_test_roms.py --sst-m68k`,
  pinned commit; `cpu/m68k/m68k_tests.c`, `tests/genesis/test_m68k.py`):
  each of the 317,500 tests runs one instruction and compares registers,
  SR, the next prefetch address, both queue words, RAM, and every bus
  transaction (kind, address, function code, strobes, data, clocks) with
  the idle spans between them. 125 of 127 families pass all 2,500 tests;
  TAS and TRAPV are compared by state only, as the corpus' README asks,
  and pass. MOVE.l passes 2,206: the rest are address errors in its write,
  where the flags MAME's microcode leaves are not modelled. Overall
  316,583 of 317,500 (99.7%); by state alone 317,206 (99.9%).
- **Found on the way**, from the corpus, each checked across all families:
  the pushed PC of an address error is the next prefetch address - 2, but
  - 4 after a displacement or index word, + 0 after a byte or word -(An)
  and in MOVEM, CMPM, ADDX/SUBX -(An), DBcc and UNLK; a byte or word (An)+
  steps even when its access faults, a long one does not; the frame's IR
  is the queue's, the next opcode once the last refill is done; CHK traps
  after 8 or 10 clocks by the sign of the microcode's s - d.
- **Builds**: MinGW gcc (all systems, `-DWERROR=ON`), WSL Linux gcc 13 and
  MSVC 2022 (`-DSYSTEMS=genesis -DWERROR=ON`), no warnings; MSVC's runner
  gives the same results. The strict suite passes (all systems).
- **Speed**: a loop of MOVE.l, ADD.l, ADDQ.l, MOVE.w (A0)+, DBF and BRA on a
  flat bus: 116 million instructions a second (MinGW gcc -O2), about 115
  times the real 7.67 MHz in clocks.
- **Not checked**: interrupts and trace (not in the corpus), clang (not
  installed here; CI builds with it), the template output for recompiled
  code (no 68000 recompiler yet).

## 2026-11-22 · Z80 (C1)
- **SingleStepTests z80** (pinned commit `ebe1875d`, MIT): all 1,604 files
  pass, 1,604,000 of 1,604,000 tests (`tests/genesis/test_z80.py`, runner
  `cpu/z80/z80_tests.c`, files converted by `fetch_sst_z80` in
  `tests/fetch_test_roms.py`). Per test it compares the registers (A to L,
  IX, IY, AF', BC', DE', HL', SP, PC, I, R, WZ, IM, IFF1, IFF2, EI, P, Q),
  every RAM byte, the port reads and writes in order, the total T-states,
  and each T-state's row of the bus: address, data and the read, write,
  memory and IO pins. The first run failed 7 files, all about Q: POP AF
  (it does not set Q) and SCF/CCF after DD or FD (the prefix counts as an
  instruction of its own, so Q reads 0). Nothing else needed a change.
- **The first converter** (files in `tests/roms/sst_z80` from before) dropped
  the cycles and the ports; the new files start with a magic and version
  and are fetched again when it is missing.
- **What the corpus has no files for**: ED opcodes outside 40-7F and the
  sixteen block instructions (they run as 8 T-state NOPs, R + 2), and chains
  of prefixes (DD DD, DD ED...: each extra prefix is a 4 T-state NOP). They
  follow the hardware as Sean Young describes it, not a test. HALT
  (4 T-state NOPs, PC stays), EI's one-instruction delay, IM 0, 1 and 2,
  NMI (11 T-states, to $66, IFF1 off, IFF2 kept, RETN restores it) and bit 7
  of R are checked by `z80_tests self` (`tests/genesis/test_z80.py`,
  `TestInterrupts`): interrupt timing 13 (IM 0 with RST, IM 1) and 19
  T-states (IM 2). They are not checked against hardware or another test.
- **Builds**: `-DSYSTEMS=genesis -DFRONTEND=OFF -DWERROR=ON` configures and
  builds clean with MinGW gcc 15, Linux gcc (WSL), clang (zig cc 0.17) and
  MSVC 2022. The corpus (1,604 of 1,604 files) and `self` pass with MinGW
  gcc, Linux gcc and MSVC; with clang `self` and three corpus files were
  run. The generated switch is byte for byte the same with gcc and clang.

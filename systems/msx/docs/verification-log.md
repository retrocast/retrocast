# MSX1 verification log

What was checked, how, and the result. Newest first. A claim without a
reproducible check is not "verified".

Checks of shared parts (the TMS9918A, the AY-3-8910): [docs/verification-log.md](../../../docs/verification-log.md).

## 2026-12-18 · Game Master II ROM banking and battery SRAM

- Both known dumps select the Game Master II board by ROM contents. It
  has one fixed and three switchable 8 KB windows. The switchable
  windows can mirror either 4 KB SRAM page. The last window enables
  writes at `$B000–$BFFF`, which use the most recently selected SRAM
  page. [OpenMSX mapper reference](https://github.com/openMSX/openMSX/blob/master/src/memory/RomGameMaster2.cc)
- `tools/reference/msx_openmsx.py` compared both Japanese dumps with
  openMSX 22.0 and C-BIOS MSX1 NTSC at frames 300 and 1,200. All four
  VRAM and VDP-register captures matched, and all four mapped pictures
  matched. Work RAM differed by two and three bytes at those checkpoints,
  as before.
- A synthetic board probe ran with `-romtype GameMaster2` in openMSX
  and through the Retrocast frontend. Its seven result bytes matched
  (`0F FF FF 78 78 56 00`), covering ROM banking, blank SRAM, mirrored
  reads, the shared write-page latch, and disabled writes. Reopening the
  probe recovered `$56` and `$78` from its two battery pages.
- The frontend replaces `ROM.sav` only after writing the complete
  8 KB to a temporary file. Game Master II save states include SRAM and
  its write-page latch in version 2. States made with the old fallback
  mapper are incompatible. The probe's state saved and loaded, and a
  version 1 Ninjakun state from `fc727bb` still reproduced frame 600.
- The original Game Master II dump built via `-DROMS` and passed
  `gm2_headless --diff --play --frames 1200 --coverage`.
  Recompiled code covered 22.38% of the run with C-BIOS.
- Windows Clang Release passed all five CTests, five MSX Python tests,
  and the malformed-game check. The MSX machine CTest also passed under
  Clang ASan and UBSan on WSL with leak detection disabled.
- Dual-cartridge use, physical hardware, and ZEXDOC/ZEXALL were
  unchecked.

## 2026-12-17 · TMS9918A 4K and 16K VRAM addressing

- Changing register 1 bit 7 now changes the logical view of the existing
  16 KiB of DRAM. The port read-ahead stays latched across a mode change.
  The machine test writes all 16 KiB through the data port and checks
  both directions, a same-mode register write, and a read through the
  new mapping.
- Ran `tools/reference/msx_openmsx.py GAME OUT --headless PATH --frames
  300,600,1200` with openMSX 22.0, C-BIOS MSX1 NTSC, and Clang 22.1.8
  Release on Windows. The reference harness pairs frames by work RAM
  and excludes untouched power-on VRAM bytes.

  | Cartridge | Before, differing VRAM bytes at frames 300 / 600 / 1200 | After |
  |---|---:|---:|
  | Ninjakun | 6787 / 6787 / 6787 | 0 / 0 / 0 |
  | Juno First (both dumps) | 6355 / 6021 / 6007 | 0 / 0 / 6 |
  | Mil Caras | 2829 / 2797 / 1717 | 0 / 0 / 0 |
  | Chugaku Hisshu Eibunpo 1 | 5280 / 5280 / 5280 | 0 / 0 / 0 |
  | Nihon-Shi Nenpyou | 5280 / 5280 / 5280 | 0 / 0 / 0 |
  | Chack'n Pop (both dumps) | 510 / 510 / 510 | 0 / 0 / 0 |

- In a 949-ROM interpreter sweep against Retrocast `3f3db6b`, all 949
  rendered pictures were byte-identical at both frames 300 and 1200.
  The same eight dumps in the table changed VRAM at both checkpoints.
  The other 941 had identical VRAM and VDP registers. The result above
  is a VRAM correction. The Juno First work RAM differences remain.
- The MSX Python suites passed 5 of 6, using the headless build for
  recompiler lockstep and the SDL build for the save-state check.
  Loading a Ninjakun save from frame 300 also reproduced the picture
  from running straight to frame 600.
- ZEXDOC and ZEXALL, PAL reference timing, and input-driven reference
  timing were unchecked.

## 2026-12-13 · R-Type and Cross Blaim

- Added both cartridge mappers using openMSX 22.0's documented register
  behaviour and identified the four No-Intro dumps by ROM contents.
  R-Type's header lives in its fixed bank, so the frontend and CMake
  also recognize it there, and the recompiler seeds from the mapped
  header. States made with the old generic mapper are refused for these
  games.
- Ran `tools/reference/msx_openmsx.py` with C-BIOS and openMSX 22.0 at
  frames 300 and 1200. All three R-Type dumps rose from about 94% to 100%
  picture match. Cross Blaim rose from 82.63% to 100% and 99.99%.
  VRAM and the VDP registers matched for all four dumps at both frames.
- All four dumps opened through `retrocast --headless` and produced
  identical pictures after 600 straight frames or a save and reload at
  frame 300. Both main dumps built through `-DROMS` and stayed in
  lockstep with the interpreter for 1,800 scripted frames.
- C tests cover switch addresses, bank masks, slot selection and open
  bus. All four CTest checks and five MSX Python tests passed.
- Full openMSX sweep, 949 dumps: at frame 300, 897 at 99.9%+ of openMSX's
  picture (893 before), 942 at 95%+ (937), VRAM equal for 861 (857); at
  frame 1200, 784 (780), 903 (899), 731 (727). Besides the four dumps, only
  four games moved, all at frame 300 (Super Pierrot -0.7%, Zexas Limited
  -0.1%, Beam Rider and Eagle Fighter up); our pictures for them are
  byte-identical before and after, so the moves are openMSX's screenshot
  timing. The compatibility page was regenerated; Backgammon now rates
  partial, as main's build also does.
- Manual play, physical cartridges and ZEXDOC/ZEXALL were unchecked for
  this change.

## 2026-12-13 · P8: release
- **What**: `msx` in the default `SYSTEMS`; `msxrecomp` in the release, its
  notes and `dist/README.txt`; the kit check recompiles an MSX cartridge on
  a stand-in BIOS; the site's list (`site_data.py`, the BIOS from
  `MSX_BIOS`). The TMS9918A's MSVC fix ([the SG-1000's log](../../sg1000/docs/verification-log.md)) holds here too.
- **How**: `site_data.py` on the No-Intro set with C-BIOS 0.29. Its first
  run copied the BIOS beside each game before picking the game from the
  archive, and C-BIOS (48 KB) outweighed most games: the BIOS is now put
  there after.
- **Result**: 500 of 575 titles boot, 75 partial (a blank or two-colour
  screen at every try), none fail to load.
- **The picture against openMSX**: `msx_openmsx.py` now runs openMSX's
  Windows release (22.0, `.tools/openmsx`; its C-BIOS in share/machines)
  in place of the unpacked Debian packages, and compares a raw screenshot
  too: openMSX draws only while throttled, so the script turns the throttle
  on a tenth of a second before each dump. The share is our picture's,
  frames g-2 to g+2, after mapping our colours to openMSX's
  (`pixels_mapped`, also in the sweep's csv). Gradius: 100% at frame 300,
  99.97% at 1200. The whole set: 893 of 949 at 99.9%+ at frame 300, 780
  at 1200 (937 and 899 at 95%+); VRAM equal for 857 and 727, as with
  openMSX 21.0 on Linux. The compatibility page's Match column is frame
  1200's.
- **Not checked**: the partial ones one by one; the games below 95% one by
  one; a release build end to end.

## 2026-12-12 · P7: the build contract
- **What**: `-DROMS` takes MSX games (`cmake/detect_system.cmake`);
  `msx_recompile` builds the window program with `FRONTEND`, which keeps
  `NAME.misses` (`msx_misses_save`) and a recompiled game's states next to
  it.
- **How**: as the SG-1000's ([its log](../../sg1000/docs/verification-log.md)):
  Nemesis 2 built with `MSX_BIOS` (C-BIOS), its program against `retrocast`
  with `--play` at frame 1800; the window program 600 frames under SDL's
  dummy video driver.
- **Result**: identical pictures; 32 misses written, all DD CB
  instructions (left to the interpreter), so the rebuild's coverage stays
  84.3%.
- **Not checked**: running the gcc-built program; `EMBED_ROM=OFF`.

## 2026-12-12 · P6: save states
- **What**: `msx_save`/`msx_load` (`runtime/msx.c`), as the SG-1000's:
  the machine's struct, the SCC's state included; on loading, the mapper,
  plain base and BIOS size taken from the game, the TMS9918A's and the
  AY-3-8910's registers (`ay8910_fix`, new) and the SCC's cut to their bits,
  its counters bounded, the clocks checked (the SCC's only on its board,
  where it runs). `fuzz_state_msx` on a made-up game and stand-in BIOS
  (`tests/fuzz`); `tests/state_hashes.py` has it.
- **How**: `scratch/rt/all.py` (not committed) on the No-Intro set with
  C-BIOS: 600 frames, then 300 saved and 300 loaded, the last pictures and
  the joined sound compared byte for byte. A Gradius state loaded into
  Becky. 120 s of `fuzz_state_msx` under ASan and UBSan (WSL, clang).
- **Result**: 944 of 944 equal (the five others aren't detected: R-Type's
  three, Jisyo Data, The Sword of Ianna); the other game's state refused;
  47,686 fuzz runs, no crash.
- **Not checked**: states with `--play` input; a real MSX BIOS.

## 2026-12-12 · P5: the window
- **What**: `systems/msx/frontend.c`: `msx_system` in `retrocast`
  (settings in `[msx]`), a detector (`runtime/detect.c`: "AB" at the start,
  or at 16 KB), the BIOS by the `bios` setting, keys typed from the
  keyboard onto the matrix (letters, digits, Space, Return, Esc, Backspace,
  `-`, `,`, `.`; held 6 frames), `--play` as `msx_headless`'s. A failed
  open leaves the last game playing.
- **How**: `retrocast --headless` against the earlier `msx_headless`
  baseline: Gradius, 900 frames with `--play` on C-BIOS, the last picture
  compared byte for byte. `tests/test_malformed.py` with the MSX added.
- **Result**: identical; no broken file crashes.
- **Not checked**: the window by hand; typing in a game that asks for keys.

## 2026-12-12 · P4: the recompiler
- **What**: `msxrecomp` (`systems/msx/recomp`): the cartridge's code into C
  blocks keyed by address and the 8 KB ROM bank under it
  (`msx_code_bank`: slot 1 only, not the SCC's window), so a bank switch or
  a slot change never runs the wrong code; after every instruction the
  block checks the bank under the next one. An instruction across two 8 KB
  windows stays interpreted, and the search goes on after it. Entry points:
  the header's INIT address and `msx_headless --misses` traces; a target in
  another window is taken in the bank mapped there at power-on. The
  cartridge's reads now go through one `cart_offset` (no change: 15 games'
  picture, sound and state identical to before).
- **How**: `tests/msx/test_recomp.py`: the Master System's
  random-instruction ROM as a plain cartridge, started at $0100 by a
  stand-in BIOS (`tests/boot_bios.c`), 600 frames under `--diff` (CPU, RAM,
  slots, banks, VRAM, VDP, PSG, SCC, the picture and the frame position
  compared after every frame). 15 games, the five mappers among them,
  traced for 1800 frames with `--play` on C-BIOS 0.29, recompiled from the
  trace, then 1800 frames under `--diff`.
- **Result**: no difference in any. Recompiled share of the T-states: the
  random ROM 99.99%; most games 49-90% (C-BIOS's routines are
  interpreted: roadmap 10); MSX Derby 0% (its code runs from the BIOS's
  side, not the cartridge's), Spy vs Spy II and Toobin under 1% (by the
  look of it, they run from RAM; not traced further).
- **Not checked**: a game recompiled through `-DROMS` (P7); speed against
  the interpreter; MSVC (built with Clang only).

## 2026-12-12 · Its own system
- **What**: the MSX1 moved out of `systems/sg1000` into `systems/msx`: its
  own machine (`Msx`, `msx_init`, `msx_frame`), its own Z80 copy, bus and
  frame loop, `msx_headless` (with `--cpm`; `MSX_RAM` logs the RAM),
  `msx_tests` and `tests/msx`. The SG-1000's `Sg` holds the SG-1000 and
  the ColecoVision only. No behaviour change intended.
- **How**: 15 MSX cartridges covering all five mappers (plain, Konami,
  Konami SCC, ASCII 8, ASCII 16), C-BIOS 0.29 (main and logo), 900 frames
  with `--play`: the last picture, the WAV and the printed state from
  `sg_headless` before the move and `msx_headless` after, compared byte for
  byte. `msx_tests`, `sg_tests`; an SG-1000 and a ColecoVision game before
  and after.
- **Result**: all 15 identical in picture, sound and state; the SG-1000
  game's picture identical; the ColecoVision game boots.
- **Not checked**: the openMSX sweep rerun (the machine's code moved
  unchanged; the tool now runs `msx_headless`); ZEXDOC and ZEXALL rerun.

## 2026-12-12 · P3: MSX1

- **What**: the MSX1, then a third machine of the SG-1000 system. Slot 0 the BIOS,
  slot 1 the cartridge, slot 3 64 KB of RAM, chosen through the PPI's port A
  ($A8); the keyboard rows through port C ($AA, $AB) and $A9; the VDP on
  $98/$99 with its interrupt on IM 1; the AY-3-8910 (new in
  `core/audio/ay8910.c`) on $A0-$A2 with the joysticks on its port A; one M1
  wait state. Cartridges: plain (placed by their header, as openMSX does),
  Konami, Konami SCC (with the SCC), ASCII 8 and ASCII 16, guessed by
  openMSX's rule, seven by CRC. `sg_headless --cpm` (now `msx_headless --cpm`) runs a CP/M program.
- **How**: `sg_tests` (now `msx_tests`: slots, RAM, plain placement, the guess, each mapper's
  banks, the SCC's registers, keyboard rows, the PPI's bit set, joysticks,
  AY envelopes). `tests/sg1000/test_sg1000.py` (now `tests/msx`): Road Fighter, Gradius and
  Nemesis 2 with `--play` on C-BIOS; ZEXDOC and ZEXALL. The No-Intro MSX set
  (949 .rom files) through `tools/reference/msx_openmsx_sweep.py` against
  openMSX 21.0 on its C-BIOS_MSX1 machine, both from all-$FF RAM, no input:
  VRAM, VDP registers and RAM at frames 300 and 1200. openMSX's frame is cut
  at the start of its vsync, ours 42 lines later; the dump times match that.
- **Result**: ZEXDOC and ZEXALL 67 of 67 each. Frame 300: VRAM equal for
  857 of 949, within 64 bytes for 919, VDP registers equal for 942. Frame
  1200: 727, 839 and 932. Work RAM is equal for only 13: the differences
  are mostly C-BIOS's stack bytes ($F2C0-$F2FF), where the interrupt lands
  within an instruction.
- **The differences, looked at**: 35 page-2 games first ran mirrored: a
  cartridge starting at $8000 is now there only. Mapper ties now follow
  openMSX's order; seven games openMSX knows by its database are by CRC
  here. Six games using the 4K VRAM mode differ: openMSX moves bytes the game
  wrote in 16K mode; a remap tried here fixed some and broke others, so it
  was left out (roadmap 14). Fa Tetris, Mr. Do, Thunder Ball and Rise Out
  from Dungeons part from openMSX's RAM at frames 143-231: not traced,
  likely interrupt timing (roadmap 15). 17 cartridges use mappers not built
  (roadmap 13).
- **Not checked**: a real MSX BIOS; sound against a reference; pictures
  (openMSX's offscreen screenshots come out blank, so VRAM stands in); PAL;
  the keyboard beyond the pad's keys; the mapper guess re-counted against
  openMSX after the CRC table.

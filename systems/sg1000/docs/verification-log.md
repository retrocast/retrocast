# SG-1000 verification log

What was checked, how, and the result. Newest first. A claim without a
reproducible check is not "verified".

Checks of shared parts (the TMS9918A, the SN76489): [docs/verification-log.md](../../../docs/verification-log.md).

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

## P3: MSX1 (2026-12-12)

- **What**: the MSX1 as a third machine of this system. Slot 0 the BIOS,
  slot 1 the cartridge, slot 3 64 KB of RAM, chosen through the PPI's port A
  ($A8); the keyboard rows through port C ($AA, $AB) and $A9; the VDP on
  $98/$99 with its interrupt on IM 1; the AY-3-8910 (new in
  `core/audio/ay8910.c`) on $A0-$A2 with the joysticks on its port A; one M1
  wait state. Cartridges: plain (placed by their header, as openMSX does),
  Konami, Konami SCC (with the SCC), ASCII 8 and ASCII 16, guessed by
  openMSX's rule, seven by CRC. `sg_headless --cpm` runs a CP/M program.
- **How**: `sg_tests` (slots, RAM, plain placement, the guess, each mapper's
  banks, the SCC's registers, keyboard rows, the PPI's bit set, joysticks,
  AY envelopes). `tests/sg1000/test_sg1000.py`: Road Fighter, Gradius and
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

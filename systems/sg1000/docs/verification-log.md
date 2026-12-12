# SG-1000 verification log

What was checked, how, and the result. Newest first. A claim without a
reproducible check is not "verified".

Checks of shared parts (the TMS9918A, the SN76489): [docs/verification-log.md](../../../docs/verification-log.md).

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

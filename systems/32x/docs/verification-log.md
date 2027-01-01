# 32X verification log

What was checked, how, and the result. Newest first.

## 2026-12-31 · 32X machine bring-up

- Added an opt-in headless 32X machine for issue #73 P2. The two SH-2s
  boot through the supplied firmware and share the Genesis runtime.
- Ran `32x_machine` and `sh2_sst` with CTest on Windows and under
  Clang ASan and UBSan on Linux. The machine regression and all 4,515
  instruction vectors passed. The machine test covers cartridge bus
  timing, cache visibility and data retention, IRQ latching, TAS.B,
  DMA, framebuffer swaps, autofill, PWM, serial transfer and division.
  It also covers a Genesis DMA crossing multiple raster events and
  an H40 line that finishes after the Genesis switches to H32.
- Ran `python -m unittest discover -s tests/32x -t .` against the local
  cartridge and firmware library. Mars Check Program 1.0 Set 1 reported
  completion and zero errors across 161 diagnostics. Set 2 booted its
  auto demo, drew a nonblank picture and ran both SH-2s from SDRAM.
  Five Genesis Python tests passed and four optional tests skipped.
- Ran [the same-BIOS ares sweep](tests.md#p2-frame-reference) from reset
  with no pad input, using the headless interpreter at `f14ca40`.
  Compared the NTSC active viewport in RGB555. ares did not publish
  a picture in the first frame. The run-length comparison produced
  identical CSVs on Windows and under Linux ASan/UBSan.

| Cartridge | Comparable frames | Different frames | First difference | First nonblack frame, Retrocast / ares |
|---|---:|---:|---:|---:|
| Mars Check Program 1.0 (Set 2) | 59 | 2 | 13 | 13 / 13 |
| 32X run-length demo | 59 | 35 | 13 | 14 / 13 |
| Knuckles' Chaotix | 239 | 158 | 83 | 102 / 83 |

Both cores began the Chaotix boot checksum in frame 9 and read 1,572,608
cartridge words. ares finished and entered cartridge code in frame 58.
Retrocast finished in frame 74 and entered in frame 75. Their first
visible pictures matched exactly. An ares control build using the
documented eight-clock minimum cartridge transfer and two additional
clocks for a taken `BF` finished in frame 75, entered in frame 76 and
showed the same picture in frame 101.
[Sega 32X hardware manual, section 4.4](https://consolemods.org/wiki/images/e/e9/32X_Hardware_Manual_1994_Sega_text.pdf#page=76)

The first nine distinct nonblack run-length pictures match in order.
Retrocast's ninth picture appears at frame 49 and ares's at frame 59.
Between the first two visible bank swaps the master SH-2 performed 63,632
SDRAM cache line fills, which are currently untimed. A scratch build
charging 12 clocks per fill reduced the run-length mismatches to 28/59
and delayed some swaps beyond ares.
[Sega 32X hardware manual, SDRAM timing](https://consolemods.org/wiki/images/e/e9/32X_Hardware_Manual_1994_Sega_text.pdf#page=77)

The secondary same-BIOS sweep against PicoDrive dbdec26 at its default
clock differed in 48/60 Mars Check Set 2 frames, 31/60 run-length demo
frames and 158/240 Chaotix frames.

Frame parity remains open. Variable bus contention, physical timing, PAL
captures, audio parity and the visual diagnostics within Mars Check Set 1
were not independently checked.

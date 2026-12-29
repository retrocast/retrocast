# Genesis / Mega Drive hardware

Facts the emulation builds on (NTSC; PAL where it differs). Sources:
Sega's Genesis technical overview and software manual as reproduced on
plutiedev.com and the SpritesMind / Sega Retro wikis; each milestone
checks what it uses against a test ROM or the single-step corpora, and
corrects this list where they disagree.

- **Clocks**: master clock 53.693175 MHz (PAL 53.203424). 68000 =
  master / 7 (7.67 MHz), Z80 = master / 15 (3.58 MHz). The YM2612 runs
  at master / 7, the SN76489 (inside the VDP) at master / 15.
- **68000 memory map**:
  - `$000000-$3FFFFF` cartridge ROM, linear (no bank register; the few
    larger games use a mapper at `$A130F3-$A130FF`). Battery RAM, when the
    header says so, is switched in over ROM by `$A130F1`.
  - `$400000-$7FFFFF` expansion. A Mega CD, with no cartridge, sits at
    `$000000`: its BIOS, a 128 KB window on its program RAM at `$020000`,
    word RAM at `$200000`, its registers at `$A12000`.
  - `$A00000-$A0FFFF` the Z80's space as the 68000 sees it (only while
    it holds the Z80 bus).
  - `$A10000-$A1001F` I/O: version register `$A10001`, pad data
    `$A10003/5/7`, pad control `$A10009/B/D`.
  - `$A11100` Z80 bus request, `$A11200` Z80 reset; `$A14000` TMSS
    (later models: the game writes "SEGA" there or the VDP stays locked).
  - `$C00000-$C0001F` VDP: data `$C00000`, control `$C00004`, H/V
    counter `$C00008`, PSG `$C00011`.
  - `$E00000-$FFFFFF` work RAM, 64 KB, mirrored (games use `$FF0000`).
- **Z80 memory map**: `$0000-$1FFF` 8 KB RAM (mirrored at `$2000`),
  `$4000-$4003` YM2612, `$6000` bank register (9 bits, written one bit at
  a time), `$7F11` PSG, `$7F00-$7F1F` VDP, `$8000-$FFFF` a 32 KB window
  into the 68000's space at the bank.
- **Interrupts** (68000 autovectors): vertical blank level 6, horizontal
  (line counter) level 4, external (pad port) level 2. The Z80 gets its
  interrupt (IM 1) at vertical blank.
- **VDP**: 64 KB VRAM, 64 colours of 9 bits in CRAM (4 palettes of 16),
  40 words of vertical scroll RAM, 24 registers. Two scrolling planes (A,
  B), a window plane, sprites; one priority bit per tile and per sprite;
  shadow/highlight mode. Widths 256 (H32) or 320 (H40) pixels, 224 lines
  (240 on PAL in V30). Sprites: 80 in H40 (64 in H32), 20 per line (16),
  each 1-4 by 1-4 tiles. DMA: 68000 memory to VRAM, CRAM or VSRAM; VRAM
  fill; VRAM copy; the 68000 stops while it copies from its memory.
  262 lines a frame (PAL 313).

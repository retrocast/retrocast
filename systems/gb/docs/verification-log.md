# Game Boy and Game Boy Color verification log

What was checked, how, and the result. Newest first. A claim without a
reproducible check is not "verified".

Checks of shared parts: [docs/verification-log.md](../../../docs/verification-log.md).

## 2026-12-13 · MBC6 and Net de Get

- Type `$20` loads two 8 KiB ROM/flash windows and two 4 KiB SRAM
  windows. The 1 MiB flash, its hidden page and sector protection
  persist in the battery save. Save states also retain pending flash
  writes. The recompiler's 16 KiB regions cannot represent these
  windows, so the cartridge runs in the interpreter.
- Booted a scratch copy of Net de Get in Retrocast and MAME 0.289 with
  SameBoy's replacement CGB boot ROM in MAME. Both reached the in-game
  room by frame 1200 with scripted input. The animation and dialogue
  were at different points. A save at frame 1200 resumed to the same
  frame 1800 image as the uninterrupted run.
- With SDL's dummy drivers, reopened the game and replayed a reset.
  Verified that sentinel bytes in SRAM, flash, the hidden page and
  the protection flag survived. `gb_mbc6_tests` covers independent
  banking, flash ID, programming, erase, protection and an unfinished
  write restored from a state. All four CTest checks passed.
- Flash completion is immediate. Flash timings on physical hardware,
  Mobile Adapter networking and the full game sweep were unchecked.

## 2026-12-12 · The TAMA5 board

- **Before**: Game de Hakken!! Tamagotchi - Osutchi to Mesutchi (type $FD)
  was refused: "cartridge type $FD not supported yet".
- **Game**: title screen, continue and new game, setting the clock
  (1-1 0:00), the clock running, choosing an egg: all work by hand.
- **SameBoy** (`tools/reference/gb_sameboy.py`, frames 120 and 600):
  100% of the picture agrees at both.
- **Tests**: `gb_tama5_tests` (banking, RAM through the registers, the
  clock's BCD and 12/24-hour modes, stopping, advancing after a long
  absence). `tests/gb/test_carts.py` now runs it with the HuC, MBC7 and
  camera tests, which no Python test ran before.
- **Not checked**: against a real cartridge; the alarm and the other
  commands the game doesn't use.

## 2026-12-11 · Pocket Camera; blank battery RAM reads $FF
- **How**: the board (type $FC) after Pan Docs and SameBoy's camera.c and
  memory.c (MIT): MBC5-like banking with RAM readable while disabled, bank
  bit 4 maps the sensor registers, a shot takes 129,792 T-cycles (+2,048
  without bit 7 of register 1) + exposure x 64, clocked only while the CPU
  isn't halted, and leaves a 128x112 picture in RAM bank 0 at $A100. The
  sensor is a stand-in diagonal gradient; `tools/reference/gb_sameboy.c`
  now gives SameBoy the same one (its own is noise).
- **Found on the way**: SameBoy fills blank battery RAM with $FF, ours with
  0; the camera games check their save area at boot and took another path
  (Game Boy Camera 90% at frame 600). Ours now reads $FF too.
- **Game sweep** (`gb_sameboy_sweep.py --jobs 8`, 3,837 files, frames 120
  and 600, this branch with blank RAM 0 and with $FF): 7,115 of 7,400 frames
  unchanged, 261 better, 24 lower; the same 136 files not run. Pictures at
  99.9%+: 3,372 → 3,373 (frame 120), 3,292 → 3,301 (600); RAM identical 824
  → 850 and 674 → 699. Better: Super B-Daman Rising Valkyrie (74% → 100%),
  Game Boy Camera and Gold (90% → 100%), Mizuki Shigeru no Shin Youkaiden
  (94% → 100%), Wario Land II (96% → 100% at 120). Lower: Honkaku Shougi -
  Shougi Ou at 600 (98.4% → 97.6%); the other 23 by RAM bytes only (Top
  Gear Rally 2, Yu-Gi-Oh! Duel Monsters, Kirby's Block Ball: 1-28 bytes).
- **Camera games against SameBoy** (the sweep, frames 120 and 600): all
  five at 100% of SameBoy's picture; RAM identical in Pocket Camera (Japan)
  and the Debug Game Tester, 0-2 bytes off in Game Boy Camera and Gold,
  21-37 in the Hello Kitty prototype.
- **Tests**: `gb_camera_tests` (banking, RAM read while disabled, the
  registers, a shot's length to the cycle, the picture), `gb_hudson_tests`
  updated for blank RAM.
- **Not checked**: photos taken by playing; the camera's other registers
  (SameBoy doesn't emulate them either). Save state version 3.

## 2026-12-07 · Compatibility list from SameBoy's method

- **What**: `docs/compatibility.md` lists every title with its automatic
  result, its match with SameBoy, and empty Status and Notes columns for
  players' reports. `tools/release/site_data.py` now runs each Game Boy game
  as SameBoy's automation does: 2,390 frames (40 s) left alone, then
  7,170 frames (120 s) of Start and A taps if the screen was blank.
- **How**: `python tools/release/site_data.py gb <the 3,564 dumps in scratch/>
  --match <sweep>/sweep.csv --reference "SameBoy ea667ad"`; the site built
  locally with `site_build.py` and looked at.
- **Result**: 2,614 titles (3,544 versions): 2,418 boot, 162 partial
  (a blank screen), 34 not yet; 251 versions not yet. The match column is
  each title's first version with a sweep row, at frame 600.
- Not checked: whether the partial titles show a picture later than
  120 s; the games themselves, played.

## 2026-12-07 · Test-suite totals in docs/tests.md

- **What**: `docs/tests.md` lists each suite's latest total, version and
  reference (the new template in `docs/templates.md`); the README's status
  table no longer carries test numbers; the roadmap puts the TAMA5, MBC6
  and Pocket Camera boards first and moves the finished PPU, sound and
  speed-switch work to Done.
- **How**: every total copied from this log's entries and their runs
  (Shootout `shoot_w`, Gambatte, sweep `sweep3`); versions from
  `tests/fetch_test_roms.py` and the Shootout checkout.
  `tests/test_docs_facts.py` passes.
- Not checked: nothing re-run for this entry.

## 2026-12-07 · DMG window toggled at its WX match

- **What**: a window turned on one dot after its WX match starts a pixel
  late without SameBoy's output shift (DocBoy's rule), and the blank
  pixel a WX match inserts with the window off no longer replaces the
  window's own first tile. Save states move to version 6 (a new PPU field).
- **How found**: per-dot traces of the WX comparator and fetcher on the
  differing lines of `m3_lcdc_win_en_change_multiple_wx`: lines 16 and 44
  took the late start with the shift; lines 3-7 and 31-35 turned the
  window off while its first tile was pushed.
- **Result**: GBEmulatorShootout 257 → 258 of 261; only the 3 SGB tests
  fail. Every Mealybug DMG test matches. Gambatte unchanged (dmg08 1,340,
  cgb04c 2,160). `tests/gb` passes. Game sweep (3,564 games, frames 120
  and 600, SameBoy ea667ad) against main: no frame or RAM byte changed;
  the same 131 run errors.
- Not checked: frames between the two sampled ones.

## 2026-12-07 · daid ppu_scanline_bgp: CGB-E palette writes, halted DMG LYC=0

- **What**: CGB-E palette writes reach the LCD three dots before the
  write's cycle ends (was two). A halted DMG takes the line-153 LYC=0
  STAT interrupt from dot 8 instead of dot 12.
- **How found**: BGP writes logged in our core and in a traced SameBoy
  ea667ad build. On CGB-E, SameBoy's writes land at pixel 1, 17, 33…,
  ours at 2, 18, 34…. On the DMG ours were a whole M-cycle late, from
  the interrupt that wakes the test's HALT. Moving the LYC=0 match for
  every case to dot 8 lost 4 Gambatte checks
  (`lycint152_lyc0irq`, `lyc0_ff45_disable`, `lyc0_m1disable`), which
  run awake; SameBoy steps a halted DMG in half M-cycles.
- **Result**: GBEmulatorShootout 255 → 257 of 261 (daid
  `ppu_scanline_bgp` DMG and CGB); left: the 3 SGB tests and Mealybug
  `m3_lcdc_win_en_change_multiple_wx`. Gambatte unchanged (dmg08 1,340,
  cgb04c 2,160; it runs CGB-C). The Mealybug CGB tests, checked against
  their `_cgb_d` pictures, are no worse. `tests/gb` passes.
- **Game sweep** (`tools/reference/gb_sameboy_sweep.py --jobs 8`, the 3,564
  .gb and .gbc copies in `scratch/`, frames 120 and 600, against SameBoy
  ea667ad), main before the DMG LCDC change (6d99f26) and this branch:
  all 6,866 compared frames show the same picture; the same 131 run
  errors on both; RAM differs in one more byte only in Darkman at frame
  600. Neither this change nor the previous entry's changes a sampled game
  frame.
- Not checked: frames between the two sampled ones.

## 2026-12-07 · DMG LCDC object and window enable in mode 3

- **What**: on the DMG, a mode-3 LCDC write that turns objects off now
  reaches the object matcher a dot before the pixel output, so a sprite
  whose fetch would start on that dot is not fetched. Turning the window
  off still lands three dots before the write's cycle ends; turning it on
  lands a dot later, with bits 0-1.
- **How found**: in `m3_lcdc_obj_en_change_variant` only the sprites at
  X=16 and 17 were wrong, with the palette bar 3 pixels early: our fetch
  started on the write's dot and was then aborted. For the window, the
  clear and set dots were each tried at the three staging points; one
  combination was clearly best.
- **Result**: GBEmulatorShootout 254 → 255 of 261
  (`m3_lcdc_obj_en_change_variant` passes); `m3_lcdc_win_en_change_multiple_wx`
  167 → 19 differing pixels, still failing. Every other Mealybug DMG
  test still matches. Gambatte dmg08 1,335 → 1,340, none lost
  (`sprite_late_disable_spx1A`/`1B`, `sprite_late_late_disable_spx18`,
  window `late_reenable` and `late_reenable_wx0f`); cgb04c 2,160
  unchanged. The floor is raised. `tests/gb` passes.
- Not checked: the game sweep. The window test's last 19 pixels are WX
  matches on the toggle dot (DocBoy's late-window glitch), not modelled.

## 2026-12-07 · Color VBlank flag a dot into line 144

- **What**: the Color sets IF's VBlank bit at dot 1 of line 144, not at
  dot 0, as SameBoy ea667ad does (Core/display.c sets it after the line's
  first sleeps). The DMG is unchanged.
- **How found**: line starts and the STOP time logged in our core and in
  a traced SameBoy build for daid `speed_switch_timing_ly` and Gambatte
  `speedchange_ly44_m3_stat_1`. Line 144 started on the same CPU cycle in
  both, but our CPU left the VBlank HALT, and reached STOP, one M-cycle
  before SameBoy's. Gambatte's test does not halt before its switch and
  already agreed. Changing the switch's PPU freeze instead fixed daid but
  lost 22 Gambatte speedchange checks.
- **Result**: GBEmulatorShootout 252 → 254 of 261 (daid
  `speed_switch_timing_ly` and `_stat`; `_div` still passes). Gambatte
  cgb04c 2,154 → 2,160, none lost (enable_display m2irq counts, m1
  lycint143 and m2m1irq_ifw in double speed); dmg08 1,335 unchanged. The
  floor in `tests/gb/test_hw_suites.py` is raised. `tests/gb` passes.
- Not checked: the game sweep; dots 2–4 gain more Gambatte checks but
  lose 3–6, so 1 is the only value tried that loses nothing.

## 2026-12-07 · Game sweep for the Shootout branch

- **How**: `tools/reference/gb_sameboy_sweep.py --jobs 8` over the 3,564
  .gb and .gbc copies in `scratch/`, frames 120 and 600, against SameBoy
  ea667ad, once with main's Game Boy code (038eacc) and once with this
  branch (75ed0fc).
- **Result**: 6,810 of 6,998 frames unchanged, 51 better, 7 lower; the
  same 130 run errors on both. Pictures at 99.9% or better: 3,126 → 3,148
  at frame 120 and 3,071 → 3,080 at frame 600. Better: The Little Mermaid
  II (+27 points), Spot (+6). Lower: Hudson Hawk at frame 120 (98.4% →
  97.4%, all three releases), where the title screen now shows the boot
  logo's leftover tiles as SameBoy does, at other places on the compared
  frame; Klax, Link's Awakening (Japan) and Bubsy II by 0.01–0.02 points.
- Not checked: the frames between the two sampled ones, and sound.

## 2026-12-06 · Color HBlank DMA start and stop, and $FF72-$FF75

- An HBlank DMA started while STAT shows mode 0 copies a block at once,
  after SameBoy ea667ad (MIT), unless the line is past dot 448 (fitted to
  Gambatte `hdma_late_enable`; a shortcut). Stopping a transfer loads the
  written length, as SameBoy does.
- $FF72-$FF73 are read/write, $FF74 read/write in Color mode only, $FF75
  bits 4-6 read/write (Pan Docs "Undocumented registers").
- SameSuite `hdma_mode0`, `hdma_lcd_off` and ashiepaws `bully` (Color) match
  their pictures. Shootout rose from 249 to 252 of 261, with no case lost.
- Gambatte Color rose from 2,153 to 2,154 (5 gained, 4 lost: the
  `hdma_late_m0halt` and `hdma_m0halt_late_m3unhalt` pairs, where HALT wake
  transfers are not modelled); DMG unchanged.
- The Game Boy Python suite passed.
- Not checked: the full game sweep.

## 2026-12-06 · DMG LCDC object size, and the first pixel's LCDC

- On the DMG in mode 3, LCDC bit 2 (object size) reaches the fetcher three
  dots before the write cycle ends, with bits 3–6 (was one dot).
- The x=0 pixel sees LCDC bits 0–1 a dot before the rest of the line does,
  after DocBoy 63fba7b (MIT, Core `ppu.cpp`: "LX == 8 seems to be an
  exception").
- Mealybug `m3_lcdc_obj_size_change`, `_obj_size_change_scx`,
  `_obj_en_change` and `_bg_en_change` match their pictures.
- Shootout rose from 245 to 249 of 261 (Mealybug 18 to 22), with no case
  lost. Gambatte unchanged (DMG 1,335, Color 2,153, the same failures).
- The Game Boy Python suite passed.
- Not checked: the full game sweep.

## 2026-12-06 · DMG SCY and SCX writes in mode 3

- A DMG SCY write reaches the fetcher three dots before the write cycle
  ends. An SCX write's tile-column bits (7–3) arrive three dots early, its
  fine-scroll bits two as before (all of SCX at three lost Gambatte
  `ly0_late_scx7_m3stat_scx3_2`).
- Mealybug `m3_scy_change` and `m3_scx_high_5_bits` match their pictures;
  `m3_scx_low_3_bits` still does.
- Shootout rose from 243 to 245 of 261 (Mealybug 16 to 18), with no case
  lost. Gambatte unchanged (DMG 1,335, Color 2,153, the same failures).
- The Game Boy Python suite passed.
- Not checked: the full game sweep.

## 2026-12-06 · DMG LCDC writes in mode 3

- On the DMG in mode 3, an LCDC write reaches the fetcher early: bits 3–6
  three dots before the write cycle ends, bits 0–1 two, bit 2 one as
  before. The LCDC.4 tile-number glitch is Color-only (it came from
  cgb-acid-hell); on the DMG it drew the wrong tile.
- Mealybug `m3_lcdc_bg_map_change`, `_win_map_change`,
  `_win_en_change_multiple`, `_tile_sel_change` and `_tile_sel_win_change`
  match their pictures; `_bg_en_change` and `_obj_en_change` differ only
  at x=0.
- Shootout rose from 238 to 243 of 261 (Mealybug 11 to 16), with no case
  lost. Gambatte DMG rose from 1,328 to 1,335 (12 gained, 5 lost: window
  `late_disable`/`late_reenable`); Color unchanged.
- The Game Boy Python suite passed.
- Not checked: the full game sweep.

## 2026-12-06 · DMG palette write timing and the boot logo in VRAM

- A DMG palette write reaches the LCD three dots before its write cycle
  ends (was two); Mealybug `m3_bgp_change` now matches its picture.
- The DMG starts with what its boot ROM leaves in VRAM: the header logo in
  tiles $01–$18, the ® in tile $19, and the logo map at $9904. Mealybug's
  sprite tests draw with tile $19.
- Shootout rose from 231 to 238 of 261 (Mealybug 5 to 11, Bully 1 to 2),
  with no case lost. Gambatte unchanged (DMG 1,328, Color 2,153, the same
  failures).
- The Game Boy Python suite passed.
- Not checked: the Color boot ROM's VRAM, and the full game sweep.

## 2026-12-06 · The DMG's early OAM STAT interrupt

- After SameBoy ea667ad (MIT): on DMG lines 1–143 the mode-2 STAT
  interrupt rises at dot 452 of the previous line, 4 dots before STAT
  shows mode 2; line 0 is unchanged. A halted DMG samples IF mid-cycle,
  so that interrupt wakes HALT one M-cycle later.
- Found by tracing SameBoy on Mealybug `m3_bgp_change`: its interrupt
  dispatch came 4 dots before mode 2 on lines 1–143, with the CPU's palette
  writes 5 pixels earlier than ours.
- Gambatte DMG rose from 1,275 to 1,328 (74 gained, 21 lost, mostly
  `halt/late_m0*` and `window/m2int_wxA6*`); Color unchanged at 2,153.
- Shootout rose from 230 to 231 of 261 (Mealybug 4 to 5), with no case lost.
  `m3_bgp_change` mismatched pixels fell from 4,059 to 992.
- Discarded: delaying line 0 and the VBlank sources by 4 dots instead
  (lost 8 Gambatte DMG checks, no Mealybug change); deferring every
  late-cycle STAT interrupt in HALT (lost three Mooneye passes).
- The Game Boy Python suite and the CPU, Hudson and MBC7 C tests passed.
- Not checked: whether SameBoy fails the 21 lost Gambatte checks, and the
  full game sweep.

## 2026-12-06 · The APU, ported from SameBoy

- `systems/gb/runtime/apu.c` is SameBoy ea667ad's Core/apu.c (Expat/MIT,
  notice kept): the channels on the APU's 2 MHz clock, DIV's primary and
  secondary events, the NRx2 and sweep glitches, PCM12/PCM34. SameBoy's
  band-limited output stage is replaced by our mix. Our M-cycle tick adds
  the 2 MHz cycles; DIV edges (including DIV writes and STOP's reset) go
  to its DIV events. Kept from before: after a switch into double speed
  with the APU on, every other switch delays DIV's APU event by an M-cycle.
- Shootout rose from 185 to 230 of 261: SameSuite 19 to 64 of 68 (the four
  left are two HDMA and two Super Game Boy cases). Blargg stays 51 of 51,
  including dmg_sound and cgb_sound.
- Gambatte: DMG 1,274 to 1,275, Color 2,155 to 2,153 (six gained, seven
  lost; floors moved to match). All seven losses are channel 2's length
  counter around NR52 or a speed switch; SameBoy passes four of them.
  AGE `spsw-ch2-lc-delay-cgbBCE` now fails and is an expected failure.
- Investigated: two other speed-switch delay rules (no gain), and the
  Color game's boot DIV (`1EA0`, from Gambatte; SameBoy's own boot ROM
  leaves `AC20`): a trace of `ch2_init_reset_length_counter_timing_nr52_3`
  shows the APU powered on with DIV bit 12 set, so SameBoy's skipped first
  DIV event applies. Other boot values gained nothing overall. What's left
  needs STOP and the speed switch stepped in T-cycles.
- The Game Boy Python suite and the Hudson and MBC7 C tests passed.
- Not checked: the audio by ear, the two skipped recompilation tests and
  the full game sweep.

## 2026-12-06 · Early palette writes

- After SameBoy ea667ad (MIT): the LCD sees a BGP/OBP0/OBP1 write before
  the CPU cycle ends. The DMG shows old|new two dots early, then the new
  value one dot early; CGB-E applies it two dots early, CGB-C one
  (single speed only).
- Mealybug `m3_bgp_change` (DMG) fell from 5,084 to 4,059 mismatched pixels
  and daid `ppu_scanline_bgp` improved too; neither passes yet. Shootout
  stayed at 185 of 261 with no case changed; the full Gambatte failure
  list is unchanged. The Game Boy Python suite passed.
- What's left in `m3_bgp_change`: a write lands one pixel late on line 0
  and five late on later lines, where SameBoy lands exactly (traced with
  a logging build of SameBoy in scratch). Raising the DMG mode-2 STAT
  interrupt four dots earlier lined the lines up but broke five Mooneye
  `intr_2_*` tests that SameBoy passes, so it was left out: the gap is
  in mode 3's timing on lines after the first.
- Not checked: the full game sweep.

## 2026-12-06 · The screen during STOP

- After SameBoy ea667ad (MIT): in a STOP that isn't a speed switch, the
  DMG's PPU stops and the LCD shows white; the Color's PPU keeps running
  but, unless STOP came in mode 3, its VRAM and palette reads are blocked
  and it draws black.
- daid `stop_instr` now matches the reference exactly on DMG and CGB-E
  (0 mismatched pixels). Shootout rose from 183 to 185 of 261, no case
  lost. The full Gambatte failure list is unchanged. The Game Boy Python
  suite and the Hudson and MBC7 C tests passed.
- daid `speed_switch_timing_ly` and `_stat` are each one sample late. A
  longer single-to-double switch (+2 M-cycles) passes both but loses 22
  Gambatte `speedchange` checks that SameBoy passes, so it was left out:
  this needs SameBoy's T-cycle double-speed alignment.
- Not checked: STOP entered during mode 3 on the Color (daid
  `stop_instr_gbc_mode3` has no pass reference), and the full game sweep.

## 2026-12-06 · DMG OAM corruption bug

- Port SameBoy ea667ad's (MIT) OAM bug for the DMG: during the OAM scan, a
  CPU read or write in $FE00-$FEFF, or an internal cycle with a 16-bit
  register on the bus (INC/DEC rr, PUSH, CALL, RST, JR, LD SP,HL), glitches
  the row the PPU is reading. The SM83 templates name that address
  (`idle_at`). Only the DMG-B formulas are modelled.
- blargg `oam_bug` 1-6 and 8 pass in `gb_headless --model dmg`; 7 still
  times out, as the Shootout expects (not scored).
- Shootout rose from 179 to 183 of 261 (Blargg 51 of 51), with no case
  lost. The Game Boy Python suite (including the Gambatte floors) and the
  Hudson and MBC7 C tests passed.
- Not checked: the OAM bug at interrupt dispatch, MGB and SGB2 variants,
  and the full game sweep.

## 2026-12-05 · STAT events, line 153, and the DMG fetcher and window

- After SameBoy ea667ad (MIT):
  - The STAT line is evaluated on PPU events (mode and LY changes, the
    VBlank coincidence and mode-2 pulse edges) and on register writes.
  - Early CGB line 153: the coincidence flag clears before the LY latch,
    the comparator gap is separate from the IRQ source, double speed
    reads the earlier LY wrap, and LYC writes in the handoff are
    compared on the PPU's edge. The CGB OAM STAT pulse ends at dot 6.
  - The background fetcher runs in map, low-plane, high-plane and push
    states, with addresses driven a dot before each read (DMG, early CGB
    and CGB-E each with their own latching). A DMG sprite fetch aborts if
    LCDC disables sprites first.
  - The DMG sees SCX two dots and WX one dot before the write cycle ends.
    The window waits a dot on a WX=0 restart with fine scroll, inserts a
    pixel on a second WX match or after a late disable, can start a pixel
    late, and still fetches when LCDC.0 disables background output.
  - Sprite selection and fetch share the OAM bus with DMA.
- Gambatte rose from 1,267 to 1,274 DMG and from 2,118 to 2,155 Color.
  Two DMG checks were lost, and SameBoy fails both:
  `oamdma/late_sp00x_2_dmg08_cgb04c_out3.gbc` and
  `oamdma/late_sp02x_2_dmg08_cgb04c_out3.gbc`.
- Shootout rose from 175 to 179 of 261 (Mealybug 1 to 4 of 24,
  Strikethrough passes), with no case lost. Reproduced on the squashed
  branch.
- Regression ROMs in `tests/gb/test_ppu.py` cover the HBlank boundary with
  WX=0 and SCX=3, and with the window and background output on and off.
- Discarded experiments: a mode-3 startup delay (lost three Mooneye
  passes), a CGB one-dot LCDC.4 conflict (broke cgb-acid-hell), a DMG
  WX=166 carry (lost ten checks SameBoy passes).
- Save-state version 4 to 5. The Game Boy Python suite (28 passes, two
  recompilation skips) and the Hudson and MBC7 C tests passed.
- Not checked: performance and the full game sweep.

## 2026-12-05 · MBC3 RTC latching and bank selection

- Latch the five RTC registers on any write to $6000–$7FFF, following
  SameBoy ea667ad (MIT). Decode only the selector's low four bits on a
  cartridge with a clock, and leave banks $04–$07 unmapped on a plain
  MBC3 (reads $FF until cartridge open bus is modelled), as
  CasualPokePlayer's rtc-invalid-banks-test (708634c) shows.
- Shootout rose from 172 to 175 of 261, with no case lost:
  `cpp/latch-rtc-test.gb` and `cpp/rtc-invalid-banks-test.gb` pass, and
  the later sample catches the existing `ax6/rtc3test-3.gb` pass.
- The Game Boy Python suite and the Hudson and MBC7 C tests passed.
- Not checked: the full game sweep.

## 2026-12-05 · Pulse trigger delay

- Delay a pulse channel's first frequency clock after a trigger: an idle
  channel starts one M-cycle later than an active retrigger, following
  SameBoy ea667ad (MIT) at the APU's M-cycle resolution.
- Shootout rose from 167 to 172 of 261, with no case lost. SameSuite rose
  from 14 to 19 of 68: both pulse channels' delay and STOP/DIV cases and
  channel 2 volume. The register-result SameSuite run rose to 20 of 78.
- The Game Boy Python suite and the Hudson and MBC7 C tests passed.
- Not checked: the full game sweep.

## 2026-12-05 · GBEmulatorShootout harness and baseline

- Added `tools/reference/gb_shootout.py`. It runs each of the 261 scored
  cases of GBEmulatorShootout e7e6d80 in `gb_headless --exact` and scores
  the screenshot with the suite's own `checkResult`. It samples the
  case's runtime and five and six seconds later, so the RTC sub-second
  test can finish.
- Command: `uv run --with pillow --with requests --with tqdm --with pyautogui
  python tools/reference/gb_shootout.py --shootout scratch/gb/shootout
  --headless build/gb_headless.exe --output scratch/gb/shootout.json`.
- Baseline before the changes below: 167 of 261 (Blargg 47/51, Mooneye
  97/97, acid 3/3, SameSuite 14/68, RTC 2/3, daid 2/8, Bully and
  Strikethrough 0/3, Mealybug 1/24, CasualPokePlayer 1/4).
- Not checked: transient results between the sampled frames.

## 2026-12-05 · Game Boy Color STOP and LCD clock phase

- Track the LCD phase in 8 MHz clocks across STOP, using SameBoy
  ea667ad (MIT). Model the divider hold and speed-switch countdown
  together. A pending enabled interrupt skips the halt and leaves the
  padding byte to execute at the new speed. The M-cycle CPU core
  approximates the reference's five-T-cycle hold at its cycle boundary.
- Compared all 120 captured LY and STAT bytes from AGE's
  spsw-mode0-cgbBCE against the expected values. All matched. Added
  a regression test for the pending-interrupt padding byte.
- Compared full Gambatte `--fails` runs. Every case matched the prior
  build, with 1,267 of 1,651 DMG and 2,118 of 3,023 Color passes.
  SameSuite stayed at 15 of 78 with identical per-ROM outcomes.
  STAT group counts stayed at lycEnable 149/225, miscmstatirq 220/279,
  enable_display 140/184, m1 121/170, m2enable 72/120, m2int_m0irq 40/72,
  ly0 65/96 and halt m0stat 104/132. A separate STAT write experiment
  gained three and lost nine checks, so it was left out.
- Ran `RETROCAST_BUILD=build python -m unittest discover -s tests/gb -t .`
  with 26 passing and two recompiled-ROM skips. The Hudson, MBC7 and SM83
  C suites passed (500 SM83 inputs).
- Timed five alternating runs of Blargg cpu_instrs with
  `gb_headless --frames 3000 --exact`. The median was 2.921 s before
  this change and 3.010 s after (3.1% slower).
- Ran `tools/reference/gb_sameboy_sweep.py` against main a09bf44 and the
  branch for all 3,564 ROM copies in `C:/projects/famicast/scratch/gb/roms`,
  with `--sameboy C:/projects/famicast/.tools/sameboy-src`. Of 6,868
  comparable frames, 6,854 had equal mapped pixel agreement, ten improved,
  and four dropped. The largest drop was 0.12 percentage points in Tarzan.
  Both builds reported 128 errors in common. The branch also stopped before
  frame 120 in 4 in 1 (Sachen-Commin) and Gangdan Wuyu 2. Replaying those
  games and the four lower-scoring frames on the pre-STOP branch reproduced
  every result, so these differences predate this change.
- Not checked: the two skipped recompilation tests. Exact STOP timing
  within a CPU M-cycle and the remaining STAT differences are open.

## 2026-12-05 · Game Boy Color OAM STAT at VBlank entry

- Sample the mode-2 STAT source at CGB VBlank entry, as in SameBoy
  ea667ad (MIT).
- Compared full Gambatte `--fails` runs. CGB rose from 2,114 to 2,118
  of 3,023 (m1 from 117 to 121 of 170), with no losses. DMG stayed
  at 1,267 of 1,651. SameSuite stayed at 15 of 78.
- Ran `RETROCAST_BUILD=build python -m unittest discover -s tests/gb -t .`
  with 25 passing and two recompiled-ROM skips. The Hudson, MBC7 and SM83
  C suites passed (500 SM83 inputs).
- Timed three alternating Blargg cpu_instrs runs with
  `gb_headless --frames 3000 --exact`. Relative to the branch baseline,
  the median went from 3.602 s to 4.063 s (12.8% slower).
- Used `tools/reference/gb_sameboy_sweep.py` with `--sameboy
  C:/projects/famicast/.tools/sameboy-src` to compare a seven-game
  sample against main a09bf44. Oracle of Ages, Pokemon Crystal, Pokemon
  Red, Super Mario Land, Tetris, Tomb Raider and Trouballs had 100%
  mapped pixel agreement at frames 120 and 600 on both builds.
- Not checked: the remaining commercial games and the two skipped
  recompilation tests. The experimental STOP clock change fails AGE
  spsw-mode0-cgbBCE. A separate mode-2 STAT pulse experiment lost eight
  Gambatte checks that SameBoy passes.

## 2026-12-05 · Game Boy FIFO window activation

- Latch WY at scanline boundaries and on the display clock after WY or
  LCDC writes. Match WX against the FIFO position, including WX=0 in
  pre-roll. Reset the fetcher and advance the window line on activation.
  A subsequent map fetch samples LCDC.5. Uses SameBoy ea667ad (MIT).
- Compared full Gambatte `--fails` runs and SameBoy's pass list. DMG rose
  from 1,242 to 1,267 of 1,651 and CGB from 2,091 to 2,114 of 3,023.
  Window rose from 241 to 287 of 440. There were 53 gains and five CGB
  checks traded away. SameBoy also fails each of these:

  - `window/arg/late_wy_1_dmg08_cgb04c_out0.gbc`
  - `window/arg/late_wy_1toFF_lcdoffset1_1_cgb04c_out0.gbc`
  - `window/late_wy_1_dmg08_cgb04c_out0.gbc`
  - `window/late_wy_ds_1_cgb04c_out0.gbc`
  - `window/late_wy_lcdoffset1_1_cgb04c_out0.gbc`

- Ran `RETROCAST_BUILD=build python -m unittest discover -s tests/gb -t .`
  with 25 passing and two recompiled-ROM skips. The Hudson, MBC7 and SM83
  C suites passed (500 SM83 inputs).
- Not checked: the commercial game sweep and the two skipped recompilation
  tests. Right-edge window timing, STOP alignment and STAT remain open.

## 2026-12-05 · Game Boy mode-3 pixel FIFOs

- Advance one background fetch phase per dot and enqueue a tile row when
  the FIFO empties. Discard fine-scroll pixels from the FIFO and overlay
  sprite data in an eight-pixel FIFO. Sprite fetch timing follows the
  background fetch phase. Based on SameBoy ea667ad (MIT). Save states
  move from revision 3 to 4.
- Compared full Gambatte `--fails` runs against the prior build and
  `scratch/gb/sb_pass.txt`. DMG rose from 1,239 to 1,242 of 1,651 and
  CGB from 2,080 to 2,091 of 3,023. There were 17 gains and three
  traded CGB checks that SameBoy also fails:

  - `m0enable/enable_wxA6_2x_spxA7_ds_3_cgb04c_out2.gbc`
  - `m0enable/enable_wxA6_2x_spxA7_ds_4_cgb04c_out2.gbc`
  - `oamdma/oamdma_late_speedchange_stat_1_cgb04c_out0.gbc`

- Ran `RETROCAST_BUILD=build python -m unittest discover -s tests/gb -t .`
  with 25 passing and two recompiled-ROM skips. The Hudson, MBC7 and SM83
  C suites passed (500 SM83 inputs).
- Timed three alternating runs of Blargg cpu_instrs in gb_headless with
  `--frames 3000 --exact`. Median wall time rose from 3.686 s to 3.933 s
  (6.7%). Both builds printed the ROM's pass message.
- Not checked: the commercial game sweep and the two skipped recompilation
  tests. Detailed window, speed-switch, and STAT timing remain open.

## 2026-12-05 · Every game against SameBoy, after the hardware-test work

- **How**: `tools/reference/gb_sameboy_sweep.py` over the 3,564 .gb and
  .gbc files (copies in `scratch/`), frames 120 and 600, against SameBoy
  ea667ad, once with `main` (`a09bf44`) and once with this branch's
  `gb_headless` (the per-dot OAM scan included).
- **Result**: the same on nearly every game. Pictures at 99.9% or better:
  3,127 → 3,126 at frame 120 and 3,070 → 3,071 at frame 600; below 90%:
  57 → 55 and 75 → 73; exact RAM 792 and 632 on both. Better: Worms
  Armageddon (Europe) (Beta) (+36 points at 600, +31 at 120), Sonic
  Adventure 8 (Taiwan) (+9). Worse: Klax (-0.01 at 600).
- **Two games now jam the CPU**: 4 in 1 (Taiwan) (4B-003, Sachen-Commin)
  and Gangdan Wuyu 2 (Taiwan). Both are already crashed on `main`: the CPU
  loops on `RST 38` at $0038, and the pushes run the stack through the
  I/O registers, starting OAM DMAs from $0000 (and serial transfers).
  Since the OAM DMA conflict change the CPU fetches different bytes during
  those DMAs and reaches an illegal opcode. Gangdan Wuyu 2's picture
  matched SameBoy before with 8,258 RAM bytes off; 4 in 1's was 78%.
  Why they crash (an unsupported mapper, likely) was not looked into.
- **Not checked**: input-driven play, sound, the 128 files neither build
  could compare.

## 2026-12-05 · Game Boy LCDC write timing during OAM DMA

- Use the existing DMA bus conflict rule for the early LCDC.2 sample.
  A write that reaches LCDC can affect the final PPU dot during DMA.
  Documented the separate shortcut in the mode-2 scan's OAM reads.
- Compared full `gb_gambatte.py --headless build/gb_headless.exe --fails`
  lists against the previous build. All outcomes matched, with 1,239 of
  1,651 DMG and 2,080 of 3,023 CGB checks passing in both builds.
- Ran `RETROCAST_BUILD=build python -m unittest discover -s tests/gb -t .`
  with 25 passing and two recompiled-ROM skips. The Hudson, MBC7 and SM83
  C suites passed (500 SM83 inputs).
- Not checked: a dedicated ROM for LCDC writes overlapping OAM DMA or
  the scan's DMA byte and open-bus behavior.

## 2026-12-05 · Game Boy per-dot OAM scan and LCDC sprite size

- Scan one OAM entry per two mode-2 dots and latch its coordinates.
  Use the current sprite size independently for selection and for each
  mode-3 tile-plane read. Follow SameBoy ea667ad's Core/display.c and
  Core/sm83_cpu.c. LCDC.2 reaches the PPU on the last dot of a DMG or
  CGB double-speed write. CGB single-speed changes it at the write
  boundary. Save states are version 3 (the latched object data).
- Diffed the full `gb_gambatte.py --headless build/gb_headless.exe --fails`
  lists before the scan, with the original scan, and after the write
  timing fix. Checked the five original losses against `sb_pass.txt`
  and ran `python scratch/gb/show.py sprites/late_sizechange`.

  | ROM stem | Model | In SameBoy pass list | Expected | Final | Outcome |
  |---|---|---|---:|---:|---|
  | late_sizechange2_sp01_1_dmg08_cgb04c_out3 | dmg08 | Yes | 3 | 3 | Restored |
  | late_sizechange2_sp01_1_dmg08_cgb04c_out3 | cgb04c | No | 3 | 0 | Traded away |
  | late_sizechange_2_dmg08_out0_cgb04c_out3 | dmg08 | Yes | 0 | 0 | Restored |
  | late_sizechange_ds_1_cgb04c_out0 | cgb04c | No | 0 | 3 | Traded away |
  | late_sizechange_sp01_2_dmg08_out0_cgb04c_out3 | dmg08 | Yes | 0 | 0 | Restored |

- Gambatte rose from 1,229 to 1,239 of 1,651 DMG checks and from 2,071
  to 2,080 of 3,023 CGB checks. All 21 gains are in the SameBoy pass list,
  and the two CGB checks listed above are the only losses.
- Ran `RETROCAST_BUILD=build python -m unittest discover -s tests/gb -t .`
  with 25 passing and two recompiled-ROM skips. The Hudson, MBC7 and SM83
  C suites passed (500 SM83 inputs).
- Not checked: the commercial game sweep and the two skipped recompilation
  tests.

## 2026-12-05 · Game Boy mode-3 fetch stages

- Stage the first background row, window restart, and sprite bitplane
  reads across separate dots, following SameBoy ea667ad's Core/display.c.
  The LCD startup line skips OAM scan and enters mode 3 with no sprites.
  The in-flight fetch state is saved (save state version 3).
- Compared individual results from
  `python tools/reference/gb_gambatte.py --headless build/gb_headless.exe`
  with `--fails`. DMG rose from 1,228 to 1,229 of 1,651 and CGB from
  2,070 to 2,071 of 3,023 (enable_display from 132 to 134 of 184).
  No baseline pass was lost.
- Tested a per-dot OAM scan separately. It gained 21 Gambatte checks and
  lost five existing sprite-size cases, so the existing scan remains in use.
- Ran `RETROCAST_BUILD=build python -m unittest discover -s tests/gb -t .`
  with 25 passing and two recompiled-ROM skips. The Hudson, MBC7 and SM83
  C suites passed (500 SM83 inputs).
- Not checked: the commercial game sweep and the two skipped recompilation
  tests. Full FIFO timing and CGB double-speed alignment remain open.

## 2026-12-05 · Game Boy Color PCM readback

- Expose the digital APU samples at FF76 and FF77 before mixing,
  following the PCM register layout in SameBoy ea667ad's Core/memory.c.
- Compared all 78 SameSuite ROMs at 600 frames with `--model cgb-e` on
  both builds. Passes rose from 7 to 15 with no losses. The gains were
  three wave timing ROMs, three noise LFSR ROMs, channel_4_volume_div
  and div_write_trigger_volume.
- Compared per-ROM results from
  `python tools/reference/gb_gambatte.py --headless build/gb_headless.exe`
  with `--fails`. All results matched the prior build (1,228 DMG and
  2,070 CGB passes).
- Ran `RETROCAST_BUILD=build python -m unittest discover -s tests/gb -t .`
  with 25 passing and two recompiled-ROM skips. The Hudson, MBC7 and
  SM83 C suites passed (500 SM83 inputs).
- Not checked: the commercial game sweep, CGB-C subcycle PCM masks and
  the two skipped recompilation tests.

## 2026-12-05 · Game Boy STAT interrupt during LCD startup

- Suppress the mode-0 STAT interrupt source during the first line's LCD
  startup period, following SameBoy ea667ad's Core/display.c.
- Compared full Gambatte results from
  `python tools/reference/gb_gambatte.py --headless build/gb_headless.exe`
  with `--fails`. DMG rose from 1,225 to 1,228 of 1,651 and CGB from
  2,068 to 2,070 of 3,023 (enable_display from 127 to 132 of 184).
  No existing pass was lost.
- Ran `RETROCAST_BUILD=build python -m unittest discover -s tests/gb -t .`
  with 25 passing and two recompiled-ROM skips. The Hudson, MBC7 and
  SM83 C suites passed (500 SM83 inputs).
- Not checked: the commercial game sweep and the two skipped recompilation
  tests.

## 2026-12-05 · Game Boy HBlank DMA with the LCD off

- Run one block when HBlank DMA is armed with the LCD off, or when
  disabling the LCD enters mode 0 from another mode. Follows SameBoy
  ea667ad's HDMA5 write and LCD-off transitions.
- Ran `python tools/reference/gb_gambatte.py --headless build/gb_headless.exe`
  with `--fails` and compared each result with the prior build. CGB
  rose from 2,066 to 2,068 of 3,023 (DMA from 115 to 117 of 229).
  DMG stayed at 1,225 of 1,651. Both gains were in the SameBoy gap list
  and no pass was lost.
- Ran all 78 SameSuite ROMs at 600 frames with `--model cgb-e` on both
  builds. Passes rose from 6 to 7, with gdma_addr_mask newly passing.
- Ran `RETROCAST_BUILD=build python -m unittest discover -s tests/gb -t .`
  with 25 passing and two recompiled-ROM skips. The Hudson, MBC7 and
  SM83 C suites passed (500 SM83 inputs).
- Not checked: the commercial game sweep and the two skipped recompilation
  tests.

## 2026-12-05 · Game Boy timer interrupt on an IF write

- Keep the timer interrupt request when TIMA reload and a CPU write to IF
  land in the same M-cycle. Checked against Gambatte tc00_irq_ifw in
  Game Boy Test ROMs v7.0.
- Ran `python tools/reference/gb_gambatte.py --headless build/gb_headless.exe`
  with `--fails` on both builds and compared individual ROM/model results.
  DMG rose from 1,224 to 1,225 of 1,651 and CGB from 2,064 to 2,066 of
  3,023. The timer group rose from 201 to 204 of 232. No baseline pass
  was lost, and all three gains are in the SameBoy ea667ad gap list.
- Ran `RETROCAST_BUILD=build python -m unittest discover -s tests/gb -t .`
  with 25 passing and two recompiled-ROM skips. The C Hudson and MBC7
  tests passed, as did all 500 SM83 SingleStepTests inputs through
  `gb_cpu_tests`.
- Not checked: the commercial game sweep and the two skipped recompilation
  tests.

## 2026-12-05 · Game Boy serial clock from DIV

- A bit shifts in (a 1: no partner) on every second fall of DIV bit 7
  (bit 2 for the Color's fast clock), as in SameBoy ea667ad's
  `GB_serial_master_edge`. SC reads back bit 1 on the DMG, and an SC write
  takes effect before its cycle's clock edge. On the Color an SC write
  takes the clock low; on the DMG it keeps its phase (mooneye
  `boot_sclk_align`: "edges align based on the reset time").
- Shortcut: the DMG's serial clock runs one M-cycle ahead of DIV from boot
  until DIV is written. Without it, `boot_sclk_align` and Gambatte's serial
  tests disagree by one cycle (both were swept over offsets -8 to +8).
- `gb_gambatte.py`: serial 40 → 59 of 82; DMG 1,216 → 1,224, Color
  2,053 → 2,064. `tests/gb` passes, mooneye's serial tests included.
- Not checked: a link cable or a second Game Boy (none emulated), and the
  23 serial checks still failing (transfers end a bit early in normal
  speed).

## 2026-12-05 · Game Boy OAM DMA bus conflicts

- The rules of SameBoy ea667ad's `is_addr_in_dma_use`, `GB_read_memory`
  and `GB_write_memory`: a CPU access on the DMA's bus reaches the byte
  the DMA read last; the Color remaps WRAM accesses into the DMA's 4 KB
  half and returns $FF on the cartridge bus for a source from $E000 up; a
  write lands in OAM (ANDed on the DMG, 0 on the Color C) instead; the
  first DMA cycle and the address the DMA reads are free; the Color's DMA
  reads $FF from $E000 up.
- `gb_gambatte.py`: oamdma 278 → 624 of 811; DMG 1,036 → 1,216, Color
  1,910 → 2,053. `tests/gb` (mooneye's `oam_dma*` included) passes.
- Not checked: the cartridge-specific open bus SameBoy notes for an
  Everdrive on CGB-A and CGB-0.

## 2026-12-05 · Gambatte's tests and SameSuite as counted tests

- `tools/reference/gb_gambatte.py` runs Gambatte's 3,524 ROMs in the
  c-sp collection v7.0 for 15 frames (`gb_headless --exact`: no early stop)
  and reads the hex digits each draws at the top left, against the ones
  in its name (`dmg08`, `cgb04c`). Audio and PNG tests are not run. The
  digit glyphs were drawn for this project from the shapes on screen.
- Checked the harness with SameBoy ea667ad (`gb_sameboy.exe`, DMG-B and
  CGB-E): 4,187 of 4,674 checks pass (1,544 DMG, 2,643 Color); 25 frames
  instead of 15 changed no result.
- First counts: ours 1,036 of 1,651 DMG and 1,910 of 3,023 Color;
  SameSuite (78 ROMs, `--model cgb-e`, 600 frames) 6 passes.
  `tests/gb/test_hw_suites.py` keeps these as floors.

## 2026-12-04 · Game Boy Color hi-colour timing

- Traced palette writes by scanline and dot in retrocast and SameBoy 1.0.5
  (CGB-E). Tomb Raider polls LY for zero before streaming its first
  palette. SameBoy returns zero from dot 8 of VBlank line 153, and its
  first 54 palette bytes land on that line. Retrocast waited until the
  next line, so the palette stream lagged the picture. FF44 now exposes
  zero while the PPU finishes VBlank.
- Trouballs diverged during startup. Its VRAM bank probe hit mode 3 in
  retrocast and the game stayed white. The SameBoy trace put the boot
  handoff on VBlank line 146, with VRAM accessible. Native CGB startup now
  uses that PPU phase.
- Ran `tools/reference/gb_sameboy.py` with `--frames 120,600 --headless
  build-gb/gb_headless.exe`. The table gives mapped pixel agreement before
  and after, using the harness's RAM-based frame pairing.

  | Game | Frame 120 | Frame 600 |
  |---|---:|---:|
  | Tomb Raider (USA, Europe) | 40.36% to 100% | 53.38% to 100% |
  | Q-bert (USA) | 70.33% to 100% | 61.62% to 100% |
  | Xena - Warrior Princess (USA, Europe) | 49.35% to 100% | 49.35% to 100% |
  | Trouballs (USA) | 86.07% to 100% | 33.65% to 100% |
  | Tiny Toon Adventures - Buster Saves the Day (Europe) | 100% to 100% | 56.42% to 100% |
  | NASCAR Heat (USA) | 70.60% to 100% | 62.10% to 100% |

- Built Release with `-DTESTS=ON -DSYSTEMS=gb` and ran
  `RETROCAST_BUILD=build-gb python -m unittest discover -s tests/gb -t .`
  (25 passed), CTest, `gb_hudson_tests`, and `gb_mbc7_tests`. The two
  synthetic CGB timing tests failed before their respective fixes and
  passed afterward. No frame hashes changed.
- Ran `tools/reference/gb_sameboy_sweep.py` with `--jobs 12` on 156 ROMs
  (every twelfth .gbc in name order plus the named titles and variants).
  Relative to the baseline sweep, 21 snapshots improved, 274 held, and
  eight ROMs had the same run errors. The sole lower score was Minnie &
  Friends (Japan) at frame 600, from 100% to 99.85%. RAM pairing selected
  retrocast frame 598. Retrocast frame 600 still matches at 100%.
- After review, FF44 wraps at line 153 dot 6 on DMG and dot 8 on CGB-E.
  STAT coincidence and its interrupt use the comparator's later wrap at
  dot 12. The CGB-E threshold is in PPU dots at either CPU speed. The
  synthetic ROM test passed on DMG, normal-speed CGB and double-speed CGB.
  Repeated the 156 .gbc sample with identical scores, plus 75 .gb files
  (every 24th in name order). Of the .gb snapshots, 147 held and one
  improved. One ROM had the same run error as before.
- The SameBoy trace at cartridge entry ($0100) in Trouballs and Q-bert
  showed VBlank line 146, dot 177. An idle native CGB ROM still advanced
  by 17,556 M-cycles per host frame from the first call. The PPU phase
  changes within that interval, so older .rcin recordings can diverge.
- Not checked: the full catalog, later gameplay, physical hardware,
  earlier CGB revisions, or replaying a recording from before this change.

## 2026-12-04 · Every game against SameBoy
- **How**: `tools/reference/gb_sameboy_sweep.py` runs each `.gb` and `.gbc`
  from power-on with no input in SameBoy 1.0.5's core (`gb_sameboy.c`, built
  with gcc against its source; DMG B or CGB E as the header asks, its random
  power-on state off, colour correction off) and in `gb_headless`, and
  compares frames 120 and 600 counted from the end of SameBoy's boot ROM (ours
  starts in the state it leaves): WRAM and HRAM byte for byte (each frame
  matched to the closest of ours by RAM, within 10) and the picture, scored
  after mapping each of our colours to SameBoy's it most often covers.
- **Result** (3,564 files; 128 not run, 6 of them licensed: the Game Boy
  Camera and Pocket Camera, Net de Get (MBC6), a Tamagotchi cart and Action
  Replay Pro): at frame 600, licensed games only, 2,832 compared; RAM
  identical in 515, 1-16 bytes off in 1,256, more in 1,061 (median 51; 1,134
  of all such games still show SameBoy's exact picture: counters and timing
  drift); pictures 99.9% or better in 2,526, below 90% in 61.
- **Below 90%**: mostly hi-colour Color games that rewrite palettes every
  line (Tomb Raider and Q-bert with RAM identical, Xena, Trouballs, Tiny Toon
  Adventures, NASCAR Heat): ours tears lines. Letting palette writes through
  in mode 3, and an HBlank HDMA started in hblank doing its first block at
  once (as SameBoy), changed neither; not fixed. Some others (Harvest Moon
  2, Pyramids of Ra) are the same picture 1 pixel scrolled: a mid-frame
  scroll the harness's frame pairing can't match.

## 2026-11-19 · Game Boy: PPU drawn a dot at a time, PPU timing tests
- **cgb-acid-hell**: 0 of 23,040 pixels differ from the reference
  (`tests/gb/test_ppu.py`); before, 2 differed (one pixel on each of two
  lines: its LCDC writes every 8 dots, one an LCDC.4 change just before
  the tile's high byte is read, which then returns the tile number). The
  result holds with the high byte read 4-6 pixels into the previous tile
  and a glitch window of 4-8 dots, not at 7 pixels or 2 dots; shifting the
  first pixel by 2 or 4 dots in either direction breaks it for 3 of the 4
  shifts. dmg-acid2 and cgb-acid2 still exact.
- **Mooneye PPU timing**: intr_2_mode0_timing, intr_2_mode0_timing_sprites,
  intr_2_mode3_timing, intr_2_oam_ok_timing, lcdon_timing-GS,
  lcdon_write_timing-GS, stat_lyc_onoff and vblank_stat_intr-GS pass and
  are out of `OPEN`: 137 ROMs pass, 12 are open. How each was found: the
  registers at the failing compare, read out of a ring of the last
  instructions (D/E hold the loop counts), and the test sources' tables of
  expected reads. What they say: STAT, VRAM and OAM see the mode a dot
  before the cycle ends (free again a dot late, taken at once for reads);
  an object costs 6 dots, +0-5 only for the first one in a background tile
  (the sprites test is a table of about 100 cases); the LCD turned on starts line
  0 four dots in, in mode 0, mode 3 two dots late; STAT's LY=LYC flag is
  clear for a cycle after LY changes and is kept while the LCD is off
  (the STAT line is held too); on the DMG the mode 2 source also fires as
  line 144 begins.
- **CGB palette RAM** reads $FF and ignores writes in mode 3 (the index
  still steps); VRAM and OAM were closed to the CPU already.
- **Games**: the 41 DMG and 36 Color games of the earlier sheets, 1,800
  frames of scripted play, before and after: all 77 still end on a
  title, menu or play picture (no frame turned blank or uniform). 10
  pictures differ (2-7,600 pixels): the games' own timing moved a little
  (LCD-on and STAT timing), the pictures seen are other moments of the
  same play. 5 DMG games (recompiled, lockstep with the interpreter, 1,800
  frames): 5 of 5 identical, 97.6-99.2% of CPU cycles recompiled.
- **Speed**: Release (gcc), 3,000 frames of one game: DMG
  1,766 frames/s before, 1,518 after; Color 1,182 before, 1,078 after (14%
  and 9% slower: a loop over the dots of a mode 3 cycle).
- **Not matched**: mealybug-tearoom's PPU tests (m3_* mid-line writes,
  window timing; about 30 ROMs, each against its CGB or DMG screenshot) differ from their references by 10-22,000
  pixels; not in the suite.

## 2026-11-19 · Game Boy G5: hint files and the misses of your own play
- **Hint files** (`systems/gb/games/NAME.toml`: `entries`, `banked`, `data`, `rom_fnv1a`)
  and `NAME.misses`: 8 new tests in `tests/gb/test_recomp.py` on a made-up
  ROM (hint entries become blocks, data ranges are never decoded, a trace
  and hints together, another dump warns, malformed files exit with 2, a
  missing file is fine).
- **Play misses**: 4 games built with `-DAUTO_HINTS=OFF` (so only the
  vectors are recompiled), `NAME --frames 600` in the window program (no
  input, dummy video and audio) wrote `NAME.misses` (1347 lines for one
  game); a second session with nothing new left the file untouched. After
  `cmake --build` the same game ran 33.1% recompiled in 3000 frames of
  `--play`, before, and 45.8% after, `--diff` OK. A real session with
  input reaches more.
- **With the trace** (default build, 1800 frames `--play --diff`, 4 games):
  no difference in any; recompiled 97.66%, 97.68%, 99.82%, 99.74%. The ROM
  code left over is small (20,000 frames of play found 16 and 104 new
  addresses in two of them: +0.001 and +0.011 points once rebuilt with them);
  the rest of the interpreted cycles is code in RAM, which no hint reaches.
- The whole suite passes; `-DSYSTEMS=nes` and `-DSYSTEMS=gb` build.

## 2026-11-19 · Game Boy models: compatibility mode and boot states
- **Boot tests**: the nine mooneye acceptance boot ROMs that were open
  (boot_div-S, boot_div2-S, boot_div-dmg0, boot_hwio-S, boot_hwio-dmg0,
  boot_regs-dmg0, -mgb, -sgb, -sgb2) pass with `gb_headless --model` set to
  the model they name; the six `misc` ones (boot_div-A, boot_div-cgb0,
  boot_div-cgbABCDE, boot_hwio-C, boot_regs-A, boot_regs-cgb) are DMG games
  and pass as a Color (`--model cgb`, `cgb0`, `agb`: compatibility mode).
  `tests/gb/test_roms.py` runs each with its model: 144 of 155 ROMs pass,
  11 stay open (8 PPU timing, rapid_toggle, boot_sclk_align, multicart).
- **DIV values**: found by running each DIV test for every counter start
  value (steps of 4, the counter's M-cycle phase): exactly one value passes
  each: DMG0 $182C, SGB $D85C (boot_div-S), SGB2 $D84C (boot_div2-S), CGB
  $2674, CGB0 $2880, AGB $2678, all as a DMG game on that Color.
  boot_hwio-dmg0 reads LY and STAT: the DMG0 must start in vblank (line
  145); every dot from 84 to 252 of that line passes, 168 is a pick.
- **Registers on the way**: found by dumping $FF00-$FF7F as a test ROM
  and comparing with the table inside the mooneye ROMs: in compatibility
  mode P1 $FF, KEY1 and SVBK read $FF, BCPS/OCPS $C8/$D0 (after the boot
  ROM's 8 and 16 palette bytes), the object palettes $FF; $FF72-$FF77 on
  any Color; the SGB has P1 $FF and no boot sound.
- **Palettes**: the table and the checksum lookup are SameBoy's
  (Expat licence, docs/sources.md); the lookup follows the boot ROM's
  routine: licensee check ($14B = $01, or $33 with "01" at $144), sum of
  the 16 title bytes, the 4th letter for the 29 shared checksums.
- **Games**: 14 sampled Game Boy games (every third) of the licensed set,
  30 s of scripted play with `--model cgb` on a colour contact sheet: all
  14 reach title, menu or play screens, in Color-style palettes. 18 sampled
  Color games give byte-identical last frames (`--ppm`) before and after
  the change; Game Boy games with `auto` are unchanged by construction
  (nothing but `model = cgb` or `--model` reaches the new code).
- Suites: `tests/gb`, and the whole of `tests` with all systems built, pass.

## 2026-11-19 · Game Boy: timer edge, serial phase, MBC1 multicart, speed switch time
- mooneye `timer/rapid_toggle` (a TAC write that enables a bit that fell
  in that same cycle counts as a falling edge), `serial/boot_sclk_align`
  (the first bit goes at DIV's next bit-8 fall, 7 more follow at 128 cycles;
  the constant -1 is the one value of -140..140 that passes) and
  `emulator-only/mbc1/multicart_rom_8Mb` (bank bits shifted by 4) pass.
- The CGB speed switch takes 2050 M-cycles in the old speed, then DIV is
  reset (reset before the wait fails AGE spsw-div; waits of 2030-2068
  and 4100 all pass it, so the length rests on Pan Docs). AGE spsw-div shows
  "TEST PASSED!"; gambatte start_stop1/2 inc_1/inc_2 show their names' 00
  and 01 (`tests/gb/test_roms.py` TestSpeedSwitch). AGE's tima, mode0,
  ch2-lc-delay and stop-prefetch ROMs fail with or without the wait.
- 77 sampled games, 1800 frames with `--play`, before and after: 74 the
  same picture, 3 Color games differ by timing only (still in play or menu).
  Lockstep with `--diff`, 1800 frames with `--play`: the 3 Color games
  that differ (all switch speed) and 3 Game Boy games, no divergence.
- The GB suites pass.

## 2026-11-19 · Game Boy: stereo sound
- 30 s of one game recorded with `gb_headless --wav` (now stereo): the mean
  of left and right has, per 5 s, exactly the RMS the mono output had in
  the G4 entry (0.028, 0.085, 0.071, 0.062, 0.068, 0.064). In the first
  10 s left and right differ (the title music pans, |L-R| RMS 0.024-0.034),
  after that they are equal.
- The GB suites (ROMs, acid2, states, the recompiled cpu_instrs in
  lockstep) pass.

## 2026-11-19 · Game Boy G6: Game Boy Color
- **cgb-acid2**: 0 of 23,040 pixels differ from the reference
  (`tests/gb/test_ppu.py`, the paletted PNG decoded there; 5-bit
  components as `(c << 3) | (c >> 2)`, the test's own formula). dmg-acid2
  still exact.
- **blargg cgb_sound**: the 12 singles (now in `tests/gb/test_roms.py`: 129
  ROMs must pass) and the combined ROM pass; the 117 earlier ones still
  pass (cpu_instrs now runs in CGB mode: its header allows it).
- **Games**: every 40th licensed title of the GBC set (36 games), 30 s of
  scripted play, on a colour contact sheet: all 36 reach a title, menu or
  play screen. Found on the way, each fixed and the game checked again:
  the speed switch must skip the byte after STOP (a game has $E3 there and
  locked up); CGB writes to STAT raise no interrupt (a STAT handler re-entered
  itself until the stack ran into HRAM); a DMA from WRAM leaves the
  cartridge bus free on the CGB (a STAT handler in ROM read the DMA's
  bytes as its JP target). Black, white and faded tiles were transitions
  (frames at 5-55 s show logos, credits and play).
- **Lockstep**: every 80th licensed GBC title (18), traced and recompiled,
  1,800 frames against the interpreter: 18 of 18 identical; coverage 83-99.97%,
  Gex 40%; in the three lowest no ROM code was interpreted (code in RAM).
  Three DMG games again in lockstep for 3,600 frames, with the coverage
  they had before (the DMG paths unchanged).
- **Speed**: a double-speed game, 3,600 frames in 2.6 s (Release, MSVC).
- **Not checked**: the CGB boot DIV value (mooneye's CGB boot tests are DMG
  games on a CGB, a mode not emulated), HDMA timing against a test ROM.

## 2026-11-19 · Game Boy G5: recompiler
- **Lockstep**: every 80th licensed title of the GB set (21 games), each
  traced (6,000 frames of scripted play) and recompiled, then run 1,800
  frames with the same input against an interpreter-only Game Boy
  (`gb_headless --diff`: CPU after every step, every field of the machine
  after every frame): 21 of 21 identical. Also three more games for 3,600
  frames and blargg cpu_instrs (passes, recompiled and in lockstep).
- **Coverage** (`--coverage`, share of CPU cycles in recompiled code): 19
  games 94.8-99.8%; Hook 29.4%, TMNT 3 74.1%. In both, no ROM code was
  interpreted (`--misses` on the recompiled build lists nothing): the rest
  runs from WRAM. HRAM DMA routines, interrupt entry and halted cycles are
  never recompiled.
- **Chaining**: MSVC has no guaranteed tail call, so blocks return to
  `gb_step` there; with MinGW gcc 15.2 the generated code for one game has
  5,709 tail calls between blocks, and two games plus cpu_instrs are in
  lockstep with chaining on (the diff no longer turns it off).
- **Speed**: 3,600 frames of one game, Release: recompiled 1.46 s,
  interpreter 1.46 s (gcc; MSVC 1.56 s vs 1.49 s). The CPU's decoding is
  a small part; every memory access steps the PPU, APU and timer.
- **Correction (G4)**: the "11x real time" there was a Debug build; in
  Release the interpreter runs about 40x.
- **Tests**: `tests/gb/test_recomp.py`: block starts, chaining, the bank
  check and a trace-made bank region from a small made-up ROM;
  cpu_instrs recompiled passes and is in lockstep.

## 2026-11-19 · Game Boy G4: sound
- **blargg dmg_sound**: the 12 singles pass (`tests/gb/test_roms.py`: 117
  ROMs must pass, 20 are listed open; the "103" in the G3 entry
  miscounted, the suite then had 105), and so does the combined
  `dmg_sound.gb`. The wave tests (09, 10, 12) pass with the first sample
  read 3 cycles (2 MHz) after the period, SameBoy's value; 1, 2, 4, 5
  and 6 fail all three.
- **Games**: 30 s with scripted input from three games, recorded with
  `gb_headless --wav`: sound throughout (RMS 0.03-0.10 per 5 s), peak
  0.64, nothing clipped, exactly 48,000 samples per emulated second. The
  strongest pitch 24 s into one game's title music is 656 Hz, its first
  note being E5 (659 Hz). Not listened to.
- **Speed**: 60 emulated seconds in 5.3 s (11x real time) with sound.
- **Window program**: `gb` with a game runs 200 frames with the audio
  device open and exits 0; the GB suites (CPU, ROMs, dmg-acid2, states)
  pass.

## 2026-11-19 · Game Boy G3: PPU and the window program
- **dmg-acid2**: 0 of 23,040 pixels differ from the reference screenshot
  (`tests/gb/test_ppu.py`, a 2-bit PNG decoded in the test).
- **Games**: every 40th licensed title (no Proto/Beta/Demo/Unl/Pirate) of a
  1,919-archive set, 30 s with scripted input: 41 of 41 load and show a
  title, menu or play screen on a contact sheet (ROM only, MBC1, MBC2,
  MBC3); the one near-white frame (Tokyo Disneyland) was a fade, frames
  at 5-45 s show the welcome screen and the park map.
- **Save states**: 600 frames straight equal 300, save, load, 300 more
  (and differ from 300 alone). Battery: Pocket Monsters Pikachu (MBC3 +
  RAM) writes a 32 KB `ROM.sav`. Not checked: the clock part of `.sav`
  (no MBC3-clock game in the sample).
- **mooneye**: `ppu/hblank_ly_scx_timing-GS` now passes (mode 3 grows with
  SCX); the 102 earlier ROMs still pass; 8 PPU timing tests open.
- **Window program**: `gb` with a game runs 200 frames and exits cleanly,
  without one prints its usage and exits 2; a fresh `gb.ini` has the
  frontend's keys and `palette`.

## 2026-11-19 · Game Boy G2: memory map, timer, interrupts, cartridges
- **Test ROMs**: the c-sp/game-boy-test-roms v7.0 zip (SHA-256 pinned);
  `gb_headless` reads the result from the serial port (blargg text,
  mooneye's 3 5 8 13 21 34 / six $42) or blargg's cartridge-RAM protocol.
  `tests/gb/test_roms.py`: 102 pass; 21 open, and the test checks they
  still fail (9 boot tests of other models, 9 PPU timing, serial boot
  phase, `timer/rapid_toggle`, the MBC1 multicart).
- **Found on the way** (each by its test):
  - I/O was blocked during OAM DMA; only the DMA's bus is. With the bus
    conflict (that bus reads the byte in flight) mooneye's instruction
    timing tests, which measure through it, pass.
  - The DMA starts 2 M-cycles after the write and holds the bus for 160
    (`oam_dma_start`: the next cycle is free; `oam_dma_timing`).
  - A halted CPU keeps reading the opcode at PC; with IME off it fetches
    the next instruction in the cycle after the interrupt shows up
    (`halt_ime0_nointr_timing`, traced to the cycle: 17,535 M-cycles
    between the DIV reset and read). An extra cycle on the IME-on exit
    (as Pan Docs puts it) broke `halt_ime1_timing2-GS` and `di_timing-GS`.
  - DIV after boot: $ABC8 (with the clocks stepped before each access) is
    the only value from $AB00-$AC00 that passes `boot_div-dmgABCmgb`.
  - `halt_bug`'s header says MBC1+RAM with RAM size 0: such types get 8 KB.
- **Open, tried**: `rapid_toggle` takes the timer interrupt one loop late
  (BC $FFD8, want $FFD9); evaluating TAC writes at the cycle's start did
  not change it, resetting DIV at the cycle's start broke every timer test.
- **Mutations**: no timer interrupt on reload: 4 ROMs fail; MBC1 bank 0
  not read as 1: 6 ROMs fail.

## 2026-11-19 · Game Boy G1: SM83 CPU
- **What**: `systems/gb/recomp/sm83.c` writes each opcode's C from its bit fields
  with the PC markers; `gbrecomp --cpu-switch` makes the interpreter's
  switch (`systems/gb/runtime/cpu.c`). The template helpers (lines, markers, their
  expansion) moved to `core/recomp/template.c`; nesrecomp uses them too.
- **SingleStepTests sm83** (`python tests/fetch_test_roms.py --sst-sm83`,
  `tests/gb/test_cpu.py`): all 500 files, 1,000 tests each, pass on
  registers, IME and the EI delay, RAM, and every M-cycle (kind, address,
  value); HALT and STOP on registers and RAM only.
- **Mutations**: ADC without the carry in the half-carry fails ADC A,(HL)
  (8E: "f = 0, want 20"); PUSH writing low before high fails C5 (RAM);
  LD HL,SP+e without its internal cycle fails F8 ("2 cycles, want 3").
- **NES unchanged**: nesrecomp from main and from this branch, same
  arguments, every 50th NES archive and every 200th FDS disk: 83 of 83
  identical (72 programs, 11 refused alike); `cpu_switch.inc` identical.
- **Not checked yet**: interrupt entry (`gb_cpu_interrupt`) and HALT
  waking need the system (G2).


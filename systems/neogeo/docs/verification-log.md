# Neo Geo verification log

What was checked, how, and the result. Newest first.

## 2026-12-21 · Recompiled games in lockstep
- `tests/neogeo/test_recomp.py` (new) runs mslug and garou recompiled, in lockstep with the interpreter to frame 3000; skipped without the sets (CI). Passed.

## 2026-12-13 · V-Liner controls

- The MVS versions read the coin and auxiliary switches at `$280000`
  and the single control panel at `$300000`. The usual board coin and
  Start inputs stay inactive for these sets. The frontend and headless
  tools share the same controller mapping.
- Checked the released port values in MAME 0.289 and added bus tests
  for active and released inputs, the test switch, and the inactive
  standard ports. `neogeo_machine_test`, all six Neo Geo Python tests
  and all three CTest tests passed.
- From clean NVRAM on all five sets, sent six-frame presses of Stop,
  Coin 1, Bet and Start beginning at frames 360, 420, 480 and 540.
  Retrocast used the runtime pad API in a scratch driver and MAME used
  Lua input fields. All five exited GAME CONFIG, took the coin, showed
  nine credits with one bet, and reached PUSH STOP. The reel symbols
  differed at frame 600.
- Manual SDL play, hopper mechanics and physical hardware remain unchecked.

## 2026-12-12 · DIP switches
- `tools/arcade/mame_table.py` (the Neo Geo's and the CPS-2's table generator) reads each
  `INPUT_PORTS` block's DIP switches from MAME 0.289's driver, `PORT_INCLUDE` and
  `PORT_MODIFY` applied, and writes them into `games.c` as `RomGame.dips`: 3 layouts
  (284 sets the standard 8 switches; the mahjong sets' controller on Mahjong Panel;
  `kizuna4p`'s 4 players), none for the AES. CPS-2's are development-board switches
  under a `PORT_CONDITION` that fails at the defaults: it gets none (`games.c` gains
  only `NULL`s). Apart from the new field both tables are unchanged.
- The switches are a setting kept beside the machine (`neogeo_dsw`), not in it, so
  save states keep their layout and load with the player's switches.
- Metal Slug, `--set` and Start pressed twice without a coin, frame 1,200: by default
  the attract mode; `free_play=on` the game's how-to-play screen; `setting_mode=on`
  the BIOS's menu (hardware test, hard and soft DIPs, bookkeeping, calendar).
  `free_play=bogus` is refused with the choices.
- With the controller on Mahjong Panel, P1 reads as MAME's arcade panel with no key
  down (`neogeo_mj_ac`: `0xff`). The four sets whose defaults changed, against MAME
  (`neogeo_mame_sweep.py`), frames 600 and 1800: `bakatono`, `minasan` 100% and 100%;
  `kizuna4p` 100%, 100% (was 99.5%); `janshin` 100%, 67.8% (was 93.4%, already on the
  roadmap as another attract scene by frame 1800; with `controller=joystick`, the old
  byte, 92.2%). The other 284 sets read the same byte as before (`0xff`).
- `romset_test` checks `rom_dip_set` (a choice's bits, the others kept, default, bad
  names); `neogeo_machine_test`, `neogeo_cart_test`, `cps2_machine_test`, `menu_test`,
  `settings_test`, `tests/neogeo`, `tests/cps2`, `test_docs_facts`, `test_malformed`
  pass.
- Not checked: the switches by hand in the window; the BIOS menu's soft DIPs kept
  across a restart; the mahjong panel's keys (roadmap 1).

## 2026-12-09 · The MAME sweep
- `tools/reference/neogeo_mame_sweep.py` (the CPS-1 sweep with the Neo Geo runner) runs MAME 0.289 and `neogeo_headless` (MVS, default BIOS) on every game of `neogeo.cpp` to frames 600 and 1800, 8 at a time, our calendar started where MAME's was (`rtc.txt`, now kept by the shared sweep).
- The folder tidied: `mslug.state`, and `mosyougi.zip` and `tws96.zip` (old MAME names of `moshougi` and `twsoc96`, both present) moved out; `kizuna4p` added, verified by MAME.
- 283 games; 280 compared. Frame 600: 273 at 99.9%+ of MAME's picture; frame 1800: 269 at 99.9%+, 271 at 99%+ and 95%+.
- Below: `irrmaze` (MAME's snapshot is its whole layout, 460x504), the `vliner` sets 89% (MAME opens GAME CONFIG), `kof2k4se` 26% at 1800 (known), `rotdh` 94% at 600 and 12% at 1800 (its logo out of step; `rotd` matches), `janshin` 93% at 1800 (another attract scene).
- Not compared: `dragonsh`, `lbowling`, `trally` (chips MAME lists as undumped). `mvstemp` (a development board) scores 100% but black against black: not yet on the page.
- The AES too (`--aes`: MAME's `aes` driver with the set as its cartridge, `-cart SET` from its `neogeo` software list; ours `NEOGEO_MODE=aes`): 270 sets compared. Frame 600: 267 at 99.9%+; frame 1800: 265 at 99.9%+, 267 at 99%+, 268 at 95%+. Below: `kof2k4se`, `diggerma`, `mslug2` (named before). MAME's list lacks 8 (`kizuna4p`, `mslug2t`, `mvstemp`, the `vliner` sets); `roboarmya` misses a file for MAME.
- Both pages are now per set, as MAME names them, from `tools/release/site_data.py neogeo FOLDER --match MVS.csv --aes AES.csv`. A picture that stays (Zed Blade's title, Jockey Grand Prix's credit menu on the AES) now counts as booting, as a moving one does; a blank one doesn't.

Docs: [compatibility](compatibility.md), [tests](tests.md), [roadmap](roadmap.md)

## 2026-12-04 · Docs on the template
- README rewritten to the system template (status table, playing, controls, recompiling, known gaps); roadmap added with *Remaining* in order of importance and *Done*.
- Remaining holds only the open items the docs already stated; to be redone against MAME.
- Every relative link in the README and roadmap checked to resolve to a file and heading.

Docs: [README](../README.md), [roadmap](roadmap.md)

## 2026-12-03 · FM timing
- The P3 replay, redone for FM alone (ADPCM writes left out) against ymfm at MAME's fidelity (one sample every 144 clocks), compared every sample of both sides over 30 seconds of the same 15 games plus `garou`.
- Before:
- `fatfury1` fell to 0.82 within 5 seconds.
- Comparing each operator's envelope state, attenuation and phase found the first difference in each game, four in all, every one in the operator shared with the Genesis and the CPS-1's YM2151 (`core/audio/fm.c`, `opn.c`).
- An attack rate that reaches 62 or 63 after key-on (a frequency written after the key) no longer jumps to full volume: only key-on does that, and the attack then holds (ymfm, after Nuked).
- The key is latched and taken at the next sample, so an off and on between two samples leaves the note playing, as on the chip.
- Envelope rates 2 to 7 step in ymfm's pattern rather than rate % 4's, and rates 0 and 1 not at all.
- The LFO counter restarts at 2 after each step, so its first step after it is turned on comes 2 samples later.
- On the YM2610 each carrier is halved before the channel's sum, not the sum after it.
- After: all 16 games match ymfm in every FM sample on both sides.
- `ym2610_test`'s program matches it too, and its hash and `md_tests`' YM2612 hash were updated.
- Streets of Rage 2 (Genesis) boots and Final Fight (CPS-1) runs 900 frames.
- Save states of the three systems take a new version.

Docs: [Running](../README.md#playing)

## 2026-12-02 · Speed
- Sprites are drawn 16 pixels at a time from a table (4 C ROM bytes to 8 pens) instead of a ROM lookup per pixel; the DAC's colour levels are worked out once instead of on every palette write; the fix layer masks its ROM address when the size is a power of two instead of dividing.
- The YM2610 no longer runs the OPN's channels 1 and 4, which it does not have, and an FM operator whose attenuation leaves nothing (832 or more) returns 0 at once.
- All 285 sets of the folder ran 2000 frames with a coin at 600 on `main` and on this change: the 280 that run give the same frame and the same sound sample after every one (hashed); the other 5 do not run on either.
- The median set runs 1.31 times as fast (1.03 to 1.74).
- Recompiled `mslug`, `garou`, `lastblad` and `blazstar` went from 13 to 14 times real time to 17 to 20 (MAME 0.289 `-bench`:
- 15 to 17).
- The FM change is in the operator shared with the Genesis:
- 16 Genesis games give the same sound and picture for 3,000 frames.
- Hand-written SIMD kernels (SSE4.1, AVX2) were tried as well and added only 3 to 10%, so they are left out.

Docs: [Status](../README.md#status)

## 2026-11-30 · AES P5
- The AES is in the root README's systems table, `docs/roadmap.md`, the release kit's `dist/README.txt` (how to run as an AES, `aes.zip`, `aes.card`, AES-only builds), the release notes' program table and the site's `systems.json` ("Neo Geo MVS / AES").
- `test_release_docs`, `test_docs_facts`, `test_site_build` and `test_site_data` pass.
- The site's game list stays the MVS one; the AES list is `docs/compatibility-aes.md`.

Docs: [Status](../README.md#status)

## 2026-11-30 · AES P4
- `-DROMS=mslug.zip` (MSVC, `EMBED_ROM` and `AUTO_HINTS` on) built `mslug.exe` with the AES default BIOS beside the set, 0.2 MB more.
- With `mode = aes` in its `neogeo.ini` and no ZIP, the window showed the AES boot screen, exited cleanly and wrote `aes.card` beside the program, and no `mslug.nv`.
- `mslug_headless` passed lockstep in AES mode with a memory card (`NEOGEO_MODE=aes NEOGEO_CARD`, 3000 frames, 83% of clocks in generated code) and still in MVS mode.
- The generated code is the same for both modes, as it is made from the cartridge's program ROM.
- A build without `aes.zip` beside the set embeds no AES BIOS, and `mode = aes` then stops with a message.
- No build option was added.
- `neogeo_machine_test` passes under gcc and MSVC.
- A folder with only `mslug.zip` and `aes.zip` also built: the build's run went in AES mode, and the built-in set has the MVS BIOS regions empty and the AES BIOS.
- With `mode = aes`, `mslug.exe` showed the AES boot screen with the title "Metal Slug - Super Vehicle-001 (mslug - AES)", and `mslug_headless` passed lockstep in AES mode.
- The message an AES-only program gives in MVS mode was not tried in the window.

Docs: [Recompiling](../README.md#recompiling)

## 2026-11-30 · AES P3
- MAME 0.289's `aes` driver (the cartridge from its `neogeo` software list, no memory card) took a snapshot of frame 1184 of each set in the list, through `tools/arcade/neogeo_mame_snap.lua`.
- `tools/arcade/neogeo_boot.py --aes` compared ours.
- 274 of our sets are in the list;
- MAME could not run `roboarmya` (missing files).
- The first run matched 253 frames pixel for pixel.
- Work RAM at frame 1184 against MAME's (Lua) showed that the BIOS saw no joysticks.
- MAME's AES joystick holds bit 7 low while bit 2 of its controller select output is set (0x380001, P1 bits 0-2, P2 bits 3-5), and the BIOS looks for that; that is now done, and `neogeo_machine_test` checks it.
- After it, 254 of the 270 comparable sets match.
- Of the other 16, `ct2k3sa`, `ct2k3sp`, `cthd2003`, `kf10thep`, `kf2k5uni`, `kof10th`, `marukodq`, `pnyaa`, `pnyaaa` and `stakwindev` differ by 29-103 pixels, and `jockeygpa` by 15.
- In `ct2k3sa` that is a random pick: the game's generator mixes in the video line counter and a call counter, and ours ends one call ahead (work RAM 0x10008d 0x95 against 0x94).
- The 68000 is already a few instructions apart from MAME's at the end of the first frames, during the BIOS boot; not traced further.
- `pbobbl2n`, `mslug2`, `kof2k4se`, `kof95` and `diggerma` differ more;
- `pbobbl2n` and `kof2k4se` differ on MVS too.
- MVS frames are unchanged.

Docs: [AES compatibility](compatibility-aes.md)

## 2026-11-30 · AES P2
- The memory card follows MAME 0.289's `ng_memcard` and `memcard_r`/`memcard_w`.
- It holds 2 KiB at 0x800000-0xbfffff, on the upper byte strobe.
- Reads return `0xff00 | byte` with the latch's register select on, else `0xffff`.
- Writes need lock 1 off and unlock 2 on.
- Each access takes 2 wait clocks.
- Bits 12-14 of 0x380000 are 0 with a card in.
- `neogeo_machine_test` checks each rule on an AES machine under gcc and MSVC, and that the AES has no backup RAM.
- In use, `mslug` (AES, blank card) read the card twice when a game began (Start, then A) and wrote nothing.
- A blank card is unformatted.
- MAME's `aes` with a new card also leaves it blank through the attract mode, and our runs read nothing there either.
- The window in AES mode wrote `aes.card` (2 KiB).
- Formatting a card and a game saving to it were not reached: the BIOS card manager was not found.
- The MVS has no card here.
- MAME also gives it a slot, left out to keep its frames as they are.

Docs: [Running](../README.md#playing)

## 2026-11-30 · AES P1
- The AES differences follow MAME 0.289's `aes_state`.
- Bit 15 of 0x380000 is 0.
- 0x320000 has no coin or calendar bits.
- There is no test button, watchdog or backup RAM.
- The fix layer and the Z80 always use the cartridge, as the `aes` set has no `sfix` or `sm1`.
- With `NEOGEO_MODE=aes` (gcc), 275 of 282 game sets showed boot progress at frame 1184.
- The three with undumped chips fail as on MVS, and `mvstemp` shows no picture.
- `jockeygp` and `jockeygpa` (MVS-only betting games) wait on their credit screen, and `zedblade` on its title.
- `mslug` showed the AES boot screen, then "PUSH START!" with "CREDITS 04" and no coin prompt.
- The window ran `mslug` with `mode = aes` and `bios = japan` from `mslug.zip` and `aes.zip` alone, and wrote no `SET.nv`.
- MVS frames of `mslug`, `kof98`, `garou`, `samsho2` and `pbobblen` at 1200 are unchanged.
- Not compared with MAME's `aes` driver yet (#117 P3).

Docs: [Running](../README.md#playing)

## 2026-11-29 · P10
- A root build with default settings (MSVC) built `retrocast`, `neogeo_headless` and `neogeorecomp`.
- `retrocast mslug.zip` opened the set as Neo Geo, and `ssf2.zip` still opened as CPS-2.
- The release kit check recompiles a two-vector code image with `neogeorecomp`, which made 4 blocks.
- `tools/release/site_data.py neogeo` probed all 282 game sets (278 boot, 4 do not: the three undumped and `mvstemp`) and groups them under 161 parents.
- `test_release_docs`, `test_docs_facts`, `test_build_contract`, `test_ci_systems`, `test_site_data` and `test_site_build` pass.

Docs: [Status](../README.md#status)

## 2026-11-29 · P9
- With `-DROMS=mslug.zip` (MSVC, `EMBED_ROM` and `AUTO_HINTS` on), the build made `mslug.exe` (34.5 MB, the set built in) and `mslug_headless`.
- Run with no argument, the window showed the attract screens, exited cleanly and wrote `mslug.nv` and `mslug.misses` beside the program.
- The next build read the misses and grew the generated code from 6570 to 6669 blocks.
- The rebuilt `mslug_headless` passed lockstep for 2000 frames.
- With `EMBED_ROM` and `AUTO_HINTS` off and `SYSTEMS=cps2;neogeo`, `retrocast`, `kof2003.exe` and `kof2003_headless` built.
- `kof2003.exe` ran its ZIP and, with no argument, exited with the usage message.
- `test_build_contract`, `test_detect` and the Neo Geo tests pass.

Docs: [Recompiling](../README.md#recompiling)

## 2026-11-29 · P8
- `neogeo_machine_test` saves a state, runs 10 frames, loads the state and runs the same 10 frames: the machine is the same byte for byte.
- A state with one byte changed is refused and leaves the machine as it was.
- `NEOGEO_STATE_AT=1500` (a coin at frame 1200, to frame 2400) replayed to the same machine in `mslug`, `kof10th`, `kof2003`, `garou`, `kof98`, `samsho2` and `fatfury2`, and in the recompiled `mslug`.
- These cover plain, PVC, SMA, kof98, ALPHA-8921 and kof10th boards, with sound, during play.
- Both compilers pass the machine test.
- F2 and F4 in the window were not tried by hand.

Docs: [Status](../README.md#status)

## 2026-11-29 · P7
- `system_detect` called all 283 game ZIPs of a full MVS folder Neo Geo, including clones that hold only their own sound or sprite chips (`kof97k`, `kof98k`, `kof98ka`, `matrimbl`).
- It rejected `neogeo.zip` and `aes.zip`, and still called `ssf2.zip` CPS-2.
- `cmake/detect_system.cmake` agreed on the sets checked (`mslug`, `kof97k`, `kof98ka`, `matrimbl`, `kof2003`, `garou`, `svc`, `kf2k3bl`, `ms5plus`, `samsho5`, `pbobblen`, `kof10th`).
- `test_detect` checks both rules on made-up ZIPs: a renamed program chip, a sound-only clone and the BIOS alone.
- `retrocast mslug.zip --frames 1500` (MSVC, `SYSTEMS=cps2;neogeo`) showed the title and attract screens in the window, exited cleanly and wrote the 64 KiB `mslug.nv`.
- Controls and sound were not checked by hand.

Docs: [Running](../README.md#playing)

## 2026-11-29 · P6
- 12 sets were recompiled with `AUTO_HINTS` (3000 traced frames, a coin at frame 1200):
- `mslug`, `kof97`, `blazstar`, `samsho5`, `pbobblen`, SMA (`kof99`, `mslug3`, `garou`, `kof2000`) and PVC (`kof2003`, `svc`, `mslug5`).
- Each then ran 3000 frames with `--diff` under MSVC and passed.
- The whole machine matched the interpreter's after every frame, except ROM pointers.
- Final frame CRCs equal the interpreter's.
- 61-89% of 68000 clocks ran in generated code.
- `mslug` also passed under gcc.
- Timing 6000 frames of `mslug` showed no speedup (gcc 7.5 s interpreted, 7.9 s recompiled).
- The 68000 is about 2.1 s of that, sound about 2.1 s, and video and loading the rest.
- Generated code makes the same bus calls as the interpreter.
- Arming `setjmp` once instead of per block also made no difference.
- `kof98` is refused with a message, as its cartridge overlays the fixed ROM.

Docs: [Recompiling](../README.md#recompiling)

## 2026-11-29 · P5 timing
- The P5 gap was five causes, found by comparing per-frame 68000 state, calendar command times and work RAM writes with MAME 0.289's (Lua taps).
- (1)
- The comparison itself:
- MAME had saved backup RAM, so its BIOS skipped the backup RAM test that ours runs on a fresh board; snapshots now use an empty NVRAM folder per set.
- MAME also sets its calendar from the host clock and games read it, so `neogeo_mame_snap.lua` records the start time and `neogeo_boot.py` gives it to `neogeo_headless` (`NEOGEO_RTC`).
- (2)
- The uPD4990A:
- TP and data out now follow MAME's timers.
- They are low until the first command, a command toggles them at once, and commands that set no rate leave a running pulse alone.
- The BIOS times itself against TP edges.
- (3)
- TP's 4096 Hz pulse ran on a period rounded to 1464 clocks, which drifted by whole toggles in a few seconds and inverted the 1 Hz pulse that followed; toggles are now counted exactly.
- (4)
- Frames ran from line 0, MAME's from vblank (line 240) from power-on, which put our vblank interrupt 24 lines off in CPU time.
- (5)
- The watchdog reset waited for the end of a line, up to 768 clocks late, and that shifted the calendar's phase after games reset themselves; it now resets at the instruction.
- A sprite rendering bug also showed up: tile codes past the sprite ROM drew nothing, but MAME wraps them at the ROM size rounded up to a power of two (`aof`, `crsword`, `lresort`, `ncombat`, `maglord`).
- Result:
- 269 of 278 booting sets match MAME's frame 1184 pixel for pixel, up from 27.
- `pbobbl2n` drifts by two frames during its attract demo (from about frame 740); not yet traced.
- All Neo Geo tests pass under gcc and MSVC.

Docs: [Compatibility](compatibility.md)

## 2026-11-29 · P5
- `tools/arcade/neogeo_boot.py` ran all 282 game sets for 1184 frames (20 emulated seconds) with gcc's `neogeo_headless`.
- MAME 0.289 took a snapshot of each set at frame 1184 through `tools/arcade/neogeo_mame_snap.lua`.
- 278 sets showed boot progress.
- 3 stop at loading on chips MAME lists as undumped (`dragonsh`, `lbowling`, `trally`).
- `mvstemp` stays black, and MAME marks it not working.
- 27 last frames match MAME pixel for pixel.
- The others show the right screens late.
- In `mslug`, MAME's first BIOS picture (frame 60) appears at our frame 92, and its frame 1184 at ours 1200.
- `samsho2` lags 62 frames and `fatfury2` over 200, so the 68000 or bus timing differs from MAME during boot and in games.
- `test_neogeo_boot` checks the PNG and PPM readers.

Docs: [Compatibility](compatibility.md)

## 2026-11-29 · P4
- All 93 protected and encrypted sets ran 20 emulated seconds from power-on, as in P2, and all reached changing title or attract screens.
- MAME 0.289's own build then took a snapshot of each set at frame 1200 for comparison.
- 11 matched pixel for pixel:
- `bakatono`, `bangbead`, `ganryu`, `kf10thep`, `kf2k5uni`, `kof97oro`, `kog`, `ms4plus`, `pnyaa`, `pnyaaa`, `zupapa`.
- The others showed the same correctly decrypted sprites, fix layer and colours, at a different point in their attract sequences.
- Plain sets drift the same way (`mslug` and `samsho2` differ from MAME at frame 1200, `kof97` matches), so the gap is the machine's timing, not the cartridges.
- Byte order:
- MAME holds the 68000 ROM as little-endian words, so its raw byte i is byte i ^ 1 here.
- A first port that read `BYTE_XOR_LE` as a swap broke the PVC sets until it was corrected.
- The 186 plain sets gave the same frame CRCs as in P2.
- `neogeo_cart_test` runs every board's decryption on generated data and pins the hashes.
- It also checks the SMA, PVC, kof98 and ALPHA-8921 bus behaviour. gcc and MSVC give the same hashes.

Docs: [Running](../README.md#playing)

## 2026-11-29 · P3
- Each game's YM2610 writes (`NEOGEO_YMLOG`, 30 emulated seconds) were replayed through MAME 0.289's ymfm at its 144-clock rate and through `ym2610.c`, over the same ROMs.
- The two were compared second by second, separately for FM+ADPCM left, right and the SSG.
- ADPCM-A, ADPCM-B and the SSG matched sample for sample; isolating each part in the logs confirmed it.
- Nine of 15 games matched to a correlation of at least 0.999 throughout:
- `mslug`, `nam1975`, `magdrop2`, `lastblad`, `sonicwi2`, `wh2`, `ncombat`, `blazstar`, `pulstar`.
- The other six had FM moments below 0.999:
- `kof95` 0.978, `samsho2` 0.987, `tophuntr` 0.987, `viewpoin` 0.874, `aof2` 0.817 and `fatfury1` 0.674.
- Isolated, their channels diverge at key-on and in feedback patches, where a one-sample timing difference changes the waveform.
- FM is not bit-exact with ymfm.
- The comparison found three bugs.
- ADPCM-B now uses ymfm's nibble buffer.
- The SSG clocks in ymfm's 5-then-4 order.
- In the shared OPN core, vibrato uses the chip's PM table, and tremolo holds its deepest level while the LFO is off.
- The core change also applies to the Genesis:
- Streets of Rage 2's 900-frame WAV is unchanged, and the `md_tests` LFO golden hash was updated.
- `ym2610_test` pins a register program that the same replay matched in ADPCM and SSG, with FM at 0.9999.
- All 279 sets boot exactly as in P2.

Docs: [Running](../README.md#playing)

## 2026-11-29 · P2
- The 279 complete game sets ran 20 emulated seconds each from power-on with the default `euro` BIOS.
- 184 of the 186 plain (`neobase`) cartridges showed changing title or attract screens.
- A 50-second look at `ssideki3` showed its logo, rankings, title and attract demo.
- `mvstemp` stays black;
- MAME marks it not working.
- 45 of 93 protected or encrypted sets also moved; the others show the BIOS crosshatch (P4).
- Coin and Start began games in `mslug`, `kof95` and `samsho2`.
- The BIOS boot shows about 4 seconds of VRAM garbage, then waits on the calendar's TP pulse before the eye-catcher.
- MSVC and gcc builds gave the same `mslug` frame CRC.
- No MAME executable was available, so frames were checked by eye, not against MAME.
- `neogeo_machine_test` checks IRQ3, the vblank interrupt count, the watchdog, the palette and the fix layer.

Docs: [Running](../README.md#playing)

## 2026-11-29 · P1
- The table generated from MAME 0.289 `snk/neogeo.cpp` holds 289 sets.
- Regenerating the CPS-2 table with the shared generator reproduced the same 324 sets, regions and chips.
- On a 285-ZIP MVS folder, the audit (also with `--verify`) found 286 sets complete and both BIOS sets complete (31 MVS and 14 AES options).
- The 3 incomplete sets (`lbowling`, `trally`, `dragonsh`) each need a chip MAME lists as undumped.
- The C loader loaded all 286 complete sets and refused the 3 incomplete ones with the same reason.
- `mslug`'s program ROM, loaded through `ROM_CONTINUE`, starts with the 68000 stack pointer `0010F300`.
- `romset_test` covers the 32-bit wirings, fills, copies and BIOS options.

Docs: [Loader](../README.md#loading-a-set), [audit](../README.md#auditing-a-folder)

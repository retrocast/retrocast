# CPS-2 verification log

What was checked, how, and the result. Newest first.

## 2026-12-21 · The generated C in parts: sfa and ddtod build
- `cps2recomp` writes the blocks into 64 files by address (64 KB of program each, `NAME_cps2_NN.c`); the lookup stays in `NAME_cps2.c`. A part is rewritten only when it changes. And a block stops at 1,000 instructions (shared 68000 recompiler): ddtod had one block of 1.7 million lines, data at $38EEE4 decoded as one straight run, that ran MSVC out of heap even in its own file.
- MSVC, -j 4: 19xx, ddtod, sfa build (before: ddtod and sfa out of heap). Lockstep passed to frame 3000 (`CPS2_PLAY=fight`): 19xx, ddtod, sfa, about 97–98% of clocks native.
- One line added to ddtod's misses: the rebuild took 5 s and rewrote 2 files (`ddtod_cps2.c` and `ddtod_cps2_00.c`); before, all 67 MB was recompiled.

## 2026-12-21 · Recompiled games keep lockstep again
- `--diff` on real games failed in every set at clock 16417 (PC 000db4 against 000db2): the 68000's clock (0.7375 × 16 MHz since 2026-12-09, in v0.12.0) was scaled once per recompiled block but once per instruction in the interpreter, with one remainder shared by both. `cps2_clock_scale` now scales after each recompiled instruction, keeping its remainder in the machine; save states go to version 3.
- After: 19xx, avsp, spf2t, ssf2, vsav, xmcota pass lockstep to frame 3000 (`CPS2_PLAY=fight`, about 97–99% of clocks native). The interpreter's frame hashes for ssf2 and 19xx at 300,000,000 clocks are unchanged.
- The recompiler's rule now runs from the build folder: Visual Studio wrote `cps2recomp.exe` as a bare name, which a shell with `NoDefaultCurrentDirectoryInExePath` refuses.
- Not built: sfa and ddtod. Their generated C (256 MB and 68 MB) runs MSVC out of heap.
- ctest (2600 and CPS-2) 8/8; `tests/cps2` OK.
- `tests/cps2/test_recomp.py` (new) runs 19xx and xmcota in lockstep to frame 3000, skipped without the sets (CI): passed 5 times of 6; the first run failed and its output was not kept.

## 2026-12-09 · The MAME sweep; the 68000's clock
- `tools/reference/cps2_mame_sweep.py` (the CPS-1 sweep with CPS-2's driver and runner) runs MAME 0.289 and `cps2_headless` on each of `cps2.cpp`'s 324 sets to frames 600 and 1800, 8 at a time; a vertical game's picture is turned to MAME's before the compare.
- First run: frame 600 192 of 277 at 99.9%+, frame 1800 only 50. Games ran the same until about frame 1,000 and then drifted apart (xmvsf, xmcota, cybots: attract screens out of step).
- Cause: MAME runs the 68000 at 0.7375 of the 16 MHz clock (11.8 MHz, for RAM wait states it doesn't emulate; its notes measure 11.8 on the hardware). Ours ran it at 16. `machine.c` now scales the 68000's cycles the same way, the `cpu_speed` setting on top; video and sound keep the 16 MHz time.
- After, with the folder completed (43 sets added, each verified by MAME): frame 600 323 of 323 at 99.9%+; frame 1800 302 at 99.9%+, 307 at 99%+ and 95%+; gigawing and its clones 99.2% (MAME's notes: its sprites a frame out). xmvsf, xmcota and cybots 100% at 600, 1000, 1400 and 1800. Lowest: the ddtod sets 93-95% and ssf2tbd, ssf2ud, ssf2xjr1d 81-86% at 1800, the same screens a few frames apart.
- Not compared: gigaman2 (MCU undumped). mmancp2u, mmancp2ur1 and mmancp2ur2 take chips from their parent, the CPS-1 `megaman.zip`, which stays in the folder: 100% at both frames.
- The ROM folder tidied: 7 MAME `.eeprom` files, and 14 zips under old MAME names moved out; 10 of them copied back under the current names (gigawinga, ecofghtra, ssf2xjr1d...), each verified by MAME.
- `tests/cps2` OK. Not checked: the window by hand with the slower 68000, the recompiled builds.

Docs: [compatibility](compatibility.md), [tests](tests.md), [roadmap](roadmap.md)

## 2026-12-04 · Docs on the template
- README rewritten to the system template (status table, playing, controls, recompiling, known gaps); roadmap added with *Remaining* in order of importance and *Done*.
- Remaining holds only the open items the docs already stated; to be redone against MAME.
- Every relative link in the README and roadmap checked to resolve to a file and heading.

Docs: [README](../README.md), [roadmap](roadmap.md)

## 2026-12-02 · Speed
- The scroll layers are drawn a tile row at a time (4 plane bytes to 8 pens through a table) instead of working out each pixel's tile; objects are sorted onto their lines once per render call instead of scanning all 1024 on every line; colours come from a table of all 65,536 palette words.
- Q-Sound's filter runs in two straight passes over its delay line, and silent voices are not mixed.
- All 287 sets of the folder ran 600 frames and the coin-and-fight script (`CPS2_PLAY=fight`) on `main` and on this change: the 270 that run give the same frame after every render and the same sound sample after every sample (hashed); the other 17 do not run on either.
- The median set runs 2.83 times as fast (2.43 to 3.51).
- Recompiled `ssf2t`, `sfa3`, `mvsc`, `19xx` and `progear` went from 5 to 6 times real time to 16 to 20 (MAME 0.289 `-bench`:
- 21 to 25); drawing takes 7 to 11 times less time, sound about 1.8 times less.
- The CPUs are now most of what is left.
- `dino`, `punisher`, `wof`, `slammast` and `mbombrd` (CPS-1, Q-Sound) give the same sound for 3,000 frames.
- Hand-written SIMD kernels (SSE4.1, AVX2) were tried as well and added only 3 to 10%, so they are left out.

Docs: [Status](../README.md#status)

## 2026-11-28 · Window and site
- The combined SDL build detected `ssf2.zip`, ran 120 frames, and wrote a 128-byte EEPROM file.
- The compatibility asset contains 44 thumbnails and results for all 324 sets.

Docs: [Frontend and site](https://github.com/retrocast/retrocast/pull/96)

## 2026-11-28 · P6
- Regenerating from MAME 0.289 reported no changes.
- A controlled CRC change reported the affected set and region.
- The staged Windows release runner passed the 10-second boot probe for `ssf2`.

Docs: [Scheduled MAME check](../../../.github/workflows/mame-cps2.yml)

## 2026-11-28 · P5
- Interpreter lockstep passed from reset into scripted gameplay for `ssf2`, `ssf2u`, and `ssf2ud`.
- Compared machine state every 16 scanlines and at input boundaries.
- Native 68000 clock coverage was 98.75%, 98.76%, and 89.38%, respectively.
- The keyless `gigaman2` bootleg remains blocked by its undumped MCU.

Docs: [Recompiler workflow](../README.md#recompiling)

## 2026-11-28 · P4
- The bounded headless probe requires changing, non-uniform video and a running 68000.

Docs: [Compatibility list](compatibility.md)

## 2026-11-28 · P3
- Both sets produced stereo gameplay output.
- The first 756 `ssf2` QSound bus writes matched MAME 0.289.
- First audible output was within 5 ms.
- Later writes diverged and the captures used different rates.

Docs: [QSound](https://github.com/retrocast/retrocast/pull/92)

## 2026-11-28 · P2
- `ssf2` and `ssf2u` reached a playable round using scripted controls.
- One title-sequence frame per set matched MAME 0.289 after alignment.
- Continuous frame comparison remains open.

Docs: [Machine and video](https://github.com/retrocast/retrocast/pull/91)

## 2026-11-28 · P1
- MAME 0.289 opcode hashes matched for `ssf2` and `ssf2u`.
- The C loader assembled 323 catalog sets.
- Region CRCs matched the provisional loader for `ssf2`, `ssf2u`, `progear`, and `vsav2`.

Docs: [Decryptor](https://github.com/retrocast/retrocast/pull/89), [loader](https://github.com/retrocast/retrocast/pull/90)

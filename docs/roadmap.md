# Roadmap

Order rule: **build the reference before the thing it checks.** For each
system the interpreter and its test harness come before the recompiler, so
the recompiler is never judged against itself. Each milestone has an exit
test; it is "done" only when that test passes in CI.

| System | Milestones | State |
|---|---|---|
| NES and Famicom Disk System | [M0-M11, speed passes](../systems/nes/docs/roadmap.md) | done (a few test ROMs and boards open) |
| Game Boy and Game Boy Color | [G1-G6](../systems/gb/docs/roadmap.md) | done (timing tests and RAM code open) |
| Sega Genesis / Mega Drive | [C1-C2 (CPUs), D1-D5](../systems/genesis/docs/roadmap.md) | done (public test ROMs and a console recording open) |
| Atari 2600 | [A1-A6](../systems/atari2600/docs/roadmap.md) | done (cartridge schemes, TIA quirks and test ROMs open) |
| Master System / Mark III | [S1-S3](../systems/mastersystem/docs/roadmap.md) | done (public test ROMs open) |
| Game Gear | a mode of the Master System ([S4](../systems/mastersystem/docs/roadmap.md)) | done (stereo open) |
| Capcom Play System I | [P1-P8](../systems/cps1/docs/roadmap.md) | P1-P8 done (zips; the machine, picture and sound; `retrocast`; 214 sets; recompiled) |
| Capcom Play System II | [P1–P6](../systems/cps2/docs/roadmap.md) | P1–P6 done, with SDL gameplay, save states, 323 of 324 game sets booting (all 323 match MAME at frame 600), and 68000 recompilation. |
| Neo Geo MVS | [P1–P10](../systems/neogeo/docs/roadmap.md) | P1–P10 done: the window, save states, 278 of 282 game sets booting, the protected cartridges and 68000 recompilation. |
| Neo Geo AES | [P1–P5](../systems/neogeo/docs/roadmap.md) | P1–P5 done: the AES board and BIOS (`mode = aes`), the memory card, 265 of 270 comparable sets matching MAME's `aes` at frame 1800, and recompiled and built-in programs on the AES. |
| PC Engine / TurboGrafx-16 | [P1–P10](../systems/pce/docs/roadmap.md) | P1–P8 done: the HuC6280 interpreter passes SingleStepTests huc6280 (640,000 tests, cycle by cycle); the machine (VDC, VCE, timer, interrupts, pad, the 384 KB and Street Fighter II mappings) compared with MAME at frame 1200 on all 411 HuCards of the No-Intro set: 329 pixel for pixel, 407 at least 95% (398 counting only the pixels not black in both); the PSG matches MAME's on its own writes; the recompiler, all 411 in lockstep with the interpreter without a difference; the window, with four pads, backup RAM saves and the detector; save states, saved, loaded and run on in all 411; the build contract (`ROMS`, `AUTO_HINTS`, `EMBED_ROM`, `FRONTEND`); in the default `SYSTEMS`, the release kit and the site. Not yet: SuperGrafx (P9) and CD-ROM² (P10). |
| Window menu | [P1–P5](https://github.com/retrocast/retrocast/issues/128) | P1–P5 done: Esc or Select+Start pauses the game; states, reset, quit and every system's settings in tabs, written to the `.ini` at once, in `retrocast` and recompiled games. |
| Atari 7800 and 5200 | [P1–P8](https://github.com/retrocast/retrocast/issues/71) | P1–P8 done: MARIA, ANTIC and GTIA, POKEY, the cartridge boards (121 of 124 7800 cartridges and 180 of 181 5200 ones show a picture), the recompiler (every cartridge in lockstep with the interpreter without a difference), the window, save states, the build contract; in the default `SYSTEMS`, the release kit and the site. |
| SG-1000 / ColecoVision | [P1–P8](../systems/sg1000/docs/roadmap.md) | P1, P2 and P4–P8 done: the SG-1000 with its cartridges' RAM, the TMS9918A and the SN76489 shared in `core/`, checked against Emulicious; the ColecoVision with its BIOS, checked against Gearcoleco; the recompiler, checked in lockstep with the interpreter; `retrocast` plays both, with save states; `ROMS` builds their games; in the default `SYSTEMS`, the release kit and the site. |
| MSX1 | [P3–P8](../systems/msx/docs/roadmap.md) | P3–P8 done: C-BIOS, the AY-3-8910 and five mappers, checked against openMSX, and ZEXALL passing; the recompiler, checked in lockstep with the interpreter; `retrocast` plays it, with save states; `ROMS` builds its games; in the default `SYSTEMS`, the release kit and the site. |
| Super Nintendo / Super Famicom | [P1–P9](../systems/snes/docs/roadmap.md) | P1–P4 and P6–P9 done: the 65816 and SPC700 pass SingleStepTests; the S-DSP, PPU, DMA/HDMA and LoROM/HiROM maps, compared with bsnes on the whole library (2,194 of 2,363 titles boot); the recompiler, checked in lockstep with the interpreter; `retrocast` plays it, with save states; `ROMS` builds its games; in the default `SYSTEMS`, the release kit and the site. P5 (coprocessors): DSP-1 done; Super FX, SA-1, Cx4 and the rest open. |
| Next systems | [Systems roadmap](https://github.com/retrocast/retrocast/issues/76) | Sega 32X, Mega CD and CPS-3 (SH-2) after the Super Nintendo |

A new system follows the same steps: CPU templates and interpreter
against independent tests, the system and its test ROMs, the window
program behind `core/frontend/system.h`, then the recompiler and the
lockstep diff. Code moves to `core/` when a second system needs it.
CPUs live in `cpu/<name>/`, one folder per CPU, shared by every system
with that CPU (the list: [cpu/README.md](../cpu/README.md)).

## Later
- **One program for every system: done for playing.** `retrocast` plays a
  game of any system, picked from the file's bytes (`core/detect.h`,
  `--system` to override); it replaced the `nes`, `gb`, `genesis` and
  `atari2600` window programs (one copy of SDL3 instead of four). The
  headless programs stay one per system: SDL-free, and the tests and CI
  run them.
- **One recompiler** (`retrocast-recomp` in place of `nesrecomp`,
  `gbrecomp`, `genesisrecomp`, `atari2600recomp`, `smsrecomp`, `cps1recomp`, `cps2recomp`, `neogeorecomp`, `pcerecomp`): open. The existing tools
  share names (`fnv1a`, `explore`, `emit_program`, `Region`, ...) and the
  6502's templates are unprefixed (`Op`, `OPS`, `body`): each recompiler
  needs its names made static or prefixed, then one `main` picks the
  system as `retrocast` does. They are build-time tools, one per system
  in the release, so this saves little.

## Stretch
- JIT for code in RAM or found at run time. With play-to-recompile and auto
  hints, ROM code is above 99.9% recompiled in the test games and FDS RAM
  code is recompiled per disk file, so a JIT has little left to gain.
- Analysis build: symbols per block for IDA/Ghidra, with a write-up.
- Hand-written x86-64 backend, checked against the C backend with `--diff`.

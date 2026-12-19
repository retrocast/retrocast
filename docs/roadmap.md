# Roadmap

Order rule: **build the reference before the thing it checks.** For each
system the interpreter and its test harness come before the recompiler, so
the recompiler is never judged against itself. Each milestone has an exit
test; it is "done" only when that test passes in CI. Results go in the
verification logs, not here.

## Systems

Every system below plays in `retrocast`, has save states, can be
recompiled, and is in the default build, the release kit and the site.
What is left for each is in its own roadmap.

| System | Roadmap | Largest open items |
|---|---|---|
| NES and Famicom Disk System | [NES](../systems/nes/docs/roadmap.md) | the last licensed board (555), NMI timing against Mesen2, two test ROMs |
| Game Boy and Game Boy Color | [Game Boy](../systems/gb/docs/roadmap.md) | DMA and sprite timing, the link cable, Super Game Boy features |
| Sega Genesis / Mega Drive | [Genesis](../systems/genesis/docs/roadmap.md) | public test ROMs, a sound reference, Mode 4 |
| Master System, Game Gear | [Master System](../systems/mastersystem/docs/roadmap.md) | a few games blank after the BIOS, public test ROMs, the FM sound unit |
| PC Engine / TurboGrafx-16 | [PC Engine](../systems/pce/docs/roadmap.md) | the games furthest from Mednafen, CD-ROM², the mouse |
| Atari 2600 | [Atari 2600](../systems/atari2600/docs/roadmap.md) | RAM drift from Stella, DPC+ and CDF |
| Atari 7800 | [Atari 7800](../systems/atari7800/docs/roadmap.md) | RAM drift from A7800, the light gun, banked-RAM boards |
| Atari 5200 | [Atari 5200](../systems/atari5200/docs/roadmap.md) | CPU timing against Altirra, the trackball |
| SG-1000 / SC-3000, ColecoVision | [SG-1000](../systems/sg1000/docs/roadmap.md) | VRAM access timing, the interrupt's place in the line, the MegaCart |
| MSX | [MSX](../systems/msx/docs/roadmap.md) | the whole keyboard, other special mappers, MSX2 |
| Super Nintendo / Super Famicom | [Super Nintendo](../systems/snes/docs/roadmap.md) | Super FX, SA-1 and the other coprocessors |
| CPS-1 (arcade) | [CPS-1](../systems/cps1/docs/roadmap.md) | the SF2 bootlegs, the Q-Sound DSP |
| CPS-2 (arcade) | [CPS-2](../systems/cps2/docs/roadmap.md) | late drift in a few sets |
| Neo Geo MVS and AES | [Neo Geo](../systems/neogeo/docs/roadmap.md) | a few sets drifting from MAME, the AES sets that don't match, special inputs |

A new system follows the same steps: CPU templates and interpreter
against independent tests, the system and its test ROMs, the window
program behind `core/frontend/system.h`, then the recompiler and the
lockstep diff. Code moves to `core/` when a second system needs it.
CPUs live in `cpu/<name>/`, one folder per CPU, shared by every system
with that CPU (the list: [cpu/README.md](../cpu/README.md)).

## Before v1

| # | Item | Why |
|---|---|---|
| 1 | **Shaders** (done): a GPU output stage in the window with our own shaders, chosen per system in the menu and `retrocast.ini`: none (today's look), sharp bilinear, CRT (scanlines and a mask), LCD grid (Game Boy, Game Gear), and three CRTs ported from RetroArch (crt-lottes, crt-geom, zfast-crt) and SameBoy's OmniScale; the GPU driver selectable. The TV frame retires. Through SDL's GPU renderer, compiled ahead of time for Vulkan, Direct3D 12 and Metal and embedded, falling back to today's path when the GPU backend can't start. Only the window's picture: states, recordings, headless runs and reference checks never pass through them. | players expect display shaders from a finished emulator |
| 2 | **In a browser** (done): the page in `core/frontend/web`, on the site and in the releases. Left: the heavier systems' speed on phones measured | nothing to install: the quickest way to try retrocast |
| 3 | Cheats: to decide | a common expectation |

## Next systems

Sega 32X, Mega CD and CPS-3 (SH-2) ([systems roadmap](https://github.com/retrocast/retrocast/issues/76)).
Disc systems (Mega CD, CD-ROM²) read raw `.cue`/`.bin` and CHD images.

## Later

- **Multi-pass shaders:** a shader as a chain of passes, each drawn into
  its own texture, listed in its folder (`core/frontend/shaders/<name>/`).
  Today each shader is one pass.
- **NTSC composite shader** (after multi-pass): the blending a composite
  TV gave dithering and stripes, which many Genesis, SNES and NES games
  drew as transparency and extra colours (waterfalls, shields). On today's
  shaders they show as stripes. Ported from a license-compatible one
  (RetroArch's ntsc-adaptive or a Blargg-style filter), and checked
  against pictures of the real output.
- **One recompiler** (`retrocast-recomp` in place of the per-system
  recompilers): the existing tools share names (`fnv1a`, `explore`,
  `emit_program`, `Region`, ...) and the 6502's templates are unprefixed
  (`Op`, `OPS`, `body`), so each needs its names made static or prefixed,
  then one `main` picks the system as `retrocast` does. They are build-time
  tools, one per system in the release, so this saves little.

## Stretch

- JIT for code in RAM or found at run time. With play-to-recompile and auto
  hints, little ROM code is left to the interpreter, so a JIT has little
  left to gain.
- Analysis build: symbols per block for IDA/Ghidra, with a write-up.
- Hand-written x86-64 backend, checked against the C backend with `--diff`.

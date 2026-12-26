# Nintendo 64: the approach (#75 P1)

The N64 is the hardest fit for retrocast's pipeline: games load code into
RAM at run time, some map it through the TLB, and the picture comes from a
programmable 3D processor. This page records what was learned from the
prior art and what retrocast does instead, so the later phases follow one
plan.

## What N64Recomp does

[N64Recomp](https://github.com/N64Recomp/N64Recomp) turns each function of
an N64 binary into a C function. It is what Zelda 64: Recompiled and the
other N64 ports are built on.

- **Input is an ELF with symbols**, normally from a decompilation, plus a
  TOML file naming sections, stubs and patches. Without a decompilation,
  the per-game metadata has to be written by hand.
- **Translation is literal**: `addiu $r4, $r4, 0x20` becomes
  `ctx->r4 = ADD32(ctx->r4, 0X20);`. `jal` becomes a C call, recognised
  tail calls do too, and delay slots are handled by duplicating the slot
  instruction. A `jr` that reads a jump table becomes a `switch`.
- **Indirect calls** (`jalr`) go through `LOOKUP_FUNC(address)`. The runtime
  keeps a table of which sections are loaded where.
- **Relocatable overlays**: `lui`/`addiu` and loads and stores that carry a
  relocation are emitted with `RELOC_HI16`/`RELOC_LO16`, so one compiled
  copy runs wherever the overlay is loaded.
- **TLB-mapped code** is planned there, through recorded relocations.
- **The runtime** (N64ModernRuntime) replaces the OS: threads, audio and
  graphics are high-level. RT64 renders the display lists on the GPU.
  None of the console's hardware timing is kept.

What fits retrocast: literal translation, delay slots by duplication,
jump tables as switches, an address lookup for indirect jumps, and
relocation-aware matching of overlays.

What does not: retrocast runs any game from the ROM alone, with no
decompilation and no per-game files, and keeps the console's behaviour
(the interpreter is the oracle, and recompiled code is checked against it
in lockstep). So code discovery comes from tracing, as on every other
system, and the machine stays a machine, not a replaced OS.

## What retrocast does

### Code: traced, compiled by what was loaded, checked at the door

N64 code runs from RDRAM (after boot, from SP DMEM and cartridge ROM). The
same address holds different code as overlays come and go, so an address
alone does not name the code.

- **The trace** (`--misses`): when the interpreter runs code that is not
  recompiled, it follows that code's branches within its 4 KB page and
  records the words found, as RAM holds them then. Pieces that share words
  are joined into a **region**, about a function. The same address may be
  in several regions (overlays). A trace holds the game's code: like an
  embedded ROM, it must not be shared.
- **The recompiler** (`n64recomp`) writes a C function per region, with an
  entry at every instruction. It reads only traces, not the ROM, whose
  code is often compressed.
- **The door check**: every page of RDRAM has a counter, raised by CPU
  stores, by PI, SI and SP DMA and by the RDP. The dispatcher remembers
  which region an address led to; when the page's counter has moved it
  compares the region's words with RDRAM again. A mismatch runs the
  interpreter, and the miss feeds the next build. A wrong guess costs
  speed, never correctness: the same rule as banks on the other systems.
- **Only the common case is compiled**: a load or store of cached RDRAM, an
  addition that does not overflow, an FPU operation with the FPU on.
  Anything else (a register of the RCP, CACHE, COP0, a trap) leaves before the
  instruction and the interpreter runs it, so its rules exist once.
- **Time**: a stretch of code runs only if its cycles fit before the next
  event, and pays them at its start; the rest is interpreted up to the
  event. So both reach every event at the same instruction.
- **The caches**: a stretch lies within one line of the code cache, and runs
  only while the line is there with the same words as RDRAM. A line that
  either cache misses is filled by the interpreter's own functions, if the time
  it takes fits before the next event too. Filling a data line may write
  another back to RDRAM, even over the running code: the stretch goes on, as the
  code cache still has it, but no code line is filled any more once the page's
  counter has moved. A stale line is the interpreter's.
- **TLB**: mapped code (GoldenEye, Perfect Dark, Conker) is translated by
  the dispatcher first; its regions carry their virtual address. Loads and
  stores through the TLB are the interpreter's.
- **Overlays loaded at varying addresses** (Ocarina of Time's actors) give
  different words wherever their relocations land. The interpreter runs
  those, and they are listed as misses. Matching them by words with the
  relocated immediates masked, as N64Recomp's relocations do, was measured to
  gain little (roadmap; the log, 2026-12-23).
- **Indirect jumps** (`jr`, `jalr`) go through the dispatcher's lookup.
  Calls are not turned into C calls, because a game can return through a
  changed `$ra` or switch threads with `eret`. Blocks chain as on the other
  systems.

### The CPU: one set of instruction bodies

The VR4300 is MIPS III with 64-bit registers. Each instruction is a short
inline C function of the CPU and the instruction word (`vr4300_ops.h`).
The interpreter fetches the word and calls the function. Recompiled code
calls the same function with the word as a constant, so the compiler folds
the field extraction away. This is the same "written once" rule as the
templates of the other CPUs, without a switch generator: MIPS decoding is
regular enough that the fields are the template. The PC is never named in
a body; branches set the delay-slot target through the CPU struct, which
the interpreter and the blocks handle the same way.

- COP0: exceptions, Count/Compare, the TLB (32 entries), Random,
  LL/SC.
- COP1: single and double, conversions, the rounding modes, the cause and
  flag bits and unimplemented-operation exceptions, as the hardware
  traps them. The host's IEEE operations give the values and flags, in
  the console's rounding mode; the VR4300's own rules (subnormal inputs
  and results, NaN inputs, out-of-range conversions) are applied on top.
- The caches: 16 KB of code and 8 KB of data, direct mapped, chosen by the
  virtual address and known by the physical page. The data cache is written
  back, so what the RCP reads is old until the game writes it back, as on the
  console.
- Timing: one cycle per instruction at 93.75 MHz with Count at half that
  rate, plus fixed times for a cache miss, uncached RDRAM, the cartridge,
  the long arithmetic and an exception. An instruction that names the register
  the last one loaded, or the FPU's last result, waits a cycle; both words
  decide that, so recompiled code knows it when it is written, except at a
  stretch's start. It is deterministic: no host time anywhere.

### The RSP and the RDP: low level first

Games bring their own RSP microcode, and some change the common
microcodes. A high-level emulation of display lists (as RT64 does)
needs a model of every microcode and does not match the console's pixels.
So the player stays at low level. The other way is an option, for phones
and computers that are too slow: *Fast graphics*, below.

- **The RSP beside the CPU**: it runs on its own clock, at most 128 CPU
  cycles behind; an access of the CPU to the RCP catches it up first. The
  SP's DMA and the RDP's end happen at their time on that clock.
- **RSP**: an interpreter of the scalar unit and the vector unit, with the
  vector unit's accumulator, clamping and divide tables exact (n64-systemtest's
  RSP tests check them).
- **The RSP's timing** depends on the few instructions before, so each such
  pipeline state has a number, and a stretch of code remembers, for the state
  it was last entered in, its cycles and the state it leaves. The
  interpreter does the same per instruction, so both agree.
- **Recompiled microcode**: traced, joined into regions and emitted by the
  CPU's machinery, with IMEM as the page and one counter for all of it,
  raised by DMA and CPU writes. IMEM never changes inside a slice, so a
  region is checked only where the RSP enters it. A stretch of code without
  a branch pays its cycles at its start; one that does not fit into the
  slice is interpreted. Known limit: overlays that share a function's tail
  become one region that needs the words of all of them, so the shared tail
  is interpreted.
- **Recompiled in the browser** (`web/`): the page has no C compiler, so it puts the
  functions together itself, while the game runs. An instruction's code is this
  program's own compiled function for its kind (`runtime/rsp_kinds.c`), copied out of
  the page's `.wasm` with the instruction word and the machine's address as constants, and what they
  decide worked out. The interpreter runs what
  is new until no more of it has come for half a second; then the browser compiles it all beside the game.
- **RDP**: a software renderer of the RDP commands, aiming for the same
  pixels as angrylion's renderer and ParaLLEl-RDP (which matches
  angrylion), so reference pictures compare exactly. Higher resolutions, and
  the GPU's part in them, have their own [design](renderer.md).
- **The RDP's timing**: primitives are drawn late, on several threads, and
  their time depends on which pixels passed. Each keeps when it could start,
  and the times are added up in order once they are drawn; the interrupt of
  SYNC_FULL falls at the sum. The RDP takes its commands at once, though.
- **VI**: the video interface's resampling, anti-aliasing and dither
  filter, as the console outputs them.
- **Fast graphics** (`runtime/hle.c`; the setting `graphics`): the display
  lists of Fast3D, F3DEX, F3DEX2, L3DEX2, S2DEX and S2DEX2 are read as those microcodes read them, and
  a graphics card draws their triangles; the RSP is left with the sound. `hle_card`
  (`runtime/hle.h`) is what a card has to do: `web/hle_web.js` does it with WebGL 2 for the
  browser page, `gpu/hle_gpu.c` with SDL's GPU API for the window. One shader does
  all that the combiner and the blender can be set to, by numbers, so none is made
  while a game plays, which would stop a phone for a moment. The page's is GLSL, the
  window's `gpu/hle.hlsl`: a change to one belongs in the other too. A picture stays on the card
  until the CPU, a DMA or the RDP reads or writes its place in RDRAM; it is put there first.
  So are the depths it was drawn with, in the window: Ocarina of Time reads them to see whether a flame is hidden.
  A card that the browser takes away, as a phone may behind another app, is opened anew once
  it is back.
  The earlier lists use different matrix flags, geometry bits, vertex numbers and
  rectangle commands. The reader translates these before the common drawing code.
  GoldenEye packs four triangles into one command and sends the sky as RDP triangles
  in half commands. Wave Race shares Fast3D's name but has its own vertex loader.
  Fast3D 2.0H also draws Sprite2D pictures from RAM, including parts of a
  larger image and palettes supplied by the game. L3DEX 1.x draws lines where
  F3DEX draws quads. A few early tasks lack a name, so the reader checks a
  fingerprint of the first 2 KiB of code.
  They also differ in what they do at the edges. The earlier ones cut triangles at the
  view's edges, F3DEX2 at twice that distance; a corner made by such a cut gets its fog
  from its own depth, where F3DEX2 takes the mean of the two ends; and a matrix is not
  pushed when the task's stack is full. The depth image keeps fewer bits than the RDP
  compares, so triangles that lie flat are rounded as it would.
  The frontend selects fast graphics by game ID. An unrecognized task runs on the RSP.
  A task's time is estimated from its commands, vertices, triangles and pixels, so
  that the game goes on as fast. For tests both ways run beside each other, the game
  going by the accurate one (`hle_open`'s `beside`), so that their pictures are of the
  same moment.

### Boot: no PIF ROM needed

The PIF's boot ROM is not needed. retrocast copies the ROM's header and
boot code (bytes `0x000`-`0xFFF`) to SP DMEM, sets the registers the PIF
leaves (`s3`-`s7`, `sp`, the CIC seed in `s6`) and runs the game's own boot
code (IPL3) on the interpreter. The CIC type comes from a hash of the boot
code (6101, 6102/7101, 6103/7103, 6105/7105, 6106/7106 and the PAL
variants), as other emulators do. The game's boot code then checks the
ROM and loads the game. RDRAM starts set up, so IPL3 skips that part; the
time a console takes for it, 97 ms, is counted, as games depend on it.

### The cartridge and the rest of the machine

- **ROM files**: `.z64` (big-endian, the native order), `.v64` (16-bit
  swapped) and `.n64` (32-bit little-endian), told apart by the first
  word and converted on load. Zipped ROMs as on the other systems.
- **RDRAM**: 8 MB (the Expansion Pak) always; games that need 4 MB ignore
  the rest.
- **Saves**: EEPROM 4 Kbit and 16 Kbit (through the joybus), SRAM 32 KB,
  FlashRAM 128 KB. The type comes from a table of game IDs, taken as facts
  from an emulator's database (credited in `docs/sources.md`), and from
  the homebrew header's save byte.
- **Controllers**: through the PIF's joybus: standard pads, the
  Controller Pak's memory (player 1). The Rumble Pak is on the roadmap;
  the Transfer Pak, the mouse,
  the VRU and the 64DD are out of scope (roadmap, last).

### Checks

As on every system ([verification ladder](../../../docs/architecture.md)):

1. The CPU against independent test ROMs: dillonb's n64-tests (each
   reports its result in `r30`) and n64-systemtest (it prints its result
   through the ISViewer port, so a test reads it as text; project64's
   release ROMs, booted as libdragon's IPL3 boots them). n64-systemtest
   also checks the RSP and other hardware, and its failures are listed by
   name until they pass.
2. The machine against a reference frame for frame, over the library:
   ParaLLEl-N64 or Mupen64Plus-Next through `tools/reference/libretro_dump.c`
   (LLE RSP and angrylion's RDP), with ares for disputed frames.
3. The recompiled code in lockstep with the interpreter (`--diff`).

### Speed

An accurate RSP and software RDP are slow. The recompiler makes the
VR4300's part cheap and about halves the RSP's. The RDP is often
the largest cost and the reason a GPU renderer may come later. Speed comes
after the pictures match.

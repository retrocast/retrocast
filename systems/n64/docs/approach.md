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

- **The trace** (`AUTO_HINTS`, `--misses`) records each executed block: its
  virtual and physical address and its instruction words.
- **The recompiler** compiles those blocks from the recorded words, keyed
  by physical address. Each block carries a hash of its words.
- **The door check**: RDRAM is split into 4 KB pages, each with a
  generation number. CPU stores, PI, SI and SP DMA into a page bump its
  number. When the dispatcher picks a block, it compares the block's
  remembered generation; on a change it compares the words in RDRAM with
  the block's (once per change, not per run). A mismatch runs the
  interpreter, and the miss feeds the next build. A wrong guess costs
  speed, never correctness: the same rule as banks on the other systems.
- **Code that changes itself**: a block that stores into its own page
  returns after the store if the page's generation changed, as blocks
  return after a bank switch elsewhere.
- **TLB**: the dispatcher translates the PC first, so mapped code
  (GoldenEye, Perfect Dark, Conker) is found by physical address. Loads and
  stores translate through the same TLB code in both the interpreter and
  the recompiled blocks.
- **Overlays loaded at varying addresses** (Ocarina of Time's actors) give
  different words wherever their relocations land. The first version
  interprets those and lists them as misses. If coverage is poor, a later
  step matches them by words with the relocated immediates masked, as
  N64Recomp's relocations do (roadmap).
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
- Timing: one cycle per instruction at 93.75 MHz with Count at half that
  rate, plus fixed stalls for RDRAM, cartridge and register access. It is
  deterministic: no host time anywhere.

### The RSP and the RDP: low level first

Games bring their own RSP microcode, and some change the common
microcodes. A high-level emulation of display lists (as RT64 does) would
need a model of every microcode and would not match the console's pixels.
It may come back as an option for a single recompiled game, whose microcode
is known; the player itself stays at low level.

- **RSP**: an interpreter of the scalar unit and the vector unit, with the
  vector unit's accumulator, clamping and divide tables exact (n64-systemtest's
  RSP tests check them). The microcode is just code: later it can be
  recompiled with the same machinery, keyed by the IMEM contents after
  each DMA.
- **RDP**: a software renderer of the RDP commands, aiming for the same
  pixels as angrylion's renderer and ParaLLEl-RDP (which matches
  angrylion), so reference pictures compare exactly. A GPU path can come
  later, checked against it.
- **VI**: the video interface's resampling, anti-aliasing and dither
  filter, as the console outputs them.

### Boot: no PIF ROM needed

The PIF's boot ROM is not needed. retrocast copies the ROM's header and
boot code (bytes `0x000`-`0xFFF`) to SP DMEM, sets the registers the PIF
leaves (`s3`-`s7`, `sp`, the CIC seed in `s6`) and runs the game's own boot
code (IPL3) on the interpreter. The CIC type comes from a hash of the boot
code (6101, 6102/7101, 6103/7103, 6105/7105, 6106/7106 and the PAL
variants), as other emulators do. The game's boot code then checks the
ROM and loads the game.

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
  Controller Pak's memory and the Rumble Pak. The Transfer Pak, the mouse,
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
VR4300's part cheap; the RSP's microcode is the next candidate. The RDP is
the largest cost and the reason a GPU renderer may come later. Speed comes
after the pictures match.

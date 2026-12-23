# Higher resolutions: the design

Status: all steps are in the program as the setting `resolution`: the scaled pass in C
on a thread of its own (`runtime/scaled.c`, `rdp.c`, `vi.c`), and the same on the
graphics card (`gpu/`), with WebGPU in the browser page.

## In short

- The software renderer stays, and stays the machine: it draws RDRAM as now, at
  the console's resolution. Games, save states, timing and recordings see only that.
- A second, scaled picture is drawn from the same primitives, for the window alone.
  The machine never reads it, so it never waits for it.
- The scaled pass comes first in C, on the threads the renderer has. That is
  enough for 2x here. It is also what a GPU version is then checked against, as
  no reference renderer's scaled picture has to be trusted.
- The GPU version is the same pass as a compute shader, for 4x and more.

## Why not the GPU alone

A game can read what the RDP drew, with the CPU or as a texture, at any time. If
only the GPU drew, the machine would wait for it in the middle of a field. The software pass costs 0.2 to 1.8 ms a field in 15 games,
so there is little to win by dropping it, and it works where there is no GPU.

ParaLLEl-RDP, which this renderer's pixels are adapted from, does the same on
the GPU: a pass at 1x for RDRAM and a scaled one beside it. Taking it whole was
considered. It is C++ on Vulkan 1.1 with 8- and 16-bit storage and imports the
host's memory; retrocast's window is SDL's GPU API (Direct3D 12, Metal or Vulkan).
It would be a second graphics stack beside that, with nothing for the web build.

## The scaled pass

`S` is 2 or 4. The pass runs where `flush()` has drawn the queue, over the same jobs.

| Part | Rule |
|---|---|
| Memory | scaled RDRAM of `S * S * 8` MB and its ninth bits. An image at address `a`, `w` wide, lies at `a * S * S`, `S * w` wide: the address arithmetic of now, with other numbers |
| Edges, colours, depth, texture coordinates | ParaLLEl-RDP's: the console's value at each console pixel, the slopes divided by `S` between them, so errors do not add up along a line |
| Rectangles | drawn as the console does, each pixel repeated (an option of ParaLLEl-RDP too). They are pictures of the console's own size, and between its pixels lies what is not meant to be seen: the next letter (Road Rash 64), a skipped row (WCW Nitro), an edge two tiles share (GT 64), a gap between strips (Tarzan, Kirby 64) |
| LOD | from a console pixel's step, so textures keep the level the game meant |
| Copy mode | each pixel repeated |
| Textures | from the console's own TMEM. One made from a drawn picture is therefore not scaled |
| Images scaled | 16 and 32 bits, 256 pixels wide or more, and their depth. Smaller ones are textures in the making |

**When something else writes the image** (the CPU, a DMA, a loaded state): a copy
of RDRAM as the RDP left it is compared with RDRAM before each pass and before
the picture is shown. A pixel that differs is copied to its `S * S`. This took
0.0 to 0.7 ms a field, and needs no notice from anyone: a save state holds
nothing new.

**On its own thread.** The machine's thread sends messages through a ring of 32 MB,
read in order: the pixels that differ, a queue of primitives with their registers
(before it draws them itself), a picture to show. Nothing the thread reads is
changed later, so its picture is the same however late it runs. The machine waits
only when a second picture is still due. The window waits for the picture until
10 ms into the field, then shows the one before.

**Shown** by `vi.c`'s filters, reading the scaled image with the steps divided by `S`:
twice the dots and lines of the VI's picture at 2x, 1280 x 480 (576 for PAL).
The setting is `resolution = 1x | 2x | 4x`, 1x by default. The card draws 2x and 4x if
there is one, else the processor, 2x at most. `n64_headless --scale 2` or `4` writes the
scaled picture, in C.

**Checked** by running the pass at 1x: it must give RDRAM and the VI's picture again.

**One rule differs when scaled.** On the console the first of two blends still sees the
colour and depth of the pixel before. Scaled, it reads its own pixel's: they lie a part
of a console pixel apart, and no pixel waits for its neighbour, which a GPU could not do.

## What the prototype measured

15 games, fields 900 to 1,100, on a 32-thread desktop, 8 of them drawing; ms a field:

| | 1x | 2x beside it | 4x beside it |
|---|---|---|---|
| Mean of the games | 0.8 | 2.5 | 9.4 |
| The game that takes longest (Majora's Mask) | 1.7 | 5.5 | 23.0 |
| The worst single field of any | | 16.3 (with 1x) | 58.0 (with 1x) |

- RDRAM was the same, byte for byte, at 1x, 2x and 4x in all 15.
- The worst field is a whole picture drawn at once: a game at 20 pictures a second
  draws one field in three. At 4x that is over the 16.7 ms there are, so 4x in C is
  for checking, not for playing.
- Pictures were looked at, not compared: the faults found were the rectangles'
  gaps (the rule above). The VI's filters were not in the prototype;
  with them 2x takes 1.2 to 6.8 ms a field more in six games ([log](verification-log.md)).

## The GPU version

A compute shader in HLSL, `gpu/rdp.hlsl`, compiled by `tools/gen/shaders.py` like the
display shaders; `gpu/rdp_gpu.c` packs a drawing for it (`gpu/layout.h`) and starts it.

- **Input**, the messages of the scaled thread: the primitives with the register states
  and their TMEM, the pixels that differ from the copy of RDRAM (`cells`), a picture to show.
- **Work:** the processor lists the primitives of each 8 x 8 tile, from their edges;
  `spans` works out each line of each primitive; `draw` then runs each tile, on
  its own, through its primitives in order. Between tiles the order does not matter,
  as between lines now.
- **Memory:** scaled RDRAM with a 32-bit word for 16 bits and their ninth bits: 64 MB at
  2x, 256 MB at 4x.
- **Integers only,** 32 bits wide. So every GPU must give the C pass's bytes, and
  the test compares bytes, not likeness.
- **Output:** `filters` and `scan` do the VI's work. The picture comes back to the
  processor and goes to the window as every system's does, so the menu, screenshots and the
  display shaders are as before. That costs a copy of up to 10 MB each way, about 1 ms a field on the RTX
  below. Leaving it on the card would need the window's device
  (`SDL_GetGPURendererDevice`), which opens after the game.
- **Without a card that can:** the C pass, up to 2x. If the card fails while a game runs,
  the picture goes on at the console's resolution.
- **The browser page:** WebGL 2 has no compute shaders; WebGPU has, in a language of its
  own. `shaders.py` makes it (WGSL) from the same source with Tint. `gpu/rdp_web.c` packs as
  `rdp_gpu.c` does, and `gpu/rdp_web.js` sends it. The picture stays on the card: the page
  draws from its canvas. The card is asked for when the first N64 game that wants it opens, which
  then opens again. A browser without WebGPU: the C pass, up to 2x. The page's
  threads (see [building](../../../docs/building.md#for-a-browser)) draw the machine's primitives and the C pass; the
  card belongs to the page's own thread, so its messages are run there.

**Known limit of the pass:** 2D pictures made of triangles can show a thin seam
(Off Road Challenge's dashboard).

**What step 3 measured:** 14 games, 36 stretches of six fields,
every primitive but fills and copies made one-cycle; ms a field at 4x:

| | Mean | Most |
|---|---|---|
| Radeon Graphics with 2 cores, in a Ryzen 9 9950X | 2.8 | 8.8 (F-Zero X) |
| GeForce RTX 4080 | 0.2 | 0.9 |
| The C pass, 8 threads | 8.1 | 23.8 |

The Radeon is among the slowest GPUs there are, and any card is several times as
fast: the limit of 5 ms is kept,
though no card in the middle was at hand to measure. At 2x it needs 1.7 to 2.4 ms in the three games tried.

The shader compiles in 0.3 s or less the first time, and then comes from the driver's
cache in about 0.03 s (Vulkan and Direct3D 12). AMD's Vulkan driver compiled one
condition wrongly, which Direct3D 12 on the same GPU did not: the test has to run on
each maker's driver, not on one.

**What step 4 measured:** everything the card does, waiting included, over 340 fields
of scripted play; ms a field, mean and most:

| | RTX 4080, 4x | Radeon, 4x | Radeon, 2x | C, 2x | C, 4x |
|---|---|---|---|---|---|
| GoldenEye | 1.1, 4.0 | 7.5, 16.0 | 2.1, 5.9 | 2.0, 4.1 | 7.6, 15.3 |
| Kirby 64 | 1.1, 1.8 | 6.7, 12.6 | 1.8, 5.2 | 2.4, 5.7 | 8.7, 18.1 |
| Majora's Mask | 1.2, 22.3 | 8.8, 24.5 | 2.4, 6.1 | 3.6, 14.4 | 13.0, 49.3 |

So a graphics card of its own has room to spare at 4x, but for one field of the RTX's,
and the Radeon in the processor is for 2x: at 4x 56 fields of Majora's Mask came late.

In the browser, on the RTX, 2x and 4x cost nothing that could be told from 1x: GoldenEye
and Majora's Mask take 12 to 14 ms a field with all three, the machine's own work on
one thread. The C pass at 2x takes over 20 ms in 6 of 14 games. With the page's threads the
machine takes 1.3 to 2.9 times less ([log](verification-log.md)).

Not known yet: Metal, Intel's GPUs and a card in the middle.

## Steps

| # | What | Done when |
|---|---|---|
| 1 | The scaled pass in C, with the setting and the VI | 1x is unchanged byte for byte in 19 games; RDRAM, sound and states are the same at 2x; `n64_tests` draws its lists at 2x and 4x and keeps their hashes; the games by eye |
| 2 | The pass on its own thread, if fields run late | done: on the desktop above 1 to 4 late fields of 300 in GoldenEye, none in three other games ([log](verification-log.md)). The first aim, under 10 ms on 4 threads, is out of reach: the pass alone is more work than that |
| 3 | One mode on the GPU: one-cycle shaded and textured triangles with depth | the C pass's bytes at 1x, 2x and 4x on Direct3D 12 and Vulkan (Metal in CI). **Stop here** if 4x takes over 5 ms on a middling GPU. Done but for Metal, which CI has not run yet |
| 4 | The rest of the modes, then the window | done: the random lists and 19 games the same as in C ([log](verification-log.md)) |
| 5 | WebGPU in the browser page | done: 14 games the same as in C in Edge |

Step 1 is useful by itself.

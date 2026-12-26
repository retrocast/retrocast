# Nintendo 64 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | Speed in the browser page: the CPU, compiled in the browser as the RSP's code is | with fast graphics it is most of what is left. Recent mid-range phones play most games at full speed then, but not the heaviest (Mario Golf, Dr. Mario 64, Choro Q 64 2, All-Star Baseball 2000); phones of 2017 play none so, and the sound crackles |
| 2 | Fast graphics for the microcodes that single companies made: Rare's (Diddy Kong Racing, Jet Force Gemini, Perfect Dark, Conker), ZSortp, F3DTEX/A and the indirect lists of Dark Rift and Last Legion UX; and lists that a game still writes after their task has started | about 30 games by ID stay accurate, among them WCW Nitro and Midway's Greatest Arcade Hits. The [verification log](verification-log.md) says why for each |
| 3 | Fast graphics: rain, stars and sparks thinner than a pixel, which the console draws faint; in the browser page, the halo of a light, which a game draws only after it has read the depth buffer (the window has it); parts of a picture used as textures, copied on the card instead of read back | at 1x such rain is bright dashes, as in Castlevania; the torches of both Zeldas have no halo in the page, where a phone would have to wait for its card each picture; Mario Tennis takes up to 110 such parts for a picture, so it stays accurate |
| 4 | The Rumble Pak, a Controller Pak for players 2 to 4, and the clock chip of one game (Doubutsu no Mori) | rumble in many games; the rest rarely |
| 5 | Wayne Gretzky's 3D Hockey '98 (Europe): no picture. Its sound thread's first turn comes 0.65 ms before its music is ready | the one release sold in shops that stays blank; how long a console takes there is not known |
| 6 | The Transfer Pak, the mouse, the VRU and the 64DD | few games each |
| 7 | Code the pipeline has fetched before it is changed, and RDRAM slowed by the VI | n64-systemtest's cycle set and 3 of its timing tests; no game is known to need them |
| 8 | The RDP reading its list at its own pace (DPC_CURRENT, and its busy counters, which read 0), and console times for triangles, fills and texture loads | how long an RSP task waits for room in its buffer; needs a test on a console |
| 9 | Overlays loaded at varying addresses matched with their relocations masked | recompiled coverage of Ocarina of Time; measured to be worth 1 to 3% of the time at most, and nothing in Majora's Mask |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| Fast graphics | the display lists of Nintendo's microcodes, from Fast3D to F3DEX2 and S2DEX2, read without the RSP and drawn by the graphics card (WebGL 2 in the browser page, SDL's GPU API in the window), as an option for over 390 games | the pictures of each beside the accurate ones, in the window; 227 games in the browser too; 16 games and Kirby 64 on four phones |
| The RSP's code compiled in the browser | what a game's microcode ran becomes WebAssembly while it plays, put together from the interpreter's own compiled instructions | 67 ROMs with the same states and sound as the interpreter; random microcode with overlays in CI |
| P8 · release | in the default `SYSTEMS`, the release kit, the browser page and the site; n64-systemtest in CI | the kit recompiles a test ROM, in lockstep with the interpreter; the library's 1,102 ROMs run and are compared with Mupen64Plus-Next |
| Threads in the browser page | the drawing on up to 8 threads; a service worker adds the headers they need, and a program without threads is there where they are not allowed | the same pictures and sound with and without in 14 games; the page from a first visit in Edge and Firefox |
| The browser page | the FPU's rounding and flags in software, the RSP with WebAssembly's SIMD, the scaled pass with WebGPU | n64-systemtest and 14 games as natively; the pictures at 2x and 4x the C pass's |
| The scaled pass on the GPU | every mode, what the CPU writes and the VI's filters as compute shaders; `resolution` 2x and 4x in the window | the C pass's bytes in random display lists and 19 games, on two makers' cards with Direct3D 12 and Vulkan |
| Accuracy · the boot's time | the 97 ms a console's IPL3 needs to set RDRAM up, which starts set up here | BattleTanx plays |
| Twice the resolution | each primitive drawn a second time into a scaled copy of RDRAM, in C, and shown by the VI's filters, on a thread of its own; the setting `resolution` | at 1x the pass gives RDRAM and the picture again; at 2x the same states and sound in 19 games |
| Speed · cache misses in recompiled code | a missing line of either cache filled without leaving for the interpreter, in the time it takes | seven games and n64-systemtest in lockstep with the interpreter; a function that changes a line of its own the cache has not, in CI |
| Accuracy · the RDP's timing | a primitive's time by its mode, the pixels that pass, RDRAM's banks and the VI | Thar0's 100 console times within 3%; five games in lockstep with the interpreter |
| Accuracy · the RSP's timing | a scalar and a vector instruction in one cycle, the waits for registers and DMEM, a taken branch's lost cycle; the cartridge's DMA by its header's speed; the same in recompiled code | n64-systemtest's RSP timing test; the RSP's count in the 6105's IPL3 in a console's range; five games in lockstep with the interpreter |
| Accuracy · the VR4300's pipeline | the wait for a value just loaded or computed by the FPU, the FPU's times by operand, the exceptions', COP0 writes and skipped slots; the same in recompiled code | n64-systemtest's timing set, the VI's and the RSP's tests aside; five games in lockstep with the interpreter |
| Accuracy · the caches | both caches with their tags, the CACHE operations and the time a miss takes; recompiled code checks its line | n64-systemtest's cache tests; five games in lockstep with the interpreter |
| Speed · the RSP's microcode | the vector unit eight lanes at once; the microcode traced and recompiled as the CPU's code is, matched by IMEM's words | five games in lockstep with the interpreter; random microcode with overlays in CI |
| Speed · the software RDP | a faster pixel path; primitives queued and drawn by line on up to 8 threads; the idle loops of more games skipped | the same states and sound as before, byte for byte, in 19 games |
| P7 · the build contract | `ROMS` makes `NAME` and `NAME_headless`; `AUTO_HINTS` traces the game first, `EMBED_ROM` puts the ROM in through the assembler, the window writes `NAME.misses` | games built from their files alone, in lockstep with the interpreter; a session's misses recompiled by the next build |
| P6 · save states | the machine, the saves, the picture and RDRAM in a PNG as on the other systems; a changed state refused by its values | a game goes on from a state exactly as if it had not stopped; the same bytes from every compiler |
| P5 · the window | four pads with the C buttons and the stick, sound at 48 kHz, the save chips and the Controller Pak beside the game, reset, the detector | `retrocast` plays it, and a save made in the window loads again |
| P4 · the recompiler | code traced as RAM held it, joined into regions, one C function each; matched by its words, checked again when its page is written; the uncommon cases left to the interpreter; the RSP in slices, idle loops skipped | five games and n64-systemtest in lockstep with the interpreter; random code with overlays, self-changing code and a moving TLB in CI |
| P3 · the machine | the memory map and the RCP's interfaces, the boot through the game's IPL3, the RSP's interpreter, the RDP as a software renderer, the VI's filters | n64-systemtest, the caches and MI's repeat mode aside; real frames redrawn as angrylion's renderer draws them |
| P2 · VR4300 interpreter | MIPS III, COP0 with the TLB and exceptions, COP1 with the VR4300's own rules, the timer; one inline function per instruction word, shared with the recompiler | dillonb's n64-tests; n64-systemtest's CPU tests, the caches aside |
| P1 · approach | N64Recomp studied; code traced and compiled by what was loaded, checked at the door by page generation; one set of instruction bodies for the interpreter and the blocks; RSP and RDP at low level; boot without the PIF ROM ([approach](approach.md)) | the plan the later phases follow |

How each was checked: [verification log](verification-log.md).

# Nintendo 64 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | P5 · the window: input, sound, EEPROM, SRAM, FlashRAM and the Controller Pak beside the game, the detector | `retrocast` plays it; Yoshi's Story halts at its start without its 16 Kbit EEPROM |
| 2 | P6 · save states | F2/F4 |
| 3 | P7 · the build contract | `ROMS`, `AUTO_HINTS`, `EMBED_ROM`, `FRONTEND` |
| 4 | P8 · release | the default `SYSTEMS`, CI, the release kit, the docs and the site |
| 5 | The VR4300's caches: the 16 KB instruction and 8 KB data caches, their tags and the CACHE operations | n64-systemtest's 46 cache tests; few games depend on them |
| 6 | The RSP's timing: a scalar and a vector instruction in one cycle, load and vector stalls (each instruction takes one cycle now) | how long a task takes; ares models it, n64-systemtest has no test for it |
| 7 | The RDP's timing: a list is drawn at once and only its estimated length is on the timeline | when a game sees its picture done |
| 8 | Overlays loaded at varying addresses matched with their relocations masked | recompiled coverage of games such as Ocarina of Time |
| 9 | The RSP's microcode recompiled | speed: with the RDP and the VI's filters, what is left of the time |
| 10 | A GPU renderer for the RDP (compute shaders), checked against the software one | speed at higher resolutions |
| 11 | The Transfer Pak, the mouse, the VRU and the 64DD | few games each |
| 12 | Maybe: high-level graphics as an option for a single recompiled game, its microcode known | higher resolutions and speed; not for the general player |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| P4 · the recompiler | code traced as RAM held it, joined into regions, one C function each; matched by its words, checked again when its page is written; the uncommon cases left to the interpreter; the RSP in slices, idle loops skipped | five games and n64-systemtest in lockstep with the interpreter; random code with overlays, self-changing code and a moving TLB in CI |
| P3 · the machine | the memory map and the RCP's interfaces, the boot through the game's IPL3, the RSP's interpreter, the RDP as a software renderer, the VI's filters | n64-systemtest, the caches and MI's repeat mode aside; real frames redrawn as angrylion's renderer draws them |
| P2 · VR4300 interpreter | MIPS III, COP0 with the TLB and exceptions, COP1 with the VR4300's own rules, the timer; one inline function per instruction word, shared with the recompiler | dillonb's n64-tests; n64-systemtest's CPU tests, the caches aside |
| P1 · approach | N64Recomp studied; code traced and compiled by what was loaded, checked at the door by page generation; one set of instruction bodies for the interpreter and the blocks; RSP and RDP at low level; boot without the PIF ROM ([approach](approach.md)) | the plan the later phases follow |

How each was checked: [verification log](verification-log.md).

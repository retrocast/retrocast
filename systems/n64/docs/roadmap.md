# Nintendo 64 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | P3 · the machine: boot through the game's IPL3, PI, SI and the PIF's joybus, the RSP (scalar and vector units), the RDP in software, the VI and the AI | games run, checked against a reference frame for frame |
| 2 | P4 · the recompiler: traced blocks keyed by physical address, checked by page generation and their words | speed; `--diff` in lockstep |
| 3 | P5 · the window: input, sound, EEPROM, SRAM, FlashRAM and the Controller Pak beside the game, the detector | `retrocast` plays it |
| 4 | P6 · save states | F2/F4 |
| 5 | P7 · the build contract | `ROMS`, `AUTO_HINTS`, `EMBED_ROM`, `FRONTEND` |
| 6 | P8 · release | the default `SYSTEMS`, CI, the release kit, the docs and the site |
| 7 | The VR4300's caches: the 16 KB instruction and 8 KB data caches, their tags and the CACHE operations | n64-systemtest's 46 cache tests; few games depend on them |
| 8 | Overlays loaded at varying addresses matched with their relocations masked | recompiled coverage of games such as Ocarina of Time |
| 9 | The RSP's microcode recompiled | speed |
| 10 | A GPU renderer for the RDP, checked against the software one | speed at higher resolutions |
| 11 | The Transfer Pak, the mouse, the VRU and the 64DD | few games each |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| P2 · VR4300 interpreter | MIPS III, COP0 with the TLB and exceptions, COP1 with the VR4300's own rules, the timer; one inline function per instruction word, shared with the recompiler | dillonb's n64-tests; n64-systemtest's CPU tests, the caches aside |
| P1 · approach | N64Recomp studied; code traced and compiled by what was loaded, checked at the door by page generation; one set of instruction bodies for the interpreter and the blocks; RSP and RDP at low level; boot without the PIF ROM ([approach](approach.md)) | the plan the later phases follow |

How each was checked: [verification log](verification-log.md).

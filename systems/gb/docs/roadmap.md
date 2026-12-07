# Game Boy and Game Boy Color roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | The TAMA5 board (cartridge type $FD) | Game de Hakken!! Tamagotchi doesn't load |
| 2 | The MBC6 board, with its flash (type $20) | Net de Get doesn't load |
| 3 | The Pocket Camera board (type $FC), with a stand-in picture for the sensor | Game Boy Camera, Camera Gold and Pocket Camera don't load |
| 4 | OAM DMA, DMA and sprite timing against Gambatte | its largest groups of failing checks ([tests](tests.md)) |
| 5 | Compatibility mode: the boot ROM's button palettes and the logo tilemap | some games need the tilemap; players can't pick a palette |
| 6 | Recompile code run from WRAM | two sampled games run 29% and 74% recompiled |
| 7 | Catch up the PPU and APU lazily, as the NES does | recompiled games run no faster than the interpreter |
| 8 | A Color game's boot DIV; the DMG0's start position in the frame | unchecked, or known only within a test's window |
| 9 | The link cable (a serial partner) | two-player games |
| 10 | HuC3 infrared and tone generator | a few Hudson games |
| 11 | Super Game Boy features (borders, palettes, multiplayer) | the 3 SGB Shootout tests, SGB-enhanced games |

## Done

| Milestone | Content |
|---|---|
| G1 | SM83 CPU from templates, interpreter: SingleStepTests |
| G2 | Memory map, timer, interrupts, MBC1/2/3/5/7: blargg and mooneye tests |
| G3 | PPU and the window program: dmg-acid2, mooneye PPU timing |
| G4 | Sound: blargg dmg_sound |
| G5 | Recompiler, lockstep `--diff`, hints and misses |
| G6 | Game Boy Color, compatibility mode, other models' boot states: cgb-acid2, cgb-acid-hell, cgb_sound |
| — | Mid-line PPU writes and the dot-level fetcher: every Mealybug DMG test, daid's PPU tests |
| — | Sound ported from SameBoy: SameSuite's APU tests |
| — | Speed-switch timing: AGE and daid's speed-switch tests |

CGB hi-colour palette streaming and Trouballs' boot-time VRAM probe are
covered in the [verification log](verification-log.md).

How each was built: [milestones.md](milestones.md). How each was checked:
[verification-log.md](verification-log.md). The latest totals:
[tests.md](tests.md).

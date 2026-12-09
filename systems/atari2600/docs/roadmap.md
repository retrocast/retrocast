# Atari 2600 roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | RAM and attract-mode drift across the cartridge library: 52 games over 10 bytes at frame 600 (2026-12-09), among them Cross Force, China Syndrome and Garfield (worse since #203) | startup values and timing can change the scene |
| 2 | DPC+, CDF and multicarts | each blocks a handful of games |
| 3 | Compare with input | the sweep runs without input, and River Raid's crash bug was found only by playing |
| 4 | H.E.R.O.'s "POWER" O missing two pixels | a known TIA difference from Stella, not yet explained |
| 5 | Late HMOVE and other motion quirks | only the cases the unit tests cover are modelled |
| 6 | Keys for the difficulty and colour switches | some games need difficulty A |
| 7 | Compare sound with Stella | sound is checked only for coming out and for lockstep |
| 8 | Driving controller, keypads | a few games |
| 9 | SECAM palette | SECAM releases show NTSC/PAL colours |
| 10 | Recompiled share and speed over many games | not measured |
| 11 | Run the remaining NMOS opcodes against the SingleStepTests vectors | they are checked through the NES's 2A03 only |

## Done

| Milestone | Content | Exit test |
|---|---|---|
| A1 · CPU | The shared `cpu/6502` with NMOS decimal mode; the 13-bit bus | NMOS vectors for the decimal and bus-cycle opcodes (`tests/nes/test_cpu.py`) |
| A2 · Cartridges and RIOT | 2K, 4K, F8, F6, F4; Superchip, FA, E0, E7, 3F; RIOT RAM, ports, timer | `atari2600_cart_tests`, `atari2600_bus_tests` |
| A3 · Picture | Playfield, players, missiles, ball, collisions, HMOVE, RSYNC; Stella 7.0's palette, window and pixel shape | `atari2600_runtime_tests`; Stella sweep of 841 cartridges |
| A4 · Sound | Both channels, adapted from Stella | `atari2600_runtime_tests`; lockstep samples |
| A5 · Window program | Window, headless, states, recordings | `tests/atari2600/test_recomp.py`, `test_cart.py` |
| A6 · Recompiler | Trace-driven recompiling, `--diff`, `--coverage` | `tests/atari2600/test_recomp.py`; 4 games in lockstep for 600 frames |
| Paddles | INPT0-3 charge timing and RIOT fire buttons, with analog recording and replay; found from the code, with a CRC table from Stella's properties for the games that mislead it | Breakout, Kaboom!, Warlords |
| Picture regressions | Console switch defaults, TIA input reads and F4 startup bank | Venture, Video Checkers, Kool-Aid Man, Berzerk Enhanced Edition |
| Automatic TV standard | NTSC/PAL startup scanline detection with explicit override | Artillery Duel, River Raid, Angriff der Luftflotten, BMX Air Master |
| Cartridge hardware | DPC, Starpath Supercharger, FE, 3E, F0, UA and CV | Pitfall II, Phaser Patrol, Decathlon, Robot Tank, MegaBoy, Funky Fish, MagiCard, and synthetic 3E tests |
| Attract-mode regressions | HMOVE pulse overflow can create a false player collision | Kool-Aid Man |
| PAL blanking | Blank lines use PAL color zero | Adventure (Europe) |
| Difficulty defaults | The 9 games Stella starts with a switch in A | Amidar, Mission Survive, Treasure Below and 6 more |

How each was checked: [verification log](verification-log.md).

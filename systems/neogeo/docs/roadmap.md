# Neo Geo roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | `pbobbl2n` (two frames ahead of MAME after its attract demo), `kof2k4se`, `rotdh` (its logo out of step by frame 600), `janshin` (another attract scene by frame 1800) | their frames don't match MAME's ([MAME sweep](tests.md)) |
| 2 | The AES sets that don't match MAME's `aes` ([AES compatibility](compatibility-aes.md)) | 16 of 270 comparable sets |
| 3 | Recompile `kof98`, `sbp`, `kof10th`, `kf2k3bl`, `kf2k3upl` | their cartridges change what the 68000 fetches from the fixed ROM |
| 4 | Make recompiled code faster than the interpreter | generated code makes the same bus accesses |
| 5 | The special inputs of `irrmaze`, `kizuna4p` and the mahjong sets | those games can't be played; one game or a few sets each |

## Done

| Milestone | Content |
|---|---|
| P1 | The game table and loader: 289 sets, with their BIOS options |
| P2 | Video and the machine: an MV-1 board; 184 of 186 plain cartridges reach their title |
| P3 | The YM2610, sample for sample with MAME's ymfm |
| P4 | The protected and encrypted sets: all 93 reach their title |
| DIP switches | The MVS's switches by MAME's names, per set, in the pause menu and `retrocast.ini` |
| P5 | The boot test and compatibility list; 278 of 282 boot, 269 match MAME's frame |
| P6 | The recompiler, lockstep on 12 sets |
| P7 | The window and detection |
| P8 | Save states |
| P9 | The build contract (`ROMS`, `EMBED_ROM`, misses) |
| P10 | The release |
| AES P1-P5 | The AES board, the memory card, against MAME's `aes`, the build contract, the release |
| Speed | Profiling pass |
| FM timing | The FM checked against ymfm at MAME's rate |

Planned in issues [#68](https://github.com/retrocast/retrocast/issues/68)
(MVS) and [#117](https://github.com/retrocast/retrocast/issues/117) (AES).
How each was checked: [verification-log.md](verification-log.md).

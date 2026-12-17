# NES and Famicom Disk System roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | The last licensed board: 555 (Nintendo Campus Challenge 1991; the only dump is marked bad) | the only licensed game that doesn't load |
| 2 | NMI a few cycles off Mesen2: stack bytes $1E0-$1FF differ in about half the games (1-16 bytes) | timing; pictures agree |
| 3 | Tecmo Super Bowl black at frame 600 (148 RAM bytes off); Family BASIC grey; Bionic Commando in Capcom Classics Mini Mix jams (header says mapper 0, 256 KB); Ganbare Goemon Gaiden (Virtual Console, mapper 25) jams at frame 7 | the other licensed games far from Mesen2 |
| 4 | Test ROMs still open: `double_2007_read`, `mmc3_test_2` #6 (MMC3 rev A) | known timing differences, 1-2 clocks |
| 5 | The Datach barcode reader | Datach games run, but cards can't be scanned |
| 6 | The Oeka Kids tablet ($4016/$4017, nesdev "Oeka Kids tablet"): a pointer input, in recordings too | the two Oeka Kids games (96) boot but can't be drawn in |
| 7 | FDS: Jingorou stays black, Graphic Editor Hokusai jams | unlicensed disks |
| 8 | Marked shortcuts: PAL CPU/PPU phase and OAM refresh, MMC5 PCM read mode, the 5B's compression, VRC6 banking modes other than 0, Namco 163 CHR banks $E0+ from nametable RAM | approximations, noted in the code |
| 9 | Unlicensed and pirate boards | the long tail: 15% of the whole set |
| 10 | FDS sound speed | its channel and low-pass every cycle cost the most in FDS games |
| 11 | NES-EVENT (105) DIP switches: a setting for the timer, fixed at 5:00 (all open); the 1990 tournament closed C (~6:15) | only the length of a Nintendo World Championships round |

## Done

| Milestone | Content |
|---|---|
| Kaijuu Monogatari title | Cycle-counting mappers run to now even while the APU frame IRQ is asserted, so the game's mid-frame split matches MesenCE |
| M0 | Repo, CMake, CI |
| M1 | Opcode table, iNES parser, decoder |
| M2 | Reference interpreter: nestest, SingleStepTests |
| M3 | PPU, NROM, video: 52 test ROMs |
| M4 | Controllers, recordings |
| M5 | Recompiler, lockstep `--diff`; speed |
| M6 | APU, sound, DMA |
| M7 | 74 mappers, the bank-aware recompiler |
| M8 | Recompiler in C, auto hints, save states, frontend |
| M9 | Expansion sound: Namco 163, MMC5, 5B, VRC6, VRC7 |
| M10 | PAL and Dendy |
| M11 | Famicom Disk System, recompiled |
| Speed | Profiling passes |

How each was built: [milestones.md](milestones.md). How each was checked:
[verification-log.md](verification-log.md).

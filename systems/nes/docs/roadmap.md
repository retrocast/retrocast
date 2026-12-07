# NES and Famicom Disk System roadmap

## Remaining

In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | The last licensed boards: 96 (Oeka Kids), 105 and 555 (Nintendo World Championships), 547 (VRC5) | the only licensed games that don't load |
| 2 | Kaijuu Monogatari: the title logo is garbled with RAM identical to Mesen2's; the game switches CHR banks mid-frame from the Namco 163 IRQ | the one licensed picture bug found with RAM matching |
| 3 | NMI a few cycles off Mesen2: stack bytes $1E0-$1FF differ in about half the games (1-16 bytes) | timing; pictures agree |
| 4 | Tecmo Super Bowl black at frame 600 (148 RAM bytes off); Family BASIC grey; Bionic Commando in Capcom Classics Mini Mix jams (header says mapper 0, 256 KB); Ganbare Goemon Gaiden (Virtual Console, mapper 25) jams at frame 7 | the other licensed games far from Mesen2 |
| 5 | Test ROMs still open: AccuracyCoin's 24 pending tests (OAM, DMA and PPU corner cases; 6 fail in MesenCE too), `double_2007_read`, `mmc3_test_2` #6 (MMC3 rev A); Ganbare Goemon! Karakuri Douchuu a cycle off MesenCE | known timing differences, 1-2 clocks |
| 6 | The Datach barcode reader | Datach games run, but cards can't be scanned |
| 7 | FDS: Jingorou stays black, Graphic Editor Hokusai jams | unlicensed disks |
| 8 | Marked shortcuts: PAL CPU/PPU phase and OAM refresh, MMC5 PCM read mode, the 5B's compression, VRC6 banking modes other than 0, Namco 163 CHR banks $E0+ from nametable RAM | approximations, noted in the code |
| 9 | Unlicensed and pirate boards | the long tail: 15% of the whole set |
| 10 | FDS sound speed | its channel and low-pass every cycle cost the most in FDS games |

## Done

| Milestone | Content |
|---|---|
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

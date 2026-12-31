# PC Engine test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| CD-ROM² unit (`pce_cd_test`) | a disc it writes itself | all checks, also with ASan and UBSan | ares's rules, Mednafen's interrupts | 2026-12-29 | The CD-ROM² unit |
| CD audio fix A/B | 542 CUE images, 3,600 frames | 485 identical video captures, 104 also identical PCM, seven gained audio, none went silent | `dda03c1` and Beetle PCE v1.29.0 | 2026-12-30 | CD-DA cue timing and end track |
| CD audio sweep | 542 CUE images, 3,600 frames | 480 audible in both, 24 silent in both, 29 reference-only, 9 Games Express unpaired | Beetle PCE v1.29.0 (`974fe08`) | 2026-12-30 | PC Engine CD audio sweep |
| CD library sweep | 542 CUE images, 3,600 frames, 38 extended to 9,000 | 497 matching later screens, 2 matching prompts, 5 progression differences, 26 hardware gaps, 12 stalls | Beetle PCE v1.29.0 (`974fe08`) | 2026-12-29 | PC Engine CD library sweep |
| HuCard regression | 485 HuCards and five SuperGrafx games, frame 900 | 490 of 490: the same picture, sound and state | v1.1.0 | 2026-12-29 | The CD-ROM² unit |
| Game sweep, frames 120 / 600 | 485 HuCard dumps | 475 / 465 of 485 at 99.9%+ of Mednafen's picture | Mednafen (libretro nightly, commit unknown) | 2026-12-14 | Horizontal placement by HDS |
| SuperGrafx HuCards | five exclusive dumps, frames 120 and 600 | 9 of 10 at 100%, 1941 frame 600 at 99.25% | Mednafen SuperGrafx libretro | 2026-12-14 | SuperGrafx |
| PCE CTest and Python | MSVC Release with SDL | 6 of 6 CTest, 11 of 12 Python (CPU corpus skipped) | | 2026-12-14 | SuperGrafx |
| SuperGrafx lockstep | Battle Ace, 600 scripted frames | all frames matched, three save-state resumes matched | interpreter | 2026-12-14 | SuperGrafx |
| SingleStepTests huc6280 | v1, commit 4ce378e | 640,000 of 640,000 (2,500 for each of 256 opcodes) | its own expected states (generated from Mesen2) | 2026-12-01 | P1 |
| Unit tests (CTest) | the three `pce_` C suites and three frontend/core suites | 6 of 6 | MAME 0.289's `huc6270` for line width | 2026-12-13 | Wide and mixed video modes |
| Python tests | `tests/pce` | 11 of 12 (SingleStepTests corpus skipped) | | 2026-12-13 | Wide and mixed video modes |
| Native capture regression, frame 600 | 485 HuCard dumps | 485 of 485 byte-identical | previous build | 2026-12-13 | Wide and mixed video modes |

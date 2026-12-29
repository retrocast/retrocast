# Genesis / Mega Drive test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| Mega CD discs | 25 discs, 7,000 frames | 25 start and play as the reference does, by eye | Genesis Plus GX (libretro nightly, commit unknown) | 2026-12-29 | Mega CD |
| Mega CD save states | the same, at frames 2,900 and 4,300 | 50 of 50: picture and state the same 400 frames on | a run without the state | 2026-12-29 | Mega CD |
| Native library A/B sweep | Windows MinGW GCC 16.2 Release | 2,614 of 2,614 cartridges byte-identical at frames 120 and 600, and 25 of 25 discs byte-identical at frame 7,000 | two-interpreter Mega CD build (`ea10ed2`) | 2026-12-29 | Native library sweep after the shared 68000 and bus changes |
| Shared 68000 save states | Windows MinGW GCC Release | 29 of 29 byte-identical after 4,300 frames, 8 of 8 byte-identical after loading and running 400 more frames | two-interpreter Mega CD build (`ea10ed2`) | 2026-12-29 | Shared Genesis and Mega CD 68000 interpreter |
| Shared 68000 WebAssembly save states | Emscripten 7.0.5 Release, Node 24.19.0 and Edge 159 | 8 of 8 titles byte-identical at both checkpoints in each Node variant, and 4 of 4 at both checkpoints in each Edge variant | two-interpreter Mega CD build (`ea10ed2`) | 2026-12-29 | WebAssembly bus access with the shared 68000 |
| Codemasters EEPROM | Windows Clang Release | 24C16 bus round trip passed | Genesis Plus GX wiring | 2026-12-18 | VDP slot timing, YM2612 details and two cartridge boards |
| Mid-line VDP | `md_tests` and H32/H40 scratch ROMs | palette and backdrop splits, VSRAM column boundary and save-state checks pass | BlastEm (libretro nightly, commit unknown) for the colour sequence | 2026-12-13 | Mid-line VDP changes |
| Genesis Python tests | `tests/genesis` | 9 of 9 | includes `md_tests` and the 39-cartridge boot sample | 2026-12-29 | WebAssembly bus access with the shared 68000 |
| CTest | Windows MinGW GCC Release, `genesis` | 5 of 5 | | 2026-12-29 | WebAssembly bus access with the shared 68000 |
| Six-button pad polling | `md_tests` and both TNN Bass games | Continued polling and timeout checks passed, both titles and menus reached | BlastEm 1.0.1-pre libretro | 2026-12-17 | Six-button pad polling |
| SingleStepTests z80 | commit ebe1875 | 1,604 of 1,604 files, 1,604,000 tests | its own expected states and bus cycles | 2026-11-22 | Z80 (C1) |
| SingleStepTests m68000 | commit 64b2531 | 127 of 127 families, 317,500 tests | its own expected states and bus transactions | 2026-11-23 | 68000 MOVE.L address errors (C2) |
| Nemesis' VDP test ROM | unknown | 122 of 122 checks (BlastEm 121) | its hardware-recorded results | 2026-12-13 | Mid-line VDP changes |
| Game sweep, frame 120 | 2,614 dumps | 2,531 of 2,574 at 99.9%+ of BlastEm's picture; 40 not run | BlastEm (libretro nightly, commit unknown) | 2026-12-14 | Mid-line VDP changes |
| Game sweep, frame 600 | same | 2,418 of 2,574 at 99.9%+ | same | 2026-12-14 | same |

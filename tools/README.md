# Tools

Scripts for developing retrocast; none is needed to play or recompile a game.
Run them from the repository root: `python tools/<folder>/<script>.py`.

| Folder | Holds |
|---|---|
| [arcade/](arcade/) | the CPS-1, CPS-2 and Neo Geo game tables generated from MAME, their monthly MAME diffs, ROM-folder audits and boot sweeps |
| [reference/](reference/) | comparisons with reference emulators (Stella, Altirra, A7800, Mesen2 and MesenCE, SameBoy, BlastEm, Genesis Plus GX, Emulicious, Mednafen, Gearcoleco, openMSX, bsnes, Mupen64Plus, MAME), game sweeps, contact sheets, benchmarks |
| [release/](release/) | the release archives, the website, which systems CI builds |
| [gen/](gen/) | generators: the menu font, the icon's pictures, the R2 6502 test data, the 2600 palettes, the Cx4's data ROM, the display shaders and the N64's (`shaders.py`; `--get-tools` gets its compilers) |

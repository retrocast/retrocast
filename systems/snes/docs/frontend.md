# SNES frontend

Build an opt-in Retrocast with `-DSYSTEMS=snes`. Add `snes` to the
semicolon-separated `SYSTEMS` list to build it alongside other systems.

```sh
cmake -S . -B build-snes -DSYSTEMS=snes -DTESTS=ON
cmake --build build-snes --config Release
build-snes/retrocast game.sfc
```

Retrocast detects an SNES cartridge from its internal LoROM or HiROM
header. It accepts a copier header and can open a ZIP containing one
identifiable SNES cartridge. Use `--system snes` to select the system
when automatic detection is inconclusive.

Put a 64-byte SPC700 IPL dump named `ipl.rom` beside the program or
the game. Use `SNES_IPL` to supply a different path, or set `ipl` in
the SNES section of `retrocast.ini`. DSP-1 cartridges additionally use
`dsp1.rom` or `dsp1b.rom`, configurable with `dsp1` or `dsp1b` in the
same section, or with `SNES_DSP1` or `SNES_DSP1B`. Keep firmware dumps
outside tracked files.

The Controls tab maps both SNES controllers. The frontend uses the
cartridge's PAL or NTSC timing and plays the S-DSP's 32 kHz stereo output.
It keeps battery-backed cartridge RAM in `game.sfc.sav`, or in
`game.zip.sav` for an archive. F5 resets the console and retains
cartridge RAM. Close the window to write a changed save.

F2 saves the current state and F4 loads it. The menu offers the same
actions. The state lives next to the game as `game.sfc.state.png` (or
`game.zip.state.png`). Its preview opens in an image viewer, and the
state includes cartridge RAM. Use the same game and firmware when
loading. In headless mode, use `--save PATH` and `--load PATH`.

Use the same frontend to capture video and audio without a window.

```sh
build-snes/retrocast --headless game.sfc --frames 600 --ppm frame.ppm --wav audio.wav
```

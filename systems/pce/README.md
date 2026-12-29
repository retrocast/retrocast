# PC Engine / TurboGrafx-16

`retrocast game.pce` plays a PC Engine or TurboGrafx-16 HuCard,
`retrocast game.cue` or `game.chd` a CD-ROM² game.
`pce_headless` runs one without a window, for tests. `pcerecomp` turns one
into a native program ([recompiling](#recompiling)).

## Status

| Part | State | Notes |
|---|---|---|
| CPU (HuC6280) | ✅ works | passes every SingleStepTests huc6280 file (640,000 tests, cycle by cycle) |
| Picture (VDC, VCE) | 🟡 partial | a line at a time, at each dot clock; against MAME at frame 1200, 329 of 411 HuCards match pixel for pixel and 407 at least 95% |
| Sound (PSG) | ✅ works | 47,727 Hz stereo |
| HuCards | ✅ works | up to 1 MB, the 384 KB layout, Street Fighter II's banks, Populous' RAM; copier headers and bit-reversed dumps |
| Saves | ✅ works | the CD-ROM unit's 2 KB backup RAM in `game.pce.sav`; save states F2, F4 |
| Recompiler | ✅ works | all 411 No-Intro HuCards in lockstep for 1,800 frames, a median of 99.999% of cycles recompiled |
| SuperGrafx | ✅ works | second VDC, HuC6202 priority and 32 KiB of work RAM |
| CD-ROM² | 🟡 partial | the drive, CD audio, ADPCM, the fader and the Super System Card's 192 KB; needs your System Card; one game tried so far; its code on the disc runs interpreted |

Speed: Bonk's Adventure runs about 36 times real time recompiled and 27
interpreted.

## Playing

```
cmake -S . -B build -G Ninja -DSYSTEMS=pce
cmake --build build
build/retrocast path/to/game.pce
```

A HuCard has no header, so it needs the `.pce` or `.sgx` extension (or `--system pce`)
to be recognised. `.7z` and `.zip` files must be unpacked first.

A CD game is a `.cue` sheet with its `.bin` files beside it, or a `.chd` image
(not in a ZIP). A `.chd` from an old `chdman` is refused: `chdman copy` makes a new one. The game starts from a System Card, which is not included: put your
own dump of the Super System Card 3.0 beside the game or `retrocast` as
`syscard3.pce`, or set `system_card`. At the card's screen, press Run.
Games save to the backup RAM, `game.cue.sav` or `game.chd.sav`. In the browser page, pick the
`.cue` with all its `.bin` files, or the `.chd`, and the System Card (whatever its name) together.

Use `.sgx` to select SuperGrafx hardware, including for enhanced HuCards.
The five SuperGrafx exclusives also select it by ROM checksum.

`pce_headless game.pce 1200 last.ppm --play` runs 1,200 frames with scripted
input and saves the last one. `tools/reference/pce_boot.py` compares a folder of games
with MAME; `tools/reference/pce_diff.py` recompiles each and runs it in lockstep.

## Controls and settings

The PC Engine pad: I = A (keyboard X), II = B (keyboard Z), Run = Start
(Enter), Select ([controls](../../docs/controls.md)). Four players, as
through a multitap. Street Fighter II' gets six-button pads: III, IV, V, VI
on Y, L, X, R (keyboard A, Q, S, W).

`[pce]` in `retrocast.ini`:

| Key | Values |
|---|---|
| `region` | `us` (a TurboGrafx-16, which US games require and Japanese ones run on), `japan` (a PC Engine) |
| `system_card` | the System Card for CD games, `syscard3.pce` by default: a file beside the game or the program, or a full path |
| `overscan` | `0` (the default: what a TV showed, as Mednafen: 352 dots wide, its lines 4-235), `1` (everything: 376 dots, 240 lines) |

## Recompiling

See the [root guide](../../docs/recompiling.md). For the PC Engine:

- The build recompiles the code a trace of scripted play reached, and the
  code in the window's `NAME.misses`.
- `--diff` compares the whole machine with the interpreter after every frame.
- Compiling a game takes up to 90 seconds and 1 GB of memory.

## Known gaps

- The mouse is missing.
- CDs: no Arcade Card or Games Express card. Seek times follow one TurboDuo's measurements, so a scene
  can load a little later than in Mednafen.
- The renderer samples horizontal settings once per scanline. Horizontal
  sync registers and changes partway through a scanline remain approximate.
- Sprite 0 collision sets the VDC's status bit as on hardware, but only at
  the line's end, not at the colliding pixel's cycle.

The [roadmap](docs/roadmap.md) lists everything left, in order.

## Docs

| File | Content |
|---|---|
| [roadmap.md](docs/roadmap.md) | What remains, most important first; what is done |
| [verification-log.md](docs/verification-log.md) | What was checked, how, and the result |
| [tests.md](docs/tests.md) | The test suites and their latest totals |
| [compatibility.md](docs/compatibility.md) | Which games run, with their match to Mednafen |

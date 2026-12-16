# Contributing

Thanks for helping. This page covers building with tests, how a change
lands, and the rules every change follows.

## Build with tests

The Python tests need the test programs and the test ROMs' recompiles. A
plain build leaves them out, so configure with `-DTESTS=ON`:

```
cmake -S . -B build -DTESTS=ON
cmake --build build --config Release
python tests/fetch_test_roms.py            # public test ROMs (the tests also fetch them on demand)
python tests/fetch_test_roms.py --sst      # optional, ~1 GB: per-opcode CPU tests (--sst-sm83: Game Boy)
python -m unittest discover -s tests -t .  # everything; one system: -s tests/gb
```

The tests need no Python packages; the few that use numpy or Pillow skip
without them. Some tools (the reference comparisons, the generators) need
them: run those with [uv](https://docs.astral.sh/uv/), e.g.
`uv run --with numpy --with pillow python tools/reference/a2600_stella.py ...`.

| Setting | Effect |
|---|---|
| `RETROCAST_BUILD=<dir>` | the build folder the tests use (default `build`) |
| `RETROCAST_STRICT=1` | a test whose program wasn't built fails instead of skipping |
| `NES_SST_REQUIRED=1`, `GB_SST_REQUIRED=1`, `SNES_SST_REQUIRED=1` | missing SingleStepTests files fail instead of skipping |
| `RETROCAST_GAMES_DIR=<dir>` | where tests look for game ROMs |

Tests are grouped by system (`tests/nes/`, `tests/gb/`, ...), with shared
helpers in `tests/`. Tests for recompiled games run only for the games the
build was configured with.

## How a change lands

1. Branch from `main`.
2. Make the change, with its test and its [verification log](#the-verification-log) entry.
3. Open a pull request. Its title becomes a line in the release notes, so
   write it for players: "Atari 2600: fix River Raid's phantom crashes",
   not "tia.c: fix delta".
4. CI must pass (`ci-ok`). A maintainer merges.

CI (`.github/workflows/ci.yml`) builds and tests only the systems a change
touches (`tools/release/ci_systems.py`): a change in `cpu/<x>/` tests the systems
using that CPU, and shared code tests all of them. It builds with GCC, Clang
(macOS, and Linux with ASan and UBSan), MSVC and MinGW-w64 GCC, warnings as errors.

### A new system or CPU

CI has no steps for one system: it runs the same steps for every system,
so a new one follows the same layout as the others. Work often starts in a
CPU's folder with its own build; before the system is done, move its tests
into this layout:

- **Build:** `systems/<x>/` and `cpu/<cpu>/` build from the root
  (`cmake -S . -DSYSTEMS=<x> -DTESTS=ON`). Add the system to
  `CPU_<x>` in `CMakeLists.txt` and to `SYSTEMS` and `CPUS` in
  `tools/release/ci_systems.py`.
- **C tests:** register them with `add_test` under `if(TESTS OR BUILD_TESTING)`;
  CI runs every CTest of the build. Name a system's `<x>_...`. A CPU's tests are
  C programs that link the core, never a shared library loaded from Python:
  they run under the sanitizers like the rest.
- **Python tests:** put them in `tests/<x>/`; CI runs it for each picked system.
- **Nothing built by hand in `ci.yml`:** a test program the build makes is a
  CTest or run by a Python test, so every compiler checks it.
- **Test data:** never commit it. Give it a flag in `tests/fetch_test_roms.py`
  that packs it into a binary form C reads directly, add the flag to the `data`
  job in `ci.yml`, and add a `<X>_SST_REQUIRED`-style setting that CI sets, so
  missing data fails instead of skipping (CTest: `SKIP_RETURN_CODE 77`).
- **Save states:** give `tests/fuzz/seeds.py` a game, so `tests/state_hashes.py`
  checks that every compiler saves the same bytes.

## Rules

### ROMs
- Never commit a ROM, BIOS or game data, not even a test excerpt.
- Never write into a ROM folder, `roms/` included. Games save states and
  battery files next to the ROM; copy it to `scratch/` (git-ignored) and
  run experiments there.
- Load a set by what is inside it, not by file or ZIP names, and ask only
  for the chips the emulation reads.

### Accuracy
- Check against the best reference for the system, not one emulator for
  everything:

  | System | Reference |
  |---|---|
  | Atari 2600 | Stella |
  | Atari 5200 | Altirra |
  | Atari 7800 | A7800 |
  | Arcade boards (CPS-1, CPS-2, Neo Geo) | MAME |
  | FM sound chips | ymfm (MAME's) |
  | Others | the system's best-known accurate emulator, or a hardware test ROM |

- Downloaded reference tools go in `.tools/` (ignored by git).
- Code ported from another project keeps its licence notice and is listed
  in [docs/sources.md](docs/sources.md).

### The verification log
Every change adds one entry to its system's
`docs/verification-log.md` (shared code: [docs/verification-log.md](docs/verification-log.md)),
in the same pull request:

```markdown
## YYYY-MM-DD · <Title>
- What changed.
- How it was checked: the command, the reference and its version, the games.
- The result, with numbers.
- Not checked: what was left out.
```

Test results belong in the log, not in READMEs or roadmaps. The latest
total of each suite is also kept in the system's `docs/tests.md`, updated
in the same pull request as the log entry.

### Docs
- Each system's docs follow [docs/templates.md](docs/templates.md).
- When work is done, its row leaves the roadmap's *Remaining* table in the
  same pull request.
- Save states: a change to what a state holds bumps that system's state
  version.

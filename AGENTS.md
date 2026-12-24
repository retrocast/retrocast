# Notes for AI coding agents

Read [CONTRIBUTING.md](CONTRIBUTING.md) first: its rules apply to you too.
This file adds what an agent working in this repo needs on top.

## Layout

| Folder | Holds |
|---|---|
| `cpu/` | CPU cores and their recompilers, shared between systems |
| `core/` | the frontend (`retrocast`), shared audio chips, ZIP, input logs |
| `systems/<x>/` | one system: `runtime/`, `frontend.c`, `recomp/`, `tests/`, `docs/` |
| `tests/` | Python tests, by system |
| `tools/` | scripts by kind: `arcade/`, `reference/`, `release/`, `gen/` ([index](tools/README.md)) |
| `site/` | the website templates |

[docs/architecture.md](docs/architecture.md) explains the pipeline. A new system or
CPU follows the shared test layout ([CONTRIBUTING.md](CONTRIBUTING.md#a-new-system-or-cpu)):
CI has no per-system steps, so don't add one.

## Working

- **Build:** `cmake -S . -B build -DTESTS=ON -DSYSTEMS=<x>` and
  `cmake --build build --config Release`. Build only the systems you touch.
- **Test:** `RETROCAST_BUILD=build python -m unittest discover -s tests/<x> -t .`,
  and the C tests (`build/<x>_*_tests`). A change to `cpu/` or `core/`
  touches every system that uses it.
- **Memory and undefined behaviour:** `-DSANITIZE=ON` (GCC or Clang) builds with
  AddressSanitizer and UBSan; run the tests with `ASAN_OPTIONS=detect_leaks=0`.
  CI's `clang-asan` job does, and `tests/test_malformed.py` feeds every loader
  broken files. A file a player could have must never crash: refuse it with a reason.
  `-DFUZZ=ON` adds the fuzz targets (`tests/fuzz/`, libFuzzer with Clang;
  CI runs them nightly): `tests/fuzz/run.sh build 60` mutates `tests/roms` against every loader.
- **Threads:** `-DSANITIZE=thread` builds with ThreadSanitizer. CI runs the N64's tests with it nightly
  (`threads.yml`): it is the only system whose core has threads. A race shows in some runs only: repeat a test
  (`ctest -R n64_machine --repeat until-fail:10`).
- **Display shaders:** edit `shader.hlsl`, run `python tools/gen/shaders.py`, then
  `ctest -R shaders_gpu` ([CONTRIBUTING.md](CONTRIBUTING.md#display-shaders)).
- **Reproduce with recordings:** `retrocast game --record f.rcin` and
  `<x>_headless game --replay f.rcin --frames N --ppm out.ppm` replay a
  player's session exactly.
- **Compare with the reference** before guessing: `tools/reference/a2600_stella.py`,
  `tools/reference/a5200_altirra.py`, the MAME Lua scripts. Diff RAM and pictures
  frame by frame; find the first frame that differs.
- **Temporary tracing:** put debug prints behind an environment variable,
  and remove them before committing (`git diff` should show none).

## Don't

- Don't write into ROM folders, `roms/` included: copy a ROM to
  `scratch/` (git-ignored) and work there.
- Don't merge pull requests, push to `main`, or start the site workflow
  unless the maintainer asks.
- Don't put personal details (names, emails) in commits, issues or
  requests to outside services.
- Don't put test results in READMEs or roadmaps; they go in the
  verification log, and each suite's latest total in `docs/tests.md`.
- Don't edit generated files (`build/gen/`, MAME-derived tables, compiled shaders): change
  their generator in `tools/`.

## Reporting back

Say what you checked and how, and end with what you didn't check.

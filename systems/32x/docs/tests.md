# 32X tests

| Suite | Coverage | Latest total |
|---|---|---:|
| `32x_machine` | Both SH-2s boot and exchange data with the 68000. Cartridge bus timing, cache visibility, cache-RAM retention, TAS.B arbitration, SDRAM, DREQ DMA, framebuffer and PWM control, division and serial transfer. | 1/1 |
| Mars Check Program 1.0 (Set 1) | Diagnostic ROM reports completion and zero errors. | 161/161 ROM tests reported passing |
| Mars Check Program 1.0 (Set 2) | Auto demo boots with both SH-2s running from SDRAM and produces a nonblank frame. | 1/1 boot check |
| `sh2_sst` | Shared SH-2 instruction vectors. | 4,515/4,515 |

```sh
ctest --test-dir build-32x -R '^(32x_machine|sh2_sst)$' --output-on-failure
RETROCAST_BUILD=build-32x RETROCAST_32X_DIR=/path/to/32x-library \
  python -m unittest discover -s tests/32x -t .
```

The local tests read the three USA BIOS ZIPs and the Mars Check Program
Set 1 and Set 2 ZIPs from the library. They extract them into scratch space.
Set 1 uses a generated pad recording and verifies the completion signature
and error count from the diagnostic.
The [Set 1 ROM contains 161 tests](https://github.com/notaz/picodrive/issues/96).
The automated result comes from its error counter. Visual and audio checks
were not independently assessed.

## P2 frame reference

Use [`32x_ares.py`](../../../tools/reference/32x_ares.py) as the primary
reference sweep for NTSC 32X cartridges. It runs both machines from reset
with the same cartridge, the same three BIOS files and no pad input.
The output contains the raw captures, BIOS SHA-256 hashes and a CSV of
per-frame RGB555 differences. Missing startup video is marked in the CSV.

Build the pinned ares headless probe from the repository root on Linux or
WSL. The probe loads the supplied firmware and uses the SH-2 interpreter.

```sh
repo="$PWD"
git clone https://github.com/paulomanrique/ares-for-ai.git scratch/ares-32x-reference
git -C scratch/ares-32x-reference checkout --detach f14ca4059b788e1f8e57ccafa98d70b0bdfcb558
git -C scratch/ares-32x-reference apply --unidiff-zero "$repo/tools/reference/32x_ares_probe.patch"
cp tools/reference/32x_ares_probe.cpp scratch/ares-32x-reference/host/ares-probe.cpp
cmake -S scratch/ares-32x-reference -B scratch/ares-32x-reference/build -G Ninja \
  -DARES_CORES=md -DARES_SKIP_DEPS=ON -DARES_BUILD_LOCAL=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build scratch/ares-32x-reference/build --target ares-probe
```

With NumPy and Pillow installed, use a fresh output directory for each run.
Capture 60 frames for Mars Check Set 2 and the run-length demo and 240 for
Knuckles' Chaotix.

```sh
python tools/reference/32x_ares.py run-length.32x scratch/rle-ares \
  --headless build-32x/32x_headless \
  --probe scratch/ares-32x-reference/build/host/ares-probe \
  --firmware m68k.bin master.bin slave.bin --frames 60
```

The sweep exits with status 1 when it finds a frame difference.
[`32x_picodrive.py`](../../../tools/reference/32x_picodrive.py) remains
available for secondary comparisons.

See the [verification log](verification-log.md) for the frame sweep results.

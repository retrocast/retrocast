# SH-2 tests

| Suite | Coverage | Latest total |
|---|---|---:|
| `sh2_sst` | [v1.1.0 instruction vectors](https://github.com/retrocast/sh2-sst/releases/tag/v1.1.0). Register and memory state, data-access order, taken delay slots, saturated multiply-accumulate, misaligned loads, and interrupt delivery. | 1,748/1,748 |

```sh
python tests/fetch_test_roms.py --sst-sh2
cmake -S . -B build-sh2 -G Ninja -DSYSTEMS= -DFRONTEND=OFF -DTESTS=ON
cmake --build build-sh2 --target sh2_sst
ctest --test-dir build-sh2 -R '^sh2_sst$' -V
```

`--sst-sh2` fetches the pinned ZIP and verifies its SHA-256 before packing
the cases. Set `SST_REQUIRED=1` to fail when the corpus is missing.
`RETROCAST_SH2_SST` can point the runner at a packed corpus in another
directory.

The runner checks architectural state and data-access order. The core
advances one instruction or exception per call. Cache, pipeline timing,
peripherals, and bus arbitration, including atomic `TAS.B` arbitration,
belong to machine integration.

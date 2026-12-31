# SH-2 tests

| Suite | Coverage | Latest total |
|---|---|---:|
| `sh2_sst` | [v1.2.0 instruction vectors](https://github.com/retrocast/sh2-sst/releases/tag/v1.2.0). Arithmetic boundaries, register aliasing, delay-slot exceptions, interrupt masking and deferral, misaligned accesses, and `TAS.B` bus-lock callbacks. | 4,515/4,515 |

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

The runner checks architectural state, data-access order, and the acquire
and release callbacks around each required `TAS.B` transaction. Cache,
pipeline timing, peripherals, and shared-bus arbitration belong to machine
integration.

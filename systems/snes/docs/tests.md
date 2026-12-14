# SNES test suites

The latest totals and reference versions are recorded in the
[verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date |
|---|---|---|---|---|
| 65816, all 256 opcodes in both modes | `307c63f5` | 5,080,400 of 5,080,400 | SingleStepTests/65816 v1 | 2026-12-15 |
| 65816 boundary cases | In-tree | 7 of 7 | Expected state and bus trace | 2026-12-15 |

## Running the 65816 tests

```sh
cmake -S cpu/65816 -B build/65816 -DBUILD_TESTING=ON
cmake --build build/65816 --config Release
ctest --test-dir build/65816 -C Release --output-on-failure
```

Set `CPU65816_SST` to the `v1` directory from
[SingleStepTests/65816](https://github.com/SingleStepTests/65816/tree/307c63f5673c8c6b861c52f71ddb89212a227480/v1)
and rerun CTest to include the reference traces. The suite expects one native
and one emulation file for each opcode. The four block-move files carry
100 cases each. Each of the other files carries 10,000 cases.

The runner checks final registers, RAM, the address and data buses, and the
cycle qualifications represented in the corpus. Reset and external interrupt
sequences are covered by standalone tests.

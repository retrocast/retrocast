# Nintendo 64 test suites

The latest totals and reference versions are recorded in the
[verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date |
|---|---|---|---|---|
| VR4300 | In-tree | 5 of 5 | Delay slots and likely branches, an overflow in a delay slot (EPC, BD, the vector), a TLB refill, the Count/Compare interrupt, FPU results and flags | 2026-12-22 |
| dillonb n64-tests | `latest` release, SHA-256 `28ee0af7` | 26 of 26 ROMs | Each ROM's own result in `r30` | 2026-12-22 |
| n64-systemtest, base set (local) | project64 `v3.0.0-1d87f63`, SHA-256 `7ad23b1f` | 604 of the 771 that run before it waits for the RSP | Its own report through the ISViewer; the 167 failures: 121 the machine's (P3), 46 the caches | 2026-12-22 |

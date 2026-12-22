# Nintendo 64 verification log

Newest first.

## 2026-12-22 · P1: the approach

- Read N64Recomp's documentation and the n64-systemtest and dillonb
  n64-tests sources: how the recompiler takes symbols, translates
  instructions, handles delay slots, jump tables, indirect calls and
  relocatable overlays; how each test ROM reports its result (`r30`; text
  through the ISViewer port at `0x13FF0020`).
- No code yet: the decisions are in [approach](approach.md).

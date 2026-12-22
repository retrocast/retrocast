# Nintendo 64

Work in progress ([#75](https://github.com/retrocast/retrocast/issues/75)): not
in the default `SYSTEMS` or the release yet. How it will work:
[approach](docs/approach.md); what comes next: [roadmap](docs/roadmap.md).

## Status

| Part | State | Notes |
|---|---|---|
| CPU (VR4300) | ✅ interpreter | MIPS III, COP0 with the TLB, COP1; [tests](docs/tests.md) |
| RSP | ✅ interpreter | scalar and vector units, DMA; one cycle per instruction, no stalls yet |
| RDP | ✅ software renderer | the same pixels as angrylion's renderer, a few rare cases aside; no timing of its own yet |
| Machine (PI, SI, VI, AI, boot) | 🟡 in progress | boots through the game's own IPL3, no PIF ROM; the VI's filters done; no save chips or Controller Pak yet |
| Recompiler | ✅ CPU code | traced code, one C function per region, run only while RAM holds the same words; `ROMS` does not know the N64 yet |
| Window | ❌ missing | |
| Save states | ❌ missing | |

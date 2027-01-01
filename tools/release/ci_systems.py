"""Which systems a change needs CI to build and test (.github/workflows/ci.yml).

    python tools/release/ci_systems.py BASE HEAD   -> prints systems=["nes","gb"], cmake=nes;gb
                                                      and label=nes, gb (the job names),
                                                      shaders=true when they need recompiling,
                                                      all=every system (main builds them all)

A file under a system's folder (systems/nes/, tests/nes/) selects that system, one
under a CPU's folder (cpu/6502/) the systems using that CPU (CPUS); docs
(any .md, docs/ and systems/<x>/docs/, dist/, release notes and workflow), the
nightly runs (fuzz.yml, threads.yml, tests/fuzz/ but its shared seeds.py) and the site (site/, its
scripts and tests, run in CI's changes job) select nothing; a reference
tool (tools/reference/a2600_*) its system; anything
else (core/, the root CMakeLists.txt, cmake/, shared tests and tools, the CI
workflow) is shared and selects every system. No usable BASE (a new branch,
a force push): every system.
"""
import json
import subprocess
import sys

SYSTEMS = ["nes", "gb", "genesis", "atari2600", "atari7800", "atari5200", "mastersystem", "cps1", "cps2", "neogeo", "pce", "sg1000", "msx", "snes", "n64", "32x"]
CPUS = {"6502": ["nes", "atari2600", "atari7800", "atari5200"], "sm83": ["gb"], "m68k": ["genesis", "cps1", "cps2", "neogeo", "32x"], "z80": ["genesis", "mastersystem", "cps1", "cps2", "neogeo", "sg1000", "msx", "32x"], "huc6280": ["pce"], "65816": ["snes"], "spc700": ["snes"], "vr4300": ["n64"], "sh2": ["32x"]}  # cpu/<name>/ -> systems (CMakeLists.txt CPU_<system>)
REFERENCE = {"a2600": "atari2600", "a5200": "atari5200", "a7800": "atari7800", "nes": "nes", "gb": "gb",
             "genesis": "genesis", "sms": "mastersystem", "pce": "pce", "coleco": "sg1000", "msx": "msx", "snes": "snes", "n64": "n64", "32x": "32x"}  # tools/reference/ name prefix -> system
DOCS = ("docs/", "dist/", ".github/release-notes.md", ".github/workflows/release.yml", "tools/release/make_release.py",
        "site/", "tools/release/site_", "tests/test_site_", ".github/workflows/pages.yml")  # the site: its tests run in the changes job
NIGHTLY = (".github/workflows/fuzz.yml", ".github/workflows/threads.yml", "tests/fuzz/")  # not built here; tests/fuzz/seeds.py is shared


def systems_for(files):
    out = set()
    for f in files:
        if f.endswith(".md") or f.startswith(DOCS) or f in ("LICENSE", ".gitignore"):
            continue
        if f.startswith(NIGHTLY) and f != "tests/fuzz/seeds.py":
            continue
        parts = f.split("/")
        if parts[0] == "systems" and len(parts) > 3 and parts[2] == "docs":
            continue
        own = [s for s in SYSTEMS if f.startswith(("systems/%s/" % s, "tests/%s/" % s))]
        if f.startswith("tools/reference/"):  # a2600_stella.py: its system's tests use it
            own = [REFERENCE[k] for k in REFERENCE if f[16:].lower().startswith(k)]
        if f.startswith("systems/atari2600/runtime/"):
            own.append("atari7800")
        if f.startswith("systems/genesis/runtime/"):
            own.append("32x")
        if f == "systems/mastersystem/tests/random_rom.c":  # the SG-1000's and MSX's recompiler test ROM too
            own += ["sg1000", "msx"]
        if parts[0] == "cpu" and len(parts) > 2 and CPUS.get(parts[1]) == []:
            continue  # a CPU no system uses yet: the changes job tests it on its own
        if parts[0] == "cpu" and len(parts) > 2:
            own = CPUS.get(parts[1], [])  # an unknown CPU: [] below selects every system
        if not own:
            return list(SYSTEMS)
        out.update(own)
    return [s for s in SYSTEMS if s in out]


def label(picked):
    """What the CI job names show: "all" for every system, else the systems."""
    return "all" if picked == SYSTEMS else ", ".join(picked)


def shaders(files):
    """Could the committed shader files no longer be what tools/gen/shaders.py makes?"""
    return any(f.startswith("core/frontend/shaders/") and not f.endswith("/test.c") or
               f.startswith("systems/n64/gpu/") and not f.endswith(("rdp_gpu.c", "rdp_gpu.h")) or
               f in ("tools/gen/shaders.py", ".github/workflows/ci.yml") for f in files)


def changed(base, head):
    if not base or set(base) == {"0"}:
        return None
    if subprocess.run(["git", "cat-file", "-e", base + "^{commit}"], capture_output=True).returncode:
        return None
    r = subprocess.run(["git", "diff", "--name-only", base, head], capture_output=True, text=True)
    return r.stdout.split() if r.returncode == 0 else None


if __name__ == "__main__":
    files = changed(*sys.argv[1:3]) if len(sys.argv) >= 3 else None
    picked = list(SYSTEMS) if files is None else systems_for(files)
    print("systems=" + json.dumps(picked))
    print("cmake=" + ";".join(picked))
    print("label=" + label(picked))
    print("shaders=" + ("true" if files is None or shaders(files) else "false"))
    print("all=" + ";".join(SYSTEMS))

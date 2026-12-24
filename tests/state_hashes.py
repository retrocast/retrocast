"""Save states are the same bytes on every build (core/state_file.c, layout).

  python tests/state_hashes.py BUILD OUT   save one state per built system with
      BUILD's retrocast, and write "system game sha256" lines to OUT
  python tests/state_hashes.py --compare FILE...   exit 1 if a game's hash
      differs between the files (CI: one file per compiler)

The games are the test ROMs and tests/fuzz/seeds.py's sets and made-up games,
so a system is checked once it has one here. Each state is taken at frame 60:
the same moment on every build, so the same file, padding and pointers
included (the saves clear them). Each game is also opened in the window program.
"""
import glob
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
ROMS = os.path.join(ROOT, "tests", "roms")


def games(seeds):
    """(system, game, extra arguments) for every system that has a game."""
    gb = sorted(glob.glob(os.path.join(ROMS, "gb", "**", "*.gb"), recursive=True))
    return [
        ("nes", os.path.join(ROMS, "nestest.nes"), []),
        ("gb", gb[0] if gb else "", []),
        ("genesis", os.path.join(ROMS, "genesis", "VDPFIFOTesting.bin"), []),
        ("atari5200", os.path.join(ROMS, "atari5200", "acid5200", "acid5200.rom"), ["--system", "atari5200"]),
        ("atari2600", os.path.join(seeds, "games", "game.a26"), []),
        ("atari7800", os.path.join(seeds, "games", "game.a78"), []),
        ("mastersystem", os.path.join(seeds, "games", "game.sms"), []),
        ("mastersystem", os.path.join(seeds, "games", "game.gg"), []),
        ("pce", os.path.join(seeds, "games", "game.pce"), []),
        ("sg1000", os.path.join(seeds, "games", "game.sg"), []),
        ("msx", os.path.join(seeds, "games", "game.rom"), []),
        ("snes", os.path.join(seeds, "games", "game.sfc"), []),
        ("snes", os.path.join(seeds, "games", "sa1.sfc"), []),
        ("n64", os.path.join(ROMS, "n64", "dillon", "basic.z64"), []),
        ("cps1", os.path.join(seeds, "fuzz_cps1", "ffight.zip"), []),
        ("cps2", os.path.join(seeds, "fuzz_cps2", "ssf2t.zip"), []),
        ("neogeo", os.path.join(seeds, "fuzz_neogeo", "mslug.zip"), []),
    ]


def chunk(path):
    """The state's chunk data (core/state_file.c): its header and parts."""
    with open(path, "rb") as f:
        data = f.read()
    at = data.index(b"rcSt") + 4
    return data[at:at + int.from_bytes(data[at - 8:at - 4], "big")]


def save(build, out):
    exe = os.path.join(build, "retrocast" + (".exe" if os.name == "nt" else ""))
    if not os.path.exists(exe):
        sys.exit("%s: not built" % exe)
    systems = os.environ.get("SYSTEMS", "").replace(";", " ").split()
    if not systems and os.path.exists(os.path.join(build, "CMakeCache.txt")):  # the build's own: opt-in systems may be absent
        with open(os.path.join(build, "CMakeCache.txt")) as f:
            systems = next((l.split("=", 1)[1].strip().replace(";", " ").split() for l in f if l.startswith("SYSTEMS:")), [])
    lines = []
    with tempfile.TemporaryDirectory() as tmp:
        seeds = os.path.join(tmp, "seeds")
        subprocess.run([sys.executable, os.path.join(ROOT, "tests", "fuzz", "seeds.py"), seeds], check=True)
        shutil.copy(exe, tmp)
        open(os.path.join(tmp, "portable.txt"), "w").close()  # its settings there, not in the user's folder
        for system, game, extra in games(seeds):
            if systems and system not in systems:
                continue
            if not os.path.exists(game):
                sys.exit("%s: no game %s" % (system, game))
            folder = tempfile.mkdtemp(dir=tmp)  # the game, with the BIOS and DSP files it reads beside it
            for f in [game, os.path.join(seeds, "qsound.zip"), os.path.join(seeds, "5200.rom"), os.path.join(seeds, "games", "msx.rom")]:
                shutil.copy(f, folder)
            name = os.path.basename(game)
            state = os.path.join(folder, "s.state.png")
            r = subprocess.run([exe, "--headless", os.path.join(folder, name), *extra, "--frames", "60", "--save", state],
                               capture_output=True, text=True, timeout=600)
            if r.returncode or not os.path.exists(state):
                sys.exit("%s %s: no state saved\n%s%s" % (system, name, r.stdout, r.stderr))
            # the window program picks the system itself (sdl3_main.c), not as --headless does: SDL's dummy driver shows it to nobody
            r = subprocess.run([os.path.join(tmp, os.path.basename(exe)), os.path.join(folder, name), *extra, "--frames", "5"],
                               capture_output=True, text=True, timeout=600, env={**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"})
            if r.returncode:
                sys.exit("%s %s: not opened in the window\n%s%s" % (system, name, r.stdout, r.stderr))
            lines.append("%s %s %s" % (system, name, hashlib.sha256(chunk(state)).hexdigest()))
    with open(out, "w", newline="\n") as f:
        f.write("".join(line + "\n" for line in lines))
    print("\n".join(lines))


def compare(files):
    seen = {}  # (system, game) -> {hash: [files]}
    for path in files:
        with open(path) as f:
            for line in f:
                system, game, digest = line.split()
                seen.setdefault((system, game), {}).setdefault(digest, []).append(os.path.basename(path))
    bad = 0
    for (system, game), digests in sorted(seen.items()):
        if len(digests) > 1:
            bad = 1
            print("%s %s: the state differs between builds: %s" % (
                system, game, "; ".join("%s %s" % (d[:12], ", ".join(fs)) for d, fs in digests.items())))
    print("%d games, %d files: %s" % (len(seen), len(files), "states differ" if bad else "the same state on every build"))
    return bad


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[1] == "--compare":
        sys.exit(compare(sys.argv[2:]))
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    save(sys.argv[1], sys.argv[2])

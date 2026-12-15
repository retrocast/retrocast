"""Prepare a cartridge, collect optional hints, and emit the game's blocks."""

import argparse
import os
from pathlib import Path
import subprocess

from cartridge import header, inspect, word
from generate import generate, load_traces


def firmware(name, default, source):
    configured = os.environ.get(name)
    if configured:
        return Path(configured).resolve()
    for candidate in (Path.cwd() / default, source.parent / default):
        if candidate.is_file():
            return candidate
    return None


def seeds(rom, h, hirom):
    # Reset enters emulation mode. Interrupt entry may use any native
    # M/X combination. Only known entry bytes are folded into the blocks.
    entries = {}
    for offset in (60, 58, 62, 52, 56, 36, 38, 40, 42, 46):
        pc = word(h, offset)
        if pc < 0x8000:
            continue
        opcode = rom[pc if hirom else pc & 0x7FFF]
        for mode in ((4,) if offset >= 52 else range(4)):
            entries[mode << 24 | pc] = opcode
    return entries


def build(args):
    image, _ = inspect(args.rom)
    selected = header(image) if image else None
    if selected is None:
        raise ValueError(f"{args.rom}: expected a single SNES cartridge")
    rom, h, hirom = selected
    hash_value = 14695981039346656037
    for byte in rom:
        hash_value = ((hash_value ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    identity = str(len(rom)), f"{hash_value:016x}", str(hirom)
    entries = seeds(rom, h, hirom)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if args.runner:
        env = os.environ.copy()
        names = {"SNES_DSP1": "dsp1.rom", "SNES_DSP1B": "dsp1b.rom"}
        for name, default in names.items():
            path = firmware(name, default, args.rom)
            if path:
                env[name] = str(path)
        ipl = firmware("SNES_IPL", "ipl.rom", args.rom)
        # A cartridge that needs a missing DSP dump can still be translated
        # at its vector entries. The dump is required when the game runs.
        chip = "SNES_DSP1" if h[:10] == b"PILOTWINGS" else "SNES_DSP1B"
        if h[22] in (3, 5) and chip not in env:
            print(f"{args.rom.name}: AUTO_HINTS needs {chip}; using vector entries")
        else:
            cart = args.output.with_name("trace-cart.sfc")
            trace = args.output.with_name("auto.trace")
            cart.write_bytes(rom)
            try:
                subprocess.run([args.runner, "--trace", trace, "--play", cart, ipl or "-",
                                str(args.frames), "-"], env=env, check=True)
                traced_identity, traced = load_traces([trace])
                if traced_identity != identity:
                    raise ValueError("automatic trace used a different cartridge")
                entries.update(traced)
            finally:
                cart.unlink()

    with args.output.open("w", encoding="ascii", newline="\n") as out:
        if args.embed:
            print("static const uint8_t embedded_rom[] = {", file=out)
            for at in range(0, len(rom), 24):
                print("    " + "".join(f"0x{v:02x}," for v in rom[at:at + 24]), file=out)
            print("};", file=out)
        generate(out, identity, entries, "embedded_rom" if args.embed else "NULL")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--embed", action="store_true")
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--frames", type=int, default=6000)
    args = parser.parse_args()
    try:
        build(args)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()

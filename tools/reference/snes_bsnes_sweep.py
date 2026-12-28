"""Compare SNES library checkpoints with bsnes, using scratch copies of ROMs."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import zipfile

from PIL import Image, ImageChops
from genesis_blastem import build

ROM_SUFFIXES = {".sfc", ".smc", ".swc", ".fig"}
FIELDS = ("game", "frame", "status", "exact", "within_8", "ours_colors",
          "reference_colors", "detail")
# bsnes libretro's default video palette applies gamma 1.5 below the midpoint.
BSNES_GAMMA = [int(32767 * (v * 257 / 32767) ** 1.5) >> 8 if v < 128 else v
               for v in range(256)] * 3
# Its default lets a coprocessor ignore the S-CPU's use of the bus: an SA-1 then runs too fast.
# Its default power-on memory is random, so a picture could differ from run to run.
# Its default also replaces the Cx4 and DSP programs by hand-written ones, without their time.
ACCURATE = ["--option", "bsnes_coprocessor_delayed_sync=OFF",
            "--option", "bsnes_entropy=None", "--option", "bsnes_coprocessor_prefer_hle=OFF"]


def run(command, cwd):
    return subprocess.run(command, cwd=cwd, capture_output=True, text=True,
                          errors="replace", timeout=90)


def rom_data(path):
    if path.suffix.lower() != ".zip":
        if path.stat().st_size <= 16 * 1024 * 1024:
            return path.read_bytes()
        raise ValueError("cartridge exceeds 16 MiB")
    with zipfile.ZipFile(path) as archive:
        members = [member for member in archive.infolist()
                   if Path(member.filename).suffix.lower() in ROM_SUFFIXES
                   and 32768 <= member.file_size <= 16 * 1024 * 1024]
        if len(members) != 1:
            raise ValueError(f"{len(members)} cartridge images in archive")
        return archive.read(members[0])


def compare(ours_path, ref_path):
    with Image.open(ours_path) as ours, Image.open(ref_path) as ref:
        # The default libretro viewport crops overscan to the same scanlines
        # as the 224-line mode. Retrocast's first stored row is scanline 1.
        for scale in (1, 2):
            if ours.height == 239 * scale and ref.height == 224 * scale:
                top = 7 * scale
                ours = ours.crop((0, top, ours.width, top + ref.height))
                break
        if ours.size != ref.size:
            if ours.width * 2 == ref.width:
                ours = ours.resize((ref.width, ours.height), Image.Resampling.NEAREST)
            elif ref.width * 2 == ours.width:
                ref = ref.resize((ours.width, ref.height), Image.Resampling.NEAREST)
            if ours.height * 2 == ref.height:
                ours = ours.resize((ours.width, ref.height), Image.Resampling.NEAREST)
            elif ref.height * 2 == ours.height:
                ref = ref.resize((ref.width, ours.height), Image.Resampling.NEAREST)
        ours_colors = len(ours.getcolors(32768) or [])
        ref_colors = len(ref.getcolors(32768) or [])
        if ours.size != ref.size:
            return ("geometry differs", "", "", ours_colors, ref_colors,
                    f"{ours.width}x{ours.height} vs {ref.width}x{ref.height}")
        r, g, b = ImageChops.difference(ours.point(BSNES_GAMMA), ref).split()
        error = ImageChops.lighter(r, ImageChops.lighter(g, b)).histogram()
        pixels = ours.width * ours.height
        return ("compared", error[0] / pixels, sum(error[:9]) / pixels,
                ours_colors, ref_colors, "")


def check(path, args, reference):
    with TemporaryDirectory(dir=args.out) as tmp:
        folder = Path(tmp)
        rom = folder / "game.sfc"
        try:
            rom.write_bytes(rom_data(path))
            shots = [(frame, folder / f"ours-{frame}.ppm") for frame in args.frames]
            captures = [part for frame, path in shots for part in (str(frame), path)]
            result = run([args.headless, rom, *captures], folder)
            if result.returncode:
                status = "unsupported" if result.returncode == 3 else "headless error"
                return [(path.name, "", status, "", "", "", "", result.stderr.strip()[:200])]
            result = run([reference, args.core, rom, ",".join(map(str, args.frames)), folder, *ACCURATE], folder)
            if result.returncode:
                raise ValueError("bsnes: " + result.stderr.strip()[:160])
            return [(path.name, frame, *compare(ppm, folder / f"{frame:05}.ppm"))
                    for frame, ppm in shots]
        except (OSError, ValueError, zipfile.BadZipFile, subprocess.TimeoutExpired) as error:
            return [(path.name, "", "error", "", "", "", "", str(error)[:200])]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("roms", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--headless", type=Path, required=True)
    parser.add_argument("--core", type=Path, required=True)
    parser.add_argument("--frames", type=int, nargs="+", default=[120, 600])
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))
    args = parser.parse_args()
    if args.frames != sorted(set(args.frames)) or min(args.frames) < 1 or args.jobs < 1:
        parser.error("frames must be positive and increasing, and jobs must be positive")
    for name in ("headless", "core", "out"):
        setattr(args, name, getattr(args, name).resolve())
    args.out.mkdir(parents=True, exist_ok=True)
    reference = Path(build(str(args.core))).resolve()
    sources = sorted(path for path in args.roms.iterdir()
                     if path.is_file() and path.suffix.lower() in ROM_SUFFIXES | {".zip"})
    with (args.out / "sweep.csv").open("w", newline="", encoding="utf-8") as file,             ThreadPoolExecutor(max_workers=args.jobs) as pool:
        writer = csv.writer(file)
        writer.writerow(FIELDS)
        for i, rows in enumerate(pool.map(lambda p: check(p, args, reference), sources), 1):
            writer.writerows(rows)
            if i % 25 == 0 or i == len(sources):
                file.flush()
                print(f"{i}/{len(sources)}", flush=True)


if __name__ == "__main__":
    main()

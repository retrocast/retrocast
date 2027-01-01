"""Compare each frame from Retrocast's 32X machine with a PicoDrive core."""

import argparse
import csv
import os
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[2]


def ppm(path):
    with path.open("rb") as image:
        magic = image.readline().strip()
        width, height = map(int, image.readline().split())
        depth = image.readline().strip()
        pixels = image.read()
    if magic != b"P6" or depth != b"255" or len(pixels) != width * height * 3:
        raise ValueError(f"{path}: invalid PPM")
    return (width, height), memoryview(pixels).cast("B")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cart", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--firmware", type=Path, nargs=3, required=True,
                        metavar=("M68K", "MASTER", "SLAVE"))
    parser.add_argument("--headless", type=Path, required=True)
    parser.add_argument("--core", type=Path, required=True)
    parser.add_argument("--frames", type=int, default=120)
    parser.add_argument("--replay", type=Path)
    args = parser.parse_args()
    if args.frames < 1:
        parser.error("--frames must be positive")

    ours, theirs = args.output / "retrocast", args.output / "picodrive"
    for folder in (ours, theirs):
        folder.mkdir(parents=True, exist_ok=True)
    exe = args.output / ("libretro_dump.exe" if os.name == "nt" else "libretro_dump")
    libraries = [] if os.name == "nt" else ["-ldl"]
    subprocess.run(["gcc", "-O2", ROOT / "tools/reference/libretro_dump.c",
                    "-o", exe, *libraries], check=True)
    replay = ["--replay", args.replay] if args.replay else []
    subprocess.run([args.headless.resolve(), args.cart, *args.firmware, "--frames",
                    str(args.frames), "--dump", ours, *replay], check=True)
    frame_list = ",".join(map(str, range(1, args.frames + 1)))
    subprocess.run([exe.resolve(), args.core.resolve(), args.cart, frame_list, theirs,
                    "--pictures", *replay], check=True)

    first = None
    with (args.output / "diff.csv").open("w", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(["frame", "retrocast_size", "picodrive_size", "different_pixels_rgb555"])
        for frame in range(1, args.frames + 1):
            name = f"{frame:05d}.ppm"
            ours_size, ours_bytes = ppm(ours / name)
            theirs_size, theirs_bytes = ppm(theirs / name)
            # PicoDrive gives RGB565, the 32X palette stores RGB555.
            if ours_size == theirs_size:
                different = sum(
                    any((ours_bytes[i + c] ^ theirs_bytes[i + c]) & 0xf8 for c in range(3))
                    for i in range(0, len(ours_bytes), 3)
                )
            else:
                different = "size"
            if different and first is None:
                first = frame
            writer.writerow([frame, ours_size, theirs_size, different])
    print(f"first different frame: {first if first is not None else 'none'}")
    print(args.output / "diff.csv")
    return first is not None


if __name__ == "__main__":
    raise SystemExit(main())

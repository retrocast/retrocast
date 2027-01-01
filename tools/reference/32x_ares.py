"""Sweep NTSC 32X cartridge frames against the same-BIOS ares probe."""

import argparse
import csv
import hashlib
import os
from pathlib import Path
import subprocess
import sys

import numpy as np
from PIL import Image


FIRMWARE = (("ARES_32X_VECTOR", 256), ("ARES_32X_MASTER", 2048), ("ARES_32X_SLAVE", 1024))


def rgb555(path, *, ares=False):
    with Image.open(path) as image:
        pixels = np.asarray(image.convert("RGB"))
    if ares:
        # ares's NTSC overscan viewport starts at (65, 11) in this capture.
        # Use the center of each four-sample group in the active picture.
        if pixels.shape != (243, 1415, 3):
            raise ValueError(f"{path}: expected the 1415×243 NTSC overscan image")
        pixels = pixels[11:235, 67:1345:4]
    return pixels >> 3


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cart", type=Path)
    parser.add_argument("output", type=Path, help="new output directory")
    parser.add_argument("--headless", required=True, type=Path)
    parser.add_argument("--probe", required=True, type=Path)
    parser.add_argument("--firmware", required=True, nargs=3, type=Path,
                        metavar=("M68K", "MASTER", "SLAVE"))
    parser.add_argument("--frames", type=int, default=120)
    args = parser.parse_args()
    if args.frames < 1:
        parser.error("--frames must be positive")
    firmware = [path.resolve() for path in args.firmware]
    env = os.environ.copy()
    hashes = []
    for (name, size), path in zip(FIRMWARE, firmware):
        if not path.is_file() or path.stat().st_size != size:
            parser.error(f"{path}: expected a {size}-byte firmware image")
        env[name] = str(path)
        hashes.append(f"{name} {hashlib.sha256(path.read_bytes()).hexdigest()}")

    ours, theirs = args.output / "retrocast", args.output / "ares"
    args.output.mkdir(parents=True)
    ours.mkdir()
    theirs.mkdir()
    (args.output / "firmware.sha256").write_text("\n".join(hashes) + "\n", encoding="ascii")
    subprocess.run([args.headless.resolve(), args.cart.resolve(), *firmware,
                    "--frames", str(args.frames), "--dump", ours.resolve()], check=True)
    subprocess.run([args.probe.resolve(), args.cart.resolve(), theirs.resolve(), str(args.frames)],
                   env=env, check=True)

    first = None
    compared = different_frames = 0
    with (args.output / "diff.csv").open("w", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(["frame", "status", "different_pixels_rgb555", "retrocast_nonblack", "ares_nonblack"])
        for frame in range(1, args.frames + 1):
            retrocast = rgb555(ours / f"{frame:05d}.ppm")
            path = theirs / f"{frame:05d}.png"
            if not path.exists():
                if compared or frame == args.frames:
                    raise FileNotFoundError(path)
                writer.writerow([frame, "ares_no_video", "", bool(retrocast.any()), ""])
                continue
            ares = rgb555(path, ares=True)
            compared += 1
            status, different = "compared", ""
            if retrocast.shape == ares.shape:
                different = int(np.count_nonzero(np.any(retrocast != ares, axis=2)))
            else:
                status = "size_mismatch"
            if different or status == "size_mismatch":
                different_frames += 1
                if first is None:
                    first = frame
            writer.writerow([frame, status, different, bool(retrocast.any()), bool(ares.any())])

    print(f"{different_frames}/{compared} frames differ. First difference: {first or 'none'}.")
    print(args.output / "diff.csv")
    return int(first is not None)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"32x_ares: {error}", file=sys.stderr)
        raise SystemExit(2)

"""Compile the window's display shaders (core/frontend/shaders/<name>/shader.hlsl)
for SDL's GPU renderer: SPIR-V (Vulkan) and DXIL (Direct3D 12) with DXC,
MSL (Metal) from the SPIR-V with SPIRV-Cross, as SDL_shadercross does.
The outputs are committed and embedded by CMake, so a build needs neither
tool; each folder's shader.sha256 records which source they were made
from (tests/test_shaders.py checks it) and the tools' versions.

    python tools/gen/shaders.py [--dxc PATH] [--spirv-cross PATH]

Defaults: .tools/dxc/bin/x64/dxc.exe (DirectXShaderCompiler's release zip
unpacked) and .tools/spirv-cross-build/Release/spirv-cross.exe (SPIRV-Cross
built with CMake); on other systems, dxc and spirv-cross on the PATH."""
import argparse
import hashlib
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DIR = os.path.join(ROOT, "core", "frontend", "shaders")


def default(windows_path, name):
    path = os.path.join(ROOT, windows_path)
    return path if os.name == "nt" and os.path.exists(path) else name


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dxc", default=default(".tools/dxc/bin/x64/dxc.exe", "dxc"))
    ap.add_argument("--spirv-cross", default=default(".tools/spirv-cross-build/Release/spirv-cross.exe", "spirv-cross"))
    a = ap.parse_args()
    run = lambda *cmd: subprocess.run(cmd, check=True)
    tool = lambda *cmd: (lambda r: (r.stdout + r.stderr).splitlines()[0].strip())(subprocess.run(cmd, capture_output=True, text=True))
    made_with = "# dxc %s; spirv-cross %s\n" % (tool(a.dxc, "--version"), tool(a.spirv_cross, "--revision").split(" Timestamp")[0])
    for name in sorted(os.listdir(DIR)):
        stem = os.path.join(DIR, name, "shader")
        if not os.path.exists(stem + ".hlsl"):
            continue
        run(a.dxc, "-T", "ps_6_0", "-E", "main", "-spirv", "-fspv-target-env=vulkan1.0", "-Fo", stem + ".spv", stem + ".hlsl")
        run(a.dxc, "-T", "ps_6_0", "-E", "main", "-Fo", stem + ".dxil", stem + ".hlsl")
        run(a.spirv_cross, stem + ".spv", "--msl", "--msl-version", "20100", "--output", stem + ".msl")
        with open(stem + ".msl", "rb") as f:  # SPIRV-Cross writes CRLF on Windows
            msl = f.read().replace(b"\r\n", b"\n")
        with open(stem + ".msl", "wb") as f:
            f.write(msl)
        with open(stem + ".hlsl", "rb") as f:
            digest = hashlib.sha256(f.read().replace(b"\r\n", b"\n")).hexdigest()
        with open(stem + ".sha256", "w", newline="\n") as f:
            f.write("%s  shader.hlsl\n%s" % (digest, made_with))
        print(name)


if __name__ == "__main__":
    sys.exit(main())

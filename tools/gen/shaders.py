"""Compile the window's display shaders (core/frontend/shaders/<name>/shader.hlsl)
for SDL's GPU renderer: SPIR-V (Vulkan) and DXIL (Direct3D 12) with DXC,
MSL (Metal) from the SPIR-V with SPIRV-Cross, as SDL_shadercross does.
The outputs are committed and embedded by CMake, so a build needs neither
tool; each folder's shader.sha256 records which source they were made
from (tests/test_shaders.py checks it).

    python tools/gen/shaders.py --get-tools    once (Windows): into .tools/
    python tools/gen/shaders.py [--dxc PATH] [--spirv-cross PATH]

The versions are locked below and no other is accepted: the same source
then gives the same files, which CI's shaders job checks. To update a tool,
change its lines here, get it and commit the files it makes.
Defaults: .tools/dxc/bin/x64/dxc.exe and
.tools/spirv-cross-build/Release/spirv-cross.exe; on other systems, dxc and
spirv-cross on the PATH."""
import argparse
import hashlib
import io
import os
import subprocess
import sys
import urllib.request
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DIR = os.path.join(ROOT, "core", "frontend", "shaders")

DXC_VERSION = "1.10.2611.19"  # as dxc --version names it
DXC_ZIP = "https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.10.2611/dxc_2026_11_26.zip"
DXC_SHA256 = "c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113"
SPIRV_CROSS_TAG = "vulkan-sdk-1.4.370.0"  # as spirv-cross --revision names it


def get_tools():
    tools = os.path.join(ROOT, ".tools")
    with urllib.request.urlopen(DXC_ZIP) as r:
        data = r.read()
    if hashlib.sha256(data).hexdigest() != DXC_SHA256:
        sys.exit(DXC_ZIP + ": not the file expected (DXC_SHA256)")
    zipfile.ZipFile(io.BytesIO(data)).extractall(os.path.join(tools, "dxc"))
    src, build = os.path.join(tools, "spirv-cross-src"), os.path.join(tools, "spirv-cross-build")
    git = lambda *cmd: subprocess.run(("git", "-C", src) + cmd, check=True)
    if not os.path.isdir(src):
        os.makedirs(src)
        git("init", "-q")
    git("fetch", "-q", "--depth", "1", "https://github.com/KhronosGroup/SPIRV-Cross.git", "tag", SPIRV_CROSS_TAG)
    git("checkout", "-q", SPIRV_CROSS_TAG)
    subprocess.run(["cmake", "-S", src, "-B", build, "-DSPIRV_CROSS_ENABLE_TESTS=OFF"], check=True)
    subprocess.run(["cmake", "--build", build, "--config", "Release", "--parallel", "--target", "spirv-cross"], check=True)


def need(version, *cmd):
    """Stops unless the tool names this version."""
    try:
        r = subprocess.run(cmd, capture_output=True, text=True)
    except OSError as e:
        sys.exit("%s: %s\nGet it with --get-tools (Windows)." % (cmd[0], e))
    if version not in (r.stdout + r.stderr).replace("(", " ").replace(")", " ").split():
        sys.exit("%s is not version %s, which this repo uses (--get-tools gets it):\n%s" % (cmd[0], version, r.stdout + r.stderr))


def default(windows_path, name):
    path = os.path.join(ROOT, windows_path)
    return path if os.name == "nt" and os.path.exists(path) else name


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dxc", default=default(".tools/dxc/bin/x64/dxc.exe", "dxc"))
    ap.add_argument("--spirv-cross", default=default(".tools/spirv-cross-build/Release/spirv-cross.exe", "spirv-cross"))
    ap.add_argument("--get-tools", action="store_true", help="download DXC and build SPIRV-Cross, the versions locked here")
    a = ap.parse_args()
    if a.get_tools:
        return get_tools()
    need(DXC_VERSION, a.dxc, "--version")
    need(SPIRV_CROSS_TAG, a.spirv_cross, "--revision")
    run = lambda *cmd: subprocess.run(cmd, check=True)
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
            f.write("%s  shader.hlsl\n" % digest)
        print(name)


if __name__ == "__main__":
    sys.exit(main())

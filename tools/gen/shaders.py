"""Compile the window's display shaders (core/frontend/shaders/<name>/shader.hlsl)
for SDL's GPU renderer: SPIR-V (Vulkan) and DXIL (Direct3D 12) with DXC,
MSL (Metal) from the SPIR-V with SPIRV-Cross, as SDL_shadercross does; and
GLSL for the browser page's WebGL 2 (core/frontend/web), the same way.
The outputs are committed and embedded by CMake, so a build needs neither
tool; each folder's shader.sha256 records which source they were made
from (tests/test_shaders.py checks it).

    python tools/gen/shaders.py --get-tools    once (Windows or Linux, x64): into .tools/
    python tools/gen/shaders.py [--dxc PATH] [--spirv-cross PATH]

The versions are locked below and no other is accepted: the same source
then gives the same files, which CI's shaders job checks. To update a tool,
change its lines here, get it and commit the files it makes.
Defaults: what --get-tools got, else dxc and spirv-cross on the PATH."""
import argparse
import hashlib
import io
import os
import platform
import subprocess
import sys
import tarfile
import urllib.request
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DIR = os.path.join(ROOT, "core", "frontend", "shaders")

DXC_VERSION = "1.10.2611.19"  # as dxc --version names it
DXC_RELEASE = "https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.10.2611/"
DXC_FILES = {  # system: the release's file and its SHA-256
    "Windows": ("dxc_2026_11_26.zip", "c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113"),
    "Linux": ("linux_dxc_2026_11_25.x86_x64.tar.gz", "71ee050836a94a9086dd8dfae37c7aa82e7bec55743f4601c3c38d6fb648f005"),
}
SPIRV_CROSS_TAG = "vulkan-sdk-1.4.370.0"  # as spirv-cross --revision names it

TOOLS = os.path.join(ROOT, ".tools")
SUFFIX = "" if os.name == "nt" else "-linux"  # one checkout may serve Windows and WSL
DXC_DIR, CROSS_BUILD = os.path.join(TOOLS, "dxc" + SUFFIX), os.path.join(TOOLS, "spirv-cross-build" + SUFFIX)
DXC = os.path.join(DXC_DIR, "bin", *(["x64", "dxc.exe"] if os.name == "nt" else ["dxc"]))
SPIRV_CROSS = os.path.join(CROSS_BUILD, *(["Release", "spirv-cross.exe"] if os.name == "nt" else ["spirv-cross"]))


def get_tools():
    if platform.system() not in DXC_FILES or platform.machine().lower() not in ("amd64", "x86_64"):
        sys.exit("--get-tools: Windows or Linux on x64 only (DXC's release has no other build)")
    name, sha256 = DXC_FILES[platform.system()]
    with urllib.request.urlopen(DXC_RELEASE + name) as r:
        data = r.read()
    if hashlib.sha256(data).hexdigest() != sha256:
        sys.exit(name + ": not the file expected (DXC_FILES)")
    if name.endswith(".zip"):
        zipfile.ZipFile(io.BytesIO(data)).extractall(DXC_DIR)
    else:
        tarfile.open(fileobj=io.BytesIO(data)).extractall(DXC_DIR, filter="data")
    src, build = os.path.join(TOOLS, "spirv-cross-src"), CROSS_BUILD
    git = lambda *cmd: subprocess.run(("git", "-C", src) + cmd, check=True)
    if not os.path.isdir(src):
        os.makedirs(src)
        git("init", "-q")
    git("fetch", "-q", "--depth", "1", "https://github.com/KhronosGroup/SPIRV-Cross.git", "tag", SPIRV_CROSS_TAG)
    git("checkout", "-q", SPIRV_CROSS_TAG)
    subprocess.run(["cmake", "-S", src, "-B", build, "-DSPIRV_CROSS_ENABLE_TESTS=OFF", "-DCMAKE_BUILD_TYPE=Release"], check=True)
    subprocess.run(["cmake", "--build", build, "--config", "Release", "--parallel", "--target", "spirv-cross"], check=True)


def need(version, *cmd):
    """Stops unless the tool names this version."""
    try:
        r = subprocess.run(cmd, capture_output=True, text=True)
    except OSError as e:
        sys.exit("%s: %s\nGet it with --get-tools (Windows, Linux)." % (cmd[0], e))
    if version not in (r.stdout + r.stderr).replace("(", " ").replace(")", " ").split():
        sys.exit("%s is not version %s, which this repo uses (--get-tools gets it):\n%s" % (cmd[0], version, r.stdout + r.stderr))


def default(path, name):
    return path if os.path.exists(path) else name


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dxc", default=default(DXC, "dxc"))
    ap.add_argument("--spirv-cross", default=default(SPIRV_CROSS, "spirv-cross"))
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
        run(a.spirv_cross, stem + ".spv", "--es", "--version", "300", "--output", stem + ".glsl")
        for text in (stem + ".msl", stem + ".glsl"):  # SPIRV-Cross writes CRLF on Windows
            with open(text, "rb") as f:
                data = f.read().replace(b"\r\n", b"\n")
            with open(text, "wb") as f:
                f.write(data)
        with open(stem + ".hlsl", "rb") as f:
            digest = hashlib.sha256(f.read().replace(b"\r\n", b"\n")).hexdigest()
        with open(stem + ".sha256", "w", newline="\n") as f:
            f.write("%s  shader.hlsl\n" % digest)
        print(name)


if __name__ == "__main__":
    sys.exit(main())

"""Compile the window's display shaders (core/frontend/shaders/<name>/shader.hlsl)
and the N64's RDP (systems/n64/gpu/rdp.hlsl, compute: WGSL, no GLSL) and fast
graphics (hle.hlsl beside it, for the window alone)
for SDL's GPU API: SPIR-V (Vulkan) and DXIL (Direct3D 12) with DXC,
MSL (Metal) from the SPIR-V with SPIRV-Cross, as SDL_shadercross does; and
GLSL for the browser page's WebGL 2 (core/frontend/web), the same way. The
RDP's for its WebGPU: WGSL from the SPIR-V with Tint, Dawn's (and Chrome's) compiler.
The outputs are committed and embedded by CMake, so a build needs none of the
tools; each folder's .sha256 records which sources they were made
from (tests/test_shaders.py checks it).

    python tools/gen/shaders.py --get-tools    once (Windows or Linux, x64): into .tools/
    python tools/gen/shaders.py [--dxc PATH] [--spirv-cross PATH] [--tint PATH]

The versions are locked below and no other is accepted: the same source
then gives the same files, which CI's shaders job checks. To update a tool,
change its lines here, get it and commit the files it makes.
Defaults: what --get-tools got, else dxc, spirv-cross and tint on the PATH. Tint names
no version: another one shows in the files it makes."""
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
RDP = os.path.join(ROOT, "systems", "n64", "gpu")
RDP_SOURCES, RDP_ENTRIES = ("rdp.hlsl", "layout.h"), ("spans", "draw", "cells", "filters", "scan")
HLE_ENTRIES = {"corner": "vs", "place": "vs", "pixel": "ps", "paint": "ps", "plain": "ps", "shown": "ps", "deep": "ps"}

DXC_VERSION = "1.10.2611.19"  # as dxc --version names it
DXC_RELEASE = "https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.10.2611/"
DXC_FILES = {  # system: the release's file and its SHA-256
    "Windows": ("dxc_2026_11_26.zip", "c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113"),
    "Linux": ("linux_dxc_2026_11_25.x86_x64.tar.gz", "71ee050836a94a9086dd8dfae37c7aa82e7bec55743f4601c3c38d6fb648f005"),
}
SPIRV_CROSS_TAG = "vulkan-sdk-1.4.370.0"  # as spirv-cross --revision names it
DAWN_TAG = "v20261222.150506"
DAWN_NEEDS = ["third_party/" + d for d in ("abseil-cpp", "spirv-headers/src", "spirv-tools/src", "jinja2", "markupsafe")]
DAWN_ON = "TINT_BUILD_CMD_TOOLS TINT_BUILD_SPV_READER TINT_BUILD_WGSL_READER TINT_BUILD_WGSL_WRITER"
DAWN_OFF = ("TINT_BUILD_TESTS TINT_BUILD_GLSL_WRITER TINT_BUILD_GLSL_VALIDATOR TINT_BUILD_HLSL_WRITER TINT_BUILD_MSL_WRITER TINT_BUILD_SPV_WRITER "
            "TINT_BUILD_NULL_WRITER TINT_BUILD_IR_BINARY DAWN_BUILD_SAMPLES DAWN_BUILD_TESTS DAWN_BUILD_PROTOBUF DAWN_BUILD_MONOLITHIC_LIBRARY "
            "DAWN_ENABLE_D3D11 DAWN_ENABLE_D3D12 DAWN_ENABLE_VULKAN DAWN_ENABLE_METAL DAWN_ENABLE_DESKTOP_GL DAWN_ENABLE_OPENGLES DAWN_ENABLE_NULL "
            "DAWN_USE_GLFW DAWN_USE_X11 DAWN_USE_WAYLAND DAWN_USE_WINDOWS_UI DAWN_ENABLE_INSTALL")

TOOLS = os.path.join(ROOT, ".tools")
SUFFIX = "" if os.name == "nt" else "-linux"  # one checkout may serve Windows and WSL
DXC_DIR, CROSS_BUILD = os.path.join(TOOLS, "dxc" + SUFFIX), os.path.join(TOOLS, "spirv-cross-build" + SUFFIX)
DXC = os.path.join(DXC_DIR, "bin", *(["x64", "dxc.exe"] if os.name == "nt" else ["dxc"]))
SPIRV_CROSS = os.path.join(CROSS_BUILD, *(["Release", "spirv-cross.exe"] if os.name == "nt" else ["spirv-cross"]))

TINT_BUILD = os.path.join(TOOLS, "tint-" + DAWN_TAG + SUFFIX)
TINT = os.path.join(TINT_BUILD, "tint" + (".exe" if os.name == "nt" else ""))


def checkout(src, url, tag):
    git = lambda *cmd: subprocess.run(("git", "-C", src) + cmd, check=True)
    if not os.path.isdir(src):
        os.makedirs(src)
        git("init", "-q")
    git("fetch", "-q", "--depth", "1", url, "tag", tag)
    git("checkout", "-q", tag)
    return git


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
    checkout(src, "https://github.com/KhronosGroup/SPIRV-Cross.git", SPIRV_CROSS_TAG)
    subprocess.run(["cmake", "-S", src, "-B", build, "-DSPIRV_CROSS_ENABLE_TESTS=OFF", "-DCMAKE_BUILD_TYPE=Release"], check=True)
    subprocess.run(["cmake", "--build", build, "--config", "Release", "--parallel", "--target", "spirv-cross"], check=True)
    src = os.path.join(TOOLS, "dawn-src")
    checkout(src, "https://github.com/google/dawn.git", DAWN_TAG)("submodule", "update", "-q", "--init", "--depth", "1", *DAWN_NEEDS)
    options = ["-D%s=ON" % o for o in DAWN_ON.split()] + ["-D%s=OFF" % o for o in DAWN_OFF.split()]
    subprocess.run(["cmake", "-S", src, "-B", TINT_BUILD, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", *options], check=True)
    subprocess.run(["cmake", "--build", TINT_BUILD, "--target", "tint_cmd_tint_cmd"], check=True)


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


def lf(path):
    with open(path, "rb") as f:
        return f.read().replace(b"\r\n", b"\n")


def unix(path):  # SPIRV-Cross writes CRLF on Windows
    data = lf(path)
    with open(path, "wb") as f:
        f.write(data)


def record(path, folder, sources):
    with open(path, "w", newline="\n") as f:
        for name in sources:
            f.write("%s  %s\n" % (hashlib.sha256(lf(os.path.join(folder, name))).hexdigest(), name))


def rdp(run, dxc, cross, tint):
    source, metal = os.path.join(RDP, "rdp.hlsl"), os.path.join(RDP, "metal.tmp")
    for entry in RDP_ENTRIES:
        out = os.path.join(RDP, entry)
        flags = ("-HV", "2021", "-T", "cs_6_0", "-E", entry)
        run(dxc, *flags, "-spirv", "-fspv-target-env=vulkan1.0", "-Fo", out + ".spv", source)
        run(dxc, *flags, "-Fo", out + ".dxil", source)
        run(dxc, *flags, "-DMETAL", "-spirv", "-fspv-target-env=vulkan1.0", "-Fo", metal, source)  # its buffers, and WebGPU's, have other numbers
        run(cross, metal, "--msl", "--msl-version", "20100", "--msl-decoration-binding", "--output", out + ".msl")
        run(tint, "--input-format", "spirv", "--format", "wgsl", "--minify", "true", "-o", out + ".wgsl", metal)
        os.remove(metal)
        unix(out + ".msl")
        unix(out + ".wgsl")
    record(os.path.join(RDP, "rdp.sha256"), RDP, RDP_SOURCES)
    print("rdp")


def hle(run, dxc, cross):
    source = os.path.join(RDP, "hle.hlsl")
    for entry, stage in HLE_ENTRIES.items():
        out = os.path.join(RDP, "hle_" + entry)
        flags = ("-HV", "2021", "-T", stage + "_6_0", "-E", entry)
        run(dxc, *flags, "-spirv", "-fspv-target-env=vulkan1.0", "-Fo", out + ".spv", source)
        run(dxc, *flags, "-Fo", out + ".dxil", source)
        run(cross, out + ".spv", "--msl", "--msl-version", "20100", "--msl-decoration-binding", "--output", out + ".msl")
        unix(out + ".msl")
    record(os.path.join(RDP, "hle.sha256"), RDP, ["hle.hlsl"])
    print("hle")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dxc", default=default(DXC, "dxc"))
    ap.add_argument("--spirv-cross", default=default(SPIRV_CROSS, "spirv-cross"))
    ap.add_argument("--tint", default=default(TINT, "tint"))
    ap.add_argument("--get-tools", action="store_true", help="download DXC and build SPIRV-Cross and Tint, the versions locked here")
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
        unix(stem + ".msl")
        unix(stem + ".glsl")
        record(stem + ".sha256", os.path.join(DIR, name), ["shader.hlsl"])
        print(name)
    rdp(run, a.dxc, a.spirv_cross, a.tint)
    hle(run, a.dxc, a.spirv_cross)


if __name__ == "__main__":
    sys.exit(main())

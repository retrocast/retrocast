"""core/frontend/shaders: each shader's compiled files were made from its
source as it is (tools/gen/shaders.py records the source's hash in the
folder's shader.sha256), every folder has the files CMake embeds and the page's, and
CMake and shaders.h list the same shaders. The same for the N64's RDP and
its fast graphics."""
import hashlib
import os
import re
import unittest

from tests.games import ROOT

DIR = os.path.join(ROOT, "core", "frontend", "shaders")


def folders():
    return sorted(n for n in os.listdir(DIR) if os.path.isfile(os.path.join(DIR, n, "shader.hlsl")))


class TestRdp(unittest.TestCase):
    def test_outputs_match_sources(self):
        folder = os.path.join(ROOT, "systems", "n64", "gpu")
        with open(os.path.join(folder, "rdp.sha256")) as f:
            for line, name in zip(f.read().splitlines(), ("rdp.hlsl", "layout.h"), strict=True):
                with open(os.path.join(folder, name), "rb") as g:
                    digest = hashlib.sha256(g.read().replace(b"\r\n", b"\n")).hexdigest()
                self.assertEqual(line, digest + "  " + name, name + " changed: run python tools/gen/shaders.py")
        for entry in ("spans", "draw", "cells", "filters", "scan"):
            for ext in ("spv", "dxil", "msl", "wgsl"):
                self.assertGreater(os.path.getsize(os.path.join(folder, entry + "." + ext)), 0, entry + "." + ext)
            with open(os.path.join(folder, entry + ".msl")) as f:  # the name rdp_gpu.c asks for
                self.assertIn("kernel void %s(" % entry, f.read())
            with open(os.path.join(folder, entry + ".wgsl")) as f:  # and rdp_web.js
                self.assertRegex(f.read(), r"fn\s+%s\(" % entry)

    def test_fast_graphics(self):
        folder = os.path.join(ROOT, "systems", "n64", "gpu")
        with open(os.path.join(folder, "hle.hlsl"), "rb") as f:
            digest = hashlib.sha256(f.read().replace(b"\r\n", b"\n")).hexdigest()
        with open(os.path.join(folder, "hle.sha256")) as f:
            self.assertEqual(f.read(), digest + "  hle.hlsl\n", "hle.hlsl changed: run python tools/gen/shaders.py")
        for entry in ("corner", "place", "pixel", "paint", "plain", "shown"):
            for ext in ("spv", "dxil", "msl"):
                self.assertGreater(os.path.getsize(os.path.join(folder, "hle_%s.%s" % (entry, ext))), 0, entry + "." + ext)
            with open(os.path.join(folder, "hle_%s.msl" % entry)) as f:  # the name hle_gpu.c asks for
                self.assertRegex(f.read(), r"(vertex|fragment) \w+ %s\(" % entry)


class TestShaders(unittest.TestCase):
    def test_outputs_match_sources(self):
        self.assertTrue(folders())
        for name in folders():
            stem = os.path.join(DIR, name, "shader")
            with open(stem + ".hlsl", "rb") as f:
                digest = hashlib.sha256(f.read().replace(b"\r\n", b"\n")).hexdigest()
            with open(stem + ".sha256") as f:
                self.assertEqual(f.readline(), digest + "  shader.hlsl\n",
                                 name + " changed: run python tools/gen/shaders.py")
            for ext in ("spv", "dxil", "msl", "glsl"):
                self.assertGreater(os.path.getsize(stem + "." + ext), 0, stem + "." + ext)
            with open(stem + ".msl") as f:  # shaders.c asks Metal for main0, SPIRV-Cross's name for main
                self.assertIn(" main0(", f.read(), name)
            with open(stem + ".glsl") as f:  # the names web/play.js gives its vertex shader and uniforms
                glsl = f.read()
            for word in ("#version 300 es", "type_Context", "in_var_TEXCOORD0", "in_var_TEXCOORD1"):
                self.assertIn(word, glsl, name)

    def test_every_shader_listed(self):
        with open(os.path.join(ROOT, "core", "frontend", "shaders.h")) as f:
            header = re.search(r"#define SHADER_LIST\(X\) (.*)", f.read()).group(1)
        with open(os.path.join(ROOT, "CMakeLists.txt")) as f:
            cmake = re.search(r"foreach\(shader ([^)]*)\)", f.read()).group(1).split()
        listed = re.findall(r"X\((\w+)\)", header)
        self.assertEqual(sorted(listed), folders())
        self.assertEqual(cmake, listed)


if __name__ == "__main__":
    unittest.main()

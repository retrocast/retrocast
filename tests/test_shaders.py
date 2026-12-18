"""core/frontend/shaders: the compiled shaders were made from the sources as
they are (tools/gen/shaders.py records their hashes in sources.sha256), and
every source has all three outputs CMake embeds."""
import hashlib
import os
import unittest

from tests.games import ROOT

DIR = os.path.join(ROOT, "core", "frontend", "shaders")


class TestShaders(unittest.TestCase):
    def test_outputs_match_sources(self):
        sources = sorted(n for n in os.listdir(DIR) if n.endswith(".frag.hlsl"))
        self.assertTrue(sources)
        lines = []
        for name in sources:
            with open(os.path.join(DIR, name), "rb") as f:
                lines.append("%s  %s" % (hashlib.sha256(f.read().replace(b"\r\n", b"\n")).hexdigest(), name))
            for ext in ("spv", "dxil", "msl"):
                path = os.path.join(DIR, name[:-len("hlsl")] + ext)
                self.assertGreater(os.path.getsize(path), 0, path)
        with open(os.path.join(DIR, "sources.sha256")) as f:
            self.assertEqual(f.read().split("\n")[:-1], lines, "a shader changed: run python tools/gen/shaders.py")

    def test_msl_entry_point(self):  # shaders.c asks Metal for main0, SPIRV-Cross's name for main
        for name in os.listdir(DIR):
            if name.endswith(".msl"):
                with open(os.path.join(DIR, name)) as f:
                    self.assertIn(" main0(", f.read(), name)


if __name__ == "__main__":
    unittest.main()

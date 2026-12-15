import json, os, sys, tempfile, unittest, zipfile

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools", "release"))
import site_data


def ppm(colours, w=16, h=16):
    px = b"".join(bytes((i % colours * 5, 0, 0)) for i in range(w * h))
    return b"P6\n%d %d\n255\n" % (w, h) + px


class Classify(unittest.TestCase):
    def test_classify(self):
        c = site_data.classify
        self.assertEqual(c(0, "game=ffight frames=3000 colours=190\n", ppm(50)), "ok")
        self.assertEqual(c(0, "game=ffight frames=3000 colours=190 halted\n", ppm(50)), "no")
        self.assertEqual(c(0, "result: locked\n", ppm(50)), "no")
        self.assertEqual(c(0, "frames=300 cycles=1 pc=F008 bank=0 jammed=1\n", ppm(50)), "no")
        self.assertEqual(c(0, "frames=300 jammed=0\n", ppm(50)), "ok")
        self.assertEqual(c(0, "", ppm(1)), "partial")
        self.assertEqual(c(1, "", ppm(50)), "no")
        self.assertEqual(c(1, "result: timeout\n", ppm(50)), "ok")  # gb_headless: a game, not a test ROM
        self.assertEqual(c(0, "", None), "no")


class MergedZip(unittest.TestCase):
    def test_keeps_the_other_systems(self):  # a folder with one system must not drop the rest; only the showcase's pictures
        new, old = (site_data.image_name(site_data.SHOWCASE[s][0]) + ".webp" for s in ("neogeo", "cps2"))
        with tempfile.TemporaryDirectory() as d:
            images = os.path.join(d, "images")
            os.makedirs(os.path.join(images, "neogeo"))
            for name, text in (("neogeo/" + new, "new"), ("neogeo/mslugj.webp", "unused")):
                with open(os.path.join(images, name), "w") as f:
                    f.write(text)
            current = os.path.join(d, "current.zip")
            with zipfile.ZipFile(current, "w") as z:  # an older zip: a picture for every game, and the lists
                for name in ("cps2/" + old, "cps2/1944j.webp", "neogeo/old.webp", "data/cps2.json"):
                    z.writestr(name, "old")
            out = os.path.join(d, "out.zip")
            self.assertEqual(site_data.merged_zip(images, current, out), ["neogeo"])
            with zipfile.ZipFile(out) as z:
                got = {n: z.read(n).decode() for n in z.namelist()}
        self.assertEqual(got, {"neogeo/" + new: "new", "cps2/" + old: "old"})


class Group(unittest.TestCase):
    def test_group(self):
        g = site_data.group(["Tetris (World) (Rev 1)", "Tetris (Japan)", "Tetris (World)", "Columns (USA, Europe)"])
        self.assertEqual(sorted(g), ["Columns", "Tetris"])
        self.assertEqual(g["Tetris"][:2], ["Tetris (World)", "Tetris (World) (Rev 1)"])
        self.assertEqual(g["Tetris"][2], "Tetris (Japan)")
        g = site_data.group(["Actraiser (Japan)", "ActRaiser (USA)", "ActRaiser (Europe)"])  # one game, not two rows
        self.assertEqual(g, {"ActRaiser": ["ActRaiser (USA)", "ActRaiser (Europe)", "Actraiser (Japan)"]})

    def test_cps1_versions(self):
        g = site_data.cps1_groups()
        sf2 = next(v for t, v in g.items() if v[0] == "sf2")
        self.assertIn("sf2j", sf2)
        self.assertTrue(all(t and " (" not in t for t in g))

    def test_not_games_skipped(self):
        for n in ["[BIOS] Sega Master System (USA) (v1.3)", "110-in-1 (Asia) (En) (Pirate)",
                  "Controller Test Program (Japan) (En) (Test Program)"]:
            self.assertTrue(site_data.skipped(n), n)
        for n in ["Micro Machines (Europe) (Unl)", "Tetris (World)"]:
            self.assertFalse(site_data.skipped(n), n)

    def test_attempts(self):  # a blank screen is tried again later: intros and attract loops
        self.assertEqual(site_data.attempts(1200), [1200, 1500, 2400, 6000])
        self.assertEqual(site_data.attempts(300), [300, 375, 600, 1500, 6000])

    def test_genesis_presses_start(self):  # untouched first (as before), then with Start: pressing can land on a black menu
        plain, pressed = site_data.input_variants("genesis")
        self.assertEqual(plain, [])
        self.assertIn("--press", pressed)
        self.assertTrue(all(a.endswith(":08") for a in pressed[1::2]))
        self.assertEqual(site_data.input_variants("nes"), [["--play", "1"]])

    def test_command(self):  # every system through retrocast --headless, the same arguments
        for system, named in (("pce", "pce"), ("atari5200", "atari5200"), ("nes", "nes"), ("gamegear", "gg"),
                              ("sg1000", "sg"), ("colecovision", "col"), ("msx", "msx")):
            cmd = site_data.command(system, "g", 300, "f.ppm")  # the system named: no guess from the bytes
            self.assertTrue(os.path.basename(cmd[0]).startswith("retrocast"), system)
            self.assertEqual(cmd[1:], ["--headless", "g", "--system", named, "--frames", "300", "--ppm", "f.ppm"], system)

    def test_pick_rom(self):  # an archive with the game and a small extra (Sonic & Knuckles' lock-on patch)
        import tempfile
        with tempfile.TemporaryDirectory() as d:
            for name, size in [("patch.bin", 256), ("game.bin", 2048), ("readme.txt", 9999)]:
                with open(os.path.join(d, name), "wb") as f:
                    f.write(b"x" * size)
            self.assertEqual(os.path.basename(site_data.pick_rom(d, (".bin",))), "game.bin")
            self.assertIsNone(site_data.pick_rom(d, (".nes",)))

    def test_cps1_names(self):
        n = site_data.cps1_names()
        self.assertTrue(n["ffight"].startswith("Final Fight"))
        self.assertNotIn("ganbare", n)  # games.c holds only the sets we run


class Showcase(unittest.TestCase):
    def test_title_and_play_side_by_side(self):
        from PIL import Image
        with tempfile.TemporaryDirectory() as d:
            frames = []
            for i in range(2):
                frames.append(os.path.join(d, f"{i}.ppm"))
                with open(frames[-1], "wb") as f:
                    f.write(ppm(50, 160, 144))
            site_data.thumbnail(frames, os.path.join(d, "out.webp"))
            with Image.open(os.path.join(d, "out.webp")) as im:
                self.assertEqual(im.size, (512, 230))


class Compatibility(unittest.TestCase):
    def test_snes_not_on_the_site_yet(self):  # its own runner, the IPL beside the game, its page all the same
        cmd = site_data.command("snes", os.path.join("w", "g.sfc"), 300, "f.ppm")
        self.assertTrue(os.path.basename(cmd[0]).startswith("snes_headless"))
        self.assertEqual(cmd[1:], [os.path.join("w", "g.sfc"), os.path.join("w", "ipl.rom"), "300", "f.ppm"])
        with tempfile.TemporaryDirectory() as d:
            os.makedirs(os.path.join(d, "systems", "snes", "docs"))
            root, site_data.ROOT = site_data.ROOT, d
            try:
                site_data.write_compat("snes", [{"title": "F-Zero", "status": "ok", "versions": ["F-Zero (USA)"]}],
                                       {"F-Zero (USA)": 1.0}, "bsnes 115")
                with open(os.path.join(d, "systems", "snes", "docs", "compatibility.md"), encoding="utf-8") as f:
                    text = f.read()
            finally:
                site_data.ROOT = root
        self.assertTrue(text.startswith("# SNES / Super Famicom compatibility"))
        self.assertIn("| F-Zero (USA) | ✅ boots | 100.0% |  |  |", text)

    def test_regions(self):  # every region a row covers, the common ones first
        self.assertEqual(site_data.regions(["ActRaiser (USA)", "Actraiser (Japan)", "ActRaiser (Germany)",
                                            "ActRaiser (Europe)", "ActRaiser (USA) (Arcade)"]), "USA, Europe, Japan, Germany")
        self.assertEqual(site_data.regions(["Columns (USA, Europe)", "Columns (Japan) (En)"]), "USA, Europe, Japan")
        self.assertEqual(site_data.regions(["homebrew"]), "")

    def test_rerun_keeps_reports_and_the_site_reads_them(self):
        import site_build
        with tempfile.TemporaryDirectory() as d:
            os.makedirs(os.path.join(d, "systems", "gb", "docs"))
            root, repo = site_data.ROOT, site_build.SOURCE
            site_data.ROOT, site_build.SOURCE = d, d
            try:
                games = [{"title": "Tetris", "status": "ok", "versions": ["Tetris (World)"]},
                         {"title": "A | B", "status": "partial", "versions": ["A | B (Japan)"]}]
                site_data.write_compat("gb", games, {"Tetris (World)": 0.9991}, "SameBoy ea667ad")
                path = os.path.join(d, "systems", "gb", "docs", "compatibility.md")
                with open(path, encoding="utf-8") as f:
                    text = f.read().replace("| ✅ boots | 99.9% |  |  |", "| ✅ boots | 99.9% | 🟢 playable | the ending flickers |")
                with open(path, "w", encoding="utf-8") as f:
                    f.write(text)
                games[0]["status"] = "partial"
                site_data.write_compat("gb", games, None)  # a rerun, no sweep: the automatic column changes, the rest stays
                with open(path, encoding="utf-8") as f:
                    self.assertIn("agrees with SameBoy ea667ad", f.read())
                got = {g["title"]: g for g in site_build.rows({"list": "systems/gb/docs/compatibility.md"})[1]}
            finally:
                site_data.ROOT, site_build.SOURCE = root, repo
        pick = lambda g: (g["status"], g["match"], g["report"], g["notes"])
        self.assertEqual(pick(got["Tetris"]), ("partial", "99.9%", "playable", "the ending flickers"))
        self.assertEqual((got["Tetris"]["id"], got["A | B"]["id"]), ("World", "Japan"))  # the regions, beside the title
        self.assertEqual(pick(got["A | B"]), ("partial", "", "", ""))


if __name__ == "__main__":
    unittest.main()

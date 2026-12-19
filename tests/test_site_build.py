import json, os, sys, tempfile, unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools", "release"))
import site_build

TITLE = 'Ghouls\'n <Ghosts> & "Pokémon"'


AUTO = {"ok": "✅ boots", "partial": "🟡 partial", "no": "❌ not yet"}


def game(title, status="ok", match="", report="", notes=""):
    return f"| {title.replace('|', chr(92) + '|')} | {AUTO[status]} | {match} | {report} | {notes} |"


class SiteBuild(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.systems = os.path.join(self.tmp.name, "systems")
        self.imgs = os.path.join(self.tmp.name, "imgs")
        self.out = os.path.join(self.tmp.name, "out")
        os.makedirs(os.path.join(self.imgs, "cps1"))
        self.old_dir, site_build.SOURCE = site_build.SOURCE, self.tmp.name

    def tearDown(self):
        site_build.SOURCE = self.old_dir
        self.tmp.cleanup()

    def put(self, sysid, rows, name="compatibility.md", folder=None):  # the committed list, as site_data.py writes it
        docs = os.path.join(self.systems, folder or sysid, "docs")
        os.makedirs(docs, exist_ok=True)
        with open(os.path.join(docs, name), "w", encoding="utf-8") as f:
            f.write("# X compatibility\n\nMade 2026-11-26 by `tools/release/site_data.py`: ...\n\n"
                    "| Game | Automatic | Match | Status | Notes |\n|---|---|---|---|---|\n" + "\n".join(rows) + "\n")

    def pic(self, name):
        with open(os.path.join(self.imgs, "cps1", name + ".webp"), "wb") as f:
            f.write(b"RIFF")

    def build(self, release=None):
        site_build.build(self.out, self.imgs, release or {"tag": "v0", "assets": []})

    def read(self, *p):
        with open(os.path.join(self.out, *p), encoding="utf-8") as f:
            return f.read()

    def test_home_and_pages(self):
        self.put("cps1", [game("Final Fight (World) (ffight)")])
        self.put("nes", [game("Tetris", "no")])
        self.build()
        home = self.read("index.html")
        self.assertIn("Capcom Play System I", home)
        self.assertIn("NES / Famicom", home)
        self.assertIn("1 of 1 play", home)
        self.assertIn("0 of 1 play", home)
        self.assertIn('href="favicon.svg"', home)
        self.assertIn('href="../favicon.svg"', self.read("cps1", "index.html"))
        for f in ("favicon.svg", "favicon.png"):
            self.assertTrue(os.path.exists(os.path.join(self.out, f)), f)
        for s in ("cps1", "nes"):
            self.assertTrue(os.path.exists(os.path.join(self.out, s, "index.html")))
            self.assertEqual(json.loads(self.read("data", s + ".json"))["system"], s)
        g = json.loads(self.read("data", "cps1.json"))
        self.assertEqual((g["made"], g["games"][0]["id"], g["games"][0]["status"]), ("2026-11-26", "ffight", "ok"))

    def test_no_data_system(self):
        self.put("cps1", [game("Final Fight (World) (ffight)")])
        self.build()
        self.assertIn("not tested yet", self.read("index.html"))
        self.assertIn("No games tested yet", self.read("gb", "index.html"))

    def test_showcase_pictures(self):  # a SHOWCASE title's picture on its first row; none without the file
        shown, missing = site_build.site_data.SHOWCASE["cps1"][:2]
        image = site_build.site_data.image_name(shown)
        self.pic(image)
        self.put("cps1", [game(f"{shown} (Japan) (aj)"), game(f"{shown} (World) (bw)"), game(f"{missing} (World) (cw)"),
                          game("Strider (World) (strider)")])
        self.build()
        g = {x["id"]: x["image"] for x in json.loads(self.read("data", "cps1.json"))["games"]}
        self.assertEqual(g, {"aj": image, "bw": None, "cw": None, "strider": None})
        self.assertTrue(os.path.exists(os.path.join(self.out, "img", "cps1", image + ".webp")))

    def test_escaping(self):
        self.put("cps1", [game(TITLE)])
        self.build()
        for root, _, files in os.walk(self.out):
            for f in files:
                if f.endswith(".html"):
                    with open(os.path.join(root, f), encoding="utf-8") as h:
                        self.assertNotIn("<Ghosts>", h.read())
        self.assertEqual(json.loads(self.read("data", "cps1.json"))["games"][0]["title"], TITLE)

    def test_release_links(self):
        names = ["retrocast-v0.7.1-windows-x64.zip", "retrocast-v0.7.1-linux-arm64.tar.gz"]
        self.build({"tag": "v0.7.1", "assets": names})
        home = self.read("index.html")
        for n in names:
            self.assertIn("https://github.com/retrocast/retrocast/releases/download/v0.7.1/" + n, home)
        site_build.build(self.out, self.imgs, None, fetch=False)
        home = self.read("index.html")
        self.assertIn("https://github.com/retrocast/retrocast/releases", home)
        self.assertNotIn("releases/download/", home)

    def test_release_candidate(self):  # linked only while it is newer than the latest release
        def rel(tag, pre=False, draft=False):
            return {"tag_name": tag, "prerelease": pre, "draft": draft}
        rc, last, images = rel("v1.0.0-rc.1", pre=True), rel("v0.12.0"), rel("site-images", pre=True)
        pick = site_build.newest_prerelease
        self.assertEqual(pick([images, rel("v1.0.0-rc.2", pre=True, draft=True), rc, last]), "v1.0.0-rc.1")
        self.assertEqual(pick([rel("v1.0.0"), rc, last]), "")
        self.assertEqual(pick([images, last]), "")
        self.assertEqual(pick([]), "")
        link = 'href="https://github.com/retrocast/retrocast/releases/tag/v1.0.0-rc.1"'
        self.build({"tag": "v0.12.0", "assets": [], "next": "v1.0.0-rc.1"})
        self.assertIn(link, self.read("index.html"))
        self.build()
        self.assertNotIn("test version", self.read("index.html"))

    def test_reports_and_game_gear(self):  # Match, Status, Notes from the file; the Game Gear's beside the Master System's
        self.put("mastersystem", [game("Columns")])
        self.put("gamegear", [game("Shinobi", "partial", "97.5%", "✔ playable", "slow"), game("Columns", "no")],
                 name="compatibility-gg.md", folder="mastersystem")
        self.build()
        g = json.loads(self.read("data", "gamegear.json"))["games"]
        self.assertEqual([(x["title"], x["status"], x["match"], x["report"], x["notes"]) for x in g],
                         [("Shinobi", "partial", "97.5%", "playable", "slow"), ("Columns", "no", "", "", "")])
        self.assertEqual(json.loads(self.read("data", "mastersystem.json"))["games"][0]["status"], "ok")

    def test_wording_and_controls(self):  # what "boots" means is said; filters are buttons
        self.put("cps1", [game("Final Fight (World) (ffight)"), game("Final Fight (Japan) (ffightj)"),
                          game("Final Fight (bootleg) (ffightb)", "no")])
        self.build()
        self.assertIn("games start-tested", self.read("index.html"))
        page = self.read("cps1", "index.html")
        self.assertIn("How games are tested", page)
        self.assertIn("3 games, 1 not yet", page)
        self.assertNotIn('<span class="chip', page)
        self.assertIn('<button class="chip on" data-f="all"', page)

    def test_release_repo(self):  # the GitHub name the downloads are read from (a folder there empties the menu)
        self.assertEqual(site_build.REPO, "retrocast/retrocast")

    def test_mac_labels(self):
        b = site_build.builds({"tag": "v1", "assets": ["retrocast-v1-macos-arm64.tar.gz", "retrocast-v1-macos-x64.tar.gz"]})
        self.assertEqual(sorted(x["arch"] for x in b), ["Apple Silicon", "Intel"])


if __name__ == "__main__":
    unittest.main()

"""Build the static site (GitHub Pages) from site/, its data and the thumbnails.

python tools/release/site_build.py OUT [--images DIR]

Templates + the game lists and thumbnails (DIR/data/<system>.json and DIR/<system>/, from the release asset
site-images.zip, unpacked to DIR) + the latest release's file names.
Standard library only: CI installs nothing.
"""
from pathlib import Path
import argparse, html, json, os, re, shutil, subprocess, sys
from string import Template

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import site_data  # SHOWCASE, image_name, title_of

REPO = "retrocast/retrocast"
SITE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "site")
RELEASES = f"https://github.com/{REPO}/releases"
ASSET = re.compile(r"^retrocast-.+-(windows|linux|macos)-(x64|arm64)\.(zip|tar\.gz)$")
OS = {"windows": "win", "linux": "linux", "macos": "mac"}
FOOTER = """<footer><p>retrocast · GPL-3.0 · No commercial games are included or linked: use your own legally dumped games. · Built from the repository by GitHub Actions.</p>
<p>Game names, title screens and trademarks belong to their owners; the small title screens only show which games the program runs.</p></footer>"""


def latest_release():
    """{"tag", "assets"} of the latest release, or None when it can't be read."""
    try:
        r = subprocess.run(["gh", "api", f"repos/{REPO}/releases/latest"], capture_output=True, text=True, timeout=60)
        j = json.loads(r.stdout)
        return {"tag": j["tag_name"], "assets": [a["name"] for a in j["assets"]]}
    except Exception:
        return None


def prerelease():
    """The tag of a pre-release newer than the latest release (a release candidate), or ""."""
    try:
        r = subprocess.run(["gh", "api", f"repos/{REPO}/releases?per_page=100"], capture_output=True, text=True, timeout=60)
        return newest_prerelease(json.loads(r.stdout))
    except Exception:
        return ""


def newest_prerelease(releases):
    """From GitHub's list, newest first. Only v* tags: site-images is a release too."""
    newest = next((r for r in releases if not r["draft"] and re.match(r"v\d", r["tag_name"])), None)
    return newest["tag_name"] if newest and newest["prerelease"] else ""


def builds(release):
    out = []
    for name in (release or {}).get("assets", []):
        m = ASSET.match(name)
        if m:
            os_, arch = OS[m.group(1)], m.group(2)
            out.append({"os": os_, "arch": "Apple Silicon" if os_ == "mac" and arch == "arm64" else "Intel" if os_ == "mac" else arch.upper(), "file": name,
                        "url": f"{RELEASES}/download/{release['tag']}/{name}"})
    order = ["win", "linux", "mac"]
    return sorted(out, key=lambda b: (order.index(b["os"]), b["arch"] != "X64"))


def js(obj):
    """JSON safe inside a <script> element."""
    return json.dumps(obj, ensure_ascii=False).replace("<", "\\u003c").replace(">", "\\u003e").replace("&", "\\u0026")


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


SOURCE = os.path.join(SITE, "..")  # the repository folder, where systems.json's paths start (tests: another)
REPORTS = ("perfect", "playable", "issues", "broken")


def rows(page):
    """(made, games) from the page's list (site/systems.json: "list", a compatibility.md: Game | Automatic |
    Match | Status | Notes), one game or arcade set a row, as site_data.py wrote it and players' reports filled it."""
    path = os.path.join(SOURCE, page["list"])
    made, games = "", []
    if not os.path.exists(path):
        return made, games
    with open(path, encoding="utf-8") as f:
        for line in f:
            if m := re.match(r"Made (\d{4}-\d\d-\d\d)", line):
                made = m[1]
            cells = [c.strip().replace("\\|", "|") for c in re.split(r" (?<!\\)\| ", line.strip().strip("|"))]
            if not line.startswith("|") or len(cells) != 5 or cells[0] in ("Game", "---"):
                continue
            auto = cells[1].lower()
            status = "ok" if "boots" in auto else "partial" if "partial" in auto else "no"
            title, where = cells[0], ""
            if page.get("id") in site_data.ARCADE:
                gid = re.search(r" \((\w+)\)$", title)  # an arcade row, "Name (set)"
                where = gid[1] if gid else ""
            elif m := re.fullmatch(r"(.+?) \(([^()]+)\)", title):  # a console row, "Name (USA, Japan)"
                title, where = m[1], m[2]
            games.append({"title": title, "id": where, "status": status, "versions": [where] if where else [],
                          "match": cells[2], "report": next((r for r in REPORTS if r in cells[3].lower()), ""),
                          "notes": cells[4], "image": None})
    return made, games


def showcase(sid, games):
    """The games with a picture (site_data.py's SHOWCASE), as a strip to scroll."""
    items = [g for g in games if g.get("image")]
    if not items:
        return ""
    e = html.escape
    cards = "".join(f'<figure><img src="../img/{e(sid)}/{e(g["image"])}.webp" alt=""><figcaption>{e(g["title"])}'
                    + (f' <span class="rep {e(g["report"])}">{e(g["report"])}</span>' if g.get("report") else "")
                    + '</figcaption></figure>' for g in items)
    return ('<div class="show"><button class="prev" aria-label="Previous">‹</button>'
            f'<div class="strip" tabindex="0">{cards}</div><button class="next" aria-label="Next">›</button></div>')


def build(out_dir, images_dir=None, release=None, fetch=True):
    if release is None and fetch:
        release = latest_release()
        if release:
            release["next"] = prerelease()
    systems = load(os.path.join(SITE, "systems.json"))
    tpl = {n: Template(Path(SITE, n).read_text(encoding="utf-8")) for n in ("index.html", "system.html")}
    if os.path.isdir(out_dir):
        shutil.rmtree(out_dir)
    os.makedirs(out_dir)
    for f in ("style.css", "app.js"):
        shutil.copy(os.path.join(SITE, f), out_dir)
    icon = os.path.join(SITE, "..", "core", "frontend", "icon")  # tools/gen/icon.py
    shutil.copy(os.path.join(icon, "retrocast.svg"), os.path.join(out_dir, "favicon.svg"))
    shutil.copy(os.path.join(icon, "retrocast-64.png"), os.path.join(out_dir, "favicon.png"))
    common = {"builds": builds(release), "tag": release["tag"] if release else "", "releases": RELEASES,
              "next": (release or {}).get("next", "")}

    cards, wall, total = [], [], 0
    for s in systems:
        sid, e = s["id"], html.escape
        made_on, games = rows(s)
        for t in site_data.SHOWCASE.get(sid, ()):  # a showcase picture: on the title's first row, if the thumbnails have it
            image = site_data.image_name(t)
            g = next((g for g in games if site_data.title_of(g["title"]) == t and not g["image"]), None)
            if g and images_dir and os.path.exists(os.path.join(images_dir, sid, image + ".webp")):
                g["image"] = image
                os.makedirs(os.path.join(out_dir, "img", sid), exist_ok=True)
                shutil.copy(os.path.join(images_dir, sid, image + ".webp"), os.path.join(out_dir, "img", sid))
        if games:
            write(os.path.join(out_dir, "data", sid + ".json"),
                  json.dumps({"system": sid, "made": made_on, "games": games}, ensure_ascii=False))
        n = {k: sum(g["status"] == k for g in games) for k in ("ok", "partial", "no")}
        total += len(games)
        pics = [f"img/{sid}/{g['image']}.webp" for g in games if g.get("image") and g["status"] == "ok"]
        wall += pics[:4]
        pic = f'<img src="{e(pics[0])}" alt="">' if pics else ""
        if games:
            num = f'<span>{n["ok"]} of {len(games)} play</span><span>View games →</span>'
            bar = f'<div class="bar"><i data-w="{100 * n["ok"] / len(games):.1f}"></i></div>'
        else:
            num, bar = '<span>not tested yet</span>', '<div class="bar"><i data-w="0"></i></div>'
        cards.append(f'\n    <a class="sys" href="{sid}/"><div class="pic">{pic}</div><div class="body"><h3>{e(s["name"])}</h3>'
                     f'<div class="cpu">{e(s["cpu"])}</div>{bar}<div class="num">{num}</div></div></a>')

        if games:
            rep_chips = "".join(f'<button class="chip" data-f="r:{r}">{r.capitalize()}</button>' for r in REPORTS
                                if any(g.get("report") == r for g in games))
            body = (showcase(sid, games) + f'<div class="tools"><div class="search"><input id="q" placeholder="Search {len(games)} {e(s["name"])} games…" aria-label="Search"></div>'
                    '<button class="chip on" data-f="all">All</button><button class="chip" data-f="ok">Boots</button>'
                    '<button class="chip" data-f="partial">Partial</button><button class="chip" data-f="no">Not yet</button>' + rep_chips +
                    '</div>'
                    '<div class="az" id="az"></div><div id="out"></div>')
        else:
            body = '<p class="sub">No games tested yet on this system. The list fills in when the boot runs are made.</p>'
        made = f' · tested {e(made_on)}' if made_on else ""
        if games:
            made += f" · {len(games)} games, {n['no']} not yet"
        write(os.path.join(out_dir, sid, "index.html"), tpl["system.html"].substitute(
            name=e(s["name"]), cpu=e(s["cpu"]), made=made, body=body, footer=FOOTER, **n,
            site=js(dict(common, id=sid, games=len(games)))))

    tag = release["tag"] if release else ""
    badges = f"<span>{len(systems)} systems</span>" + (f"<span>{total:,} games start-tested</span>" if total else "") + \
             "<span>recompilers checked cycle by cycle against an interpreter</span>"
    tagline = (f"{html.escape(tag)} · " if tag else "") + "retrocast, which plays every system (and runs headless for scripts), a recompiler per system, and the kit to recompile your own games."
    if common["next"]:
        tagline += f' To try what comes next: <a href="{RELEASES}/tag/{html.escape(common["next"])}">{html.escape(common["next"])}</a>, a test version.'
    write(os.path.join(out_dir, "index.html"), tpl["index.html"].substitute(
        badges=badges, cards="".join(cards), tagline=tagline, footer=FOOTER, site=js(dict(common, wall=wall))))
    write(os.path.join(out_dir, ".nojekyll"), "")


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("out")
    ap.add_argument("--images", help="the unpacked thumbnails: <dir>/<system>/<image>.webp")
    a = ap.parse_args(argv)
    build(a.out, images_dir=a.images)
    print("site built in", a.out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

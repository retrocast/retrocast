"""The site's game lists and pictures, from boot runs (local only: it needs the games).

python tools/release/site_data.py SYSTEM FOLDER... [--frames N] [--match SWEEP.csv --reference NAME]
python tools/release/site_data.py SYSTEM FOLDER... --pictures [--images DIR] [--upload]

The first runs every game of FOLDER in retrocast --headless, sorts it into
boots / partial / not yet and writes systems/SYSTEM/docs/compatibility.md:
the site's list, committed (the one record of it; Match, Status and Notes
kept unless a new sweep is given). --pictures runs only SHOWCASE's games and
writes a 256-wide WebP of each into DIR/SYSTEM/ (never committed); --upload
puts DIR's systems into site-images.zip on the release "site-images" (the
other systems kept from it), which the Pages workflow downloads. Needs
Pillow; 7-Zip for .7z archives.
"""
from pathlib import Path
import argparse, concurrent.futures, datetime, hashlib, json, os, re, shutil, subprocess, sys, tempfile, zipfile, zlib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BUILD = os.environ.get("RETROCAST_BUILD", os.path.join(ROOT, "build"))
EXE = ".exe" if os.name == "nt" else ""
SYSTEMS_JSON = os.path.join(ROOT, "site", "systems.json")  # the display names
SEVENZIP = shutil.which("7z") or r"C:\Program Files\7-Zip\7z.exe"
# the game files it takes, frames to the title screen, whether it is played (input_variants)
SYSTEMS = {
    "nes": ((".nes",), 300, True),
    "gb": ((".gb", ".gbc"), 900, True),
    "genesis": ((".md", ".gen", ".bin", ".smd"), 1200, True),
    "mastersystem": ((".sms",), 600, True),
    "gamegear": ((".gg", ".sms"), 600, True),  # the Master System's, its own list; some of its dumps are .sms
    "atari2600": ((".a26", ".bin"), 300, True),
    "cps1": ((".zip",), 1200, True),
    "cps2": ((".zip",), 1950, False),
    "neogeo": ((".zip",), 1184, False),
    "pce": ((".pce", ".sgx"), 1200, False),
    "atari7800": ((".a78", ".bin"), 900, True),
    "atari5200": ((".a52", ".bin", ".car"), 900, True),
    "sg1000": ((".sg", ".sc"), 600, True),
    "colecovision": ((".col",), 900, True),  # systems/sg1000's, its own list on the site
    "msx": ((".rom", ".mx1", ".mx2"), 900, True),
    "snes": ((".sfc", ".smc", ".swc", ".fig"), 1200, False),  # through snes_headless, as the bsnes sweep
    "n64": ((".z64", ".n64", ".v64"), 1500, True),
}
# SameBoy's automation (sameboy.github.io/automation): 40 seconds left alone, then
# 120 seconds of Start and A taps; the first that shows a picture counts.
PLANS = {"gb": [(2390, []), (7170, ["--play"])],
         "nes": [(2400, []), (7200, ["--play", "1"])]}  # the same seconds; --play: Start, then scripted buttons
PLAN_HOW = {"gb": "with Start and A taps (SameBoy's method)",
            "nes": "of scripted play: Start, then pseudo-random buttons (SameBoy's method in seconds)"}
# The games whose picture the site shows, as a strip on the system page (famous or hard ones);
# every other game is listed without one. merged_zip drops the unused pictures.
# With a frame: the picture there, without input (its title screen or intro; pressing buttons lands on menus).
SHOWCASE = {
    "gb": ["Tetris",
           "Pokemon - Red Version",
           "Legend of Zelda, The - Oracle of Seasons",
           "Super Mario Land 2 - 6 Golden Coins",
           "Metroid II - Return of Samus",
           "Pokemon - Crystal Version",
           "Wario Land 3",
           "Shantae",
           "Donkey Kong",
           "Prehistorik Man"],
    "nes": ["Super Mario Bros. 3",
            "Legend of Zelda, The",
            "Metroid",
            "Mega Man 2",
            "Castlevania III - Dracula's Curse",
            "Kirby's Adventure",
            "Battletoads",
            "Mike Tyson's Punch-Out!!",
            "Ninja Gaiden",
            "Final Fantasy III"],
    "mastersystem": ["Sonic The Hedgehog",
                     "Alex Kidd in Miracle World",
                     "Phantasy Star",
                     "Wonder Boy III - The Dragon's Trap",
                     "Castle of Illusion Starring Mickey Mouse",
                     "Shinobi",
                     "Power Strike II",
                     "Columns"],
    "gamegear": ["Sonic The Hedgehog",
                 "Sonic Chaos",
                 "Streets of Rage 2",
                 "Shining Force - The Sword of Hajya",
                 "Shinobi",
                 "GG Aleste",
                 "Defenders of Oasis",
                 "Mortal Kombat",
                 "Columns"],
    "pce": ["Bonk's Adventure",
            "Blazing Lazers",
            "R-Type",
            "Splatterhouse",
            "Bomberman '93",
            "Neutopia",
            "Soldier Blade",
            "Devil's Crush",
            "Air Zonk",
            "Military Madness"],
    "genesis": ["Sonic The Hedgehog 2",
                "Streets of Rage 2",
                "Gunstar Heroes",
                "Phantasy Star IV",
                "Castlevania - Bloodlines",
                "Contra - Hard Corps",
                "Earthworm Jim",
                "Ecco the Dolphin",
                "Thunder Force IV",
                "Shining Force II"],
    "atari2600": ["Pitfall! - Pitfall Harry's Jungle Adventure",
                  "River Raid",
                  "Adventure",
                  "Space Invaders",
                  "H.E.R.O.",
                  "Yars' Revenge",
                  "Enduro",
                  "Demon Attack",
                  "Missile Command",
                  "Asteroids"],
    "atari7800": ["Ms. Pac-Man",
                  "Food Fight",
                  "Ninja Golf",
                  "Alien Brigade",
                  "Commando",
                  "Galaga",
                  "Pole Position II",
                  "Joust",
                  "Xevious",
                  "Bentley Bear's Crystal Quest",
                  "Dragon's Descent"],
    "atari5200": ["Star Raiders",
                  "Pac-Man",
                  "Robotron 2084",
                  "Rescue on Fractalus!",
                  "Ballblazer",
                  "Defender",
                  "Centipede",
                  "Montezuma's Revenge - Featuring Panama Joe",
                  "Space Dungeon",
                  "Star Wars - The Arcade Game"],
    "sg1000": ["Flicky",
               "Congo Bongo",
               "Wonder Boy",
               "Zaxxon",
               "Choplifter",
               "Ninja Princess",
               "Star Force",
               "Bomb Jack",
               "Elevator Action",
               "Girl's Garden"],
    "colecovision": ["Donkey Kong",
                     "Zaxxon",
                     "Venture",
                     "Lady Bug",
                     "Mr. Do!",
                     "BurgerTime",
                     "Pitfall II - Lost Caverns",
                     "Frogger",
                     "Q-bert",
                     "Cosmic Avenger"],
    "msx": ["Gradius",
            "Nemesis 2",
            "Knightmare - Majou Densetsu",
            "King's Valley",
            "Knightmare II - The Maze of Galious",
            "Antarctic Adventure",
            "Hyper Olympic 1",
            "Road Fighter",
            "Penguin Adventure",
            "Yie Ar Kung-Fu"],
    "snes": ["Super Mario World",
             "Legend of Zelda, The - A Link to the Past",
             "Super Metroid",
             "F-Zero",
             "Super Mario Kart",
             "Donkey Kong Country",
             "Street Fighter II Turbo",
             "Chrono Trigger",
             "ActRaiser",
             "Donkey Kong Country 2 - Diddy's Kong Quest"],
    "n64": {"Super Mario 64": 600,
            "Legend of Zelda, The - Ocarina of Time": 2000,
            "Legend of Zelda, The - Majora's Mask": 800,
            "Mario Kart 64": 1000,
            "Star Fox 64": 2600,
            "GoldenEye 007": 2400,
            "Banjo-Kazooie": 2200,
            "Super Smash Bros.": 2800,
            "Paper Mario": 1600,
            "Kirby 64 - The Crystal Shards": 1200},
    "cps1": ["Street Fighter II': Champion Edition",
             "Final Fight",
             "Street Fighter II': Hyper Fighting",
             "Cadillacs and Dinosaurs",
             "The Punisher",
             "Knights of the Round",
             "Strider",
             "Ghouls'n Ghosts",
             "Captain Commando",
             "Warriors of Fate",
             "Mercs",
             "U.N. Squadron"],
    "cps2": ["Super Street Fighter II Turbo",
             "Street Fighter Alpha 3",
             "Marvel Vs. Capcom: Clash of Super Heroes",
             "X-Men Vs. Street Fighter",
             "Dungeons & Dragons: Shadow over Mystara",
             "Vampire Savior: The Lord of Vampire",
             "Alien vs. Predator",
             "Armored Warriors",
             "Progear",
             "19XX: The War Against Destiny",
             "Battle Circuit",
             "Super Puzzle Fighter II Turbo"],
    "neogeo": ["Metal Slug - Super Vehicle-001",
               "Metal Slug X - Super Vehicle-001",
               "Metal Slug 3",
               "The King of Fighters '98 - The Slugfest / King of Fighters '98 - Dream Match Never Ends",
               "The King of Fighters 2002",
               "Garou - Mark of the Wolves",
               "Samurai Shodown II / Shin Samurai Spirits - Haohmaru Jigokuhen",
               "Real Bout Fatal Fury 2 - The Newcomers / Real Bout Garou Densetsu 2 - The Newcomers",
               "The Last Blade / Bakumatsu Roman - Gekka no Kenshi",
               "Blazing Star",
               "Shock Troopers",
               "Twinkle Star Sprites"],
}
STOPPED = re.compile(r"\bhalted\b|jammed=1|result: (halted|locked)")
RANK = {"ok": 0, "partial": 1, "no": 2}
NOT_GAMES = re.compile(r"\[BIOS\]|\(Pirate\)|\(Test Program\)|\(Program\)")  # BIOSes, pirate copies, test carts


def skipped(name):
    return bool(NOT_GAMES.search(name))


def colours(ppm):
    """Distinct colours of a binary PPM (P6), or 0 if it isn't one."""
    parts = ppm.split(maxsplit=4)
    if len(parts) < 5 or parts[0] != b"P6":
        return 0
    px = parts[4]
    return len({px[i:i + 3] for i in range(0, len(px) - 2, 3)})


def classify(returncode, stdout, ppm):
    ran = returncode == 0 or "result: timeout" in stdout  # gb_headless exits 1 when no test-ROM result came: a game ran
    if not ran or ppm is None or STOPPED.search(stdout):
        return "no"
    return "partial" if colours(ppm) <= 2 else "ok"


def title_of(name):
    return name.split(" (")[0].strip()


def _region_first(name):
    return (0 if re.search(r"\((World|USA)", name) else 1, name)


REGION_ORDER = ("World", "USA", "Europe", "Japan")


def regions(versions):
    """The regions a row's versions cover, from each No-Intro name's first group: "USA, Europe, Japan"."""
    found = []
    for v in versions:
        m = re.search(r" \(([^()]+)\)", v)
        for r in (m[1].split(", ") if m else ()):
            if r not in found:
                found.append(r)
    return ", ".join(sorted(found, key=lambda r: (REGION_ORDER.index(r) if r in REGION_ORDER else len(REGION_ORDER), r)))


def group(names):
    """No-Intro names -> {title: [names]}, the World or USA versions first; titles that differ
    only in case are one game ("ActRaiser (USA)", "Actraiser (Japan)"), spelled as the first."""
    out = {}
    for n in names:
        out.setdefault(title_of(n).lower(), []).append(n)
    return {title_of(v[0]): v for v in (sorted(v, key=_region_first) for v in out.values())}


def cps1_names():
    """{set: MAME's full name} from games.c."""
    sys.path.insert(0, os.path.join(ROOT, "tools", "arcade"))
    import cps1_audit
    return {gid: name for gid, name, *_ in cps1_audit.table()}


def cps1_groups():
    """{title: [set ids]} from games.c: a parent and its clones, the parent first."""
    sys.path.insert(0, os.path.join(ROOT, "tools", "arcade"))
    import cps1_audit
    t = cps1_audit.table()
    title = {gid: name for gid, name, *_ in t}
    by = {}
    for gid, _, parent, *_ in t:
        by.setdefault(parent if parent in title else gid, []).append(gid)
    return {title_of(title[p]): [p] + [c for c in v if c != p] for p, v in by.items()}


def image_name(gid):
    slug = re.sub(r"[^a-z0-9]+", "-", gid.lower()).strip("-")[:40]
    return slug if slug == gid else f"{slug}-{hashlib.sha1(gid.encode()).hexdigest()[:6]}"


def thumbnail(ppm_path, out_path):
    """ppm_path: one frame, or a list of frames put side by side (title, then play)."""
    from PIL import Image, ImageDraw, ImageFont
    frames = [Image.open(q).convert("RGB") for q in (ppm_path if isinstance(ppm_path, list) else [ppm_path])]
    frames = [f.resize((256, round(f.height * 256 / f.width)), Image.LANCZOS) for f in frames]
    im = Image.new("RGB", (256 * len(frames), max(f.height for f in frames)))
    for i, f in enumerate(frames):
        im.paste(f, (256 * i, 0))
    d = ImageDraw.Draw(im, "RGBA")
    font = ImageFont.load_default(size=10)
    text = "© its owner"
    w = d.textlength(text, font=font)
    d.text((im.width - w - 4, im.height - 14), text, font=font, fill=(255, 255, 255, 150),
           stroke_width=1, stroke_fill=(0, 0, 0, 150))
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    im.save(out_path, "WEBP", quality=80, method=6)


def input_variants(system):
    """The inputs tried in turn while the screen stays blank. The Genesis is left alone first, then Start is
    pressed (as the build's traces do): pressing can land some games on a black menu."""
    if system == "nes":
        return [["--play", "1"]]  # the NES's --play takes a seed
    if system == "genesis":
        return [[], [a for f in (300, 500, 700, 900, 1100, 1500, 2000, 2500, 3000) for a in ("--press", f"{f}:08")]]
    if system in ("atari7800", "atari5200"):  # left alone first, as the Genesis
        return [[], ["--play"]]
    return [["--play"]]


def attempts(frames):
    """Frame counts to try while the screen is blank: some intros are long, some attract loops blank a while."""
    return list(dict.fromkeys((frames, frames * 5 // 4, frames * 2, frames * 5, max(frames * 5, 6000))))


def pick_rom(folder, exts):
    """The game in an unpacked archive: the largest file of the system's kinds (an archive may hold a patch too)."""
    found = [os.path.join(folder, f) for f in os.listdir(folder) if f.lower().endswith(exts)]
    return max(found, key=os.path.getsize) if found else None


# the BIOS a system's games need: the name retrocast looks for beside the game, its size and CRC (found
# in the game folders); the MSX's is $MSX_BIOS (C-BIOS: no dump of it sits in a set). The SNES has its
# own sound IPL; its DSP-1 games need $SNES_DSP1 and $SNES_DSP1B, read by snes_headless, or show as not yet
BIOSES = {"atari5200": ("bios.bin", 2048, 0x4248D3E3), "colecovision": ("coleco.rom", 8192, 0x3AA93EF3),
          "msx": ("msx.rom", None, None)}
BIOS_ENV = {"msx": "MSX_BIOS"}
BIOS = {"path": None}  # set by make()


def find_bios(system, folders, tmp):
    """The system's BIOS in folders, by its CRC, also inside a .7z or .zip named as one; the MSX's from $MSX_BIOS."""
    name, size, crc = BIOSES[system]
    if system in BIOS_ENV:
        path = os.environ.get(BIOS_ENV[system], "")
        if not os.path.isfile(path):
            raise FileNotFoundError("set %s to the %s's %s" % (BIOS_ENV[system], system,
                                    "BIOS (C-BIOS's cbios_msx1.rom, or 32 KB)" if size is None else "%d-byte BIOS" % size))
        if size is not None:
            with open(path, "rb") as fh:
                if zlib.crc32(fh.read()) != crc:
                    raise FileNotFoundError("%s is not the %s's BIOS (CRC %08x)" % (path, system, crc))
        return path
    for folder in folders:
        for f in sorted(os.listdir(folder)):
            path = os.path.join(folder, f)
            if "BIOS" in f and f.lower().endswith((".7z", ".zip")):
                work = tempfile.mkdtemp(dir=tmp)
                subprocess.run([SEVENZIP, "e", "-y", "-o" + work, path], capture_output=True)
                candidates = [os.path.join(work, n) for n in os.listdir(work)]
            else:
                candidates = [path] if os.path.isfile(path) else []
            for c in candidates:
                if os.path.getsize(c) == size:
                    with open(c, "rb") as fh:
                        if zlib.crc32(fh.read()) == crc:
                            return c
    raise FileNotFoundError("%s's BIOS (%d bytes, CRC %08x) is not in %s" % (system, size, crc, ", ".join(folders)))


DETECTOR_ID = {"gamegear": "gg", "sg1000": "sg", "colecovision": "col"}  # --system takes the detector's id


def command(system, rom, frames, ppm):
    if system == "snes":  # its own runner, as the bsnes sweep measured
        return [os.path.join(BUILD, "snes_headless" + EXE), rom, str(frames), ppm]
    # the system named: its detector gives up on some unlicensed carts (Sachen, ...) the folder says are its
    return [os.path.join(BUILD, "retrocast" + EXE), "--headless", rom, "--system", DETECTOR_ID.get(system, system),
            "--frames", str(frames), "--ppm", ppm]


def unpack(system, path, work):
    """The ROM to run: the file, or the one picked from its archive (None if none). A game that needs a
    BIOS goes into work with it beside, where retrocast looks (the ROM folder is not written)."""
    if system in BIOSES:
        if path.lower().endswith((".7z", ".zip")):
            subprocess.run([SEVENZIP, "e", "-y", "-o" + work, path], capture_output=True)
            rom = pick_rom(work, SYSTEMS[system][0])  # before the BIOS is beside it: C-BIOS (.rom) outweighs most games
        else:
            rom = shutil.copy(path, work)
        shutil.copy(BIOS["path"], os.path.join(work, BIOSES[system][0]))
        return rom
    if system in ARCADE or not path.lower().endswith((".7z", ".zip")):  # MAME sets: the zip itself
        return path
    subprocess.run([SEVENZIP, "e", "-y", "-o" + work, path], capture_output=True)
    return pick_rom(work, SYSTEMS[system][0])


def title_and_play(system, path, tmp, out_path):
    """A chosen game's picture: its frame after the plan's quiet run beside the one after play."""
    work = tempfile.mkdtemp(dir=tmp)
    rom = unpack(system, path, work)
    ppms = []
    for i, (n, inputs) in enumerate(PLANS[system]):
        ppm = os.path.join(work, f"{i}.ppm")
        subprocess.run(command(system, rom, n, ppm) + inputs, capture_output=True, timeout=600)
        if os.path.exists(ppm) and colours(open(ppm, "rb").read()) > 2:  # a blank frame keeps the single picture
            ppms.append(ppm)
    if ppms:
        thumbnail(ppms if len(ppms) == 2 else ppms[0], out_path)


def run_one(system, path, frames, tmp):
    play = SYSTEMS[system][2]
    work = tempfile.mkdtemp(dir=tmp)
    rom = unpack(system, path, work)
    if not rom:
        return "no", None, ""
    ppm = os.path.join(work, "f.ppm")
    plan = PLANS.get(system) or [(n, i) for i in (input_variants(system) if play else [[]]) for n in attempts(frames)]
    for n, inputs in plan:
        if os.path.exists(ppm):
            os.remove(ppm)
        cmd = command(system, rom, n, ppm) + inputs
        try:
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=600, errors="replace")
            code, out = r.returncode, r.stdout
        except subprocess.TimeoutExpired:
            code, out = 1, ""
        data = None
        if os.path.exists(ppm):
            with open(ppm, "rb") as f:
                data = f.read()
        st = classify(code, out, data)
        if st != "partial":
            break
    return st, (ppm if data else None), out


def collect(system, folder):
    """{id: path} of the games in folder."""
    exts = SYSTEMS[system][0]
    out = {}
    if system == "cps1":  # MAME sets: the folder itself
        return {f[:-4]: os.path.join(folder, f) for f in sorted(os.listdir(folder)) if f.lower().endswith(".zip")}
    for root, _, files in os.walk(folder):  # consoles: subfolders too (0-9/, A/, ...)
        for f in sorted(files):
            stem, ext = os.path.splitext(f)
            if ext.lower() in exts + (".7z", ".zip") and not skipped(stem):
                out[stem] = os.path.join(root, f)
    return out


def cps2_site(folders, frames, images):
    sys.path.insert(0, os.path.join(ROOT, "tools", "arcade"))
    from cps2_boot import probe
    from cps2_rom_audit import TABLE, read_table, stack

    catalog = read_table(TABLE)
    groups = {}
    for gid in catalog:
        parent = tuple(stack(catalog, gid))[-1]
        parent = parent if parent in catalog else gid
        groups.setdefault(parent, []).append(gid)
    runner = os.path.abspath(os.path.join(BUILD, "cps2_headless" + EXE))
    if not os.path.isfile(runner):
        raise FileNotFoundError(runner)
    folders = [os.path.abspath(folder) for folder in folders]

    def statuses(gid):
        for folder in folders:
            if probe(runner, folder, gid, 10)[0] == "Boot progress":
                return folder
        return None

    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
        booted = dict(zip(catalog, pool.map(statuses, catalog)))

    def entry(item):
        parent, members = item
        versions = [parent] + sorted(gid for gid in members if gid != parent)
        compatible = [gid for gid in versions if booted[gid]]
        image = None
        if compatible and images and title_of(catalog[parent]["title"]) in SHOWCASE.get("cps2", ()):  # the strip's only
            gid = compatible[0]
            with tempfile.TemporaryDirectory() as work:
                ppm = os.path.join(work, "frame.ppm")
                for n in (frames, frames + 120, frames + 240):
                    result = subprocess.run(command("cps2", os.path.join(booted[gid], gid + ".zip"), n, ppm),
                                            capture_output=True, timeout=120)
                    if result.returncode == 0 and os.path.isfile(ppm):
                        with open(ppm, "rb") as file:
                            usable = colours(file.read()) > 2
                        if usable:
                            image = image_name(gid)
                            thumbnail(ppm, os.path.join(images, "cps2", image + ".webp"))
                            break
        return {"title": title_of(catalog[parent]["title"]), "id": parent,
                "status": "ok" if compatible else "no", "versions": versions, "image": image,
                "failing": [gid for gid in versions if not booted[gid]]}

    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
        return list(pool.map(entry, groups.items()))


def neogeo_site(folders, frames, images, aes=False):
    """Neo Geo sets by parent, each probed as tools/arcade/neogeo_boot.py does (MAME's
    default BIOS, from power-on); a booting version's last frame is the picture."""
    sys.path.insert(0, os.path.join(ROOT, "tools", "arcade"))
    from cps2_rom_audit import read_table, stack
    from neogeo_boot import BIOS_SETS, probe
    from neogeo_rom_audit import TABLE

    catalog = {k: v for k, v in read_table(TABLE, "neogeo").items()
               if k not in BIOS_SETS and not k.startswith("ng_")}
    groups = {}
    for gid in catalog:  # the eldest game: every chain ends at the BIOS set
        parent = [name for name in stack(catalog, gid) if name in catalog][-1]
        groups.setdefault(parent, []).append(gid)
    runner = os.path.abspath(os.path.join(BUILD, "neogeo_headless" + EXE))
    if not os.path.isfile(runner):
        raise FileNotFoundError(runner)
    folders = [os.path.abspath(folder) for folder in folders]

    def booted(gid):
        for folder in folders:
            if probe(runner, folder, gid, frames, None, aes)[0] in ("Boot progress", "Still picture"):  # a title or menu that stays
                return folder
        return None

    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
        where = dict(zip(catalog, pool.map(booted, catalog)))

    def entry(item):
        parent, members = item
        versions = [parent] + sorted(gid for gid in members if gid != parent)
        compatible = [gid for gid in versions if where[gid]]
        image = None
        if compatible and images and title_of(catalog[parent]["title"]) in SHOWCASE.get("neogeo", ()):  # the strip's only
            gid = compatible[0]
            with tempfile.TemporaryDirectory() as work:
                ppm = os.path.join(work, "frame.ppm")
                result = subprocess.run(command("neogeo", os.path.join(where[gid], gid + ".zip"), frames, ppm)
                                        + (["--set", "mode=aes"] if aes else []), capture_output=True, timeout=300)
                if result.returncode == 0 and os.path.isfile(ppm):
                    with open(ppm, "rb") as file:
                        if colours(file.read()) > 2:
                            image = image_name(gid)
                            thumbnail(ppm, os.path.join(images, "neogeo", image + ".webp"))
        return {"title": title_of(catalog[parent]["title"]), "id": parent,
                "status": "ok" if compatible else "no", "versions": versions, "image": image,
                "failing": [gid for gid in versions if not where[gid]]}

    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
        return list(pool.map(entry, groups.items()))


ARCADE = ("cps1", "cps2", "neogeo")
AUTO = {"ok": "✅ boots", "partial": "🟡 partial", "no": "❌ not yet"}


def match_of(csv_path):
    """{version: share} from a reference sweep's sweep.csv (gb_sameboy_sweep.py), its last frame."""
    import csv
    out = {}
    with open(csv_path, encoding="utf-8") as f:
        for r in csv.DictReader(f):
            share = r.get("pixels_mapped", r.get("within_8"))  # snes_bsnes_sweep.py: within 8 levels
            if share:
                out[os.path.splitext(r["game"])[0]] = float(share)  # later frames overwrite earlier
    return out


def write_compat(system, entries, match=None, reference="", aes=False):
    """systems/SYSTEM/docs/compatibility.md (aes: the Neo Geo's compatibility-aes.md): the automatic
    columns from this run, Status and Notes kept from the file as people reported them."""
    page = next((x for x in json.loads(Path(SYSTEMS_JSON).read_text(encoding="utf-8")) if x["id"] == system),
                {"list": f"systems/{system}/docs/compatibility.md"})  # a system not on the site yet
    path = os.path.join(ROOT, page["also"] if aes else page["list"])  # site/systems.json: the page's list
    kept, kept_match = {}, None  # Match too, without a new sweep
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                if line.startswith("**Match**"):
                    kept_match = line.rstrip("\n")
                cells = [c.strip() for c in line.strip().strip("|").split(" | ")]
                if len(cells) == 5 and cells[0] not in ("Game", "---"):
                    kept[cells[0]] = cells[2:]
                    kept.setdefault(title_of(cells[0]), cells[2:])  # a row written before regions were shown
    cell = lambda t: t.replace("|", "\\|")
    plan = PLANS.get(system)
    how = (f"{plan[0][0]} frames left alone, then {plan[1][0]} {PLAN_HOW[system]}" if plan
           else f"up to {SYSTEMS[system][1]} frames and longer while the screen stays blank")
    name = next((x["name"] for x in json.loads(Path(SYSTEMS_JSON).read_text(encoding="utf-8"))
                 if x["id"] == system), system)
    lines = [f"# {'Neo Geo AES' if aes else name} compatibility", "",
             f"Made {datetime.date.today().isoformat()} by `tools/release/site_data.py`: each game runs {how}"
             + (" on the AES console (no memory card)." if aes else "."),
             "**Automatic**: boots (a picture, the CPU running), partial (runs, blank screen), not yet (fails to load or halts).",
             ("**Match**: the share of the picture that agrees with " + reference + "." if match
              else kept_match or "**Match**: no reference sweep yet."),
             "**Status** and **Notes**: from players' reports (the game report issue form); empty until someone reports.", "",
             "| Game | Automatic | Match | Status | Notes |", "|---|---|---|---|---|"]
    for e in sorted(entries, key=lambda e: e["title"].lower()):
        m = next((match[v] for v in e["versions"] if match and v in match), None)
        where = "" if system in ARCADE or aes else regions(e["versions"])  # arcade titles name their set
        title = f"{e['title']} ({where})" if where else e["title"]
        old, st, notes = kept.get(cell(title)) or kept.get(cell(e["title"]), ["", "", ""])
        shown = old if not match else "" if m is None else f"{100 * m:.1f}%"
        lines.append(f"| {cell(title)} | {AUTO[e['status']]} | {shown} | {st} | {notes} |")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    n = {k: sum(e["status"] == k for e in entries) for k in RANK}
    print(f"wrote {path}: {len(entries)} rows, {n}")


def arcade_names(system):
    """{set: MAME's full name}."""
    if system == "cps1":
        return cps1_names()
    sys.path.insert(0, os.path.join(ROOT, "tools", "arcade"))
    from cps2_rom_audit import read_table
    if system == "cps2":
        from cps2_rom_audit import TABLE
        return {gid: g["title"] for gid, g in read_table(TABLE).items()}
    from neogeo_rom_audit import TABLE
    return {gid: g["title"] for gid, g in read_table(TABLE, "neogeo").items()}


def make(system, folders, frames=None, match=None, reference="", aes=None):
    frames = frames or SYSTEMS[system][1]
    if system in ("cps2", "neogeo"):  # MAME sets: by set name, grouped by parent
        site = cps2_site if system == "cps2" else neogeo_site
        entries = site(folders, frames, None)
        names = arcade_names(system)
        write_compat(system, per_set(entries, names, match), match_of(match) if match else None, reference)
        if aes:  # the Neo Geo's AES page, against neogeo_mame_sweep.py --aes
            entries = neogeo_site(folders, frames, None, aes=True)
            write_compat(system, per_set(entries, names, aes), match_of(aes), reference, aes=True)
        return
    games = {}
    for folder in folders:
        games.update(collect(system, folder))
    if system == "cps1":
        groups = {t: [v for v in vs if v in games] for t, vs in cps1_groups().items()}
        groups = {t: vs for t, vs in groups.items() if vs}
    else:
        groups = group(list(games))
    result = {}
    with tempfile.TemporaryDirectory() as tmp, concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as ex:
        if system in BIOSES:
            BIOS["path"] = find_bios(system, folders, tmp)

        def job(gid):
            return gid, run_one(system, games[gid], frames, tmp)[0], None
        for gid, st, img in ex.map(job, [g for vs in groups.values() for g in vs]):
            result[gid] = (st, img)
            print(f"{st:8} {gid}", flush=True)
    names = cps1_names() if system == "cps1" else {}
    if system == "cps1" and match:  # MAME's sets ours doesn't run (cps1_mame_sweep.py lists every one): not yet
        import csv
        with open(match, encoding="utf-8") as f:
            for row in csv.DictReader(f):
                if row["game"] not in names:
                    names[row["game"]] = row["name"]
                    groups.setdefault(title_of(row["name"]), []).append(row["game"])
                    result[row["game"]] = ("no", None)
    entries = []
    for t, vs in groups.items():
        st = min((result[v][0] for v in vs), key=RANK.get)
        img = next((result[v][1] for v in vs if result[v][1]), None)
        entries.append({"title": t, "id": vs[0], "status": st, "versions": vs, "image": img,
                        "failing": [v for v in vs if result[v][0] != "ok"]})
    if system == "cps1":
        entries = per_set(entries, names, status={v: st for v, (st, _) in result.items()})
    write_compat(system, entries, match_of(match) if match else None, reference)


def per_set(entries, names, match=None, status=None):
    """An arcade page lists every set, as MAME names it: "Final Fight (World, set 1) (ffight)";
    with a MAME sweep's csv, its sets missing here too, as not yet."""
    out = [{"title": f"{names[v]} ({v})", "versions": [v], "status": status[v] if status else "no" if v in e.get("failing", ()) else e["status"]}
           for e in entries for v in e["versions"]]
    if match:
        import csv
        seen = {v for e in entries for v in e["versions"]}
        with open(match, encoding="utf-8") as f:
            for row in csv.DictReader(f):
                if row["game"] not in seen:
                    seen.add(row["game"])
                    out.append({"title": f"{row['name']} ({row['game']})", "versions": [row["game"]], "status": "no"})
    return out


def wanted(system):
    """The picture files the site can show for system: one per SHOWCASE title."""
    return {image_name(t) + ".webp" for t in SHOWCASE.get(system, ())}


def pictures(system, folders, images, frames=None):
    """images/SYSTEM/<image_name(title)>.webp for each SHOWCASE title: its first version that boots."""
    games = {}
    for folder in folders:
        games.update(collect(system, folder))
    if system in ARCADE:  # by MAME's name; the parent (shortest set name) first
        names = arcade_names(system)
        cands = lambda t: sorted((g for g in games if title_of(names.get(g, "")) == t), key=lambda g: (len(g), g))
    else:
        groups = group(list(games))
        cands = lambda t: groups.get(t, [])
    os.makedirs(os.path.join(images, system), exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        if system in BIOSES:
            BIOS["path"] = find_bios(system, folders, tmp)

        def one(t):
            out = os.path.join(images, system, image_name(t) + ".webp")
            for gid in cands(t):
                if isinstance(SHOWCASE[system], dict):
                    ppm = os.path.join(tmp, image_name(t) + ".ppm")
                    rom = unpack(system, games[gid], tempfile.mkdtemp(dir=tmp))
                    subprocess.run(command(system, rom, SHOWCASE[system][t], ppm), capture_output=True, timeout=600)
                    if os.path.exists(ppm):
                        thumbnail(ppm, out)
                        return f"{t}: {gid}"
                    continue
                st, ppm, _ = run_one(system, games[gid], frames or SYSTEMS[system][1], tmp)
                if st == "ok" and ppm:
                    thumbnail(ppm, out)
                    if system in PLANS:  # title screen | in play
                        title_and_play(system, games[gid], tmp, out)
                    return f"{t}: {gid}"
            return f"{t}: none boots" if cands(t) else f"{t}: not in the folders"
        with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as ex:
            for line in ex.map(one, SHOWCASE.get(system, ())):
                print(line, flush=True)


def merged_zip(images, current, out):
    """Writes out: the pictures of the systems in images (SYSTEM/), every other system's as in
    current (the release's zip, or None); only the ones the site shows (wanted)."""
    local = sorted(s for s in SYSTEMS if os.path.isdir(os.path.join(images, s)))
    with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as zf:  # WebP is already compressed
        for system in local:
            for pic in sorted(wanted(system) & set(os.listdir(os.path.join(images, system)))):
                zf.write(os.path.join(images, system, pic), "%s/%s" % (system, pic))
        if current:
            with zipfile.ZipFile(current) as old:
                for name in old.namelist():
                    system, _, pic = name.partition("/")
                    if system in SYSTEMS and system not in local and pic in wanted(system):
                        zf.writestr(old.getinfo(name), old.read(name))
    return local


def upload(images):
    tmp = tempfile.mkdtemp()
    current = None
    if not subprocess.run(["gh", "release", "download", "site-images", "-p", "site-images.zip", "-D", tmp],
                          capture_output=True).returncode:
        current = os.path.join(tmp, "site-images.zip")
    z = os.path.join(tmp, "out", "site-images.zip")
    os.makedirs(os.path.dirname(z))
    print("replacing", ", ".join(merged_zip(images, current, z)), "- other systems kept from the release")
    if subprocess.run(["gh", "release", "view", "site-images"], capture_output=True).returncode:
        subprocess.run(["gh", "release", "create", "site-images", "--latest=false", "--title", "Site images",
                        "--notes", "Only the website's small title-screen pictures (no games). Updated by tools/release/site_data.py --upload."],
                       check=True)
    subprocess.run(["gh", "release", "upload", "site-images", z, "--clobber"], check=True)
    print("uploaded", z)
    # no site build: the next published release shows it (or, by exception, the workflow run by hand)


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("system", choices=sorted(SYSTEMS))
    ap.add_argument("folders", nargs="+")
    ap.add_argument("--frames", type=int)
    ap.add_argument("--images", default=os.path.join(ROOT, "site-images"))
    ap.add_argument("--pictures", action="store_true", help="only SHOWCASE's pictures, into --images")
    ap.add_argument("--upload", action="store_true", help="with --pictures: into site-images.zip on the release")
    ap.add_argument("--match", help="a reference sweep's sweep.csv, for the Match column")
    ap.add_argument("--reference", default="", help="what --match was checked against, e.g. 'SameBoy ea667ad'")
    ap.add_argument("--aes", help="neogeo: neogeo_mame_sweep.py --aes's sweep.csv, for compatibility-aes.md")
    a = ap.parse_args(argv)
    if not a.pictures:
        make(a.system, a.folders, a.frames, a.match, a.reference, a.aes)
        return 0
    pictures(a.system, a.folders, a.images, a.frames)
    if a.upload:
        upload(a.images)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

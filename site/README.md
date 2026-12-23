# The website

`https://retrocast.github.io/`, built by `.github/workflows/pages.yml`
on a published release and by hand, so it describes what can be downloaded.
A change to `site/` reaches the site with the next release, or run the workflow.

- `index.html`, `system.html`, `style.css`, `app.js`: the templates and their
  styles and scripts; `systems.json`: the systems, in order.
- The game lists are each system's `docs/compatibility.md`
  ([template](../docs/templates.md)), committed: the one record of every game
  tested (an arcade set a row), its status (boots, partial: runs with a blank
  screen, not yet: fails to load or halts), Match, and the players' reports
  (perfect, playable, issues, broken, with notes). `systems.json` names each
  page's list (`"list"`): the Game Gear's is the Master System's
  `compatibility-gg.md`. The Neo Geo's `"also"`, `compatibility-aes.md`, is
  the record of its AES check (the same games and statuses, Match against
  MAME's AES), not a page.
- The pictures are **never committed**: only the games in `site_data.py`'s
  `SHOWCASE` have one, in `site-images.zip` on the release `site-images` as
  `<system>/<title's image_name>.webp`, shown as a strip at the top of the
  system page. With a run plan (`PLANS`), the title frame beside the in-play one.
- `play/` is the browser page (`core/frontend/web`), built by the workflow.
- No game, and no link to one, is part of the site, but one: Tobu Tobu Girl
  on the browser page, free to share (MIT; art and music CC BY 4.0) and
  credited there. Another needs a licence that allows it as clearly.

## Players' reports

The **Game report** issue form (`.github/ISSUE_TEMPLATE/game-report.yml`)
asks for the system, the game and its dump, the build, how it plays and
what was seen. A maintainer checks a report, then edits the game's row in
`systems/<x>/docs/compatibility.md` (Status, Notes) in a pull request; the
site shows it from the next build. Nothing is written to the list unchecked.

## Refreshing a system's list (where the games are)

    python tools/release/site_data.py cps1 "D:/roms/CAPCOM - Play System I"
    python tools/release/site_data.py mastersystem "D:/roms/Sega - Master System - Mark III"
    python tools/release/site_data.py gamegear "D:/roms/Sega - Game Gear"
    python tools/release/site_data.py atari5200 "<ROM-FOLDER>"    (the BIOS in it, also as a .7z)
    python tools/release/site_data.py sg1000 "<ROM-FOLDER>"
    python tools/release/site_data.py colecovision "<ROM-FOLDER>"    (the BIOS in it)
    MSX_BIOS=cbios_msx1.rom python tools/release/site_data.py msx "<ROM-FOLDER>"
    SNES_DSP1=dsp1.rom SNES_DSP1B=dsp1b.rom python tools/release/site_data.py snes "<ROM-FOLDER>" --match <sweep>/sweep.csv --reference "bsnes 115"
    python tools/release/site_data.py n64 "<ROM-FOLDER>" --match <sweep>/sweep.csv --reference "Mupen64Plus-Next (angrylion)"
    python tools/release/site_data.py gb "<ROM-FOLDER>" --match <sweep>/sweep.csv --reference "SameBoy ea667ad"

It runs every game in `retrocast --headless` and rewrites the system's
`compatibility.md`: commit it (the diff shows what changed). Run it when
compatibility should be measured again, after a change to the emulation; the
Match column is kept unless a new sweep is given, Status and Notes always.

## The pictures

    python tools/release/site_data.py nes "<ROM-FOLDER>" --pictures --upload

Runs only the system's `SHOWCASE` games (minutes) and writes a 256 px WebP of
each into `site-images/<system>/` (about 8 KB, marked "© its owner").
`--upload` updates `site-images.zip` on the release: the systems in
`site-images/` are replaced, every other system is kept, and only showcase
pictures go in, so the zip stays small. The upload does not redeploy the
site: the pictures appear with the next published release, or when the
workflow is run by hand in an exception. Nothing to commit.

## Building it locally

    python tools/release/site_build.py _site --images site-images   (the lists: from systems/)
    python -m http.server -d _site

The download menu lists the latest release's files, read from GitHub (`gh`).

# The website

`https://retrocast.github.io/`, built by `.github/workflows/pages.yml`
on a published release and by hand, so it describes what can be downloaded.
A change to `site/` reaches the site with the next release, or run the workflow.

- `index.html`, `system.html`, `style.css`, `app.js`: the templates and their
  styles and scripts; `systems.json`: the systems, in order.
- The game lists and title screens are **never committed**: they live only in
  `site-images.zip` on the release `site-images`, as `data/<system>.json`
  (every game tested, its status: boots, partial: runs with a blank screen,
  not yet: fails to load or halts; its versions, the failing ones marked) and
  `<system>/<image>.webp`. BIOSes, pirate copies and test carts are left out.
- No game, and no link to one, is ever part of the site.
- Each system's `docs/compatibility.md` ([template](../docs/templates.md))
  is committed and read by the build: it adds the Match column and the
  players' reports (perfect, playable, issues, broken, with notes) to the
  list. `site_data.py` rewrites its automatic columns and keeps the reports.
- Pictures: only the games in `site_data.py`'s `SHOWCASE` get one, shown as
  a strip at the top of the system page; the list itself has no pictures. With a
  run plan (`PLANS`), the picture is the title frame beside the in-play one.

## Players' reports

The **Game report** issue form (`.github/ISSUE_TEMPLATE/game-report.yml`)
asks for the system, the game and its dump, the build, how it plays and
what was seen. A maintainer checks a report, then edits the game's row in
`systems/<x>/docs/compatibility.md` (Status, Notes) in a pull request; the
site shows it from the next build. Nothing is written to the list unchecked.

## Refreshing a system's list (where the games are)

    python tools/release/site_data.py cps1 "D:/roms/CAPCOM - Play System I"
    python tools/release/site_data.py cps2 "<ROM-FOLDER>"
    python tools/release/site_data.py neogeo "<ROM-FOLDER>"
    python tools/release/site_data.py pce "<ROM-FOLDER>"
    python tools/release/site_data.py atari7800 "<ROM-FOLDER>"
    python tools/release/site_data.py atari5200 "<ROM-FOLDER>"    (the BIOS in it, also as a .7z)
    python tools/release/site_data.py mastersystem "D:/roms/Sega - Master System - Mark III" --upload
    python tools/release/site_data.py gb "<ROM-FOLDER>" --match <sweep>/sweep.csv --reference "SameBoy ea667ad"

It runs every game in the system's headless program (`build/`), writes
`site-images/data/<system>.json` and the thumbnails into `site-images/<system>/`
(256 px WebP, about 8 KB, marked "© its owner"). `--upload` updates
`site-images.zip` on the release: the systems with data in `site-images/` are
replaced, and every other system is kept as it was, so the folder may hold just
the system you refreshed. The upload does not redeploy the site: the list
appears with the next published release, or when the workflow is run by hand in
an exception. Nothing to commit.

## Building it locally

    python tools/release/site_build.py _site --images site-images
    python -m http.server -d _site

The download menu lists the latest release's files, read from GitHub (`gh`).

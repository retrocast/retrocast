# Doc templates

Every system has the same four files, with the same sections in the same
order, so a reader who knows one system can find anything in another.

| File | Says |
|---|---|
| `systems/<x>/README.md` | What works, how to play it, what is missing |
| `systems/<x>/docs/roadmap.md` | What remains, most important first; what is done |
| `systems/<x>/docs/verification-log.md` | What was checked, how, and the result |
| `systems/<x>/docs/tests.md` | The test suites and their latest totals, with the reference each was checked against |
| `systems/<x>/docs/compatibility.md` | Which games run, which do not (when there is a list) |

Write for a person, not a search engine: short paragraphs, a table where
there are columns, a list where there are items, one fact per line.

## System README

```markdown
# <System name>

One or two sentences: what plays (`retrocast game.ext`), what the
headless program and the recompiler are for.

## Status

| Part | State | Notes |
|---|---|---|
| CPU | ✅ works | one line |
| <chip> | 🟡 partial | what is missing, in a few words |
| <thing> | ❌ missing | |

## Playing
Build and run commands, the file types it takes, BIOS files if any.

## Controls and settings
A table of keys; the settings file's keys and values.

## Recompiling
Only what differs from the [root guide](../../docs/recompiling.md).

## Known gaps
The few things a player will notice, each linked to the roadmap.

## Docs
| File | Content |
|---|---|
```

A section with nothing to say is left out (Recompiling, for a system
without a recompiler); the others keep their names.

## Roadmap

```markdown
# <System> roadmap

## Remaining
In order of importance: the first item is the next one to do.

| # | What | Why it matters |
|---|---|---|
| 1 | ... | games it blocks, or how wrong it is now |

## Done
| Milestone | Content | Exit test |
|---|---|---|
```

An item leaves *Remaining* in the same PR that does it, and the order is
kept current: what to do next is always row 1.

## Verification log

```markdown
# <System> verification log

What was checked, how, and the result. Newest first.

## YYYY-MM-DD · <Title>
- What changed or was checked.
- How: the command, the reference (emulator and version), the games.
- The result, with numbers.
- Not checked: what was left out.
```

Every entry has a date and a ` · ` (U+00B7) between the date and the
title. One entry per change, added in the PR that makes the change.

## Test suites

```markdown
# <System> test suites

The latest totals; how each was reached is in the [verification log](verification-log.md).

| Suite | Version | Passed | Checked against | Date | Log |
|---|---|---|---|---|---|
| <suite> | <release, tag or commit> | 51 of 51 | <its own pass marks / emulator and commit> | YYYY-MM-DD | <log entry title> |
```

A row changes in the PR that changes its total, next to that PR's log
entry. Unknown versions or commits are written `unknown`, never guessed.

## Compatibility list

```markdown
# <System> compatibility

How the list was made (the date, the reference, the frames run).

| Game | Automatic | Match | Status | Notes |
|---|---|---|---|---|
| ... | ✅ boots / 🟡 partial / ❌ not yet | 99.9% | ✅ perfect / 🟢 playable / 🟡 issues / ❌ broken | what is wrong |
```

- **Game**: the title, as the site lists it; an arcade set a row, "Name (set)".
- **Automatic** and **Match** are written by `tools/release/site_data.py`;
  Match is the share of the picture that agrees with the reference emulator,
  left empty where no reference sweep was run.
- **Status** and **Notes** come from people who played the game, through the
  game report issue form; empty until someone reports. A rerun of
  `site_data.py` keeps them, and Match too unless a new sweep is given.
- The site reads this file: it is the one source for a system's list.

Arcade systems whose list is by set (CPS-2, Neo Geo) keep their own columns.

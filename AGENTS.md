# Notes for agents working on OpenCol

How to build, test and contribute: [CONTRIBUTING.md](CONTRIBUTING.md) and
[docs/DEVELOPING.md](docs/DEVELOPING.md). This file covers what those don't: what kind of
change you are making, and how changes are written up for players.

## Decide the kind of change before writing code

OpenCol keeps the classic game and adds to it only by choice. Every change is one of four kinds
([docs/VISION.md](docs/VISION.md)): **quality of life**, **bug fix**, **rule option** or
**addition**. Use VISION.md's decision tree and say which in the commit message.

- A **bug fix** for everyone is only where the original crashes or contradicts itself, and the
  fix changes no computer player's decision and gives the player nothing new. A wrong-looking
  rule that a player could want is not a bug: it is a rule option.
- A **rule option's** value 0 is the original's rule. Do not choose its default yourself: say
  in the issue or pull request that the default is for the community to decide, and propose one.
- When the kind is unclear, stop and ask. Do not quietly fix for everyone what should be an
  option.

## Every change gets a CHANGELOG line, and pictures if it can be seen

- Add the change to [CHANGELOG.md](CHANGELOG.md) under its part of the game, marked
  **(next)**. The CHANGELOG is where the full explanation goes: what changed, why, and how to
  turn it off.
- If the change shows on screen, add a **before** (the original, or OpenCol with the change
  turned off) and an **after**:
  - Save them as `docs/changes/<change>/before.png` and `after.png`. `<change>` is a short
    kebab-case name.
  - Take both shots from the same saved game and view, at the same size (640 x 400 or 960 x 600
    is best), so the only difference is the change itself. To drive `opencol` for
    screenshots, use `OPENCOL_SCRIPT` with `shot:NAME` / `winshot:NAME` and `OPENCOL_SHOT`.
  - A recipe that works: copy `opencol` into two empty folders, each with its own
    `OPENCOL.INI` and `saves/`. In the *before* folder put `screen = original`, `pages = full`,
    `world-view = off`, and every `[Interface]` switch off (`combat-analysis = original`). In
    the *after* folder turn on the change you want to show. Run both with the same script,
    `--seed N --virtual-clock --no-sound --scale 2` and `OPENCOL_SHOT_SCALE=2`. Copying the
    saved game into `saves/` before each run keeps every run the same. Use
    `tests/scenarios/_DECLARE.SAV` for a mid-game map with colonies. A unit that blinks may be
    hidden in one frame, so take two shots 250 ms apart. Menus and popups that OpenCol
    replaced outright can't be switched back, so take their *before* from `docs/ui-kit/`, which
    holds the original's own screens.
  - **Movement** (zooming, panning, a route following the pointer) goes in `after.gif`.
    Script many `shot:f000 shot:f001 ...` steps 60–180 ms apart, then join the frames into one
    GIF with a single shared 256-colour palette and no dithering. Keep each GIF under about
    2 MB: drop every other frame if it is bigger. On a Mac, the World View's wheel pans the
    map; zoom with `pinch:94` / `pinch:106` steps instead. `pmove`, `ldown`, `mdown` and
    `pinch` use window points, which at `--scale 2` are the game's pixels times 2.
  - **A save made for the picture**: when no saved game has the right moment (a unit next to
    a village, a chief who will talk), make one with the rules tests' harness
    (`tests/rules/game.py`). Load a saved game with `load_game_file`, change what you need
    (`create_unit`, `relocate_unit`, a unit's `orders` and `moves_used`, a tribe's `anger`),
    and write it out with `save_game`. The `.SVX` it writes goes into the run's `saves/`.
  - Before committing, store the PNGs as lossless 256-colour palette images. The game has no
    more colours than that, and it makes the files about 10x smaller.
  - Add a row to **Before and after** at the top of the CHANGELOG. Both pictures go on that
    one row: `| **Name**: one line (version) | ![before](...) | ![after](...) |`. Give each
    image alt text that says what it shows.
  - Then remove the change from the CHANGELOG's *Still without pictures* list, or add it there
    if no picture is possible yet.
- Changes that can't be seen (rules, saves, the command line) need no pictures.

## Releases

**To make a release, follow [.claude/skills/release/SKILL.md](.claude/skills/release/SKILL.md)**.
It works the same on any machine. In short:
1. A release commit: the CHANGELOG's `(next)` marks become the version, a *By release* line is
   added, and the notes go in `docs/releases/vX.Y.Z.md`.
2. `python3 tools/release_check.py X.Y.Z` passes.
3. The tag `vX.Y.Z` is pushed.
4. GitHub Actions (`.github/workflows/release.yml`) builds every package (macOS, Windows x64
   and x86, Linux x64), publishes the release and updates opencol.github.io.

Don't publish a release by hand. The rules for what the notes say are below.

The GitHub release notes, and the README, stay **short**. The CHANGELOG holds the detail.

- **One line per change**: a bold name and at most one short sentence. No explanations of how
  it works, no lists of hidden steps, no history. If a change takes more than a line, link
  to the CHANGELOG instead.
- **The notes are a file**: `docs/releases/vX.Y.Z.md`, committed with the release. The
  workflow publishes it as it is.
- **Pictures**: put the before/after rows from `docs/changes/` for this release's visible
  changes into the notes. Use the same table, with URLs pinned to the tag:
  `https://raw.githubusercontent.com/OpenCol/OpenCol/vX.Y.Z/docs/changes/<change>/after.png`.
  Two or three pairs is plenty; choose the most visible changes.
- **Always end with the CHANGELOG link**: "Everything that changed, explained:
  [CHANGELOG.md](https://github.com/OpenCol/OpenCol/blob/vX.Y.Z/CHANGELOG.md)".
- Keep the parts players need: what to download and how to start it, upgrading from the last
  release, the macOS warning, and known limits, each in a few lines.
- In the CHANGELOG, change **(next)** to the version number, and add the release's line
  under **By release**, which also stays to one or two lines.
- The README is a front page: what OpenCol is, how to start it, where to go next. How to use a
  feature goes in [docs/GUIDE.md](docs/GUIDE.md), under its part of the game; what changed and
  why goes in the CHANGELOG. A change that adds a setting, a menu item or a rule option updates
  the GUIDE.
- In the README, **What is different** stays one line per item and points to the CHANGELOG.
  Only add a new line there for a big feature. The README has no before-and-after pictures:
  those stay in the CHANGELOG. Its only pictures are the three screenshots at the top
  (`docs/screenshots/`), shown in one row of equal height. Replace one when a release changes
  what it shows.

A release's notes look like this:

```markdown
OpenCol X.Y.Z: **the headline feature**, and two fixes.

| The original | OpenCol X.Y |
|---|---|
| ![...](https://raw.githubusercontent.com/OpenCol/OpenCol/vX.Y.Z/docs/changes/<change>/before.png) | ![...](https://raw.githubusercontent.com/OpenCol/OpenCol/vX.Y.Z/docs/changes/<change>/after.png) |

## New
- **Headline feature**: one sentence.
- **Smaller thing**: one sentence.

## Fixed
- **Bug's name**: one sentence. (#issue)

## Download
Unpack the zip for your system where you can write, start `opencol`, and point it at your
game's folder once. Coming from X.Y-1: unpack over the old folder. macOS: right-click > Open
the first time. Linux (x86-64, glibc 2.29 or later): unpack the `.tar.gz` into your game's
folder and start `./opencol` there.

Everything that changed, explained: [CHANGELOG.md](https://github.com/OpenCol/OpenCol/blob/vX.Y.Z/CHANGELOG.md)
```

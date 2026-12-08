<p align="center">
  <a href="docs/screenshots/america.png"><img src="docs/screenshots/america.png" width="19.5%" alt="The whole of the Americas in 1716 on one screen: the colonies, roads and villages of four nations"></a>
  <a href="docs/screenshots/path-preview.png"><img src="docs/screenshots/path-preview.png" width="38.8%" alt="A scout dragged toward Providence: its route drawn on the map, numbered by the turn it reaches each stop"></a>
  <a href="docs/screenshots/founding-fathers.png"><img src="docs/screenshots/founding-fathers.png" width="38.8%" alt="The Continental Congress choice: five Founding Fathers, each with a face, a field and what he would change"></a>
</p>

# OpenCol

**OpenCol** is *Sid Meier's Colonization* (MicroProse, 1994), rebuilt to run on today's
computers: one program for Windows or macOS, with no DOSBox and nothing to set up. It is the
same game: the same pictures, music and sound, the same rules unless you choose otherwise, and
it loads your 1994 saved games.

It is made from the DOS game's own code (version 3.0, February 1995), reconstructed and checked
against the original, so it plays as the 1995 game does. OpenCol keeps that game and lets you
add to it: quality-of-life improvements that never change the rules, fixes for the original's
clear bugs, and rule options you choose. The classic game stays the classic game, and nothing
new is forced on you ([docs/VISION.md](docs/VISION.md)).

## What is different

- **Runs on today's systems**: Windows 10 and 11, macOS 11 or later, Linux (x86-64).
- **More of the map**: larger screen sizes, UI Scale, and a map that pans by the pixel and zooms.
- **Settings** in one place: screen, volume, scrolling, the original's game options.
- **The map tells you more**: the go-to route, action cursors, the Village Adviser.
- **Fewer popups**: Founding Father cards, one Turn Report page, scrolling lists.
- **Rule options**: where players disagree about a rule, you choose; at 0 each is the original's.
- **The map editor is built in**, with more to place and *Play This Map in Game*.
- **Custom Scenario**, **Exit to Main Menu**, and **start it from anywhere**.

How to use all of it: [docs/GUIDE.md](docs/GUIDE.md). Every change, with before-and-after
pictures and the release it came in: [CHANGELOG.md](CHANGELOG.md).

## Get started

**1. Your own copy of the game.** OpenCol contains no game files. You need *Sid Meier's
Colonization* for DOS, version 3.0, as sold today:

| Your copy | Where to get it |
| --- | --- |
| **Steam**: *Sid Meier's Colonization (Classic)* | [store.steampowered.com/app/327400](https://store.steampowered.com/app/327400/) |
| **GOG**: *Sid Meier's Colonization* | [gog.com/en/game/sid_meiers_colonization](https://www.gog.com/en/game/sid_meiers_colonization) |

Make sure you buy the 1994 *Classic* game, not *Civilization IV: Colonization* (2008).

**2. OpenCol**, from the [releases page](https://github.com/OpenCol/OpenCol/releases/latest):

| File | For |
| --- | --- |
| `opencol-VERSION-windows-x64.zip` | Windows 10 or 11, 64-bit (most computers) |
| `opencol-VERSION-windows-x86.zip` | Windows 10, 32-bit |
| `opencol-VERSION-macos.zip` | macOS 11 or later, Apple silicon and Intel |
| `opencol-VERSION-linux-x64.tar.gz` | Linux x86-64, glibc 2.29 or later (Ubuntu 20.04, Debian 11 and later) |

Or build it from source: [docs/DEVELOPING.md](docs/DEVELOPING.md).

**3. Play.** Unpack the zip where you can write (not in `Program Files`) and start `opencol`
(`opencol.exe` on Windows). The first time, it asks for your game's folder: the one with
`VICEROY.EXE` in it. For Steam, right-click the game > *Manage* > *Browse local files*; for GOG,
the `COLONIZE` folder. OpenCol remembers it.

**On macOS the first start needs your permission**, because OpenCol is not signed by Apple:
right-click `opencol` and choose *Open*, then *Open* again.

**F11** or **Alt+Enter** switches between the window and full screen. Your saved games, maps
and settings stay in OpenCol's own folder ([docs/GUIDE.md](docs/GUIDE.md#your-saved-games)).

**Upgrading**: unpack the new version over the old folder. Your saved games and settings stay.

## Known limits

- **Sound is the Sound Blaster's and the AdLib's**, played by the original's own driver on an
  emulated card. The Roland MT-32 and General MIDI music are not supported.
- The colony screen, Europe and the reports keep the original's 320 x 200: their pictures were
  drawn at that size.
- On Linux there is no folder picker: put OpenCol into the game's folder, or start it with
  `--game FOLDER`.
- Rule options have no menu yet: they are set in `OPENCOL.INI`
  ([docs/GUIDE.md](docs/GUIDE.md#rule-options)).

## Help and bug reports

Something does not work, plays differently from the 1995 game, or a rule you would change:
[open an issue](https://github.com/OpenCol/OpenCol/issues/new). A saved game from just before
the problem and `OPENCOL.LOG` help most;
[docs/GUIDE.md](docs/GUIDE.md#reporting-a-problem) says what else to send. To talk about the
game: [Discord](https://discord.gg/4XP4S9yfJ8) and
[r/ColonizationGame](https://www.reddit.com/r/ColonizationGame/).

## For developers

- [CONTRIBUTING.md](CONTRIBUTING.md), and your first change in 30 minutes:
  [docs/first-change.md](docs/first-change.md)
- How it is built and how we know it plays like the original:
  [docs/DEVELOPING.md](docs/DEVELOPING.md); what the tests measured: [STATUS.md](STATUS.md)
- How it was rebuilt from the 1995 game: [docs/history.md](docs/history.md)

## License

OpenCol's own code, tools, tests and documents are MIT licensed ([LICENSE](LICENSE)). The game's
code in `src/game/` and `src/include/` is a reconstruction of MicroProse's program, and no license
is offered for it; [NOTICE.md](NOTICE.md) says what is whose. The game itself is not included:
you need your own copy.

---

*Sid Meier's Colonization* is © 1994–1995 MicroProse Software, Inc. This project is not
affiliated with or endorsed by MicroProse, Take-Two Interactive, Firaxis Games or Sid Meier.

![Two sailing ships with striped sails on a rough sea at sunset](ship-sailing.png)

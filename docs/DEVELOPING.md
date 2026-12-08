# Developing OpenCol

How OpenCol is built and tested, and what is in this repository. The player's guide is the
[README](../README.md); how to contribute a change is [CONTRIBUTING.md](../CONTRIBUTING.md), and
your first one, step by step, [first-change.md](first-change.md). The project's words are in the
[glossary](glossary.md).

## Building from source

On Linux and macOS you need CMake, clang or GCC, and SDL3 (Homebrew's `sdl3`; on Linux your
distribution's SDL3 development package, or SDL3 built from its release).

```
cmake -S . -B build/cmake && cmake --build build/cmake -j4
build/cmake/opencol --game GAME
```

Releases are built by GitHub Actions from their tag (`.github/workflows/release.yml`; the steps:
[.claude/skills/release/SKILL.md](../.claude/skills/release/SKILL.md)). To build the packages
yourself, `RELEASE_CHECK=0 tools/release.sh VERSION` on a Mac builds macOS, Windows and Linux
(Linux in Docker); `RELEASE_TARGETS=linux` builds Linux alone, on any machine with Docker.

## How we know it plays exactly like the original

The original game runs in DOSBox-X, made deterministic, and records checkpoints. OpenCol runs
the same scenario and must match at every one of them:
- the whole game state: every global variable, the map, the random number generator;
- every screen the player sees, pixel by pixel, before each key press and mouse click;
- every saved game, byte for byte. OpenCol and the original load each other's saves.

The scenarios include AI-only games from dozens of seeds, the War of Independence, and human
sessions that play through the colony screen, Europe, the reports, Colonopedia, trade routes,
the menus, saving and retiring. A session you play in `opencol` can be recorded and
replayed in the original as a new test.

The rules are the same at every screen size: the tests replay the computer-only games with the
larger map, and with the size changed every turn, and compare every turn with the original
([resolution-plan.md](resolution-plan.md), [settings-plan.md](settings-plan.md)).

Single functions are also compared with the original's machine code, one by one, in an
emulator. [port.md](port.md) explains how it all works, and [port-plan.md](port-plan.md) is the
plan we follow. [STATUS.md](../STATUS.md) shows what the tests measured on the latest commit.

## The repository

- `decomp/` (not in this repository): OpenCol/dos-decomp, the decompiled C source of the DOS
  game, which compiles back to the shipped machine code. It is not published. Only the tests
  against the original use it (the oracle, the flat link of the unit tests), from a checkout of
  it at `decomp/`; the port, CI and `tests/golden/golden.py` need nothing of it.
- `src/`: that source as a modern C++ program (`src/game`), with the machine it ran on
  (`src/port`, `src/platform`). Each of their folders has a `README.md`: what it does, its files,
  its functions, its traps.
- `src/mapedit`: the 1994 map editor, its code copied from
  [OpenCol/mapedit](https://github.com/OpenCol/mapedit) and built into `opencol`: the main
  menu's Map Editor opens it in the game's window.
- `tests/`: the oracle (the original in DOSBox-X), the lockstep comparison, the per-function
  tests and the recorded scenarios.
- `tools/`: the gate (`tools/gate.py`, every check in one command), the source tools it runs,
  and `tools/release.sh`, which builds the release packages.
- `third_party/`: the CPU emulator that runs the original's sound driver, and the AdLib's chip.

## What comes next

- The community's list: fixes for the original's bugs, rule changes, new features and
  quality-of-life improvements, each sorted and decided as [VISION.md](VISION.md) says and
  tested against the original ([rules-plan.md](rules-plan.md)).
- Past the original's 1 MB memory: the game's tables in the port's own memory, the 1 MB kept as
  the Classic game's view for the tests, and the accessors new code uses instead of it
  ([memory-plan.md](memory-plan.md)).

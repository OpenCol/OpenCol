# Your first change in 30 minutes

This guide takes you from a fresh clone to a tested change, with nothing but your own copy of
the game: no DOSBox-X and no recordings of the original. It assumes you know C or C++ and a
terminal; it does not assume you know DOS or 16-bit code. The words this project uses are in the
[glossary](glossary.md); how the port works is [port.md](port.md); what each folder of the game
does is its `README.md` (`src/game/colony/README.md`, `src/game/units/README.md`, ...).

## 1. The game's folder

OpenCol contains nothing of the game. You need the DOS *Sid Meier's Colonization*, version 3.0,
as Steam or GOG sells it. Find the folder that holds `VICEROY.EXE`:

- **Steam**: in Steam, right-click the game > *Manage* > *Browse local files*.
- **GOG**: the `COLONIZE` folder in the game's installation.

Below, `GAME` stands for that folder. The tests only read it; they write into folders of their
own. To be safe, you can copy it and use the copy.

## 2. Build

You need CMake 3.16 or later, clang or GCC, and SDL3 (on macOS `brew install sdl3`; on Linux your
distribution's SDL3 development package).

    git clone https://github.com/OpenCol/OpenCol.git
    cd OpenCol
    cmake -S . -B build/cmake && cmake --build build/cmake -j4

It makes `build/cmake/opencol` (the game in a window), `build/cmake/opencol-headless` and
`build/cmake/libport` (what the tests run). Without SDL3 it builds everything but `opencol`.
The `decomp/` checkout (dos-decomp, not published) is not needed for any of this.

## 3. Play it

    build/cmake/opencol --game GAME

The main menu opens; this is the game you are about to change. Close the window to quit.

## 4. The tests' Python

    python3 -m venv build/venv
    build/venv/bin/pip install -r tests/requirements.txt

The commands below use `build/venv/bin/python`. (The two tests this guide uses, golden and the
rules tests, need nothing beyond Python 3; the venv's `unicorn` is for the per-function tests.)

## 5. Golden: does the game still play the same?

    build/venv/bin/python tests/golden/golden.py check --game GAME

This replays every recorded game on your build (the computer players' games from dozens of
seeds, the War of Independence, sessions played by hand through the screens and menus) and
compares a hash of the game's state at every checkpoint with `tests/golden/*.json`. It takes a
minute or two. Each recording prints one line, and the last line is the verdict:

    ai_0x0101                identical at all 873 checkpoints, and 174 saved games
    ...
    selftest_b               identical at all 591 checkpoints, and 118 saved games
    golden: ok

Those hashes were written from a build that the lockstep proved identical to the original, so
`golden: ok` means your build still plays exactly like the 1995 game. To replay one recording,
name it: `... golden.py check --game GAME ai_0x2b67` (a few seconds).

## 6. Example (a): a change that must not alter the game

Most first changes make the code clearer: a better name, a comment, a simpler expression. Such a
change must leave the game exactly as it was, and golden proves it.

`get_combat` in `src/game/combat/defense.cpp` computes a unit's strength in a fight. Its result
is kept in a local called `r`. Rename it to `strength` (every use in that function, nothing
else), then rebuild and check:

    cmake --build build/cmake -j4
    python3 tools/format.py --check
    python3 tools/wrap16.py --check
    build/venv/bin/python tests/golden/golden.py check --game GAME

`tools/format.py --check` says the layout is clang-format's (it needs clang-format 23.1:
`pip install clang-format==23.1.2`), `tools/wrap16.py --check` that the 16-bit arithmetic is still
spelled out, and golden ends with `golden: ok`. The rename changed nothing: commit it.

**What it looks like when a change does alter the game.** Say that in the same function you
"simplified" `str -= 2` (damaged artillery) to `str -= 1`. Golden then says where the game went
another way:

    ai_0x0101                DIFFERS at checkpoint 434 of 873: the state
    ...
    ai_0x7a1e                DIFFERS at checkpoint 566 of 993: 202703 rand() calls against 202776
    ...
    golden: FAILED (ai_0x0101, ai_0x0202, ...)

"The state" means the game's memory differed there; a count of `rand()` calls means the game made
a different number of random draws, so everything after it differs too. Golden says where, not
what: undo the change, or look at what it does in that game.

The traps that turn a harmless-looking cleanup into a different game are listed in
[CONTRIBUTING.md](../CONTRIBUTING.md), "Kinds of change": the order and number of calls (above all
`rand_range`), `DOS_LOCAL` locals, the reads past an array's end the 1994 code relies on, and the
16-bit casts. Each folder's README has a "Careful here" list of its own.

## 7. Example (b): a rules test

A rules test sets up a situation in a real game and checks what the game decides. It is how a
rule is pinned down, and it is what a change to a rule must come with. `tests/rules/test_combat.py`
shows the form; here is a new one, for the rule that a fortified unit in the open defends half
again as well. Save it as `tests/rules/test_fortify.py`:

```python
"""Fortifying (get_defense, combat/defense.cpp): a fortified unit in the open defends better."""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')     # the debug demo: four computer players


def unit_in_the_open(g):
    """a land unit of a European nation standing outside every colony and village"""
    d = g.dg
    for i in range(d.g_game.unit_count):
        u = d.g_units[i]
        if ((u.flags & 0xf) < 4 and not C.UNIT_SHIP_FIRST <= u.type <= C.UNIT_SHIP_LAST and u.x < 0xec
                and g.call('is_colony', u.x, u.y) < 0 and g.call('is_village', u.x, u.y) < 0):
            return i
    raise AssertionError('no unit in the open')


def test_fortified_unit_defends_half_again():
    with Game(**DEMO) as g:
        g.run_to(turn=10, kind=2)
        i = unit_in_the_open(g)
        u = g.dg.g_units[i]
        terrain = g.dg.g_terrain_rows[g.call('terrain_at', u.x, u.y)].defence
        base = g.call('get_combat', i, 0)
        u.orders = C.ORDERS_FORTIFIED
        assert g.call('get_defense', i, i) == (terrain + 2 + 4) * base >> 2, 'fortified: +50%'
```

What it does:

- `Game(...)` starts a seeded game on the port: here the game's debug demo, four computer
  players. `run_to(turn=10, kind=2)` lets it play to the start of a nation's turn 10 and stops
  it there.
- `g.dg` is the game's data segment, every global by its name in `src/include/dgroup.h`, and every
  record's fields by their names in `src/include/records.h`: `g.dg.g_units[i].orders` reads and
  writes the game's own memory. `C` holds the game's named constants (`src/include/game/*.h`).
- `g.call('get_defense', i, i)` calls a game function while the game waits. Any function declared
  in a `src/game/*/*.h` header can be called with integer arguments.
- The expected value comes from the rule: `get_defense` adds 2 quarters (50%) for fortifying to
  the terrain's bonus, and returns `(bonus + 4) * strength / 4`.

Run it:

    build/venv/bin/python tests/rules/run.py --game GAME test_fortify

Success:

    test_fortify.test_fortified_unit_defends_half_again      ok
    rules: ok

A failure names the assertion and its line. Had the test expected +100% (`terrain + 4 + 4`):

    test_fortify.test_fortified_unit_defends_half_again      FAILED: fortified: +50% (test_fortify.py:26)
    rules: FAILED (test_fortified_unit_defends_half_again)

`tests/rules/run.py --game GAME` with no name runs every rules test (the gate does too).

**Changing a rule.** OpenCol exists to fix the original's bugs and add features, but each such
change is an option the player chooses, with the 1994 rule as its default
([rules-plan.md](rules-plan.md)). The options are not built yet, so a pull request that changes a
rule waits for them (CONTRIBUTING.md says so). Meanwhile, open an issue to discuss it, and write
its rules test: the original's rule first, the new one beside it.

## 8. Example (c): a feature of your own

New code that reads the game (a report, an advisor, notes the player keeps) does not touch the
original's memory: it goes in `src/features/` and reads the game through `src/port/api.h`, typed
handles that read the records by their fields' names and return plain numbers and strings, and
another entry as its handle (a colony's nation is a `NationRef`):

```cpp
#include "api.h"

for (oc::ColonyRef c : oc::colonies())          /* every colony */
    if (c.nation() == oc::nation(n))
        food += c.stock(GOODS_FOOD);
int year = oc::game().year();
```

`src/features/summary.cpp` (a nation's holdings) and `src/features/founding.cpp` (when each colony
was founded, kept in a side table of its own) are the worked example, and
`tests/rules/test_api.py` checks them against the records:

    build/venv/bin/python tests/rules/run.py --game GAME test_api

`python3 tools/api_check.py` (in `tools/ci.py` and the gate) says whether a file in
`src/features/` names anything of the 1 MB it should reach through api.h instead.
[CONTRIBUTING.md](../CONTRIBUTING.md), "Writing a feature", has the rest.

## 9. Before you open a pull request

    python3 tools/ci.py
    python3 tools/gate.py --game GAME

`tools/ci.py` builds with warnings as errors and runs the checks that need no game; it ends with
`CI: ok`. The gate runs every check and ends with `GATE: ok`. Without the recordings and the flat
link, its lockstep and per-function steps say `skipped`, not `ok`: golden and the rules tests are
your proof, and your pull request says so. If you changed a folder's functions or files, update
its `README.md` in the same commit: `python3 tools/subsystem_docs.py --check` (in both) says what
is missing. [CONTRIBUTING.md](../CONTRIBUTING.md) has the rest.

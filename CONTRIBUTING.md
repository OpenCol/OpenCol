# Contributing to OpenCol

OpenCol is *Sid Meier's Colonization* for DOS, rebuilt as a modern program that plays **exactly**
like the original. Every change is measured against that: the tests replay games recorded in
the original and compare every turn, every screen and every saved game. That exactness is the
floor, not the goal: OpenCol keeps the classic game and lets the community take it further,
each change of the rules a choice the player makes. [docs/VISION.md](docs/VISION.md) says what
kind of change yours is, and how it is decided: read it before you start. Then read
[docs/port.md](docs/port.md) first: how the port runs the game on a copy of the original's
memory, and how it is proven.

New here? [docs/first-change.md](docs/first-change.md) takes you from a clone to a tested change
in half an hour, with nothing but your copy of the game, and [docs/glossary.md](docs/glossary.md)
explains the project's words. Each folder of the source has a `README.md`: what it decides, its
files and functions, and its traps.

Bug reports and ideas are as welcome as code: [open an issue](https://github.com/OpenCol/OpenCol/issues),
with a saved game from just before the problem if you have one.

## What you need

- **Your own copy of the game**: the DOS version 3.0 (February 1995) that GOG and Steam sell.
  Nothing of the game is in this repository, and nothing of it may be added, but for
  screenshots: those in `docs/ui-kit/`, which `tools/ui_shots.py` makes, the before-and-after
  pictures of each change in `docs/changes/` (see [AGENTS.md](AGENTS.md)), and the proposals'.
- CMake 3.16 or later and a C++17 compiler: clang or GCC.
- SDL3, for `opencol`, the program you play (`opencol-headless`, the tests' program, needs none).
- Python 3, with a virtual environment for the tests: `python3 -m venv build/venv &&
  build/venv/bin/pip install -r tests/requirements.txt`.
- clang-format 23.1 (`pip install clang-format==23.1.2`), for the code's layout.
- For the lockstep tests: DOSBox-X and the recordings of the original (`tests/oracle/oracle.py`
  records them from your copy of the game; see docs/port.md, "The tests").

Build:

    cmake -S . -B build/cmake -DOPENCOL_WERROR=ON && cmake --build build/cmake -j4
    build/cmake/opencol --game PATH/TO/COLONIZE

## The gate

    python3 tools/gate.py --game PATH/TO/COLONIZE [--quick] [--full] [--gcc] [--asan]

It builds the port, runs every check (the layout, the 16-bit arithmetic, the named constants,
the per-function differential against the original's machine code, the lockstep on every
recording, the wide view) and ends with `GATE: ok` or `GATE: FAILED`. **A change is ready when
the full gate says `GATE: ok`.** The wide view's replays, the costliest, run on a sample of the
recordings (every one a player plays, every third of the others); `--full` runs them on every
recording: do it before a pull request is merged. `--quick` (the first checkpoints of each
recording) is for while you work; `--gcc` also builds the port with GCC at -O3, as the Linux release is, and replays
every recording on it: use it for anything that touches memory, arrays or records. `--asan`
plays the games past the original's limits on a build with AddressSanitizer and UBSan
(`tools/soak.py`, which on its own plays them longer and runs the limits' rules tests too): use it
for anything in the port's own memory -- the tables past the original's, the native regions, the
indexes (docs/limits-plan.md).

**What the gate reuses, and the machine's cores.** A check that passed is not run again while
nothing it depends on has changed, and its line says `(cached)` where the time was: the build it
ran on (by its content, not its time nor the version string), the recording it replays, its
scripts and what they import and read (`harness()` in `tools/gate.py`; its `READS` names what a
module reads of `src/` or `decomp/`, and the gate's `harness` line fails when a module reads more),
the game's files, `build/flat`, the Python and its packages, the environment's switches
(`OPENCOL_*`, `PORT_*`, `LOCKSTEP_*`, ...) and the check's own command. The checks that read the
source itself (format, literals, ...) depend on all of `src/`, `tests/`, `tools/`,
`third_party/`, `cmake/`, `decomp/` and `CMakeLists.txt` (but the `.md` files). So a change that
leaves the library as it was (a comment, the docs), or that changes a test or a tool, re-gates
in seconds, but for the checks that read what changed; unit-auto keeps each function's result
on its own. Only results that passed are kept, so a failure always runs again; `--no-cache`
runs everything.

**While you work: `--affected` and `--fail-fast`.** `tools/gate.py --game ... --impact-map`
replays every recording (as `--full` does) and runs every unit-auto function alone on
`build/cov`, a build with clang's profiling, and keeps what each run executed (its impact map).
Then `--affected` also reuses a passed check whose run executed nothing that changed: its own
functions' code in this build, the data and the compiler's fragments they reach
(`tools/impact.py`); its line says `(unaffected)`. A change to one subsystem then replays only
the recordings that run it. A map shows what a run executed when it was made, so a change that
makes a run take other code is not seen until `--impact-map` runs again (after a merge, or
nightly): a gate that reused anything so ends `GATE: affected-ok (...)`, never `GATE: ok`, and a
merge needs `GATE: ok`. `--fail-fast` says the first check that fails at once and stops the
others. The checks that failed lately (in any checkout) run first. The results live in your cache folder (`~/Library/Caches/OpenCol`
on macOS, `$XDG_CACHE_HOME/opencol` elsewhere, or `$OPENCOL_GATE_CACHE`), which every checkout
and worktree shares, with wrap16's and constants' per-file results. Every gate on the machine
also takes its cores from one budget there: `$OPENCOL_GATE_SLOTS` slots (the cores but two),
one per core a check uses, so two gates at once share the cores instead of each taking them
all; a gate that waits for another's checks says so once. `tools/gate_cache_test.py --game
PATH/TO/COLONIZE` proves the reuse gives no false green (each kind of change, put back after),
and `python3 tools/gatecache.py --selftest` that the budget holds with gates started at once.
The lockstep checks each recording's golden file in its own replay (`lockstep.py --golden`):
those lines say "(in the lockstep's replay)".

| A full gate, `--gcc --asan`, 10 cores (2026-10-22) | before | now |
|---|---|---|
| nothing cached (a new machine) | 175 s | 199 s (8 slots); 153 s with `OPENCOL_GATE_SLOTS=10` |
| again, nothing changed | 140 s | 2 s |
| after a docs-only change | 144 s | 2 s |

| A full gate, `--gcc`, 10 cores (2026-10-23, harness keys, `--affected`) | |
|---|---|
| the replays' keys new (unit-auto's functions kept from earlier gates) | 153 s |
| again, nothing changed | 6 s |
| a comment in a rules test (before: every check again) | 11 s |
| a store added to `delete_colony` | 221 s; 117 s with `--affected` (130 replays unaffected; 1 of 495 unit-auto functions ran) |
| `--impact-map` (691 runs on build/cov) | 284 s |
| `--quick --fail-fast`, `delete_colony` broken: the first failure | 8 s; 3 s when it failed lately |
| two gates at once (`--no-cache`) | 363 s each | 281 s each |

**Without the recordings** (they hold the game's memory, so they stay on the machine that made
them), the gate's `golden` step still tells you whether your change altered the game: it replays
every recording on the port and compares hashes of its state at every checkpoint with
`tests/golden/` (`build/venv/bin/python tests/golden/golden.py check --game PATH/TO/COLONIZE`
on its own). "DIFFERS at checkpoint 412" means your change made the game play differently
there, and the lines under it say what: the parts of the state that differ there (a record
table, such as "colonies 5D46-8325 (g_colonies[48])", a block of globals named by its first and
last, a map plane, the far data, the screen). The original's saved games, caught while the
recordings were made, are published: `golden.py fetch-saves` downloads them into
`build/golden-saves/` (once; with `gh` if you have it). With them, a saved game your change
wrote differently is compared with the original's by record and field ("colony 1 ('Isabella')
.stock[GOODS_FOOD]: 9, the original 8"), and the check names the original's saved game nearest
after the turn where the state first differs, for you to load and look at. A check whose
inputs you lack says `skipped`, not `ok`: say so in your pull request.

Before you push, also run `python3 tools/ci.py`: the checks that need no copy of the game (the
Python compiles, the layout, the 16-bit arithmetic, the folders' READMEs) and the port built
with warnings as errors under clang and every GCC installed. It ends with `CI: ok`. (GitHub
Actions runs it only by hand: the project's minutes ran out.)

## Kinds of change

First decide which of [VISION.md](docs/VISION.md)'s four kinds your change is: **quality of
life** (never changes what the game does), **bug fix** (the original crashes or contradicts
itself; always on), **rule option** (players may disagree; a switch, its default decided with
the community) or **addition** (new content, behind its own option). If it is not clear, ask in
the issue first. The kinds below are how each is written.

**Making the code clearer** (names, structure, comments) must not change what it does. The
rules that have broken this port before:
- Every call (above all `rand_range` and `rand`, but also drawing, sound, popups, file I/O) and
  every write to a global happens in the same order, the same number of times. Mind `&&` and
  `||` when folding conditions, and the order arguments are evaluated in.
- `DOS_LOCAL(...)` locals live inside the original's memory and pointers to them are stored
  there: never move one into another function, reorder or remove one.
- Locals start at zero, as the tests' original's do; a local read before it is written says so.
- The 1994 code reads past the end of arrays on purpose (into the next global): keep it.
- `int` was 16 bits: keep the int16_t types and every cast `tools/wrap16.py` wrote.

**The port's own machinery** (the window, the settings, the wide view, the map editor) lives in
`src/port`, `src/platform` and `src/main`, and must not change the game's rules either. **A new
feature that reads or keeps the game's state** goes in `src/features/`, written on `api.h`: see
"Writing a feature" below. The
display reaches the rules in a few places (redrawing the sidebar sorts the stack under the
cursor, recentring moves it): run the lockstep with `--wide` for any change to the map screen.
A new screen, panel or menu is built from the game's own elements (popups, menus, buttons, its
colours and fonts): [docs/ui-kit.md](docs/ui-kit.md) lists them.

**A bug fix** that VISION.md says is for everyone (the original crashes, or contradicts
itself, and the fix changes no computer player's decision and gives the player nothing new)
replaces the original's lines, with an `/* opencol: */` comment saying what the original did and
why it is a bug, and a rules test that fails on the original's lines
(`tests/rules/test_route_boycott.py`, `perform_orders_route` in `src/game/units/orders.cpp`).

**Changing the game's rules** (a rule players may disagree about, an addition) is what OpenCol is
for, and every such change is a *rule option* the player chooses, whose value 0 is the original's rule:
[docs/proposals/rule-options.md](docs/proposals/rule-options.md) is the design, and
[docs/rules-plan.md](docs/rules-plan.md) the plan around it; when an issue cites FreeCol,
[docs/freecol-differences.md](docs/freecol-differences.md) says what FreeCol really does. Pull
requests that change a rule are welcome; open an issue first if the change needs a decision (which
variant, what the computer players do). An option is:

1. a line in `src/port/rules.cpp`'s table with the next number (never one used before), a name
   that says what it does when on (`custom-house-obeys-boycotts`), its values, its default (0, the
   original's, until its issue decides another with the community), its kind -- it only
   takes away a choice the player has anyway (`RULE_CHOICE`), or it changes what the game does
   (`RULE_SIMULATION`: a saved game with it then needs an OpenCol that has it) -- and a
   description; and its `RULE_...` in `src/port/rules.h`;
2. at the change, `if (rule(RULE_X))` the option's lines, `else` the original's lines unchanged,
   with an `/* opencol: */` comment saying what each does (`load_goods` in `src/game/ai/foreign.cpp`
   shows the form); a condition asks `rule()` first, so the original's game evaluates nothing
   new;
3. a rules test (below) with the original's rule and the option's side by side;
4. a line in the proposal's table and in [docs/GUIDE.md](docs/GUIDE.md)'s *Rule options*, with its default; the
   default is proposed in the option's issue and decided with the community, not by the pull
   request.

With every option at 0 the game is the original's, and the gate must stay green. A player turns
options on in OPENCOL.INI's `[Rules]` (`custom-house-obeys-boycotts = 1`); a new game takes
them and keeps them to its end, through its saves (the `.SVX`'s `RULE` chunk). There is no menu
for them yet.

**A choice the player makes goes through the decision interface** (`src/port/decisions.h`,
[docs/decisions-plan.md](docs/decisions-plan.md)). A rule that waits for the player's answer --
accept, refuse, pick one, name it -- asks a question with an id of its own (`src/port/questions.h`:
a new line, the next number, never reused) and what it is about, around the call that shows the
popup: `ans = DECIDE(Ask(Q_TAX_RAISE).nation(n).goods(g), Popup_exec(p));`. Never branch on a
popup's answer directly in rule code: with no answerer the popup asks, as the original's did; a
test (`g.answer(C.Q_TAX_RAISE, 2)`), a replay or another seat can answer instead. The `Ask`'s
arguments are reads only, so the Classic game stays the original's.

A rule change comes with a **rules test** (`tests/rules/test_*.py`, run by
`build/venv/bin/python tests/rules/run.py --game PATH/TO/COLONIZE` and by the gate): start a
seeded game, run it to a turn, set up the situation through the records' fields, call the game
or let it play, and assert what the rule says. `tests/rules/test_ai_loads.py` shows the form: the
original's rule first, the option's beside it, set with `g.lib.port_set_rule(b'NAME', 1)` before
the game runs.

## Writing a feature

A feature (a report, an advisor, notes the player keeps, a new rule's state) lives in
`src/features/`, a file or a pair (`NAME.cpp`, `NAME.h`) of its own, and reaches the game through
`src/port/api.h` alone: typed handles that read the records by their fields' names, whichever
memory a table lives in ([docs/memory-plan.md](docs/memory-plan.md), "The accessor API for new
code"). `src/features/founding.cpp` and `summary.cpp` are the worked example.

```cpp
#include "api.h"                                /* first: the port's headers come with it */
#include "notes.h"

struct VillageNotes {                           /* a side table's row: plain bytes */
    int16_t visits;
};
OC_SIDE_TABLE(VillageNotes, "VNOTES", 1, SIDE_SETTLEMENTS, 0)

extern "C" int16_t villages_visited(int16_t nation)
{
    int16_t n = 0;
    oc::NationRef us = oc::nation(nation);              /* a number made a handle, once */
    for (oc::SettlementRef s : oc::settlements())        /* 0 .. the count - 1 */
        if (s.mission_nation() == us || s.side<VillageNotes>().visits > 0)
            n++;
    return n;
}
```

- **Reading.** `oc::unit(i)`, `oc::colony(i)`, `oc::settlement(i)`, `oc::tribe(t)`,
  `oc::nation(n)`, `oc::route(r)`, `oc::square(x, y)`, `oc::game()`, `oc::display()`, and
  `oc::units()` and the like for a range-for. Their methods return plain `int`s, `bool`s and
  `std::string`s by field name (`u.attack()`, `c.stock(GOODS_FOOD)`, `c.name()`), and what names
  another entry as its handle (`c.nation()`, `u.owner()`, `u.home_colony()`, `s.tribe()`), so a
  village passed for a colony, or a tribe for a European nation, does not compile. A European
  nation is a `NationRef` (0-3); the game's 0-11 that owns a unit is an `OwnerRef`, which a
  `NationRef` or a `TribeRef` widens to and `nation()` or `tribe()` narrows (invalid when it is the
  other). A handle is an
  index, good until the game next creates or deletes an entry of its table; `id()` and
  `oc::colony_by_id(id)` name an entry for the whole game. `rec()` is the 1994 record, by its
  fields' names, for what no method offers yet; when a second feature needs the same field, add
  the method to api.h (inline, a read only, through the table's name and the plain accessor if
  one exists) and list it in `src/port/README.md`.
- **Keeping state.** Never in the 1 MB: a side table, `OC_SIDE_TABLE(Row, "NAME", version, kind,
  flags)`, one row per unit, colony or settlement that the game's own hooks keep beside its
  entry, saved in the `.SVX` (a `STAT` chunk). `handle.side<Row>()` is the row; a row type's
  `static void made(Row &row, int index)` fills a new entry's row. A new row layout is a new
  version; rows that change how the game plays are `SIDE_CHANGES_GAME`.
- **Not allowed in a feature file**, and refused by `tools/api_check.py` (in `tools/ci.py` and the
  gate): `far_ptr`, `near_ptr`, `code_ptr`, `DOS_LOCAL`, `LIT`, `MK_FP`, `FP_SEG`, `seg_byte`,
  the `mem_` functions, any `g_` name (the 1994 globals, `g_mem`, `g_dgroup`, `g_dg`: a feature's
  own statics are `s_` names) and `rand()` (a feature's chance is a random stream,
  `src/port/random_streams.h`). Being in `src/features/` is what makes a file a feature file.
- **Text** is `std::string`; OpenCol's own words come from the catalogue (`tr()`,
  `src/port/i18n.h`).
- **Writing** game state goes through what keeps the port's indexes (`u.set_xy(x, y)` is
  `unit_set_xy`); a feature that changes how the game plays is a rule option (below).
- **The game calls a feature** from a one-line hook where it decides, as it calls the side tables'
  hooks; the hook leaves the Classic game as it was. Until it has one, its rules test calls it:
  `tests/rules/test_api.py` reads the example's functions through `g.lib` and checks them against
  the records, and plays a game with and without the reads to prove they change nothing.
- `src/features/README.md` lists the folder's files and the functions its headers declare
  (`tools/subsystem_docs.py --check`).

## The code

- **Layout:** clang-format's (`python3 tools/format.py FILE`); `tools/format.py --check` is a
  gate step.
- **Comments:** plain prose, in `/* */`, saying what the code decides and why, in the game's
  words. A 1994 bug kept on purpose is commented as one.
- **Where things are:** `src/game/SUB/` is one subsystem of the game (colony, units, ai, ...);
  its header `SUB/SUB.h` declares the functions the folder defines, and a file includes the
  headers of the subsystems it calls. A helper used in one file is `static` there, not in a
  header.
- **The folders' READMEs:** `src/game/SUB/README.md`, `src/port/README.md` and
  `src/platform/README.md` say what the folder does and list its files and the functions its
  headers declare. A change to a folder's functions or files updates its README in the same
  commit: a function added, renamed or removed, a file added or gone. `tools/subsystem_docs.py
  --check` (in `tools/ci.py` and the gate) enforces the lists and says what to add; the reviewer
  checks the prose.
- **Accessors:** a record's common readings are small `static inline` functions after the table
  of declarations in the header of the subsystem that owns it: `unit_nation(u)`,
  `unit_is_ship(u)` and `unit_type_of(u)` in `units/units.h`, `nation_is_human(n)` in
  `politics/politics.h`, `road_at(x, y)` in `map/map.h`. Use them rather than spelling out the
  fields. When an idiom repeats, add one: exactly the expression it names (the same types and
  casts, its index evaluated once), with a one-line comment, and replace its sites by a script
  that checks the operators around each one.
- **Globals:** every global is a field of `struct Dgroup` in `src/include/dgroup.h`, at its 1994
  offset, under its macro `g_NAME`. To name bytes of a pad, split the pad, add the field's
  `DG_AT` line and its macro. A rename is one whole-word substitution over the tree.
- **Numbers:** the game's enumerations have names in `src/include/game/*.h` (units, goods, jobs,
  buildings, nations, ...); `tools/constants.py` names a number where what receives it says
  which. Quantities are decimal; bit patterns and key codes are hex.
- **Switches in the environment** (for tests and runs nobody watches) are a table in
  `src/port/debug_env.cpp`: add a line there, never a `getenv` of your own.
- **Warnings** are errors (`tools/ci.py`) under clang and GCC.

## Commits and pull requests

- One change per commit. The message: a sentence saying what changed, then a body saying why,
  and how it was proven (the gate's line, what you could not run).
- A pull request says what changed for the player (if anything), and attaches the gate's
  result.
- **Licensing.** OpenCol's own code, tools, tests and documents are MIT licensed
  ([LICENSE](LICENSE)); what you contribute to them is too. `src/game/` and `src/include/` are a
  reconstruction of MicroProse's program, for which no license is offered
  ([NOTICE.md](NOTICE.md)); changes to them are contributed on the same terms as the rest of it.
  Never add any of the game's files, data, art, music or text.

## Asking

Unsure where something goes, or whether a change is welcome? Ask in the
[issues](https://github.com/OpenCol/OpenCol/issues) or on [Discord](https://discord.gg/4XP4S9yfJ8).

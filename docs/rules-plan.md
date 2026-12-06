# Plan: rule options, and what a saved game holds

OpenCol's fixes and features change the game's rules, and every one of them is a choice: a player
can keep the 1994 game. This plan says where a rule option lives, how a game remembers its
options, what a saved game holds, and how the tests keep proving the original's game while the
options grow. It ends with what it takes to go past the original's 1 MB memory.

**Decided (Daniel, 2026-10-17):** OpenCol loads the original's saved games. The original does
not have to load OpenCol's.

**Built (2026-10-21), [proposals/rule-options.md](proposals/rule-options.md):** the options'
table (`src/port/rules.{h,cpp}`), OPENCOL.INI's `rules=` line that a new game takes, the `RULE`
chunk that keeps them with the game, the log line, and two options: #19's
`custom-house-obeys-boycotts` and `ai-loads-what-it-plans` (the 1994 bug in `load_goods`). There
is no menu: a player chooses in OPENCOL.INI. The proposal is the design as built and the steps for
adding an option; where it and this plan differ, it is the newer.

**Decided (Daniel, 2026-10-19), docs/proposals/svx-mpx.md:** OpenCol writes only `.SVX`, a
chunked file, Classic games included, and offers no way back to `.SAV`. This replaces the
appended "OpenCol part" this plan first described. Below, the options travel in a `RULE` chunk
and the side tables in `STAT` chunks.

## The contract stays

With every option at its original value, OpenCol is the original: the gate replays every
recording, compares every checkpoint and every saved game byte for byte, and must stay green.
Value 0 is always the original's rule, so every option at 0 is the Classic game. Each
option's default for a new game is decided with the community, option by option
([VISION.md](VISION.md)) and kept in the table; OPENCOL.INI gets a line at the default when
it has none, and a line the player set is never changed.

## A rule option

- **One table**, `src/port/rules.h` and `rules.cpp`, like the environment switches
  (`debug_env.h`): each option has a stable number (never reused), a name for OPENCOL.INI, its
  values (0 is always the original's), its kind (it only takes away a player's choice, or it
  changes the simulation) and a description.
- **The values live outside the 1 MB** (`g_rules`, the port's own memory): the original's
  memory stays byte for byte the original's, and the lockstep keeps comparing it.
- **At the change, beside the original's code:** `if (rule(RULE_SHIP_LOADS_WHAT_IT_PLANS)) ... else`
  the original's lines, unchanged. The original's path is the else, so a reader sees both, and
  the classic game runs exactly the lines it ran before.
- **An option is one change.** A fix that needs two unrelated changes is two options.

## How a game gets its options

- **A new game** takes them from OPENCOL.INI's one line, `rules=NAME:VALUE,...` (only those
  that differ), which the player writes. Presets (*Classic*, every original value; *Extended*,
  each option at its community default; [VISION.md](VISION.md)) wait for a menu.
- **The options travel with the game.** A game keeps the options it started with: they are in
  its saved games, and loading one restores them, whatever OPENCOL.INI says. No option can be
  changed during a game (decided 2026-10-19).
- **Where the player chooses:** OPENCOL.INI only, for now (decided 2026-10-21): no Game Rules
  page, nothing in Settings. OPENCOL.LOG says which rules each new or loaded game plays by.

## What a saved game holds

A saved game is an `.SVX` (docs/proposals/svx-mpx.md): a header and a list of chunks, each with
an id, a length, its own version, a REQUIRED and a KEEP flag, and a CRC. The original's records
are chunks in the original's order, with the original's bytes (`GAME`, `NTXT`, `COLO`, `UNIT`,
... `ROUT`). OpenCol's own data are chunks beside them:

    RULE   the game's options that differ: (number u16, value i16,  REQUIRED when one changes
           flags u16, the name), proposals/rule-options.md            the simulation
    STAT   state the original has no room for, one per side table   (below; state-plan.md)
    ORIG   the OpenCol version that started it, a game id (for the replays' chronicle)
    INFO   the writer, the features it needs, a title (ASCII)

- **Loading an original's save:** the `.SAV` loader, unchanged. There is no `RULE` chunk to
  read, so the game has every original value (Classic). From then on it is saved as `.SVX`.
- **Loading an OpenCol save:** the chunks. A REQUIRED chunk the reader does not know refuses the
  file with its reason ("made by a newer OpenCol", "needs feature X"). An unknown optional chunk
  is skipped.
- **A Classic game writes `.SVX` too.** The proof does not change: for a game the original can
  hold, the chunks of the original's records join into the original's `.SAV`, byte for byte, and
  the gate compares that join with the oracle's saves. The join is a test tool, never shipped.
- **The original loading an OpenCol save** cannot happen: its menus list only `.SAV`.

## State the original has no room for

The records are full: a feature that needs more data (a unit's experience, a colony's queue,
trade route options) cannot add a field without changing every saved game and the memory the
tests compare. Such data lives beside the original's state, in the port's own memory:
**side tables keyed by the original's indexes** (unit, colony, tribe, nation), each owned by
the feature that needs it, saved in their `STAT` chunks. The original moves units around in its
table (`delete_unit` compacts it), so the side tables follow the original's create, delete and
move points through hooks in those functions, and the tests check a side table's indexes after
every one.

## How the tests prove an option

1. **Off, it changes nothing.** The gate, as today: all options at their original values.
2. **On, it changes only what it says.** A *rules test* (`tests/rules`): a seeded game run to a
   turn, the situation set up through the records' fields, the input or the call that triggers
   it, and assertions on the state after (the ship carries what it planned, not 100). Rules
   tests run on the port alone: no DOSBox-X needed.
3. **On, everything else still holds.** The corpus replayed with the option on, port against
   port: the recordings' first turns up to the first place the rule applies must stay identical,
   and the run must not stop (`--rules` for lockstep.py, comparing to the point where the
   option's first use is logged).
4. **Saves round-trip.** An original save loaded and saved by a Classic game joins back into
   the original's bytes; an `.SVX` with options, loaded and saved, is byte-identical.

## Order of work

1. `rules.h`/`rules.cpp`, the OPENCOL.INI line, the `RULE` chunk in save and load, and the
   round-trip tests (4): done (2026-10-21), `tests/rules/test_rule_options.py`.
2. Rules tests (2): done, `tests/rules/run.py` (a `Game` over the port library, the records by
   their fields' names).
3. The pilot options: done (2026-10-21). #19's `custom-house-obeys-boycotts`, which only takes
   away a choice (`tests/rules/test_custom_house.py`), and the ship that always loads up to 100,
   `ai-loads-what-it-plans` (`load_goods`, ai/foreign.cpp; `tests/rules/test_ai_loads.py`),
   which changes the simulation and so makes the `RULE` chunk REQUIRED. The mercenary menu
   checking the wrong tribe (`europe_ask_mercenaries`, ai/diplomacy.cpp) is left for a
   contributor.
4. A Game Rules menu and the presets: not now (2026-10-21); the model does not change when they
   come (proposals/rule-options.md, "When a menu comes later").
5. `STAT` chunks and the side tables, when the first feature needs them.

## Open questions

proposals/rule-options.md lists the questions the build answered by default. Still open:

- Does a hot-seat game (several humans, MULTI) need per-player options? (Assumed no.)
- Each option's default: decided in its issue, with the community, and written down by the
  maintainers ([VISION.md](VISION.md), *How a change is decided*), then written in
  `rules.cpp`'s table (decided 2026-10-31).
- Should the Hall of Fame mark a game played with options? (No, for now: decided 2026-10-19.)

## Beyond the 1 MB

The port runs on a copy of the original's memory: a 64 KB data segment holding every global and
the fixed tables (units, colonies, tribes, nations), and DOS blocks below 1 MB for the map's
planes, the pictures and the rest. That copy is what makes the proof simple: one memory, compared
byte for byte. It is also the limit. Five things are fixed by it:

1. **The tables' lengths**: the units and colonies have the lengths the data segment gives them.
2. **The data segment itself**: 64 KB, its globals to A8B0h and the stack above them, every
   global at its 1994 offset, so a table cannot just grow in place.
3. **Coordinates are bytes**, and part of their range means "in Europe" or "at sea" (map-size-plan.md).
4. **Pointers the game stores are 16-bit segment and offset** (far_ptr, near_ptr), so a stored
   address reaches 1 MB plus 64 KB, and an offset wraps at 64 KB.
5. **The saved game's records** are the tables, at their lengths.

There is no switch that removes it, and going past it all at once would throw away the proof. The
way through is one table at a time, each step proven by the gate in the Classic game:

- **First, nothing new goes into the 1 MB.** New features use side tables in the port's own
  memory (above), and so does any state OpenCol adds. This costs nothing and is enough for most
  features.
- **Then, a table that must grow moves out, behind its name.** Since struct Dgroup, `g_units` is
  one macro: it can name a native table of any length instead of the data segment's. The table
  is the truth; the data segment keeps a *projection* of it (the original's first entries, in the
  original's layout), written where the tests compare and where an original save is written,
  and read back where an original save is loaded. The gate compares the projection, so the
  Classic game is still proven byte for byte. What has to be found first, per table: every stored
  pointer into it (a far_ptr in the data segment that points at a unit), every read past its end
  that the original did on purpose, and every place that copies the table as a block.
- **Coordinates and pointers** follow the tables that need them: a map wider than the byte range
  needs 16-bit coordinates in the units, colonies and plans (map-size-plan.md lists every place),
  and a table outside the 1 MB is reached by native pointers, not by far_ptr, once nothing
  stores its address in the original's memory.
- **The saved game** holds the whole table in its chunk, whatever its length (`UNIT` with
  1,000 rows). While a game fits the original, the chunks still join into the original's
  `.SAV`, so a Classic game stays proven byte for byte.

The order follows the features that ask for it: bigger maps (the planes, coordinates, the coarse
grids: map-size-plan.md) and more units (the units table, its stored pointers, the stack links)
are the two the community has asked for. Each is a project of its own, with its own plan; this
one only fixes the rule that they follow: **the original's memory is a view the tests read, and
the moment a table outgrows it, the port's own table becomes the truth.**

docs/memory-plan.md is that plan for the tables themselves: what ties the game to the 1 MB,
measured; the native tables and their projection; the accessors new code uses instead of the
1994 memory; and the order of work, one table at a time.

# features: OpenCol's own features, written on api.h

This folder holds the features OpenCol adds to the game that are written on `src/port/api.h`
alone: they read the game through its typed handles (`oc::unit(i).attack()`,
`oc::colony(i).stock(GOODS_FOOD)`, `oc::game().year()`), keep their own state in side tables
(`OC_SIDE_TABLE`, `handle.side<Row>()`), and name nothing of the original's 1 MB: no `far_ptr`,
`near_ptr`, `DOS_LOCAL`, `LIT`, segment arithmetic or 1994 global (`g_*`). `tools/api_check.py`
(in `tools/ci.py` and the gate) refuses any of them in a file here: being in this folder is what
makes a file a feature file. CONTRIBUTING.md, "Writing a feature", says how to write one.

A feature is reached from the game by a one-line hook where the game decides (a call to a
function its header declares), or, until it has one, only by the tests. The two here are the
worked example of api.h: nothing in the game calls them, and tests/rules/test_api.py reads them
and checks them against the records.

## Files

- `founding.cpp`, `founding.h`: when each colony was founded: a side table on the colonies (FOUNDED) whose row the game's founding fills with the year and season; kept through deletions, saves and loads.
- `summary.cpp`, `summary.h`: a European nation's holdings in one record (its colonies, colonists, food, units, ships, missions, explored squares, gold, largest colony), read through every handle.

## Functions

### founding.h: when each colony was founded

- `colony_founded_year`, `colony_founded_season`: the year and season (0 spring, 1 autumn) colony c was founded in; 0 when not known (a game loaded from a save without the table), -1 for no such colony. (start here)

### summary.h: a nation's holdings

- `nation_summary`: European nation n's summary written into a `NationSummary`; 0 for no such nation.

## Careful here

- A feature file includes `api.h` before any other header of the port: it gives the file the host's C library, where the game's files see Microsoft C's (msc.h), whose `rand()`, `printf()` and FILEs live in the original's memory. Standard headers go before it or after it.
- A feature must leave the Classic game as the original's: it reads, and writes only its own side tables, unless it is a rule option (docs/rules-plan.md). A draw of chance is a random stream's (random_streams.h), never `rand()`. A side table whose rows change how the game plays is `SIDE_CHANGES_GAME`; a new row layout is a new version.
- A handle is an index: it is good until the game next creates or deletes an entry of its table. Keep an entity across turns by its `id()`, or in a side table, which the game's hooks keep beside it.

# Plan: OpenCol's own state and text, outside the 1994 memory

OpenCol's features need data the original never had (a unit's experience, a colony's build
queue, a trade route's options, the options of the rules plan) and text the original never
showed (new menus, new messages). The port runs the game on a copy of the original's memory, and
that memory has no room for either. This plan says where OpenCol's state and text live instead,
how they follow the original's tables, how they are saved, and how the tests keep the classic
game proven. It builds on docs/rules-plan.md (the options) and docs/proposals/svx-mpx.md (the saved game)
and is the first step of its "beyond the 1 MB".

## What is full (measured 2026-10-18)

- **The records.** Every byte of a unit (28), a colony (202), a tribe, a nation is the original's.
  A field cannot be added without changing every saved game and the memory the tests compare.
- **The data segment's globals**, DS:0000-A8AF: every byte is the original's. The 61 pads of
  `struct Dgroup` are bytes nobody has named, not free ones.
- **The stack area**, DS:A8B0-D540 (11,408 bytes), is shared by two things that grow towards
  each other: the port's shadow stack for the DOS_LOCALs (down from D540) and the pool of strings
  copied in for the game (up from A8B0: a literal the data segment does not hold, a native
  string whose address the game stores). In six recordings measured (a 1492-1726 computer game,
  the War of Independence, four human sessions) the stack reaches 2.8 KB at its deepest and the
  pool holds 17 to 23 bytes: about 8.6 KB stay free at the worst moment. It is enough
  for today, and it never shrinks: a string copied in stays. Above D540 are the C library's
  file buffers.
- **Conventional memory.** The game's own allocations take it all: in the four recordings
  measured, the free DOS memory reaches 0 KB at its tightest. OpenCol cannot allocate DOS memory during a
  game without failing, or moving every block the original allocates after it (and the tests
  compare far pointers).
- **The game's text** is the player's copy (GAME.TXT and the other .TXT files): OpenCol cannot
  add a line to them, and the repository cannot hold them.

## The rule

**The original's memory holds what the original holds, nothing more.** OpenCol's state lives in
the port's own (native) memory; its text comes from OpenCol's own file. Both are invisible to
the classic game, so the gate keeps proving it byte for byte, and its state is saved in
the game's `.SVX`.

## State: side tables

A feature's data per unit, colony, settlement, tribe or nation is a **side table**: a native
array indexed like the original's table, one row per entry.

    static SideTable s_exp("UNITEXP", 1, 0, SIDE_UNITS, sizeof(int16_t));  /* name, version, flags */
    ...
    side_row<int16_t>(&s_exp, u) += 1;

(Built: `src/port/side_tables.{h,cpp}`, 2026-10-20.)

**Following the original's tables.** The original adds at the end and deletes by shifting the
rest down, so a side table does the same at the same moments, through hooks in the original's
functions (one line each, `side_tables_created(SIDE_UNITS, u)`, `side_tables_deleted(SIDE_UNITS, u,
count_before)`, tables.h; `side_tables_new_game()` at the top of `start_new_game`):

| Table | Added | Deleted (the rows after it shift down) |
|---|---|---|
| units (`g_units`, 300) | `create_unit`, `make_fake_unit`, `make_fake_unit_2` | `delete_unit` |
| colonies (`g_colonies`, 48) | founding (colony.cpp, `colony_count++`) | `delete_colony` |
| settlements (`g_settlements`, 84) | natives.cpp (`settlement_count++`) | natives.cpp (`settlement_count--`) |
| tribes (8), nations (4) | fixed | fixed |

Loading a saved game sets every table's length at once (`load_game_file`): the side tables take
their rows from the save's `STAT` chunks, or default rows for an original's save. An index the original
fills again (after a deletion the next unit takes the freed last place) gets a new, default row:
the hooks write it.

- **One registry** (`src/port/side_tables.h`): a table registers itself when it is made (a static
  `SideTable`): its name, version, flags, kind, row size, its own state's size, and two
  functions, `made` (a new row's defaults) and `fresh` (a new game's, or a loaded game's saved
  without it). A table of kind `SIDE_GAME` has a fixed number of rows of its own.
- **Invariants, checked**: `OPENCOL_TABLE_CHECK=1` (the lockstep, golden and rules replays set it)
  compares each table's length with the original's count at every checkpoint, and a hook that
  finds another length says so; tests/rules/test_side_tables.py deletes and creates units and
  checks the rows follow.
- **Not in the original's memory, so not compared**: the lockstep sees nothing of them. A pure
  draw (docs/render-plan.md) keeps them and gives them back, and the draw check hashes them.
  A feature's own behaviour is proven by its rules tests.

## The first tables: ids and random streams (built 2026-10-20)

- **Ids** (`UNITID`, `COLONYID`, `SETTLID`): a unit's, colony's and settlement's id, from 1,
  given when the game creates it and never given again in that game (the table's state is the
  next id, saved with it); `entity_id(kind, i)` and `entity_index(kind, id)`. A game loaded
  without them (an original's save) numbers its entries in their tables' order. Replays, network
  play, scenarios and mods can name an entity by its id where an index moves with every
  deletion.
- **Random streams** (`RANDOM`, src/port/random_streams.h): a feature that needs chance draws
  from a stream of its own (PCG32), never from the original's `rand()`, whose every extra draw
  would move the classic game. Sixteen streams, each a row, seeded for a new game from `rand()`'s
  state read without a draw (the same seed, the same streams), saved and loaded with the game.
  A stream is a number, appended by a feature, never reused.

## Saved: the STAT chunk

A saved game is an `.SVX` (docs/proposals/svx-mpx.md, decided 2026-10-19). Each side table is
one `STAT` chunk:

    STAT   name (8 bytes)  version  flags  kind  rows  row size  state size (u16 each)  state  rows

It travels as a record of the OpenCol part of the game's stream (tables.cpp, record 5), which
svx.cpp cuts into its chunk, its flags from the table's.

- **Its flags say what an older reader may do.** A side table that changes the game is
  REQUIRED: a reader that does not know it refuses the save with its reason, instead of playing
  on without it. A table that does not change the game may skip it.
- **Never KEEP.** Its rows follow the unit, colony and settlement indexes, so a reader that
  copied an unknown one through would save stale rows.
- **A table missing from the save** (an older save, an original's) gets default rows. A table
  version the reader does not know gets its defaults, with a message (a REQUIRED one is refused
  before: its chunk is REQUIRED).
- **A Classic game writes the ids and the streams** (revised 2026-10-20: an id must outlive a
  save to be one). They are STAT chunks no reader needs, so they change nothing of the rule that
  matters: the other chunks join into the original's `.SAV`, byte for byte, and `tools/ocf.py
  to-sav` (the gate's projection) skips them. A Classic game writes no REQUIRED `STAT` chunk.
- **The units' native fields** (`UnitExt`, docs/limits-plan.md) are the first such table. They
  are saved as the `UEXT` chunk.

## Text: a gettext catalogue, and OPENCOL.TXT for the dialogs' layout

Built 2026-10-21, docs/text.md: OpenCol's words are `src/port/text/opencol.pot` (the English, each
string under a key) and `LANG.po` translations, built in, a `LANG.po` in the player's folder read
instead; `tr`/`trf`/`tr_n` (src/port/i18n.h) for the code, the game's own code included.
`OPENCOL.TXT` is now the layout of OpenCol's dialogs in the game's text format, its words keys
(`<<settings.title>>`), which dos.cpp serves with the keys replaced, so the game's popup code reads
it as it reads GAME.TXT. The game's fonts are 7-bit ASCII: a translation's accents are dropped
until OpenCol has fonts of its own. `tools/text.py check` (CI) keeps the catalogue, the code and
the translations in step.

- **Strings OpenCol builds** (a menu item with a number in it) are passed as native strings. A
  native string is copied into the pool only when the game stores its address, and the pool
  interns by content, not by address (mem.cpp, `intern`), so a menu redrawn a thousand times
  copies its text once; the gate is to report the pool's use and the stack's depth (as measured
  above) so that growth shows before it fails.

## Memory the game's code must reach

Most features need none: their data is native, and the game's code is called with integers or
reads native strings. Where a feature needs the game's own drawing or file code to work on a new
buffer (a new picture, a larger page), the canvases show the way (src/port/canvas.h): the
buffer is native, named by a tag segment the game never allocates (the HMA), and the drawing
operations that reach it are the port's. Never a DOS block during a game.

## Tests

1. The gate, unchanged: no side table registered, no `STAT` chunk, the classic game identical.
2. Rules tests for the hooks: units, colonies and settlements created and deleted, the rows
   following; a save with its `STAT` chunks written and read back, byte for byte.
3. The gate's report of the stack area: the pool, the deepest stack, what stays free.

## Order of work

1. The stack area's report in the gate, and the pool interning by content (done). (Small;
   nothing for the player.)
2. The side table registry and the hooks, with their rules tests (done, with the ids and the
   random streams as its first tables).
3. The `STAT` chunk (done).
4. OPENCOL.TXT and its DOS overlay, with one OpenCol text read by the game's text code (done:
   the Settings menu), then a gettext catalogue for every word (done: docs/text.md).
5. The first feature that needs a side table, through its rule option.

## Open questions

- Should side tables also follow a unit's index across a load (the original renumbers nothing
  on load, so yes by construction), and across the end of a game (cleared)?
- (Answered 2026-10-21: one gettext catalogue per language, docs/text.md.)
- Does a feature ever need to grow the original's tables (more than 300 units)? That is not
  this plan: it is the next step of rules-plan.md's "beyond the 1 MB", moving a table out
  behind its name, and it reuses this plan's registry and `STAT` chunk for the rows past the
  original's length.

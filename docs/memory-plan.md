# Plan: past the 1 MB memory model

OpenCol runs the 1994 game on a copy of its 1 MB of memory. That copy is what makes the proof
simple: one memory, compared byte for byte with the original's at every checkpoint. It is also
what every contributor meets first: a record is reached through a 64 KB data segment, a pointer
the game keeps is a 16-bit segment and offset, a local whose address is taken lives on a stack
inside that segment, and a table is as long as 1994 made it.

This plan takes OpenCol past that model one table at a time, so that new code and new features
stop depending on it, while the Classic game stays proven byte for byte. It is the next step of
docs/rules-plan.md's "Beyond the 1 MB" and builds on docs/state-plan.md (side tables),
docs/limits-plan.md (split tables), docs/map-size-plan.md (bigger maps) and docs/render-plan.md
(pure draws).

## Decided (Daniel, 2026-10-21)

1. **New state never goes into the 1 MB.** It lives in side tables in the port's own memory
   (docs/state-plan.md). Partly done.
2. **Tables move out one at a time, behind their names.** The native table is the truth. The 1 MB
   keeps a **projection**: the original's entries, in the original's layout, at the original's
   address. It is written where the tests compare and where an original save is written, and read
   back where one is loaded.
3. **Contributors never touch `far_ptr`, `DOS_LOCAL` or 1994 offsets in new code.** They use typed
   accessors: `unit(i).attack()`, `colony(i).side<Notes>()`.
4. **The end state:** the 1 MB copy is only the Classic compatibility view (the tests, the
   original's saves).
5. **Settlements move first**, with the machinery (projection, `NativeTable`, the address map).
6. **The fixed tables move too, in time.** More than four European nations is a goal at some
   point, so the game record, nations, nation text and tribes leave the 1 MB after the split
   tables; that step also reaches the per-nation arrays, `NATION_EUROPEAN_COUNT` and plane 2's
   owner nibble.
7. **Stored fields go through one address map**, as the design below says: the next stored
   field works by itself. Its cost is measured with `tools/bench_limits.py` in step 1; if it shows,
   the hot reads are revisited then.

## The rule

**A table's truth is native; the 1 MB holds its projection, written at the sync points.** Between
two sync points nothing may read or write the projection by address. The gate proves the
projection at every checkpoint, as it proves the original's memory today, and a trap (below)
proves that nothing reads it in between. (The counts kept in bytes are the exception the code
made: the 1994 code reads their bytes past its own arrays' ends, so their projection is written
with every write; step 6.)

## Where things stand (measured 2026-10-21, main 4ac40ad)

### What the limits work did

The limits work (docs/limits-plan.md) made every growing table **split**, not native:

| Table | Where its first entries are | Past them | Stored pointer |
|---|---|---|---|
| units | native since step 5 (below): all 4,000 in `g_terrain_and_units`, after the terrain rows, the 301 projected into DGROUP | the same rows | none |
| colonies | native since step 4 (below): all 1,000 in `g_tribes_and_colonies`, after the tribes' 8, the 48 projected into DGROUP | the same rows | `g_cur_colony_rec`: `NearRecRef`, through the address map, F000h + n past 48 |
| settlements | native since step 1 (below): all 1,000 in `g_settlement_rows` (in `g_game_and_settlements` since step 7), the 84 projected into DGROUP | the same rows | `g_cur_settlement_rec`: `NearRecRef`, through the address map |
| routes | native since step 3 (below): all 512 in `g_route_rows`, the 12 projected into the far data segment (load + 1B22h) | the same rows | `g_cur_route_rec`, `g_cur_route_stop`: `FarRecRef`, through the address map, FFEFh:n past 12 |

`SplitTable` (dgroup.h) sent an index below the original's length to the 1 MB and the rest to
the port's memory, with `classic_check` on the second path (gone since step 5: no table is split). Beside the tables it added `Wide`
counts (19 byte counts with a native high byte; native values since step 6), `UnitExt` (a unit's route and home high bytes),
`BlockGrid` (a bigger map's coarse grids), native regions (15 slots of 64 KB, reached by far
pointers) and the square index (`unit_first_at`).

So the first entries of every table were still the truth in the 1 MB, and no table was native in
the sense of the decision above; the settlements (step 1), the routes (step 3), the colonies
(step 4) and the units (step 5) are now, so no table is split any more: each native table holds
every entry and the 1 MB a copy of the first ones.

### Why turn it round

The split already lets tables grow. What it cannot do:

- **New code still has to know the 1 MB.** Entry 3 and entry 300 live in different memory; a
  pointer to one is a DGROUP offset, to the other a tag. Every helper that takes an entry's
  address must know both.
- **The rows can never change shape.** The first entries are the 1994 records in the 64 KB
  segment, so a wider coordinate or an added field is impossible for them. A native table whose
  projection is *written* can convert while it writes (a later decision, below).
- **The 1 MB has to be right at every instant**, so every debugging tool, test and new path must
  respect the 1994 layout. With a projection it has to be right only at the sync points.
- **The tests reach records through the 1 MB.** `tests/rules/game.py` has split views
  (`unit`, `colony`, `settlement`, `route`) that switch arrays at the boundary.

## The inventory

### The record tables

Counted in `src/game` (1994 code, 52,461 lines). "Indexed" counts `g_NAME[` sites; "current
pointer" counts the uses of the pointer the game keeps to the current entry.

| Table | 1994 place | Length (room) | Row | Bytes | Indexed (files) | Current pointer (files) |
|---|---|---|---|---|---|---|
| units `g_units` | DS:3144 | 300 + the fake unit's place (4,000) | 28 | 8,428 | 1,984 (40) | none |
| colonies `g_colonies` | DS:5D46 | 48 (1,000) | 202 | 9,696 | 130 (21) | `g_cur_colony_rec` 1,166 (20) |
| settlements `g_settlements` | DS:54EC | 84 (1,000) | 18 | 1,512 | 76 (15) | `g_cur_settlement_rec` 200 (14) |
| routes `g_routes` | far data, load + 1B22h | 12 (512) | 74 | 888 | 11 (2) | `g_cur_route_rec` 36, `g_cur_route_stop` 20 (3) |
| tribes `g_tribes` | DS:5AD6 | 8 | 78 | 624 | 27 (11) | `g_cur_tribe_rec` 169 (14) |
| nations `g_nations` (native since step 7) | DS:8808 | 4 | 316 | 1,264 | 146 (23) | `g_cur_nation_rec` 328 (11) |
| nation text `g_nation_text` (native since step 7) | DS:540E | 4 | 52 | 208 | 270 (35) | none |
| the game `g_game` (native since step 7) | DS:5380 | 1 | 142 | 142 | 1,647 uses (48) | none |
| plans `g_plans`, `g_strategies` | DS:98B0, 9EAA | 4 x 64, 4 x 16 | 4 | 1,280 | 42, 24 | none |

Together about 23 KB of the data segment's 43 KB of globals. The rule tables (unit types,
buildings, fathers, terrain, goods: loaded from the player's GAME.TXT at start, one row,
`UNIT_TEMPORARY`, rewritten in combat) are data, not state; they stay (below).

**No game record holds a pointer.** Unit, Colony, Settlement, Tribe, Nation, RouteRec, Stop,
Plan, GameState, NationText, MapView and Pickup were checked: their links are indexes (a unit's
`link`, a stop's colony). No `Unit *` or `Colony *` local exists in `src/game` either: the code
names an entry by index or through the current pointer. No typed view (`g_NAME__type`, 27 of
them) and no raw offset falls inside a table.

### Pointers stored into the tables

Six typed pointers, each written in exactly one function, each with an index twin the same
function sets:

| Pointer | Kind, place | Written by | Index twin |
|---|---|---|---|
| `g_cur_colony_rec` | near, DS:8542 | `set_colony` (colony_rules.cpp) | `g_cur_colony_idx` |
| `g_cur_settlement_rec` | near, DS:8D4A | `set_village` (anger.cpp) | `g_cur_settlement` |
| `g_cur_tribe_rec` | near, DS:8D4E | `set_tribe` (anger.cpp) | `g_cur_tribe` |
| `g_cur_nation_rec` | near, DS:84FC | `set_europe` (europe.cpp) | `g_cur_nation` |
| `g_cur_route_rec` | far, DS:9E14 | `set_dest` (trade_routes.cpp) | `g_cur_route` |
| `g_cur_route_stop` | far, DS:9E18, inside a route | `set_route` (trade_routes.cpp) | `g_route_stop` |

**A field's address stored** (found while measuring): `popup_ask` keeps its default text's
address in `g_dialog_default` (near, DS:A5B4), and three callers pass a record's field:
`colony_rename` (a colony's name), the LEADERNAME and LANDHO popups (a nation text's leader and
country). The lockstep compares that pointer at the screen checkpoints. For a colony past the 48th
the field is native, and `mem_near_of` copies it into the stack area's pool (mem.cpp, `intern`).
The pool kept that copy by the native address and never refreshed it, so renaming such a colony a
second time offered its first name as the default; it now keeps its copies by text, and the
default is the colony's current name (tests/rules/test_limits.py,
`test_renaming_a_colony_twice_offers_its_current_name`). The pointer stored is still the pool
copy's, not the field's, until the address map below. Since step 4 a colony within the 48 is
offered by its name's 1994 offset again, which reaches the row through the address map; past them
the copy stays (step 4's status).

**Addresses in passing** (taken, used, not stored): `swap(&g_units[a].link, ...)` and the hold's
`amount` in units.cpp, a nation's `father_bits` in congress.cpp, `&g_nations[...]` in combat.cpp
and europe.cpp, `&g_game.game_flags` and `&g_game.unit_count` (9 sites). Any storage serves them.

### Reads past the ends

- **Past the end:** `SplitTable` sent it to the port's memory through `classic_check`, and
  `NativeTable` does the same on its rows; the corpus never takes that path, so the original's game
  never reads past a growing table's end.
- **Before the start:** an index below 0 reads the bytes before the table, as the original did.
  `buy_horses` (colony_plan.cpp) reads `g_units[-1]` when no unit stands on the square;
  `top_unit_in_square`, which returns -1 for none, has 105 callers. `set_colony`, `set_village`
  and `set_tribe` clamp their index, so their pointers never go below.
- **What lies before each table** matters as soon as one table is native: a neighbour's index
  outside its own table reaches the native table's projection, which is stale. Measured over the
  71 recordings (step 1, a counter per table): `g_tribes` below 0 about 440,000 times (tribes -1 to
  -5, inside the settlements, in every recording; unit-auto found `set_field`'s `piss_off` writing
  tribe -4's anger there), `g_tribes` past the eighth about 543,000 (tribes 8 to 11, inside the
  colonies: step 4 measured and mapped them), `g_nation_text` past the fourth 150 (texts 6 and 7, inside the
  settlements) and below 0 162 (the game record); `g_units` below 0 about 2.1 million (the terrain
  rows, which stay); `g_colonies`, `g_settlements` and `g_routes` below 0 never. The plan said this
  mattered "once two neighbours are native"; it matters from the first, so the tribes and the
  nations' texts read an entry outside their tables through the address map (`FixedTable`,
  dgroup.h).

| Table | The bytes before it | The bytes after it |
|---|---|---|
| units | `g_terrain_rows` (rule data, stays) | `g_unit_types` |
| the game record | `g_unit_types` (rule data, stays; type 24 is the record's first bytes) | nation text |
| nation text | `g_game` | 14 bytes, then settlements |
| settlements | nation text | 2 bytes, then tribes |
| tribes | settlements | colonies |
| colonies | tribes | `g_slide_port` |
| nations | the coarse grids, `g_view_x1`, `g_view_y1` | `g_nearest_unit_dist`, `g_foreign_owner`, then the counts |

- **On purpose past a fixed table:** `europe_ask_mercenaries` (diplomacy.cpp) reads per-tribe
  arrays with a nation's index, past the eighth into the next globals'. Not a table move's
  concern while those arrays stay.
- **The table as a block:** the save's `write_table`/`read_table` and `write_routes`/`read_routes`
  (game.cpp), and the deletions' struct copies (`delete_unit`, `delete_colony`, `delete_village`,
  the two in trade_routes.cpp). All go through the tables' names.

### The map's planes

- Four far pointers, `g_plane0..3` (DS:015C-016B), to DOS blocks of w x h bytes (4,176 each at
  58 x 72), compared by the lockstep. A bigger map's planes are native regions (4 of the 15 slots),
  and the map editor points them at its own (`map_api_planes`). Native for every map since step 8:
  the DOS blocks are the native planes' projection.
- Reached by the accessors in map/map.cpp (`map_get` 30 callers, `feature_get` 61, `land_region_at`
  62, `on_map` 97, ...); by the `*_loc` functions, which return a pointer into a plane (32 uses);
  by the generator through `g_plane0_port..g_plane3_port` (92 uses, all in map/, and `seg_byte`
  under `fill_rect` and `frame_rect`); and by view/terrain.cpp's walks (`g_cur_p0/p1/p3`, 28 uses,
  reading `[-1]`). Measured in step 8: 2.27 billion reads through the accessors, 346 million through
  the walks, 9 million bytes through `seg_byte`, over the 71 recordings.
- Saved as the `PLAN` chunk.

### DOS blocks and conventional memory

- The game allocates from DOS at 18 places (`far_alloc`, `far_alloc_tagged`, `arena_create`):
  the planes, the 80,000-byte work buffer (`g_work_buf`), pictures and icon sheets (images.cpp),
  ports' bitmaps (ports.cpp), the packer's work area, the text pool, menus, popups, Colonopedia's
  lists, tiles.
- In the recordings measured, free DOS memory reaches 0 KB at its tightest (docs/state-plan.md).
  The blocks' places are part of the proof: 31 far pointers and 15 `DosPort`s in DGROUP hold
  far addresses, most of them into these blocks, and the lockstep compares them.
- OpenCol's own buffers never come from DOS during a game: canvases (a tag segment in the HMA,
  src/port/canvas.h) and native regions (FFF0h + n, mem.h).

### The stack area

- DS:A8B0-D540, 11,408 bytes: the shadow stack for `DOS_LOCAL` (878 sites in 67 files) growing
  down, the string pool growing up. Measured: 2.8 KB deepest, 17-23 bytes of pool, about 8.6 KB
  free at the worst moment (docs/state-plan.md).
- The literals: `LIT` 755 sites, `LIT_AT` 124. `mem_copy_string` 4.
- The pool interns a native pointer the game stores **by its text**: a copy it holds of the same
  text, unaltered, serves again, until the program restarts (`mem_set_ds` clears it). A native
  table's field stored this way is copied, not reached (above). The recordings never intern one.

### 16-bit numbers and byte coordinates

- `tools/wrap16.py` writes Microsoft C's 16-bit meaning into every `src/game` file; any code put in
  `src/game` is rewritten by it.
- The records' fields keep their 1994 widths. Coordinates are bytes: `g_units[u].x` and `.y` are
  read at 259 sites, `dest_x`/`dest_y` at 66; off the map is x >= E4h, so a side is at most 228
  (docs/map-size-plan.md). A unit's home is a signed byte (`unit_home` widens it), its route 4 bits
  of `spec` (`route_hi`), and 19 per-nation and per-region counts were bytes with a native high byte
  (`Wide`), one native value each since step 6 (`Count`).
- Indexes are 16-bit everywhere: a unit's links, the selected unit, the plans. Enough for any room
  the tables have (4,000).

### Pointers stored in the game's memory

- DGROUP has 57 pointer fields: 31 far, 12 near, 14 code. Six point into the tables (above); the
  rest into DOS blocks, the literals, the C library's FILEs or code.
- The UI's records (menus, popups, fonts, sprites, arenas: 61 pointer fields in records.h) are
  chains of far pointers in DOS blocks. They are the 1994 UI's own structure.

### The saved game

- `write_save` (game.cpp) writes one stream through the game's FILE, 51 writes, every table by its
  name; `read_save_records` reads it back the same way. `svx.cpp` cuts the stream into 16 chunks
  (`GAME`, `NTXT`, `VIEW`, `COLO`, `UNIT`, `NATN`, `SETL`, `TRIB`, `LEAD`, `AIST`, `CURS`, `PLAN`,
  `GRID`, `REGN`, `SEED`, `ROUT`) and OpenCol's own (`UEXT`, `WIDE`, `RSRC`, `RUMR`, `STAT`).
- For a Classic game the chunks join into the original's `.SAV` byte for byte
  (`tools/ocf.py to-sav`, which the gate compares). A `.SAV` loads through the same reader.

### What contributors' code touches today

Five prototype branches (village notes, the console, touch, the rules screen, the graphics
switch) add about 4,400 lines. 135 of them name a 1994 global; 7 use `LIT`; 11 use a raw pointer,
a typed view or `g_mem`; none uses `DOS_LOCAL`. Most name the display's globals (the view's
geometry, the mouse, the screen port, the fonts and icons); the rest the game's state (`g_game`'s
year, season and flags, the map's size, `*g_cur_settlement_rec`). The village notes keep their
rows in a list searched by a village's square, not in a side table at the settlement's index.

## The design

### Native tables

`SplitTable` becomes `NativeTable`, behind the same names (`g_units`, `g_colonies`, ...):

    g_units[i]   i >= 0: the native rows, all of them      i < 0: the bytes before the
                 (the original's 301 first, then the rest)        projection, as the original read

- **One contiguous native array per table**, of the table's room: `Unit g_unit_rows[4000]`. The
  `_more` arrays fold into it. A block write is one block for any count.
- **The rows keep the 1994 record's layout.** The 1994 code reads them by field, copies them as
  structs and writes them as blocks; a row of another shape would change all three. OpenCol's own
  fields are side tables at the same index (`UnitExt` already is one in all but name).
- **`CLASSIC` stays**: the projection's length, the original's block in a save, and the
  `classic_check` on the path past it (the corpus never takes it).
- **An index below 0** reads the 1 MB before the projection. When the neighbour there is itself
  native, the address map (below) sends the read to the neighbour's rows.

### The projection

`src/port/projection.{h,cpp}`: a registry like the side tables'. Each projected table names its
native rows, its 1994 address (a DGROUP offset, or the far data segment's), its row size and its
classic length.

- `projection_write()`: every table's first rows, copied to their 1994 place (the whole classic
  block, stale rows past the count included, as the original left them). About 23 KB for every
  table; a `memcpy` per table.
- `projection_read()`: the reverse, after the 1 MB was written by bytes.
- **The address map:** `projection_native_at(seg, off)` gives the native byte for a 1994 address
  inside a projection, and `projection_address_of(p)` the 1994 address of a native byte inside a
  table's classic rows. The current-record pointers decode and encode through it (`NearRecRef`
  and a `FarRecRef` for the routes); a stored field (`g_dialog_default`) keeps the 1994 offset
  the original stored and reaches the native row when read.
- **Past the classic rows** a stored pointer is a tag: F000h + n near, as today, and for the
  routes' two far pointers a tag segment their `FarRecRef` decodes itself, so the routes no longer
  need a native region. A field past them is interned by its text, as the pool does today.

### The sync points

| Point | Where | What |
|---|---|---|
| The program's data loaded | `port_load` (load.cpp), and the restart (`port_restart_request`, main.cpp) | read: the tables' initial bytes are the EXE's |
| A checkpoint | `port_checkpoint` (run.cpp), before its callback: kinds 1 and 2 (natives.cpp, turn.cpp), kind 3 at every input step (headless.cpp) | write: the lockstep, the golden hashes and the rules tests read the 1 MB there |
| The 1 MB written by bytes | `port_memory_changed()`, where `units_moved()` is called today for the same reason: tests/unit/diff.py, tests/rules/game.py (`run_to`, `call`) | read, then the square index rebuilt |
| The original's machine code run on the 1 MB | tests/unit (`diff.py`, `auto.py`, `icons.py`, `sorts.py`) | write before, read after |
| A pure draw | `game_state_keep`/`game_state_give_back` and the draw check (draw_check.cpp) | write before comparing; the native rows kept and given back (`port_native_keep`) |

**Saving and loading need none**: `write_save` and `read_save_records` reach every table by its
name, so the stream is written from the native rows and read into them. The next checkpoint writes
the projection. The player's program writes the projection at the same points as the tests do, so
the two never run different code.

`port_native_state` (the raised games' hash) keeps hashing the rows past the classic ones, the
same bytes in the same order as the `_more` arrays today: `tests/golden/raised.py` stays valid.

### The proof

1. **The gate, unchanged.** The lockstep compares the data segment, the far data segment and the
   planes at every checkpoint: after the write, that is the projection, compared byte for byte
   with the original. The saved games join into the original's. The golden hashes stay.
2. **The projection trap** (`OPENCOL_PROJECTION_TRAP=1`, set by the lockstep and golden replays,
   as `OPENCOL_CLASSIC_CHECK` is): after each checkpoint's callback, every projection is filled
   with a poison pattern. A read by address in between reads poison and the game parts from the
   original's at once; a write by address is found at the next sync point, where the poison must
   be intact, and stops the run naming the table. It is the canvases' trap
   (`OPENCOL_CANVAS_TRAP`) for tables.
3. **The classic check**, unchanged: no entry past the original's length in the corpus.
4. **Rules tests** for each moved table: entries created, deleted, saved and loaded across the
   classic length; `tests/rules/game.py`'s views read the native rows for every index.
5. **The time a turn takes** (`tools/bench_limits.py`) before and after each step.

## The accessor API for new code

New code reaches the game through `src/port/api.h`, namespace `oc`, and nothing else of the 1 MB:

    #include "api.h"

    for (oc::UnitRef u : oc::units())             /* 0 .. the unit count - 1 */
        if (u.owner() == nation && u.attack() > 0)   /* nation: an oc::NationRef */
            ...
    oc::ColonyRef c = oc::colony(i);              /* by index; oc::colony_by_id(id) by id */
    int food = c.stock(GOODS_FOOD);
    Notes &notes = c.side<Notes>();               /* a side table's row (side_tables.h) */
    int year = oc::game().year();

- **Shape.** A handle per kind (`UnitRef`, `ColonyRef`, `SettlementRef`, `TribeRef`, `NationRef`,
  `RouteRef`) holds an index and nothing else. Its methods read the record by field name and
  return plain `int`s and `bool`s, never a 1994 width, and another entry as its handle (the status
  below, `OwnerRef`). `id() and `*_by_id()` use the entity ids
  (`entity_id`, side_tables.h): a handle is good until the next creation or deletion, an id for the
  whole game.
- **Built on the plain accessors.** The 1994 code is getting plain inline accessors for its common
  idioms (`g_unit_types[g_units[u].type].attack` is written 41 times, `.holds` 43, `.name` 57).
  The handles' methods call those, so each idiom has one definition; the plain accessors stay the
  1994 code's vocabulary, the handles the contributors'.
- **Side tables** by type: `OC_SIDE_TABLE(Notes, "VNOTES", 1, SIDE_SETTLEMENTS, 0)` registers a
  `SideTable` with `Notes` as its row, and `side<Notes>()` finds its row at the handle's index.
  The hooks keep it at that index; a feature never touches them.
- **Writes** go through the functions that keep the port's indexes: `u.set_xy(x, y)` is
  `unit_set_xy` (the square index). `rec()` gives the 1994 record itself, by its fields' names, for
  what no method offers yet.
- **No 1994 memory in the signatures.** No `far_ptr`, no `near_ptr`, no `char *` into the 1 MB:
  text comes back as `std::string`, OpenCol's own text from OPENCOL.TXT or `tr()`.
- **Zero cost in Classic.** Every method is inline over the table's name: `u.attack()` compiles to
  the expression the 1994 code writes. It adds no state, no branch and no `rand()` draw, so the
  classic game runs the same instructions whether a feature reads through it or not.
- **The display** gets read-only accessors of its own in the same header (the view's squares, the
  mouse, the screen's size): most of what the prototypes name. Drawing stays the graphics and
  render plans' (canvases, pure draws).
- **Where it applies.** Feature code lives in `src/features/`, in files of its own, called from
  one-line hooks in the 1994 code. `tools/api_check.py`, run by `tools/ci.py` and the gate,
  refuses `far_ptr`, `near_ptr`, `DOS_LOCAL`, `LIT`, `MK_FP`, `FP_SEG`, `seg_byte`, `g_mem`,
  `g_dgroup` and `g_dg` in those files, and more (step 2's status, below); the machine's own code
  (`src/port`'s memory, DOS and C library layers, `src/platform`) is exempt.

The API does not depend on where a table lives. It can land before the first table moves, and a
move changes nothing for the code that uses it.

## Each item: what moving it takes

**Units.** Takes: `UnitTable` native; the deletions and creations already hooked
(`create_unit`, `make_fake_unit`, `make_fake_unit_2`, `delete_unit`); `g_units[-1]` reading the
terrain rows before the projection; the draw check's own comparison of the DGROUP units
(draw_check.cpp) moved to the native rows. Risk: the most sites (1,984 in 40 files), but all
through the name and no stored pointer; the hot path keeps one branch (i < 0 instead of
i < 301). Proof: the gate, the trap, the square index check. Gain: one array of any length;
the units' new fields (experience, orders) as side tables beside it, reached by `unit(i)`.

**Colonies.** Takes: the native table; `ColonyRecRef` through the address map; `g_dialog_default`
for `colony_rename` through the address map. Risk: 1,166 uses of
the current pointer, all through `ColonyRecRef`; tribes before the projection (a colony's index
below 0). Proof: the gate, the trap, and the rename test (tests/rules/test_limits.py), which
renames a colony below and past the 48th and checks the default offered, extended to
`g_dialog_default`'s bytes. Gain: colonies' fields (a build queue) as side tables.

**Settlements.** Takes: the native table; `SettlementRecRef` through the address map. Risk: small
(76 + 200 sites, no field pointer). Proof: the gate, the trap. Gain: the mechanism proven on a
DGROUP table; one array behind `settlement(i)`. Nothing for the player.

**Routes.** Takes: the native table, the far data segment's 888 bytes as the projection;
`g_cur_route_rec` and `g_cur_route_stop` as `FarRecRef`s (the stop is inside a route: the address
map's byte offset serves it); `write_routes`/`read_routes` one block. Risk: the smallest table;
`(char *)g_cur_route_stop + n` byte arithmetic stays inside the native row. Proof: the lockstep
compares the far data segment. Gain: routes leave the native regions (which keep the big maps'
planes); a route's options as a side table.

**Tribes, nations, nation text, the game record.** (The tribes moved in step 4, with the
colonies: their entries reach into them.) Takes: the same, four more current pointers
and the LEADERNAME and LANDHO field pointers. Risk: about 2,600 sites with their pointers, for
tables that never grow; `g_game` is the most named global of all. Gain: the end state's purity
and, only with more work, more nations (step 7's status). Behind the API, contributors gain little
more. (Done in step 7: one pointer kept its 1994 offset, the field pointers needed nothing new, and
unit type 24 turned out to be the game record's bytes.)

**The counts kept in bytes** (`Wide`, the `AIST` chunk). Takes: the high bytes become the native
values' own, the bytes their projection. Risk: the arithmetic of a count past its byte (docs/
limits-plan.md proves none in the corpus). Gain: one place per count. (Done in step 6, which found
the 1994 code reading the bytes past its own arrays' ends: the projection is written with every
write, not at the sync points only; below.)

**The planes.** Takes: native planes always, the DOS blocks as their projection; `g_plane0..3`
keep the blocks' addresses; every far read of a block (the ports' bitmaps, `seg_byte`, the `*_loc`
pointers, the `g_cur_p*` walks) through the address map. Risk: the drawing code's hot loops pay a
lookup per byte; the walks read before a plane. Gain: little: a bigger map's planes are native
already, and the map's accessors serve contributors. (Done in step 8: the drawing's loops never
reach a plane, only the generator's fills do, and the walks stay inside their planes; the hot path
was the accessors, which now skip the address map. Below.)

**DOS blocks, the stack area, the literals, the code pointers, the C library.** Not moved: see
what stays.

**Coordinates and widths.** Native rows of the 1994 layout keep byte coordinates. A map past 228 a
side, or a unit field past its byte, needs **wider rows**: the native record changes shape, the
projection narrows it when written, and every site of the widened field is checked (259 for a
unit's x and y). Only a native table allows it; it is a decision for the feature that needs it,
not part of this plan's steps.

## Order of work

Each step is one table or one tool, proven by the gate in the Classic game.

| Step | What | Sites | Proof | Gain |
|---|---|---|---|---|
| 1 | Projection machinery, trap, sync points; **settlements** native (done) | 76 + 200 | gate, trap, rules tests | the mechanism, on the smallest growing DGROUP table |
| 2 | `api.h` with the handles over today's tables, `OC_SIDE_TABLE`, `tools/api_check.py` (done) | none in `src/game` | CI; a rules test reads through it | contributors stop naming 1994 globals (can run beside step 1) |
| 3 | **Routes** native, `FarRecRef` (done) | 11 + 56 | gate (far data segment), trap, rules tests | the far case; routes out of the native regions |
| 4 | **Colonies** native, the address map for stored fields; the tribes with them (done) | 130 + 1,166 | gate, trap, the rename test | colony side tables |
| 5 | **Units** native; `UnitExt` registered as a side table (its `UEXT` chunk kept) (done) | 1,984 | gate, trap, index check, bench | the table everyone asks to grow, in one array |
| 6 | The counts kept in bytes: native values, byte projections (done) | 19 counts | gate, the high-byte trace | one place per count |
| 7 | Nations, nation text, the game record (the tribes moved in step 4) (done) | about 2,600 | gate, trap | the 1 MB holds no game state's truth |
| 8 | The planes: native for every map, the classic DOS blocks their projection (done) | the map accessors, 92 port uses | gate, the draw check, bench | a bigger map and a classic map one code path; no game state's truth left in the 1 MB but the computer's plans and the data segment's other globals |

### Step 1, concretely

- **`src/port/projection.h`, `projection.cpp`**: the registry, `projection_write`,
  `projection_read`, `projection_native_at`, `projection_address_of`, the trap
  (`ENV_OPENCOL_PROJECTION_TRAP` in debug_env.h) and `port_memory_changed`.
- **dgroup.h**: `NativeTable<T, Classic, Max, Rows, ProjBase>` beside `SplitTable`;
  `SettlementTable` on it; `g_settlements_more` folded into `Settlement g_settlement_rows[1000]`
  (tables.cpp). `NearRecRef::decode` and `operator=` for settlements through the address map; the
  stored bytes stay the original's DS offsets below 84 and F000h + n past them.
- **The functions unchanged** but now on the native rows: `create_village` and `delete_village`
  (natives.cpp, the row copy at its shift), `set_village` (anger.cpp), `write_table` and
  `read_table` for `g_settlements` (game.cpp), and the 76 + 200 sites.
- **Sync points:** `port_load` (read), `port_checkpoint` (write), `port_memory_changed` in place of
  `units_moved` in tests/unit/diff.py and tests/rules/game.py, the draw check's keep and compare,
  `port_native_state`'s list (`g_settlement_rows + 84`, the same bytes as `g_settlements_more`).
- **Tests:** `tests/rules/game.py`'s `settlement(i)` reads `g_settlement_rows` for every i, and the
  7 places that use `g.dg.g_settlements` move to it; `tests/rules/test_projection.py` creates and
  burns villages across 84 with a raised limit, saves, loads, and checks the projection after a
  checkpoint against the rows; the gate with the trap set.
- **Measured on the way:** how often each table is read below index 0 in the corpus (a counter
  per table, reported once), so that step 4 knows whether colonies read tribes that way.

**Status (2026-10-21): done**, on branch settlements-native. What was built, and where the code
said otherwise than the plan:

- **Built as planned:** `NativeTable` (its fifth parameter `Projected` is a function, as the data
  segment's place moves with the load), `SettlementTable` on `g_settlement_rows[1000]`,
  `src/port/projection.{h,cpp}` with the registry, `projection_read`, `projection_write`,
  `projection_native_at`, `projection_address_of`, `port_memory_changed`, the trap, and
  `port_native_state` hashing `g_settlement_rows + 84` (golden-raised unchanged).
  `tests/rules/test_projection.py`: the rows and the projection at a checkpoint, a stored pointer
  reaching the row, bytes written into the 1 MB reaching the rows, villages made, deleted across the
  84th, saved and loaded, three turns played with the trap on.
- **The address map is all stored addresses, not `NearRecRef`.** Decoding goes through it in
  `mem_at`, `mem_near` and `near_ptr`'s `->`; encoding in `mem_near_of`, `mem_far_of` and
  `mem_far_peek` (only on their native-pointer branch). `NearRecRef` needed no change: its stored
  bytes are the 1994 offsets and `mem_near` reaches the row.
- **Not in `seg_byte`.** With the map there too, the drawing's byte loops (`port_blit_xy`,
  `tile_draw`, `draw_icon`) cost a fifth to a third of a raised turn: the map's bounds are globals
  every byte store may alias, so they are reloaded per pixel. `seg_byte` (the code ported from
  assembly, all of it drawing on DOS blocks) reads the 1 MB itself; the trap would show a moved
  table reached that way.
- **The neighbours** (above): `g_tribes` and `g_nation_text` became `FixedTable`s, an entry
  outside them reached through the map by its first byte. Tribe -1 straddles the settlements' end:
  its last 2 bytes read the 85th row's first where the original read the 2 bytes between the
  tables.
- **`port_memory_changed` takes the changed bytes, not the whole projection.** A rules test writes
  the rows themselves (`settlement(i)` is the rows) and then calls into the game; a whole read
  would undo it. It takes the bytes that differ from what was last written there, which for a
  state loaded by bytes (tests/unit) is all that differ. Beside it `port_memory_sync` writes the
  projection after a test's call into the game (tests/rules/game.py `call`, tests/unit/diff.py),
  so the 1 MB the test reads shows the call.
- **More sync points:** `port_run`'s start (what a test wrote since the load) and its end (the
  tests read the 1 MB after the run); `port_checkpoint` takes back what its callback wrote by bytes
  before the poison goes on. Of tests/unit only diff.py's `Port` loads memory by bytes (auto.py
  uses it); icons.py and sorts.py go through `port_load`.
- **The draw check** keeps and compares the first 84 rows through `projection_keep`,
  `projection_give_back` and `projection_hash`, not `port_native_keep`, whose hash must stay the
  same bytes.
- **The trap**: poison (E5h) after each checkpoint's callback and at the run's start, checked at
  the next checkpoint and the run's end. Proven both ways by a defect put in on purpose: a write by
  address stops the run naming the settlements, the entry and the byte; a read by address parts
  from the original at the first checkpoint (the stale projection alone shows most such reads; the
  poison shows the rest). Set by the lockstep, golden and rules replays, so the gate and the soak
  run with it.
- **Cost** (`tools/bench_limits.py`, s a turn, three runs each, main 886d600 against the branch):
  classic 0.002 / 0.002, units1000 0.190 / 0.203, units3000 0.614 / 0.636, colonies300 0.012 /
  0.012, map228 0.003 / 0.003. A classic golden replay (ai_0x6c3d, 1,707 checkpoints): 4.33 s /
  4.50 s. With `seg_byte` through the map the raised turns were 0.25 and 0.79 s.

Nothing of step 1 remains. Step 4 inherits the tribes past the eighth, which read the colonies.

### Step 2: the accessor API

**Status (2026-10-21): done**, on branch api-handles. What was built, and where the code said
otherwise than the plan:

- **`src/port/api.h`**, namespace `oc`: the handles `UnitRef`, `ColonyRef`, `SettlementRef`,
  `TribeRef`, `NationRef`, `RouteRef` (an index each, `valid()`, `id()` where the kind has ids,
  `rec()`, `side<Row>()` for the three kinds with side tables), `GameView` (`oc::game()`), and
  `oc::units()` ... `oc::routes()` for a range-for, `oc::unit_by_id()` and its colony and
  settlement twins. Every method is inline over the table's name (`g_units[i]`, `g_routes[i]`:
  the routes are read through their table's `operator[]`, so step 3's move leaves them working),
  through the plain accessors (`unit_nation`, `unit_is_ship`, `unit_type_of`, `nation_is_human`,
  `road_at`, `unit_home`) and through the game's functions that only read (`move_rate`,
  `get_cargo`, `get_cargo_amount`, `get_unit_route`, `colony_has_building`, `has_father`,
  `get_treaty`, `get_name`, `get_adjective`, `strings`, `find_village`, `next_unit`, `top_unit`,
  `unit_first_at`). Not `find_colony` or `top_unit_in_square`: each may show a popup when the map
  and the table disagree, so `Square::colony()` walks the colonies itself and `Square::top_unit()`
  asks the square index. Covered: what the prototype branches and the proposals read (a unit's
  square, type, nation, orders, destination, moves, strengths, cargo, home, route; a colony's
  square, name, nation, colonists, stock, production, buildings; a village's square, tribe,
  capital, mission, anger; a tribe's level, anger, mood, arms; a nation's gold, tax, boycotts,
  fathers, treaties, leader and names; a route's stops; the game's year, season, turn, nations,
  counts and independence), not every byte: `rec()` serves the rest.
- **A map square** (`oc::square(x, y)`), not in the plan: on the map, terrain, ocean, road,
  explored by a nation, and the colony, village and top unit on it. Every prototype asks the map.
- **`u.set_xy(x, y)`, not `u.move_to(x, y)`.** `unit_set_xy` writes x and y and tells the square
  index; it does not move the unit's stack links (the game's `relocate_unit` does), and `move_to`
  is the game's own name for a step towards a destination. Beside it `set_orders`,
  `set_destination` and a colony's `set_stock`: fields no index depends on.
- **`NationRef` is a European nation, 0-3**; a tribe is a `TribeRef` (its nation `t + 4`). The
  game's 0-11 that owns a unit or takes a turn is an `OwnerRef` (2026-10-26): a `NationRef` or a
  `TribeRef` widens to it, `nation()` and `tribe()` narrow it (invalid when it is the other), so
  `u.owner() == nation` reads as it should and a tribe never reaches a `NationRef`'s
  `g_nations[i]`. What names another entry comes back as its handle (`c.nation()`,
  `u.home_colony()`, `u.home_village()`, `u.route()`, `s.tribe()`, `s.mission_nation()`,
  `route.stop_colony(k)`), and what takes a nation takes a `NationRef` (`seen_by`, `anger`,
  `mood`, `explored_by`); before, they were plain ints, and a tribe's 4-11 passed where 0-3 was
  meant would have read the European nations' tables past their end without a word.
- **`OC_SIDE_TABLE(Row, "NAME", version, kind, flags)`** registers a `SideTable` at the file's
  top level and defines `oc::Side<Row>::table()`; `side<Row>()` checks the handle's kind against
  the table's (a wrong one stops the run). A row type's `static void made(Row &, int)`, when it has
  one, fills a new entry's row: the plan had no way for a feature's table to learn of a new entry
  without a hook of its own in `src/game`, and the side tables' own hook already runs there.
- **The display: the view's squares, centre, tile size and zoom, the mouse, the screen's size.**
  The mouse is the game's last reading (`g_mouse_x`, `g_mouse_y`, `g_mouse_buttons`), never
  `mouse_read`, which polls the platform. Which screen is shown (the map, a page) has no clean
  getter today (canvas.cpp keeps the pages open in a static; the prototypes add their own), so
  it is not offered yet.
- **api.h comes first in a feature file, and gives it the host's C library** (`MSC_IMPL`):
  through port.h a file sees Microsoft C's names, so a feature's `rand()` or `printf()` would
  have drawn from the game's generator or written the game's FILEs in the 1 MB. api.h refuses to
  come after the port's headers (#error), and undefines `max` and `min`.
- **Feature files are `src/features/`**: the folder is the rule, no marker. The prototypes keep
  their features in `src/port`; they move there when they land. `tools/api_check.py` reads every
  `.cpp` and `.h` there, comments and strings blanked, preprocessor lines read, and refuses the
  plan's names plus `code_ptr`, `LIT_AT`, `FP_OFF`, the `mem_` functions, every `g_` name (the 1994
  globals: a feature's statics are `s_` names) and `rand`/`srand` (a random stream instead). The
  gate runs it as `api`, `tools/ci.py` as `api`; `tools/subsystem_docs.py` checks
  `src/features/README.md`, `tools/format.py` and `tools/text.py` read the folder, CMake builds it
  with the port.
- **The worked example**: `src/features/summary.cpp` (a nation's colonies, colonists, food, units,
  ships, missions, explored squares, gold and largest colony, through every kind of handle) and
  `src/features/founding.cpp` (the year and season each colony was founded, a side table on the
  colonies filled by `made`). Nothing in the game calls them. `tests/rules/test_api.py` checks
  the summary against the records at two turns, the founding through a colony's deletion, a save
  and its load (an original `.SAV` loads as "not known") and the colonies founded after, and plays
  the same game with and without the reads: the data segment and the `rand()` count agree.
- **A cost of the example**: every `.SVX` now holds a `FOUNDED` STAT chunk (not REQUIRED; the
  `.SAV` projection, which the gate compares, is unchanged); `tests/rules/test_svx.py` lists it.
- **Zero cost in Classic**: `src/game` is untouched; the gate (`--gcc`: lockstep, golden, wide,
  rules, the unit checks, GCC's lockstep) says `GATE: ok`, and `tools/ci.py` `CI: ok` (clang,
  g++-15, g++-13, no warnings). unit-auto's notes of side tables out of step (it loads states by
  bytes) now name FOUNDED where they named COLONYID: the same notes, a table registered earlier.

### Step 3, as built

**Status (2026-10-21): done**, on branch routes-native, on step 1's machinery. What was built, and
where the code said otherwise than the plan:

- **Measured first** (a counter per question over the 71 recordings of the lockstep corpus): the
  routes' code runs in two of them (human_e, human_i): `set_dest` 8 times, `set_route` 33,
  `dest_name` 22. No route index below 0 (nothing before the far data segment is ever read as a
  route), none past the 12th (`classic_check` already proved that), none past the count but
  `route_create`'s `set_dest(count)` for the route it is making; no stop outside 0-3, so no read
  through the two pointers leaves the original's 888 bytes. **Who stores a pointer into it:** only
  `set_dest` (`g_cur_route_rec`) and `set_route` (`g_cur_route_stop`); no field's address is
  stored (`set_name_slot` copies a route's name, `route_create`'s popup default is a local's).
  With so few recordings reaching the routes, the rules tests (below) carry most of the proof.
- **Built as planned:** `RouteTable` a `NativeTable` over `g_route_rows[512]`, `g_routes_more`
  folded into it; the far data segment's 888 bytes a second projection in projection.cpp's
  registry, written, read, poisoned and kept at the same sync points as the settlements';
  `port_native_state` hashes `g_route_rows + 12`, the same bytes as `g_routes_more`.
- **`FarRecRef` (dgroup.h) is one template for both pointers**, as `NearRecRef` is for the colony
  and the settlement: `RouteRecRef` and `RouteStopRef`, T the route or the stop, the table the
  routes. For a byte of the original's 12 the 4 bytes are the 1994 seg:off, the projection's, and
  the address map reaches the row (`mem_at`, `mem_far_of`): no new decoding there. Past them they
  are FFEFh (below the regions' FFF0h-FFFEh and the canvases' FFFFh) and the byte's distance from
  the 13th route, so the stop needs no index of its own: the plan's "the address map's byte
  offset serves it" holds on both sides. The tag's room (500 routes, 37,000 bytes) fits 16 bits,
  checked at compile time, so the original's far arithmetic, which moves the offset only, stays
  inside the table. `(char *)g_cur_route_stop + n` is native arithmetic on the row.
- **The routes left the native regions,** and the regions' slots moved down by one: a bigger
  map's planes are FFF0h-FFF3h now, not FFF1h-FFF4h. The raised games world120x150 and world228
  hash those pointers, so their turn hashes were written again (their saved games' are unchanged);
  with slot 0 held by a dummy region the old hashes held, so nothing else changed.
- **`write_routes`, `read_routes` one block** of `max(12, count)` rows, the same bytes; a
  `classic_check` past the 12th, which the split table's `[]` gave before.
- **The address map's span** now runs from the far data segment (DS - 380h) to the settlements'
  end, 23 KB: a stored pointer into DGROUP below the settlements pays `projection_native_at`'s two
  comparisons. Not measurable (below).
- **The trap** names a projection by its 1994 seg:off (the far data segment's for the routes),
  not DS:offset. Proven both ways with a defect put in on purpose: a route's byte written by
  address stops the run ("the routes' projection (2474:0020, entry 0, byte 32)"); a stop's orders
  read by address part from the original at the next screen checkpoint (human_e, human_i).
- **Rules tests** (tests/rules/test_projection.py): the routes' projection is their rows at a
  checkpoint; the two pointers keep their 1994 seg:off and read the row, and bytes written into
  the far data segment reach the rows; with the limit raised, `route_create` makes route 12 (its
  popups answered by keys, the pointer tagged FFEFh:0), its stops and orders edited through the
  tagged stop pointer, a wagon train following it (loads at its first stop, heads for the second),
  saved and loaded, a colony's deletion renumbering its stops, a route deleted below it moving it
  down into the 12 and the projection, and a turn played with the trap on. `tests/rules/game.py`'s
  `route(i)` reads `g_route_rows` for every i.
- **Cost** (`tools/bench_limits.py`, s a turn, three runs each, main 0dce855 against the branch):
  classic 0.003, 0.003, 0.002 / 0.002 x 3; units1000 0.201, 0.199, 0.203 / 0.201, 0.199, 0.199;
  units3000 0.641, 0.641, 0.643 / 0.634, 0.629, 0.635; colonies300 0.013, 0.015, 0.014 / 0.013 x 3;
  map228 0.003, 0.003, 0.004 / 0.003 x 3. A classic golden replay (ai_0x6c3d): 4.73, 4.43, 4.48 s /
  4.43, 4.39, 4.39 s.

Nothing of step 3 remains. The native regions now hold only maps' planes (a bigger map's, the
editor's).

### Step 4, as built

**Status (2026-10-22): done**, on branch colonies-native, on step 1's machinery. What was built,
and where the code said otherwise than the plan:

- **Measured first and again after** (a counter per question over the 71 recordings of the
  lockstep corpus). No colony index below 0 or past the 48th; past the count only `set_colony(0)`
  with no colony yet (36,071 times, 59 recordings: the row is the same in both memories). **Who
  stores an address into the colonies:** only `set_colony` (`g_cur_colony_rec`, 12.6 million
  times), always a row's first byte; no far pointer ever (`mem_far_of`, `mem_far_peek`), and no
  field's address in the corpus (`colony_rename` is never recorded: the rules tests carry it). Into
  the tribes: only `set_tribe` (`g_cur_tribe_rec`, 22.3 million, `set_village`'s included). The
  current colony's pointer is read through the address map about 744 million times in 33
  recordings (a first count, before the move).
- **The tribes moved with the colonies**, which the plan left to step 7. Tribes 8 to 11 (not 9 to
  11: tribe 8 begins at colony 0's first byte) are read inside colonies 0 and 1 543,000 times, all
  by `pissed`; `FixedTable` sends those through the map, as step 1 planned. But the gate found more:
  `piss_off` writes, and `pissed` reads, a tribe's anger with a nation outside 0-3 (1,613 times:
  the nation -1, and a tribe's own nation, tribe + 4), and tribe 7's anger with nation 11 is
  colony 0's bytes 14 and 15 (31 times, 9 recordings). That is a field past an entry inside its
  table, which no map by entry can see: the trap stopped five recordings on the write and a sixth
  parted from the original on the read. So the tribes' 8 rows and the colonies' 1,000 are one
  native block, `g_tribes_and_colonies` (tables.cpp), laid out as the data segment lays them
  (static_asserts in dgroup.h), and the tribes are a projection of their own at DS:5AD6: every
  reach from one into the other lands where it landed in 1994. `get_treaty` and `set_treaty` read a
  tribe's treaty bytes through a byte view at DS:5AD6 (`g_tribes__u8`); it now reads the rows.
  `g_cur_tribe_rec` (a plain near pointer, 169 uses) needed no change: it keeps the 1994 offset
  and reaches the row through the map. A tribe below 0 still reads the settlements' rows by its
  first byte.
- **Built as planned:** `ColonyTable` a `NativeTable`, `g_colonies_more` folded into the rows;
  `port_native_state` hashes the rows past the 48th, the same bytes (golden-raised unchanged);
  `NearRecRef` unchanged (the 1994 offset within the 48 reaches the row through `mem_near`,
  F000h + n past them). `NativeTable` and `FixedTable` take their rows by a function (C++17 takes
  no member of a global as a template argument); `FixedTable` maps an entry outside the table by
  its 1994 address.
- **`g_dialog_default` needed nothing new.** Within the 48, `popup_ask` stores the name's 1994
  offset (`mem_near_of` through `projection_address_of`), which reads the row through the map, as
  the original's pointer read the record; past them the string pool's copy by text stays, as the
  plan says a field past the original's entries is interned. `test_renaming_a_colony_twice_offers_
  its_current_name` now checks `g_dialog_default` against the field's 1994 offset.
- **The trap**, proven both ways with a defect put in on purpose: `NearRecRef` reading the colony
  pointer's bytes in the 1 MB stops the run at the next sync point ("the colonies' projection
  (24a8:5d46, entry 0, byte 0) was written by address"); `colony_has_building` reading the
  projection parts from the original at checkpoint 22 of ai_0x6c3d.
- **Rules tests** (tests/rules/test_projection.py): the colonies' projection is their rows at a
  checkpoint; the current colony's pointer keeps its 1994 offset and reads and writes the row
  (`produce_something`); bytes written into the 1 MB reach the rows; tribes 8 to 11, and tribe 7's
  anger past the fourth, read and write the colonies' rows (`pissed`, `piss_off`); with the limit
  raised, 120 colonies founded, the pointer tagged past the 48th, colony 70 renamed through the
  colony screen, colony 90 finishing its docks, colony 80 taken by France in combat, colony 30
  deleted (48 moving down into the projection), every row saved and loaded, three turns played,
  the trap on throughout. `tests/rules/game.py`'s `colony(i)` and the new `tribe(i)` read the
  rows; the tests that read `g.dg.g_colonies` (custom house, decisions, the computer's loads) read
  `g.colony(i)`. test_api.py (the FOUNDED side table) passes unchanged.
- **Cost** (`tools/bench_limits.py`, s a turn, three runs each, alternated, main e927790 against the
  branch, the machine shared): classic 0.002, 0.003, 0.003 / 0.003 x 3; units1000 0.200, 0.201,
  0.228 / 0.199, 0.204, 0.211; units3000 0.638, 0.646, 0.705 / 0.640, 0.657, 0.662; colonies300
  0.014 x 3 / 0.014, 0.014, 0.015; map228 0.003 x 3 / 0.003, 0.004, 0.004. A classic golden replay
  (ai_0x6c3d): 4.74, 4.63, 4.61 s / 4.73, 4.67, 4.74 s. The current colony's reads through the
  map do not show, so `NearRecRef` kept no fast path of its own.

Nothing of step 4 remains. Step 7 is now the nations, their texts and the game record: the tribes
are native.

### Step 5, as built

**Status (2026-10-22): done**, on branch units-native, on step 1's machinery. What was built, and
where the code said otherwise than the plan:

- **Measured first** (a counter per question, every read of `g_units[i]` and every stored or
  mapped address, over the 71 golden recordings): 3.93 billion unit reads in all. **Below 0:**
  2,115,460, always -1, in all 71 recordings (`explore_map_square` 2.05 million, then
  `foreign_country`, `negotiate_tribe`, `get_specialty`, `colony_plan`, `plan_move`,
  `king_invasion`, `special_kill`, `status_redraw` and a few more): the terrain rows, which stay
  in the 1 MB. **Past the count:** only the count itself, 5,580 times in 50 recordings
  (`special_kill`, `try_to_improve`): a row inside the 301, the same bytes in both memories.
  **Past 301:** never. **Who stores an address into the units:** nobody: no near or far pointer
  (`mem_near_of`, `mem_far_of`, `mem_far_peek`) ever pointed into DS:3144-522F, no stored address
  was read there through the address map, and `seg_byte` never reached it; the fields' addresses
  in passing (`swap(&g_units[a].link, ...)`, the hold's turn stamp) are native pointers, never
  stored. **A field past its entry:** none: `get_cargo`, `set_cargo`, `get_cargo_amount` and
  `set_cargo_amount` (the only indexed fields, `cargo[3]` and `hold.amount[6]`) never took an
  index outside their arrays, and nothing does byte arithmetic on a unit.
- **The terrain rows moved with the units**, which the plan kept in the 1 MB as rule data. The
  recordings never run a field past a unit's entry, but the gate's unit-auto does: it calls the
  cargo functions (`unload_cargo`, `colony_unload_slot`, `cargo_to_ship`, `stow_cargo`,
  `cargo_from_europe`, `cargo_to_europe`) with unit -1, whose `cargo_count` is a byte of the
  terrain rows, and their loops over the hold run from unit -1 into unit 0 (DS:3144-3145). With
  unit -1 read in the 1 MB and unit 0 in the rows, the write landed in the projection: 6 of the 8
  unit-auto slices differed from the original. It is step 4's tribes again, a field past an entry
  into its neighbour, so the fix is step 4's: the 29 terrain rows and the 4,000 units are one
  native block, `g_terrain_and_units` (tables.cpp), laid out as the data segment lays them
  (static_asserts in dgroup.h), the terrain rows a projection of their own at DS:2F74 and a
  `FixedTable` (a row past the 29th is in the units' rows). Measured again with them moved: no
  terrain index outside 0-28 in the recordings, and no stored or mapped address, nor `seg_byte`,
  into DS:2F74-3143. `load_data` fills them by name, as before. What lies after the units (the
  unit types) is never reached from a unit (no index past 301, no field past an entry).
- **Built as planned:** `UnitTable` a `NativeTable` over the block's 4,000 rows (`g_units_more`
  folded in, `SplitTable` gone: no table is split any more); the units and the terrain rows are
  the fifth and sixth projections in projection.cpp's registry, written, read, poisoned and kept
  with the others; `port_native_state` hashes the units past the 301st, the same bytes as
  `g_units_more`
  (golden-raised unchanged); `write_table`/`read_table` and the 1,984 sites unchanged.
- **The square index follows the projection.** A projection may name a function told when its
  rows change by other means than the game's (`changed`): for the units `units_moved`, called when
  `projection_take_changes` takes bytes written into the 1 MB, when `projection_read` reads it and
  when `projection_give_back` gives back other rows after a pure draw. The draw check's own
  comparison of the data segment's units is gone. `projection_take_changes` compares a table
  whole before it looks at its bytes.
- **A unit below 0** reads the terrain rows through the address map, as the plan said (now their
  native copy, in the same block), out of line (`projection_before`), to keep the table's `[]`
  small. clang inlines it at all but 115 of
  the sites, in large functions (`europe_click_unit`, `plan_move`, `check_tut`, ...), where the
  split table's had been inlined at every one; the bench shows no cost (below). The hot path is
  one comparison, `(unsigned)i < 301`, not the plan's `i < 0`: past the 301st it takes the second
  comparison and `classic_check`, as the split table did.
- **`UnitExt` is a side table**, `UNITEXT`, kind `SIDE_UNITS`, whose rows are the array
  `g_unit_ext` itself (a `SideTable` may now be given its storage: `SideRows`), so `unit_home` and
  `get_unit_route` reach it as before, without a load more. The side tables' hooks move it;
  `unit_ext_created`, `unit_ext_deleted` and `unit_ext_reset` are gone, and a new game zeroes it
  too. **Its `UEXT` record is kept** (`SIDE_OWN_RECORD`: not written as a `STAT` chunk;
  `side_table_given` marks it read when the record is), so the saves of 0.5 and later load
  unchanged and a Classic game's `.SVX` holds the same chunks (test_svx's list unchanged).
- **The trap**, proven both ways with a defect put in on purpose: `unit_set_xy` also writing a
  unit's x in the 1 MB stops the run ("the units' projection (24a8:3144, entry 0, byte 0) was
  written by address"); `move_rate` reading a unit's type in the projection parts from the original
  at checkpoint 1 of ai_0x6c3d (with the trap off too: the stale projection shows it).
- **Rules tests** (tests/rules/test_projection.py): the units' projection is their rows at
  checkpoints; bytes written into it reach the rows and the square index; with the limits raised,
  a ship and a colonist made past the 301st, the colonist boarding, carried two squares and put
  ashore (`move_unit`), braves attacked until one dies (`combat_fight`) and the units after it
  moving down with their routes, a route past 15 and a home past 127 on a unit past the 301st,
  unit 301 deleted down into the projection with its native fields, every row and the `UEXT`
  chunk saved and loaded, and three turns played, the trap on throughout. `tests/rules/game.py`'s
  `unit(i)` reads the block's rows for every i; the tests that read `g.dg.g_units` read
  `g.unit(i)`.
- **Code that put the 1 MB back** now puts the rows back too: the action cursors' selftest
  (action_cursor.cpp, from main during this step) asked `move_is_legal` on the side and restored
  the 1 MB alone, but `move_is_legal` restacks units, so the cursors' lockstep parted from the
  original; it keeps and gives back the moved tables' rows and the port's own state as a pure draw
  does. And `unit_home` writes a sink for an index past the units' room (never taken): GCC 15 at
  -Werror saw it as a write past the block's 4,000 rows, which the split table's separate array
  had hidden.
- **Cost** (s a turn by the process's CPU time, the machine shared by other gates; the quietest of
  three alternated runs, main 1ccece1 against the branch): classic 0.003 / 0.003, units1000 0.230
  / 0.201, units3000 0.665 / 0.635, colonies300 0.017 / 0.015, map228 0.004 / 0.004; a classic
  golden replay (ai_0x6c3d, 1,707 checkpoints, wall) 5.07 / 4.98 s. A first build, with the map's
  lookup inline in `[]`, gave units3000 0.666 / 0.660 s and 5.27 / 5.07 s. The address map costs
  nothing measurable on the units' paths: no read of a unit goes through it but the -1.

Nothing of step 5 remains. Step 6 (the counts kept in bytes) is next.

### Step 6, as built

**Status (2026-10-22): done**, on branch counts-native, on step 1's machinery. What was built, and
where the code said otherwise than the plan:

- **The 19 counts** are the `Wide` counts of the data segment: a nation's units, ships, armed ships,
  ships in transit, land units in Europe, free colonists and colonies; the unit tallies per type,
  the specialists; a region's units, colonies and villages; a tribe's villages; the colonies
  besieged, blockaded and with room; and three that are not counts but were wide the same way: the
  route the trade route list opens on (`g_last_route`) and the generator's bounds (`g_x_hi`,
  `g_y_hi`). A unit's home and a nation's villages burned are `Wide` fields of records (the units'
  rows and `UnitExt`, a nation's record) and stay `Wide`: the first is native with its table since
  step 5, the second moves with the nations (step 7).
- **Measured first** (a counter per question over the 71 recordings of the golden corpus, the
  `Wide` code instrumented): 32.8 million reads and 8.3 million writes of the counts. **By a stored
  address:** never (no near or far pointer decoded into their bytes, no `seg_byte` there); the only
  address taken is `is_enemy`'s 1994 bug (diplomacy.cpp), a region row's offset added as a number
  (1,806 times, 49 recordings), never dereferenced. **Written other than through `Wide`:** never
  (each count's bytes compared at every checkpoint with what `Wide` last wrote), but for the save's
  block reads and writes (`save_game`, `read_save_records`). **An index past a count's array:**
  only reads, all in `colony_plan`, whose nation is a square's owner (-1 for none, 4 to 11 for a
  tribe): the armed ships at -1 and 4 to 11 (6,654 times, 63 recordings, into `g_military_power`'s
  last byte, `g_ai_military_target`, `g_nation_strength`), a nation's colonies at -1 (105 times, 4
  recordings: the last unit tally's byte, one count into another) and at 11 (22, 2), the unit
  tallies at -2 (210, 4). **No write past one count into a neighbour.**
- **The plan was wrong on the sync points: the 1994 code reads the counts' bytes by address.**
  With the projection written at the sync points only (the first build), 42 of the 71 recordings
  and the raised world120x150 parted from the original. Measured with the neighbours' arrays
  instrumented: their indexes past their own ends read a count's byte 530,066 times in 55
  recordings, never a write: `preassign_colonist_to_field` reads `g_tribe_region` for a tribe past
  the eighth (`claim`, a nation's index), which is the unit tallies (529,965 times, 53 recordings);
  `colony_plan` reads `g_nation_population` at 11, a nation's ship count (22, 2); `plan_move`'s
  coarse sketch at 270 (a square past the map's last row) reads the first nation's colonies with
  room (79, 11). So the projection is **written with every write of a value** (`Count`'s store
  writes the value and its low byte), and the 1994 code's reads find the original's byte at any
  moment; at a sync point a byte that is not its value's low byte was written by address and is
  taken into the value, its high byte kept (a test, the original's code in tests/unit; never the
  corpus). The counts are not poisoned: the trap checks instead, at each sync point, that every
  count's byte is its value's low byte, and stops the run naming the count otherwise.
- **Built:** `Count<Lo>`, `CountArray`, `CountArray2` (dgroup.h) behind the same names, over
  `int16_t NAME_native[n]` (tables.cpp), one list (`PROJECTED_COUNTS`) for the declarations, the
  values, the registry and the hash. The value is what `Wide` read (the byte as the original read
  it, signed or not, plus 256 times the high byte); a write keeps `Wide`'s rule (only upwards past
  the byte, `classic_check` when the high byte is set). An index past an array reaches the byte the
  original's did: read from the 1 MB (current, since every value writes its byte; through the
  address map for a moved table's), written through `count_set_byte`, which gives a count's byte to
  that count's value. projection.cpp's `s_counts`: read, written, taken back, kept and given back
  (with their bytes) and hashed (the draw check) with the tables. Outside the address map: nothing
  stores their address, and they lie far above the tables, whose span the map tests.
- **Saves unchanged.** `write_counts`/`read_counts` (game.cpp) write the values' low bytes where the
  original's records hold the bytes; the OpenCol part's record 2 (the `.SVX`'s `WIDE` chunk) keeps
  its numbers and holds each value's high byte, as the arrays of high bytes held them; `opencol_part_
  read` clears and sets those through the values. `port_native_state` hashes the values' high bytes
  in the old arrays' order (the villages burned between them), so the raised games' hashes held:
  `tests/golden/raised.py` unchanged.
- **The trap**, proven both ways with a defect put in on purpose: a count's byte written as its
  value plus 1 on one write stops the run at the next sync point ("the count
  g_tribe_settlement_count's projection (DS:962f, entry 5) was written by address between two sync
  points"); the projection written at the sync points only parts 42 recordings from the original
  (above).
- **Rules tests** (tests/rules/test_projection.py): every count's byte is its value's low byte at
  checkpoints and right after a call that writes the values with no sync point around it; bytes
  written into the projection reach the values, their high bytes kept, signed where the original
  read them signed, and a byte reached past an array (`count_set_byte`, a nation's colonies at -1)
  reaches the last unit tally; every count given a value past its byte, saved (the `WIDE` chunk's
  bytes checked by number), scrambled and loaded, the ten saved ones whole, and two turns played
  with the trap on; an `.SVX` whose `WIDE` chunk is written from the format alone, as OpenCol wrote
  it before (with a count number this build does not know, skipped), loaded into the values.
  test_limits' nation past 255 units also checks the unit tally and the free colonists the game
  counts past their bytes. And once, not kept: an `.SVX` with 248 high bytes set, written by the
  build before this step, loaded by this one into the same values, and a turn played.
- **Cost** (`tools/bench_limits.py`, s a turn, three alternated runs, main 73aa8a1 against the
  branch, the machine shared): classic 0.003 x 3 / 0.003 x 3; units1000 0.205, 0.204, 0.215 / 0.222,
  0.203, 0.206; units3000 0.689, 0.666, 0.658 / 0.653, 0.669, 0.644; colonies300 0.016 x 3 / 0.016 x 3;
  map228 0.004, 0.004, 0.007 / 0.004 x 3. A classic golden replay (ai_0x6c3d, wall): 5.25, 4.89,
  4.96 s / 4.82, 4.88, 4.94 s.

Nothing of step 6 remains. Step 7 (the nations, their texts and the game record) is next, if wanted;
it takes the villages burned, the last `Wide` field outside a native table, with the nations.

### Step 7, as built

**Status (2026-10-23): done**, on branch fixed-tables-native, on step 1's machinery. What was
built, and where the code said otherwise than the plan:

- **Measured first** (a counter per question over the 71 recordings of the golden corpus, a build
  instrumented for it and thrown away; it did not count the settlements' index below 0, which goes
  through `projection_before`, not `mem_lin`: below): every index of `g_nations`, `g_nation_text` and the
  neighbours before and after the three records (`g_unit_types`, `g_order_letter`); every index of
  every array field of `GameState`, `Nation` and `NationText` (`father_owner`, `war_started`,
  `royal_forces`, `force`, `base_sales`, `woodcuts_seen`, `recruit`, `father_bits`, `f1b`, `rel`,
  `timer`, `price`, `drift`, `trade_gold`, `trade_tons`, `sold`, `leader`, `country`); every stored
  address decoded (`mem_lin`: `mem_at`, `mem_near`, `near_ptr`'s `->`) or encoded (`mem_near_of`,
  `mem_far_of`, `mem_far_peek`) and every `seg_byte` inside DS:5380-54DD or DS:8808-8CF7; the coarse
  grids' bytes (before the nations) and the counts' bytes past their arrays (after them).
  **No nation index outside 0-3, and no field index outside its array**: no field runs past an
  entry, into a neighbour or inside its record. **No far pointer and no `seg_byte`** reaches them,
  nor a coarse grid or a count past its array. **What reads them by address**, four things: the
  current nation's pointer (`g_cur_nation_rec`, set by `set_europe` 364,632 times, decoded 6.1
  million times in all 71 recordings, `europe_adjust_prices` two thirds of them, always a row's
  first byte); a nation's text below 0 (162 times, 54 recordings: the game record's last 52 bytes)
  and past the fourth (`move_to`, texts 5 to 11, 150 times, 39 recordings: the settlements' rows);
  the popups' default text (`g_dialog_default`: a leader's or a country's 1994 offset, 8 times, 5
  recordings, read back 19 times); and **unit type 24**, which the plan did not know: `colony_plan`
  reads `unit_type_of(-1)` (unit -1's type is a terrain row's byte, 24), whose `attack` and `holds`
  are the game record's first 14 bytes (5,679 reads, 66 recordings; never a write).
- **Written at the sync points**, not written through (step 6): every read by address has a
  pointer or an index the address map can follow. The first build made each record a block of its
  own, as the corpus allowed, and the corpus passed with the trap; **the gate's unit-auto and the
  sanitized soak did not.** `delete_village(-1)` (unit-auto calls it, comparing with the
  original's machine code) copies settlement 0 over settlement -1, which is nation 3's text's last
  4 bytes and the 14 order letters (`g_order_letter`, DS:54DE): the copy reached the text's row
  through the map and ran 14 bytes past the texts' rows, where the original wrote the order
  letters; and in the raised game of 1,500 units `menace` reads the anger of a unit's home village
  -1 (`g_settlements[home].anger[nation]`), the same bytes, past the texts' rows (AddressSanitizer:
  a global-buffer-overflow 6 bytes after them). The settlements' index below 0 was measured "never"
  in step 1, and is never in the recordings: only the unit checks and the raised games take it.
  Step 4's and 5's lesson a third time, so the fix is theirs: **the game record, the four texts,
  the order letters and the settlements are one native block**, `g_game_and_settlements`
  (tables.cpp), laid out as the data segment lays them (static_asserts in dgroup.h), each a
  projection of its own (the order letters too: rule data, 14 bytes, written by `load_data`, read
  by `pieces.cpp`); a settlement below 0, a text outside 0-3 and unit type 24 now land in the
  block where they landed in 1994. The nations are a block of their own (`g_nation_rows`): nothing
  reaches them from a neighbour. `g_game` is the block's `GameState`, behind the same name, a
  plain record: no `g_dg` load, no comparison, so the most named global costs less than before.
  `g_nations` and `g_nation_text` are `FixedTable`s over four rows (`NATIONS_CLASSIC`): an index in
  0-3 one comparison, outside it the address map by its first byte. The four new projections come
  last in projection.cpp's registry, since the address map looks them up least. **`g_unit_types`
  became a `FixedTable` over the 1 MB** (the nations' texts were one before this step), so that type
  24 reaches the game record's row through the map; the rule data stays where it was.
  `g_cur_nation_rec` needed no change (it keeps the 1994 offset, as `g_cur_tribe_rec` does, and
  reaches the row through the map), nor did `g_dialog_default` (`mem_near_of` stores the field's
  1994 offset). `g_nation_text__char` (`input.cpp`'s leader for a name slot) reads the rows. The
  plan's "four more current pointers" were one, the nations'.
- **The address map's span** now runs to the nations' end (DS:8CF8), so a stored pointer into DGROUP
  between the colonies and the nations (the ports, the data path, the grids) pays
  `projection_native_at`'s walk. Not measurable (below).
- **`villages_burned` keeps its `Wide` form.** Its high byte would fold into the native record only
  if the record changed shape, and it cannot: the rows keep the 1994 layout, because the save
  writes them as one block (`fwrite(g_nations, 1264, ...)`), the projection is a copy and the
  address map a byte offset. So the high byte stays beside the rows (`g_villages_burned_hi`, now
  `NATIONS_CLASSIC` long), as `UnitExt` beside the units, saved in the `WIDE` chunk as before.
- **The trap**, proven both ways with a defect put in on purpose: `set_europe` also writing a
  nation's tax in the 1 MB stops the run ("the nations' projection (24a8:8809, entry 0, byte 1) was
  written by address between two sync points"); `europe_ask_price` reading a price in the
  projection parts from the original at checkpoint 30 of ai_0x6c3d (with the trap off, at 457: the
  stale projection), and reading the game record's turn in the projection at checkpoint 40 (and at
  9 of human_e).
- **The tests read the records natively.** `tests/rules/game.py` has `game_record()`,
  `nation_record(n)` and `nation_text(n)`, the rows; `g.turn`, `g.nation` and `g.year()` read
  them. Every test that read `g.dg.g_game`, `g.dg.g_nations[n]` or `g.dg.g_nation_text[n]` (about
  185 sites, the editor's tests and `bench_limits.py` too) reads them; two needed it, since they
  call the game's functions directly, outside `call`'s sync point (test_saves' quick load,
  test_sound's switches). New tests (tests/rules/test_projection.py): the three records'
  projections are their rows at checkpoints; the current nation's pointer keeps its 1994 offset and
  reads a price in the row (`europe_bid_price`); bytes written into the 1 MB (a nation's gold, the
  year, a country) reach the records; a nation's gold (`check_gold`, `add_gold`), tax and prices
  (`traffic_to_europe` through the pointer), relations (`get_treaty`), a country
  (`get_america_name`, a pointer into the row), the game's flags and nations (`get_name`: the
  rebels' name), its unit count (`create_unit`), year and turn (a turn played on from 1550)
  changed in the rows alone and read and written there by the game; every record saved and
  loaded; the declaration's scenario (decl_d's start) and four turns of its war; and a village
  burned with nation 0's count at 255, counted to 256 (the byte 0, the high byte 1), saved and
  loaded. The trap is on throughout. The settlement below 0 is proven against the original by
  unit-auto (`delete_village(-1)`) and by the sanitized soak (`menace` in the raised games). test_api, test_projection, test_limits, the rule options' and
  the decisions' tests pass unchanged in what they assert.
- **The gate** (`--gcc --asan`: the lockstep, golden, wide, switch and cursors replays with the
  trap, unit and unit-auto, the rules and editor tests, the raised games on clang and GCC, the
  sanitized soak) says `GATE: ok` on eb3d7e9, and `tools/ci.py` `CI: ok` (clang++, g++-15, g++-13,
  no warnings).
- **Cost** (`tools/bench_limits.py`, s a turn, three alternated runs, main 47d7453 against the
  branch's final build, the machine shared): classic 0.003 x 3 / 0.003 x 3; units1000 0.200, 0.201,
  0.200 / 0.200, 0.202, 0.202; units3000 0.641, 0.632, 0.628 / 0.635, 0.634, 0.635; colonies300
  0.018, 0.015, 0.015 / 0.018, 0.017, 0.015; map228 0.004 x 3 / 0.004 x 3. A classic golden replay
  (ai_0x6c3d, wall): 4.85, 4.81, 4.88 s / 4.82, 4.84, 4.82 s. (The first build, each record a block
  of its own, measured the same.) The address map's longer span and the new projections' place
  last in it do not show, so the current nation's pointer kept no fast path of its own.

Nothing of step 7 remains. Of the inventory's record tables only the computer's plans (`g_plans`,
`g_strategies`, which no step names) keep their truth in the 1 MB, with the planes (native since
step 8, below), the data segment's other globals (the per-nation and per-region arrays, the
computer's state) and the 1994 code's own runtime (what stays forever, below). **More European
nations** is now a separate piece of work on native records, not on the 1 MB: the rows' room
(`NATIONS_CLASSIC` rows of each, `g_villages_burned_hi`), the projection of the first four, and the
rest the plan listed: the per-nation arrays of the data segment (48 globals are `[4]` arrays, these
two records and a few not by nation among them: the counts, Europe's goods values, the computer's
plans), the 181 uses of `NATION_EUROPEAN_COUNT` in `src/game`, a nation's `rel[12]` (four Europeans,
then eight tribes), a tribe's nation as `t + 4`, and plane 2's 4-bit owner. None of them is a table
move.

### Step 8, as built

**Status (2026-10-23): done**, on branch planes-native, on step 1's machinery. What was built, and
where the code said otherwise than the plan:

- **Measured first** (a build counting every address-mapped read, every `seg_byte`, every far
  pointer stored, by the plane it lands in, over the 71 recordings of the lockstep corpus, thrown
  away after). The planes are the bulk of what the game reads by a far pointer: 2.62 of the 4.70
  billion address-mapped reads. **Who reads them:** map/map.cpp's accessors 2.27 billion (`map_get`
  746 million, `is_unit` 405, `land_region_at` 327, `is_city` 191, `is_colony` 150, ...: each a far
  pointer `g_planeP + y * w + x` converted to a native one); the map view's walks 346 million
  (`draw_seams` 168, `coast_scan` 71, `draw_square` 64, ...: `g_cur_p0/p1/p3[k]`); the generator's
  `buffer_get`/`buffer_put` 4.2 million; `seg_byte` 9.1 million bytes, all of them the generator's
  `fill_rect` and `frame_rect` on the plane ports (7.8 million of them plane 3, its scratch plane).
  **The drawing's loops never reach a plane**: no icon, tile or blit draws from or onto one, so the
  plan's risk, a lookup per pixel, was not there. **Past a plane:** only through plane 0's far
  pointer, 10,452 times in 65 recordings: `terrain_is_ocean` for a square off the map (from
  `special_kill` and `plan_move`) reads planes 1 and 3 (offset 14,986: plane 3) and, below 0, 64 KB
  further on in the 1 MB; `plan_move` reads the 32 bytes between plane 0 and plane 1 (the block's
  slack and plane 1's memory control block, 802 times); and `do_rivers` reads and **writes plane 1
  through plane 0's port** (a river's square off the map's last row). **The walks never leave their
  plane** in a classic game: they start on row and column 1 (`[-1]` and `[-w]` land inside). **Who
  stores a pointer into them:** `allocate_map_memory` (the four pointers, the ports' bits) and
  `GenerateTerrainMapRegion` (`g_cur_p0/p1/p3`, once a row, 2.07 million times). Every recording
  lays the four blocks the same way: one after another, 107h paragraphs apart (4,176 bytes, 16 of
  slack, the next block's header), at six different segments.
- **Not written through.** Step 6's model (every write writes the 1 MB too, the hot reads need no
  address map) fits a value written by one typed store. The planes are written through pointers:
  the `*_loc` functions hand out a pointer the caller writes (`*feature_loc(x, y) |= MAP1_SETTLEMENT`,
  the clearing's `*mp = *mp - 8`, independence's loops over a whole plane), the generator writes by
  `seg_byte`, a load by `far_fread` into the pointer. And the hot reads are not the drawing's but the
  accessors', which can skip the address map anyway (below). So the planes are a projection as the
  tables are: **written at the sync points**, taken back where a test writes them by bytes, poisoned
  between sync points under the trap.
- **Built:** four native planes, each a native region of 64 KB (`s_plane_rows`, projection.cpp,
  registered by `mem_region_projected`): `seg_byte` reaches a region by its tag, and a far pointer's
  offset arithmetic, which wraps inside 64 KB, stays inside it. The DOS blocks the game allocates
  are their projection, at the same addresses; `g_plane0..3`, the ports' bits and `g_cur_p0/p1/p3`
  keep those addresses (`mem_far_of` stores a pointer into a projected region as its 1994 address,
  not the tag; `mem_normalized` records its form by that address, as before). **The projection
  follows the pointers**, not an allocation hook: `planes_rebase` reads `g_plane0..3` and
  `g_map_bytes` when `set_plane_ports` runs and at every sync point, and begins the projection when
  they are four DOS blocks the program owns (`dos_owned_block_bytes`: a block header of its own at
  each, offset 0, room for the plane, none overlapping), reading their bytes into the native planes;
  a bigger map's regions or the editor's planes leave it as it is. DOS freeing or resizing a
  projected block (`load_game_file` frees planes 0 to 2 when a load that allocated them fails)
  writes the planes back first (`projection_dos_block_changing`), and `port_load` drops them
  unwritten. The unit
  checks lay their planes by hand, 4,096 bytes apart and overlapping by 80 (tests/unit/emu.py), and
  own no DOS chain: their planes stay the 1 MB's, as before.
- **The address map** has a second window for the planes (`g_planes_lo`, `g_planes_span`, mem.h): the
  four blocks lie far above the data segment's tables, so one window over both would make every
  stored pointer between them pay the walk. Inside it `planes_native_at` finds the plane; the bytes
  between two blocks stay the 1 MB's, so `plan_move`'s reads of a block's slack and the next header
  read what they read in 1994, and plane 0's offsets past its end reach planes 1 and 3 natively.
- **The accessors skip the address map**, for every map: `plane_byte` (dgroup.h) keeps per plane a
  view, the native address its far pointer reaches and how many bytes lie there, made again when the
  pointer or the regions change (`planes_views_reset`), so a square costs a comparison of the
  pointer and one of the offset; an offset past the bytes (a square off the map, an index below 0)
  takes the original's 16-bit path through `mem_at`. A bigger map's planes (regions) and the
  original's (projected regions) take the same path: **one code path**, which the plan asked for.
- **The generator's port operations** take their segment through `mem_planes_redirect` once per
  call (`pixel_normalized` for the fills and blits, `hline`, `vline`), never per byte. Its slow path
  takes and returns values: the first build passed it the loops' own `seg` and `off` by address,
  and the compiler then kept every blit's counters in memory, reloaded at each byte `seg_byte`
  stored: units1000 cost 0.232 s a turn against 0.199 (`port_blit_xy` three times its samples).
- **The trap** poisons the four blocks with the tables (E5h) and checks them at each sync point.
  Proven both ways with a defect put in on purpose: `feature_set` also writing the byte into the
  1 MB stops the run ("map plane 1's projection (6b23:003b, square 59) was written by address
  between two sync points"); `map_get` reading the block parts from the original at checkpoint 0
  of ai_0x6c3d with the trap off (the stale projection: the rand() count) and at 6 of human_e with
  it; with the trap on, ai_0x6c3d's new world, generated on poison, never ends.
- **Rules tests** (tests/rules/test_projection.py): the four blocks the projection of native planes at
  checkpoints, two turns apart with the trap on; a byte written into a block read by the game and
  kept; a road built (`perform_orders_road`, through `feature_loc`'s pointer), a forest cleared
  (`perform_orders_clear`, through `map_loc`'s) and a colony founded natively, read back, in the
  projection after the call, the road drawn by the map view (`main_screen_draw`) and drawn the same
  when written into the 1 MB by bytes, then two turns played on the changed map; the planes saved,
  overwritten and loaded; a bigger map's planes with no projection. test_limits (the bigger maps,
  their planes by region), test_path_preview (the fog written through `site_loc`'s pointers), the
  editor's tests and golden-raised pass unchanged: `port_native_state` hashes the owned regions
  only, so the raised games' hashes held.
- **Cost** (`tools/bench_limits.py`, s a turn, three alternated runs, origin/main bdc927d against
  the branch, the machine shared): classic 0.003 x 3 / 0.003 x 3; units1000 0.203, 0.197, 0.200 /
  0.204, 0.206, 0.205; units3000 0.636, 0.634, 0.641 / 0.650, 0.645, 0.645; colonies300 0.015 x 3 /
  0.015, 0.015, 0.016; map228 0.005, 0.004, 0.003 / 0.004 x 3. A classic golden replay (ai_0x6c3d,
  wall, `golden.py check`, the trap on): 4.83, 4.81, 4.81 s / 4.93, 4.87, 4.83 s; its wide replay
  (`lockstep.py --wide 800x600`): 11.42, 11.12, 11.13 s / 11.28, 11.39, 11.18 s. About 1 to 2 per
  cent in the raised units games and the golden replay (profiles of units3000 show no
  function standing out), nothing in the wide view.

Nothing of step 8 remains. The 1 MB holds no game state's truth now but the computer's plans and the
data segment's other globals (the per-nation and per-region arrays, the computer's state, the
view): what stays forever, below, with the plans.

## Saves at each stage

- **No file format changes in any step.** The stream is written from the tables by name; a moved
  table writes the same bytes from its native rows. The chunks, their versions and their order
  stay; a Classic game's `.SVX` still joins into the original's `.SAV` byte for byte, which the
  gate compares.
- **An original `.SAV`** loads through `read_save_records` into the native rows, before and after
  every step (Load Game, and Import 1994 save: `svx_prefer_sav`). OpenCol writes only `.SVX`
  (decided 2026-10-19), so "loadable both ways" means: the original's saves load in OpenCol, and
  a Classic game's `.SVX` projects to a `.SAV` the original loads (the gate's join).
- **Rows past the classic length** stay in the same chunk (`UNIT` with 1,000 rows), as now.
- **OpenCol's own fields** are `STAT` chunks (side tables). `UEXT` and `WIDE` kept their chunks
  when step 5 and step 6 changed where their values live, so 0.5 and later saves load unchanged.
- **Wider rows**, if a feature ever needs them: the chunk's version goes up and its row size with
  it; a game whose values do not fit the 1994 bytes has no `.SAV` projection, and the join refuses
  it (a test tool only).

## What stays forever

- **The 1994 code's own runtime.** DGROUP has 640 named fields; the saved game writes about 45 of
  them. The rest are the view, the screens, the popups and menus, scratch, the C library. With
  the DOS blocks (pictures, fonts, ports, popups), the shadow stack (878 `DOS_LOCAL`s), the
  literals (879 sites) and the code pointers (14), they are what the 1994 code runs on, and the
  gate compares them, the screens pixel by pixel. Moving them would be rewriting the game, which the port does not do. Contributors do
  not need them: they have the API, side tables, canvases and OPENCOL.TXT.
- **The 16-bit arithmetic** of the 1994 code (wrap16). New code, outside `src/game`, is ordinary
  C++.
- **The rule tables** (unit types, buildings, fathers, terrain, goods; the terrain rows native
  since step 5, beside the units, projected like them; the unit types a `FixedTable` over the 1 MB
  since step 7, whose type 24 is the game record's first bytes): read from GAME.TXT into the
  1 MB at start, compared, read by name and through the API. A rule option changes a value, not
  where it lives.
- **The projection itself:** the tests and the original's saves need it. In the end state it is all
  the 1 MB holds of the game's state.

## Open questions

None: the three asked when the plan was written are decided above (5-7).

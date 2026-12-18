# Plan: past the DOS limits

The original runs in a DOS program's memory, and its limits are that memory's: 300 units, 48
colonies, 84 native settlements, 12 trade routes, a 58 x 72 map, all in a 64 KB data segment and
a 640 KB machine that is full during a game. OpenCol runs the game on a copy of that memory, which
is what lets the tests prove it plays exactly like the original. This plan lifts the limits one
by one, and keeps the proof.

## The limits, and what holds them

| Limit | Held by |
|---|---|
| 300 units (292 for the computer and the natives, 200 per European nation) | `g_units[300]` in the data segment; `create_unit`'s caps; the per-nation counters are bytes (`g_nation_unit_count`, `g_unit_tally`: 255 at most) |
| 48 colonies | `g_colonies[48]`; a 16-bit pointer to the current one (`g_cur_colony_rec`) |
| 84 native settlements | `g_settlements[84]`; `g_cur_settlement_rec`; a unit's home village is a signed byte (127) |
| 12 trade routes | `g_routes[12]`, in the far data segment; a far pointer to the current one |
| 58 x 72 map | coordinates are bytes, part of their range means "in Europe"; fixed 15 x 18 grids (docs/map-size-plan.md) |
| 10 saved games, 8.3 names | the save menu and DOS's names |

**For players (OPCOL-85):** the rule option `raised-limits` (docs/proposals/rule-options.md, 13)
raises the units' and colonies' limits to 2,000 units (1,000 a nation) and 100 colonies (50 a
nation), `g_limits_raised` in game_limits.cpp; on by default, and at 0 the game keeps the
original's. The saves
went `.SVX` on 2026-10-19, so the warning below no longer holds them back.

## The way: split tables

A table keeps its first entries where the original had them, at their 1994 address, and the
entries past the original's length live in the port's own memory:

    g_units[i]   i < 300: the data segment, as in 1994      i >= 300: native, OpenCol's

`g_units` is one macro (struct Dgroup), so it becomes an accessor with that rule, and the 1,670
places that use it do not change. (docs/memory-plan.md turned every growing table round since:
all its rows native, the original's entries a projection into the 1 MB written at the
checkpoints. The units were the last, in its step 5; no table is split now.) What this keeps:

- **The classic game is untouched.** With the original's limits nothing is ever written past
  entry 299: the memory, the saved games and the tests are the original's, byte for byte. The
  original's own reads past a table's end (`g_units[-1]`, which reads the bytes before the
  table) still read what they read.
- **The limits are named once and raised together, later.** Every limit is a value in one
  place (`src/port/game_limits.h`), today the original's, and every place in the code that knew one
  reads it there. Each table is made ready past it (split, its pointers, its indexes, its lists),
  and a table's room (how many it can hold) is separate from its limit. Raising the limits is
  then one change, made when every table is ready; nothing asks the player. Until then the rules
  tests raise them in a test run only (`port_set_limits`), to prove the code is ready.
- **A saved game** holds every entry. Since 2026-10-19 that is an `.SVX`
  (docs/proposals/svx-mpx.md): a table is one chunk with all its rows. While a game fits the
  original, the chunks join into the original's `.SAV` byte for byte, so the gate keeps its
  proof. Until `.SVX` lands, `write_table` writes the native rows after the original's in the
  `.SAV` itself. **The limits must not be raised for players while saves still go out that
  way:** such a file says version 0x0049, and the 1994 game (or OpenCol 0.5.1) would read its
  extra rows into the original's tables.

Per table, three things are checked before it is split:

1. **Pointers stored into it.** A far or near pointer the game keeps to an entry (the current
   colony, settlement, tribe, nation, route) cannot point into native memory. Such a pointer
   becomes a *table pointer*: the same 2 or 4 bytes, the original's address for an entry below
   the original's length, and an index the port decodes for an entry past it.
2. **Indexes stored narrowly.** A unit's home village in a signed byte cannot name settlement
   200; a per-nation count in a byte saturates at 255. Each is widened, through the record's
   native part, where the raised limit needs it.
3. **The table as a block.** `fread`/`fwrite` of the whole table (saving and loading), and any
   copy or loop by pointer, go through the accessor.

And one beyond the data: **the screens that list a table** (a report of every colony, the trade
route list) must page or scroll when the table outgrows the original's screen.

## The units first

The units table is the cleanest of all:

- **No pointer is stored into it**: only a field's address in passing (`swap(&g_units[a].link,
  ...)`), which any storage allows.
- **Every unit index is 16-bit**: the stacks' links, the selected unit, the plans.
- **It is read as a block in two places**: `save_game` and `load_game_file`.
- **The limit is written in four**: `create_unit` (292, 300, 200 per nation), the debug menu's
  "create unit", and `special_kill`'s `loser >= 300` guard.
- **One deliberate overrun**: `g_units[-1]`, which stays in the data segment.
- **Native since docs/memory-plan.md's step 5**: all 4,000 rows in the port's memory (`UnitTable`,
  a `NativeTable`, in `g_terrain_and_units` after the terrain rows, which moved with them), the
  original's 301 and the terrain rows projected into the data segment at the checkpoints;
  `g_units[-1]` reads the terrain rows' native copy through the address map.

Steps, each one gated:

1. **The split accessor** for `g_units`, with the original's 300 and no native entries used: the
   gate proves nothing changed.
2. **The limit named**: `g_limits.units` (300, the computer stopping 8 short), `units_per_nation`
   (200): the four places read it; saving and loading write and read every unit. A limit above
   its table's room is refused.
3. **Rules tests**: a test run with the units' limit raised to 1,000 creates past 300, deletes
   across the boundary (the table shifts down through it), saves and loads them back byte for
   byte, and plays on.
4. **The per-nation counters** (bytes, 255) are widened when the per-nation limit goes past 255;
   until then it stays at most 255.

## Trade routes (done: 512)

- **Raised for players to 100** (`ROUTES_PLAYER`, `port_open_routes`, game_limits.h): opencol sets
  it at its start, always, not a rule option. The tests' program and a recorded session keep the
  original's 12.

- The table was split: the original's 12 in the program's far data segment, room for 512 in the
  port's memory, reached by the game's far pointers through a native region. Since
  docs/memory-plan.md's step 3 it is **native**: all 512 rows in the port's memory (`RouteTable`, a
  `NativeTable` over `g_route_rows`), the original's 12 projected into the far data segment at the
  checkpoints.
- **The far pointers** the game keeps to the current route and stop (`g_cur_route_rec`,
  `g_cur_route_stop`, a pointer inside a route) are table pointers (`FarRecRef`, dgroup.h): for the
  original's 12 their 1994 seg:off, byte for byte, which reaches the row through the address map;
  past them segment FFEFh and the byte's distance from the 13th route (a segment the original never
  forms), which the type decodes itself. The routes no longer take a native region.
- **The route list** (`route_get`) did not scroll: past about 15 routes the popup is taller than
  the screen, the game's fatal error. Past the original's 12 it has pages of 10, with the game's
  "More" items, as the colonies' list (`ask_port`); with 12 or fewer it is the original's list.
- **The narrow index:** a unit keeps the route it follows in 4 bits of its `spec`
  (`get_unit_route`); the bits past them are in the unit's native fields (below), so a unit
  follows any of the 512.

## The units' native fields (done)

- `UnitExt` (src/port/tables.h): a native record beside each unit, at its index, for what the
  1994 record has no room for. Since docs/memory-plan.md's step 5 it is a side table
  (side_tables.h, `UNITEXT`) whose rows are the array `g_unit_ext`: it moves with the unit as every
  side table does (a row zeroed when a unit is created, the rows above a deleted unit shifted
  down: the side tables' hooks in `create_unit`, `make_fake_unit`, `make_fake_unit_2` and
  `delete_unit`), and is read from the save, or zeroed, when a game is loaded. Every field is 0 in
  the original's game. Its fields: a route's high bits (`route_hi`), a home's high byte
  (`home_hi`).
- **Saved, for now, in the OpenCol part** (`src/port/tables.cpp`): after the original's records,
  `OPENCOL\0`, a version and typed records (the units' native fields, record 1). Since the
  `.SVX` (docs/proposals/svx-mpx.md, src/port/svx.cpp) it lives only inside the stream between
  the game and an `.SVX`, never in a file: there these fields are the REQUIRED `UEXT` chunk, so a
  reader that does not know them refuses the save instead of losing the routes past 15. As a
  side table it keeps that record and chunk (`SIDE_OWN_RECORD`), not a `STAT` chunk, so the saves
  before and after step 5 are the same.

## A nation's units past 255 (done)

- `g_nation_unit_count` was a byte per nation, counted with `++` each turn (`collect_stats`): past
  255 it wrapped to 0, and the per-nation limit with it. It is wide (below).

## The counts and indexes kept in bytes (done)

- **Wide counts** (`Wide`, dgroup.h): a count the original kept in a byte stayed there (its low 8
  bits), with a high byte in the port's memory; its value is the byte, read as the original read
  it (unsigned or signed), plus 256 times the high byte. With the original's limits the high byte
  is always 0, so the classic game's bytes and arithmetic are the original's. Since
  docs/memory-plan.md's step 6 the 19 counts of the data segment are **one native value each**
  (`Count`, dgroup.h: an `int16_t`, the same value), whose low byte the data segment holds,
  written with every write (the 1994 code reads those bytes past its own arrays' ends); the
  records' fields (a unit's home, a nation's villages burned) stay `Wide`. The bytes a saved game
  holds have their high bytes in the OpenCol part (record 2: number, size, bytes per count), and
  in the REQUIRED `WIDE` chunk of `.SVX`, unchanged by step 6.
- **Which counts:** those the original's limits keep inside their byte and a raised limit takes
  past it. Units (at most 200 a nation): a nation's units, ships, armed ships, ships in transit,
  land units in Europe, free colonists, the units per region and per type, the specialists.
  Colonies (48): a nation's, a region's, the besieged and blockaded, those with room (a signed
  byte, 127). Settlements (84): a region's, a tribe's.
- **Not widened:** counts that pass their byte already in the original's game keep the
  original's arithmetic: a nation's or a tribe's population, cargo room, strength (stopped at
  255), the units the computer moves per region (`g_region_unit_tally`: past 255 in a 1717
  recording) and the goods its colonies want (`g_goods_wanted`, a signed byte up to 3 a colony).
- **A count taken below 0** wraps in its byte as the original's did (255): the high byte only
  extends a count upwards.
- **Proof:** the whole corpus replayed with a trace of every high byte written: none is set in
  the original's game.
- **Indexes:** a unit's home (the colony or village it belongs to: a signed byte, 127) is wide
  (`unit_home`, its high byte in the unit's native fields); the King's and the allies' invasion
  lists of colonies and the route the trade route list opens on (`g_last_route`, a signed byte)
  keep the original's bytes and the whole index beside them.

## Colonies (done: 1000)

- The table was split: the original's 48 in the data segment, room for 1,000 in the port's
  memory. Since docs/memory-plan.md's step 4 it is **native**: all 1,000 rows in the port's memory
  (`ColonyTable`, a `NativeTable` over the colonies' rows in `g_tribes_and_colonies`, right after
  the tribes' as in the data segment), the original's 48 projected into the data segment at
  DS:5D46 at the checkpoints.
- **The near pointer** to the current colony (`g_cur_colony_rec`, 16 bits in the data segment)
  is a table pointer (`NearRecRef`, dgroup.h): for the original's 48 it holds their 1994 offset, byte for
  byte, which reaches the row through the address map; past them it holds F000h + n (an offset
  the data segment's globals never reach), which the port decodes to the native entry. A colony's
  name offered as a popup's default (`g_dialog_default`) is the name's 1994 offset within the 48,
  reaching the row the same way, and past them a copy of its text (the string pool).
- Saving and loading write the original's block for the first 48, then the rest in the same
  202-byte records.
- **The room is 995**, not the table's 1,000: the original's menus and route stops number a
  colony by its index + 1 and keep 997-1001 for their own (the pages' "More", Europe as 999, a
  stop's deletion).
- **The screens:** the labour report counted per colony in 48 places (now the table's); the
  economy, liberty, military and ship reports page by themselves (17, 9, 9, 7 a page); the
  colonies' list (`ask_port`) pages by 10. The extended labour report shows 30 colonies, as the
  original's did. The per-nation limit (38) is checked only in the human's "build colony" order.
- **Ships on one square:** `cargo_check` kept one place per ship in 64 bytes (the original's
  units could overrun it too); past 64 the places are the port's.

## Settlements (done: 1000)

- The table was split as the colonies' were; since docs/memory-plan.md's step 1 it is **native**:
  all 1,000 rows in the port's memory (`SettlementTable`, a `NativeTable` over
  `g_game_and_settlements`, after the game record, the nations' texts and the order letters since
  docs/memory-plan.md's step 7), the original's 84 projected into the data segment at the
  checkpoints. The
  current settlement's near pointer (`g_cur_settlement_rec`) is a table pointer like the current
  colony's: the 1994 offset for the original's 84 (reaching the row through the address map),
  F000h + n past them.
- A brave's home village is the unit's wide home (above); a tribe's and a region's villages are
  wide counts; a nation's villages burned (a byte in its record, counted to 84 in the original's
  game) is wide (`villages_burned`, its high byte beside the nations' rows and in the OpenCol
  part; the record itself native since docs/memory-plan.md's step 7).
- Saving and loading: the units, colonies and settlements are one function over a split or
  native table (`write_table`, `read_table`): the original's block, then the rest in the same
  records.

## More than four European nations (not started)

A goal at some point (docs/memory-plan.md, decision 6). Since the memory plan's step 7 the nations'
records, their texts and the game record are native (`g_nation_rows`; the texts and the game record
in `g_game_and_settlements`; four nations, `NATIONS_CLASSIC`), the data segment holding the original's four as a
projection, so their rows can grow without the 1 MB. What still holds the four:

- the per-nation arrays of the data segment (48 globals are `[4]` arrays, a few of them not by
  nation: the counts, Europe's goods values, the computer's plans and strategies, its military
  power, the regions by nation, ...), each its own move or side table;
- the 181 uses of `NATION_EUROPEAN_COUNT` in `src/game`, and the code that takes a nation's index
  as 0-3 and a tribe's as 4-11 (`t + 4`), with a nation's relations `rel[12]` (four Europeans,
  then eight tribes) in its record;
- plane 2's owner nibble (4 bits: 16 owners, 12 taken) and a unit's nation nibble in its flags;
- the saved game: the original's records hold four nations, so more need their own chunk.

## The map (done: up to 228 x 228, 65,535 squares)

docs/map-size-plan.md, its steps 1-3 and the generator's scaling: the map's limits named here (a
new world of 58 x 72, 12,000 squares at most); a bigger map's planes, blocks and continent
labels in the port's memory; coordinates past 127; a bigger map's saved game with its own
version; the generator's land, hills, rivers and climate scaled to the map. The rules tests
start new worlds of 120 x 150 and 228 x 228 and play them. Since docs/memory-plan.md's step 8 the
original's map's planes are native too, the DOS blocks the game allocates their projection, so a
classic map and a bigger one are read through the same code (`plane_byte`, dgroup.h).

## Then
- **Raising the limits together**: the values in game_limits.h, and how a player chooses a
  bigger game (the rules plan's options, or a new-game choice).
- **`.SVX` first** (docs/proposals/svx-mpx.md): it must land before the limits are raised for
  players.
- **Saved games**: any number, named, browsed (the port's own menu, beside the original's ten
  slots, which stay), on `.SVX`.

## How the tests keep up

- The gate, unchanged, proves the Classic game at every step.
- **The classic check** (`OPENCOL_CLASSIC_CHECK`, src/port/mem.h): every path only a raised
  limit needs (a split table's entry past the original's, a wide count's high byte, a tagged
  near pointer, a native region, a bigger map, the limits' records in the OpenCol part) calls
  `classic_check` first, in its cold branch. The lockstep and golden replays set the switch, so
  the whole corpus proves the classic game never takes one; a change that sends it there stops
  the replay, naming the path. A new such path calls it too.
- **The time a turn takes** (`tools/bench_limits.py`): the seeded demo with a limit raised and
  filled (about 1,000 and 3,000 units, 300 colonies, a 228 x 228 map), five turns timed. Measure
  before raising a limit: the original answers many questions by scanning a whole table. Found so
  far: the units on a square (`top_unit_in_square` scanned every unit; now a square index kept as
  units move, `unit_first_at`, checked against the scan at every question by
  `OPENCOL_INDEX_CHECK` in the replays and the rules tests) and a file's name (each open listed
  the whole folder; the DOS layer now keeps the listings). A turn's time grows linearly with
  the units: 0.18 s at 800, 0.59 s at 2,600.
- Rules tests (tests/rules) prove each raised limit: entries past the original's length created,
  deleted, saved, loaded, and a game that plays on with them.
- The golden hashes (tests/golden) stay the Classic game's.
- **Raised games' own hashes** (`tests/golden/raised.py`): with no original to compare a raised
  game with, four seeded ones (1,500 units; 150 colonies and 20 routes; a 120 x 150 world with
  300 villages allowed; a 228 x 228 world) are hashed turn by turn, the original's memory and the
  port's own (`port_native_state`), with their saved game. The gate checks them on the clang build
  and with `--gcc` on GCC's: a change that alters a raised game shows, whichever compiler. After a
  change that alters them on purpose, `raised.py write`, and the reason in the commit.
- **Sanitized soak** (`tools/soak.py`, the gate's `--asan`): those games played on to turn 60 and
  the limits' rules tests, on a build with AddressSanitizer and UBSan (`OPENCOL_SANITIZE`), no
  report allowed. The original's memory is one array, so its deliberate overruns stay inside it;
  what the sanitizers watch is the port's own. Its first run found the game's `strcpy(p, p + 1)`
  (an overlapping copy: the game's strcpy and strcat now copy forward as MSC's did), a shift by
  -1 and an empty string's trim (both now as the original's 16-bit code computed them).

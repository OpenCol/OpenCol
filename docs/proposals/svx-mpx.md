# New save and map formats: .SVX and .MPX

**Verdict:** Worth doing, and now is the time to do it. Every decision is made (below). The limits work and the bigger-maps work (528d82d through a30ce33) built most of what `.SVX` needs:

- one place that reads and writes each table;
- count checks;
- state that lives outside the 1 MB and follows the tables;
- a typed "OpenCol part" of the saved game.

The same work also shows three problems that a chunked, versioned file solves:

- the save version now means "big map", not "format revision";
- a save with raised limits says it is a 1994 save, and would overrun the 1994 game's tables;
- the OpenCol part drops records it does not know without saying so.

None of these commits is in a release yet, so no player owns a file in either new form. Changing the format now leaves nothing to migrate.

This reverses an earlier decision. Today a Classic game writes the original's `.SAV` byte for byte (`docs/rules-plan.md`, `tables.cpp:102-103`). OpenCol will write only `.SVX` and `.MPX` (decided below). The proof does not have to suffer for it. For a game the original could hold, the `.SVX` chunks are the original's records in the original's order, so the gate can rebuild the exact `.SAV` from them and keep comparing byte for byte.

**Kind:** feature (file formats)
**Size:** M for `.SVX`, L for `.MPX`.
- `.SVX` was L in the first draft. Each existing table read and write becomes one chunk, and the OpenCol part's two records become chunks. The new code is the container, the gate's comparison and the menus.
- `.MPX` stays L. The map editor's tools for placing things are most of it, and the recent work did not touch the editor.

**Decided (Daniel, 2026-10-19):**
- OpenCol writes only `.SVX` and `.MPX`, Classic games included.
- There is no way back to `.SAV` or `.MP` for players: no export, in the game or beside it.
- The two stop-gaps in `.SAV` (version 0x0100 and the OpenCol part) are deleted before any release writes them, so no player ever owns such a file.
- The load menu shows a slot's `.SVX` over its `.SAV`, and "Import 1994 save..." lists every `.SAV`.
- One container for both files.
- Map authors place resources with a full per-square resource map.
- `INFO` text is plain ASCII for now.
- No compression.
- The AI's 705-byte block is one opaque chunk in version 1.
- `.MPX` is a full scenario format, not only a map.
- The gate may rebuild a `.SAV` from an `.SVX` with a test-only tool that is never shipped.
- Rumours are a full per-square map, like resources.
- A square's resource is its terrain's bonus or none.
- `.SVX` lands before the next release and before the limits are raised for players.
- A scenario reuses `.SVX`'s chunk definitions. It is a starting point with no turn history.
- A scenario has no goals: no victory conditions, no scripted events.
- A scenario locks nothing the player chooses.
- The map editor becomes the scenario editor straight away.
- `VILL` version 2 names a village's tribe by its number, 0-7 in the original's order, not by its adjective, which depends on the player's text files.
- The editor's tools are sketched before they are built: `docs/proposals/mpx-editor.md`.

*Revised 2026-10-19, after the limits and bigger-maps commits. The first draft was written against 79813d8.* I read the code and checked the decisive lines myself. Two survey passes (saves, maps) produced the rest. I did not build or run anything. Anything not checked is marked *unverified*.

## What is asked

1. **.SVX**, a saved game that can grow: more nations, more settings, more of everything the original's fixed records cannot hold.
2. **.MPX**, a map that holds more than terrain: resources placed by hand, and units. By extension also villages, start positions and rumours.
3. **Versioning** in both, so an OpenCol release knows what it can read and says so when it cannot.
4. **One-way compatibility.** OpenCol keeps loading `.SAV` and `.MP`. Once a game is loaded and played, OpenCol writes only `.SVX` and `.MPX`. The 1994 game will not load the new files, and that is accepted.

## How it works today

### The saved game (.SAV)

`write_save` (`src/game/start/game.cpp:196-312`) writes one stream of records. `read_save_records` (`:387-530`) reads them back in the same order.

| # | Record | Bytes | Written by |
|---|---|---|---|
| H | `"COLONIZE\0\x1a"`, version u16, `MapSize` {w, h} | 16 | `game.cpp:198-203` |
| 1 | `g_game` (GameState: year, season, difficulty, counts, flags, Founding Fathers) | 142 | `records.h:251-266` |
| 2 | `g_nation_text`, 4 x NationText (leader, country, `control`) | 208 | |
| 3 | `g_nation_views`, 4 x MapView | 24 | |
| 4 | colonies, `colony_count` x 202 | 202·C | `write_table` (`:210`) |
| 5 | units, `unit_count` x 28 | 28·U | `write_table` (`:212`) |
| 6 | `g_nations`, 4 x 316 | 1264 | |
| 7 | settlements, `settlement_count` x 18 | 18·S | `write_table` (`:216`) |
| 8 | `g_tribes`, 8 x 78 | 624 | |
| 9 | leader traits, 4 x 3 | 12 | |
| 10 | the AI's and statistics' tables (per-nation counts, region tables, ...) | 705 | the byte counts through `.bytes()` |
| 11 | cursor, zoom, map centre | 10 | |
| 12 | four map planes | 4·w·h | |
| 13 | blocks (coarse grids), sea and land | 2 x 270, or the map's own size | `g_coarse_grid_*.size()` |
| 14 | region farmland and size | 64 | |
| 15 | 4 unassigned bytes, `g_seed_base`, `g_scenery_seed` | 10 | |
| 16 | routes: the original's 12 x 74, then any past 12 | 888 + 74·(R−12) | `write_routes` (`:309`) |
| — | the OpenCol part, only when needed | | `opencol_part_write` (`:311`) |

A Classic save is 4507 + 202·C + 28·U + 18·S + 4·w·h bytes, about 24 KB on a 58 x 72 map (the oracle's saves measure 24,059 to 24,463 bytes).

**What the limits and bigger-maps work built** (`docs/limits-plan.md`, `docs/map-size-plan.md`):

- **Split tables.** Units, colonies, settlements and routes keep their first entries at their 1994 addresses. The entries past those live in the port's memory: units to 4,000, colonies to 1,000, settlements to 1,000, routes to 512 (`dgroup.h:1415, 1547, 1616, 2369`).
- **One read and one write per table.** `write_table` and `read_table` (`game.cpp:121-146`) write the original's record for the original's entries and then the entries past them, in the same place in the stream. `write_routes` and `read_routes` (`:148-174`) do the same for routes.
- **Counts are checked.** `read_table` refuses a count above the table's room (`count > Table::MAX`), and `read_routes` refuses more routes than its room. The original's loader checked no count.
- **The limits are named once**, in `src/port/game_limits.h`. They are the original's values. Only the rules tests raise them (`port_set_limits`, `port_set_map`). Nothing asks the player yet.
- **State outside the 1 MB.** `UnitExt` (`src/port/tables.h:12`) is a native record beside each unit. It follows the unit through creates and deletes. Its first field holds a route's bits past the 4 that the 1994 record has room for. Counts the original kept in a byte have a native high byte (`Wide`, `dgroup.h`; since docs/memory-plan.md's step 6 one native value each, `Count`, whose high bytes the `WIDE` chunk still holds).
- **The OpenCol part** (`src/port/tables.cpp:61-160`):

      "OPENCOL\0"  version u16 (1)  record count u16
      records: type u16  length u32  data
        1  the units' native fields: count u16, row size u16, rows
        2  the wide counts' high bytes: n, then (id u16, size u16, bytes) each

  A record type the reader does not know is skipped. The part is written only when the game holds something the original's records cannot (`tables.cpp:102-103`). A rules test pins this: `test_the_originals_game_saves_the_originals_file` (`tests/rules/test_limits.py:154`).
- **A big map's save.** A map wider than 60 or taller than 72 is saved with version 0x0100, and its blocks at its own size (`game.cpp:180-191, 199, 390`). The 1994 game refuses it as "not a valid save file".
- **`map-size-plan.md` dropped its "OCXT" trailer** in favour of the OpenCol part (`map-size-plan.md:22-24`). The two competing extensions of the first draft are now one, and that one is in the code.

### Three problems in today's save

1. **The version is a flag.** 0x0100 means "big map". The reader takes the block size from it (`game.cpp:390`) and refuses it on a map that is not big (`:188-191`). There is no number left to say "a newer layout", and every future change that the original must refuse has to invent another one.
2. **A raised-limit save says it is a 1994 save.** With more than 300 units or 48 colonies, `write_table` writes the extra rows inline, and the version stays 0x0049 unless the map is big (`:199`). The 1994 game, and OpenCol 0.5.1, would read `unit_count` units into a 301-entry table with no check. That overruns the data segment. Nobody can reach this today, because the limits are raised only in tests. It becomes real the day a player can raise them.
3. **Unknown records are dropped silently.** A reader that skips the OpenCol part's record 1 loses every route number past 15. A reader that skips record 2 counts every wide count modulo 256. Both keep playing a different game. The part also has no checksum, and the loader never checks that it reached the end of the file.

### Slots and folders

- **Names:** `save_name` builds `COLONYnn.SAV` (`main_menu.cpp:207-212`).
- **Menus:** the save menu offers slots 00-07, and the load menu 00-09. Both are fixed slots, not a directory listing.
- **Other writers:** the autosave writes 08 or 09 (`game_loop.cpp:70-76`), winning independence writes 10, and the debug demo writes 05.
- **Folders:** saves go to `SDL_GetPrefPath(NULL, "OpenCol")`, with the game folder as a read-only layer beneath it (`src/port/dos.cpp`).
- **Planned:** `limits-plan.md` plans "any number, named, browsed" saves, beside the original's ten slots, which stay.

### The map (.MP)

The editor writes it with `write_map_file` (`src/mapedit/core/mapfile.c:163-206`). The game reads it with `load_map_file` (`src/game/map/map_memory.cpp:139`):

    w (i16)  h (i16)  version (i16, must be 4)
    plane 0: terrain    w*h bytes   (terrain id, hills, mountains, rivers)
    plane 1: features   w*h bytes   (roads, plowed, depleted, ...)
    plane 2: continents w*h bytes   (region and owner nibbles)

There is no magic and no checksum. `AMER2.MP` is 12,534 bytes: 6 + 3 x 58 x 72. The format already holds any size. The game now loads maps up to 228 x 228 with a raised limit (`map_check`, `map_memory.cpp:80`). The editor is still limited to 12,000 squares.

What a new game on a loaded map does with the file (`build_map(1)`, `src/game/map/generate.cpp:256`):

- **It keeps only plane 0.** It renumbers the continents (`:695`) and clears the feature plane (`:696`). `map_init` sets every owner to nobody (`game.cpp:1183`). The editor never writes plane 1 anyway.
- **Resources and Lost City Rumours are not stored anywhere.** They are hashes of x, y and `g_scenery_seed` (`map.cpp:251-308`), and the seed is drawn fresh for every game, custom maps included (`generate.cpp:281`). A map author cannot choose them.
  - Resources: at most two squares in every 4 x 4 block, and the kind follows the terrain (`g_terrain_bonus`).
  - Rumours: at most one square per 4 x 4 block, never on water or arctic, and none on an owned square.
- **European start positions are computed.** Four rows at h/5 intervals, each at the western edge of the eastern sea lane (`generate.cpp:730-752`). The `@SCENARIO` positions in NAMES.TXT are read (`game.cpp:867-871`) and then overwritten.
- **Villages can already be placed**, through a companion file `NAME.MPP` (`settle.cpp:96-106`). It holds one section per tribe with `x, y` lines, and the first line is the capital. Each village is moved up to ±2 squares at random, and is dropped silently if it does not fit (`settle.cpp:140-195`).
- **Units cannot be placed.** Every nation gets the same starting ship, pioneer and soldier (`game.cpp:1205-1223`), and every village one brave (`settle.cpp:262-283`).

## The proposal

### One container for both files

`.SVX` and `.MPX` share one container: a short header followed by a list of chunks, close to PNG and RIFF in shape. One reader and writer (`src/port/ocf.{h,cpp}`, with a C interface for the editor's C code) and one Python tool (`tools/ocf.py`) serve both.

    magic      4 bytes   "OCSV" (.SVX) or "OCMP" (.MPX)
    guard      4 bytes   0D 0A 1A 0A   (catches text-mode and FTP damage, as PNG does)
    major      u16       the container's version: a reader refuses a higher major
    minor      u16       informational; adding chunks never changes it
    chunks ...
    "END "     length 0

    chunk:
      id       4 ASCII bytes
      length   u32       of the data only
      version  u16       this chunk's own layout version
      flags    u16       bit 0 REQUIRED, bit 1 KEEP (below); the rest 0
      data     length bytes
      crc32    u32       over id .. data

All integers are little-endian, as in the original's files. The OpenCol part's records already have a type and a length, and record 1 already has a count and a row size. The chunk adds a version, flags and a checksum.

**How versioning works.** The file carries three kinds of version, and each answers a different question:

| Version | Where | Answers | A reader that does not know it |
|---|---|---|---|
| Container `major` | header | "can I parse the chunks at all?" | refuses: "made by a newer OpenCol (x.y)" |
| Chunk `version` | every chunk | "do I know this chunk's layout?" | REQUIRED: refuses, naming the chunk and the writer. Otherwise: skips it. |
| Writer and features | INFO chunk | "who wrote this, and what does it need?" | shows it in the load menu and in the refusal |

- **REQUIRED** marks a chunk that changes how the game plays: rules, native unit fields, wide counts, a fifth nation. A reader that does not know it must not load the file, because it would play a different game without noticing. This is problem 3 above.
- **KEEP** marks a chunk that an older reader may copy unchanged when it saves the game again: metadata, an author's note, a replay index. A chunk whose data follows the game's tables (rows keyed by unit index) must not have KEEP, because its rows go stale once units move. Without KEEP, an unknown optional chunk is dropped on save, and the load menu says so.
- **INFO** lists features by name (`map:big`, `limits:units=1000`, `nations:5`). An older OpenCol can refuse with a reason a player understands ("needs bigger maps: OpenCol 0.6 or later") before it reads any game data.
- **No more version-as-flag.** A big map is a `PLAN` chunk with a big `w` and `h`. Raised limits are table chunks with big counts. The original's 0x0049 survives only inside `HEAD`, as the version a rebuilt `.SAV` carries (below).

The container itself should almost never change. Everything new is a new chunk, or a new version of an existing chunk.

**Safety:**

- Every count is checked against what the reader can hold. `read_table` does this already, and the chunk reader keeps it.
- Every chunk has a CRC. A damaged autosave is refused with a message instead of loading garbage.
- A save is written to a temporary file, then renamed, so a crash during an autosave never destroys the previous one.

### .SVX: the saved game

**Chunks for the original's records.** Each record above becomes one chunk, and its data is the original's bytes. Table chunks carry `count` and `row size` before the rows, and hold every row: the 1994 table's and the port's.

| Chunk | Record | Today's code it wraps |
|---|---|---|
| `HEAD` | H | the original's version (0x0049) and `MapSize` |
| `GAME` | 1 | GameState, 142 bytes |
| `NTXT` | 2 | count 4, row 52 |
| `VIEW` | 3 | count 4, row 6 |
| `COLO` | 4 | `write_table(g_colonies)`: count C, row 202 |
| `UNIT` | 5 | `write_table(g_units)`: count U, row 28 |
| `NATN` | 6 | count 4, row 316 |
| `SETL` | 7 | `write_table(g_settlements)`: count S, row 18 |
| `TRIB` | 8 | count 8, row 78 |
| `LEAD` | 9 | count 4, row 3 |
| `AIST` | 10 | 705 bytes, opaque in version 1 (decision 10) |
| `CURS` | 11 | 10 bytes |
| `PLAN` | 12 | plane count 4, w, h, the planes |
| `GRID` | 13 | block w, block h, the two grids (270 bytes each, or the big map's size) |
| `REGN` | 14 | 64 bytes |
| `SEED` | 15 | 10 bytes, the 4 garbage bytes included |
| `ROUT` | 16 | `write_routes`: count R (12 at least), row 74 |
| `UEXT` | OpenCol part, record 1 | REQUIRED: `g_unit_ext`, count U, its row size |
| `WIDE` | OpenCol part, record 2 | REQUIRED: the wide counts' high bytes, by id |

**The projection rule.** For a game the original can hold, joining these chunks' data in this order rebuilds the original's `.SAV` byte for byte. That means:

- no table past its 1994 length;
- no `UEXT` or `WIDE` row that is not zero;
- a map that fits the 15 x 18 blocks.

This is the only promise that ties `.SVX` to the 1994 format, and it is what keeps the proof. The gate does the join and compares the rebuilt `.SAV` with the oracle's, exactly as it compares `.SAV` files today. The join is a test tool only. It is not shipped and not offered to players (decided: no way back). It is a test-only tool (decision 12).

**OpenCol's own chunks:**

| Chunk | Flags | Holds |
|---|---|---|
| `INFO` | KEEP | writer ("OpenCol 0.6.0"), the lowest OpenCol that can read the file, features, the save's title, time saved; ASCII |
| `ORIG` | KEEP | the game's id, the OpenCol version that started it, where it came from (a new game on map X with its hash, or "imported from COLONY03.SAV" with its hash) |
| `RULE` | REQUIRED when an option that changes the simulation differs from the original | the game's rule options that differ, as (number u16, value i16, flags u16, name) entries (`rule-options.md`) |
| `LIMT` | REQUIRED when any differs from the original | the game's limits (`struct Limits`), so a loaded game keeps the limits it was started with |
| `STAT` | REQUIRED or not, as each side table declares | one chunk per future side table: name, table version, rows, row size (`state-plan.md`). `UEXT` is the first such table and gets its own id. |
| `MULT` | REQUIRED | hotseat: which nations are human, and the turn order (`hotseat.md`) |
| `THMB` | none (it goes stale once the game moves on) | the save browser's picture: the minimap of the whole map as the human knew it, w and h (u16, at most 128), the nation, its colours as RGB and a byte a square (`save-browser.md`, `src/port/save_browser.cpp`); written just before `INFO` |

**How it grows.** A table chunk holds the whole table, whatever its length. A 1,000-unit game is `UNIT` with count 1,000. A fifth nation is `NTXT` and `NATN` with count 5, a new chunk version and the REQUIRED flag. The split tables already keep the original's entries at their 1994 addresses and the rest native. That stays the port's business: the file describes the game, and the port fills its memory from the file.

**What does not go in.** The player's display and sound settings (screen size, UI scale, volumes) stay in OPENCOL.INI. `docs/volume-plan.md` decided that they are the player's choice, over loaded games too.

### .MPX: the map

| Chunk | Flags | Holds |
|---|---|---|
| `INFO` | KEEP | title, author, description, writer, features; ASCII |
| `HEAD` | REQUIRED | w, h (u16 each). The game already plays maps up to 228 x 228. |
| `TERR` | REQUIRED | plane 0, w·h bytes, the same bits as `.MP` |
| `FEAT` | KEEP | the `.MP`'s feature plane, as it was. A new game clears it (`generate.cpp:696`), and `IMPR` is what will place roads. Written only when a byte is set, so an `.MP` comes back byte for byte. |
| `CONT` | KEEP | the editor's continent plane. The game renumbers continents anyway (`generate.cpp:695`), so this is only a cache for the editor. Written only when a byte is set. |
| `RSRC` | REQUIRED | the resource map: one byte per square, w·h bytes, replacing the hash. 0 is none, 1 is the square's terrain bonus (`g_terrain_bonus`). |
| `RUMR` | REQUIRED | the rumour map: one byte per square, w·h bytes, replacing the hash. 0 is none, 1 is a rumour. |
| `STRT` | REQUIRED | a start square per nation, or "computed" for a nation not listed |
| `VILL` | REQUIRED | villages: tribe, x, y, capital, and "exact" or "jitter ±2" (what `.MPP` does today) |
| `UNIT` | REQUIRED | placed units: nation, type, x, y, role, and per nation "instead of" or "in addition to" the standard starting units |
| `IMPR` | REQUIRED | roads and plowed squares (plane 1's bits, which the game clears today) |

**Resources and rumours: full maps (decided).** `RSRC` says which squares have a resource, and `RUMR` which have a rumour. `resource_at` and `lost_city_at` read them instead of the hash whenever a map loaded them. Without them (any `.MP`, or an `.MPX` that has none) the code path is the original's: the hash, with a fresh seed each game.

- **The kind follows the terrain**, as in the original: a square has its terrain's bonus or nothing. Production, the display and the AI keep reading `g_terrain_bonus`, so this is no rule change.
- **A painted resource on a changed terrain.** If a forest with a resource is cleared, the square has the bonus of its new terrain, as the hash's squares do today.
- **A rumour is used up** as today, when a European unit gives the square an owner (`units.cpp:148`). `lost_city_at` keeps its checks for owned, water and arctic squares, so a stale rumour on such a square stays invisible.

- **The editor** can start a map's `RSRC` from the hash with a seed it shows, so an author never starts from an empty map. Its `resource_at` returns nothing today, because its seed is 0 (`src/mapedit/core/map.c:25-27`).
- **A saved game carries them.** `resource_at` and `lost_city_at` read them on every turn, so an `.SVX` started from such a map has its own `RSRC` and `RUMR` chunks.
- **Depletion** (`MAP1_DEPLETED`, `map.cpp:251-284`) stays a bit in the feature plane, as today: it changes during a game, and the resource map does not.

**`.MPX` is a scenario (decided).** Besides the map, an `.MPX` can hold colonies, the nations' and tribes' state (gold, Founding Fathers, relations, tax) and a start year. The chunks above are its map part.

- **The scenario part reuses `.SVX`'s chunks** (`GAME`, `NATN`, `NTXT`, `COLO`, `TRIB`, `SETL`, ...), with the same layouts and versions. There is one specification, and one reader for both files.
- **A scenario is a starting point.** It is started as a new game and has no turn history.
- **No goals.** A scenario has no victory conditions and no scripted events. It ends as any game ends.
- **It locks nothing.** The player still chooses the difficulty, the nation and the rule options at the start, as for any new game. A scenario's contents can still *need* something: 400 placed units need the units' limit raised. Such a need is a feature in `INFO`, and the game refuses the scenario with a reason when it cannot hold it. That is a requirement, not a lock.
- **The new game fills in the rest.** What the scenario leaves out (a nation with no colonies and no units, a tribe with no villages) comes from the original's new-game code, as today. Units and colonies are created with the game's own functions (`create_unit`, the founding code), so stack links, `UnitExt`, ownership of squares and the counts stay consistent. A scenario never copies raw records.

### Reading old files, writing new ones

| Action | Today | Proposed |
|---|---|---|
| Load `COLONYnn.SAV` | the loader above | the original's 0x0049 files only (the stop-gaps are deleted). `ORIG` records the import. |
| Save to slot nn | `COLONYnn.SAV` | `COLONYnn.SVX`. The `.SAV` is never overwritten or deleted. |
| Autosave (08, 09), independence (10), debug demo (05) | `.SAV` | `.SVX` |
| Load menu, slot nn | `COLONYnn.SAV` | `COLONYnn.SVX` if it exists, else `COLONYnn.SAV`, marked "(1994)". Plus "Import 1994 save..." listing every `*.SAV` (decision 4). |
| New game on a custom map | `choose_file("*.MP")` (`game.cpp:1381`) | lists `*.MPX` and `*.MP` |
| Editor: open | `*.MP` | `*.MPX` and `*.MP`. Opening `NAME.MP` also reads `NAME.MPP` into `VILL`. |
| Editor: save | `NAME.MP` | `NAME.MPX`. `NAME.MP` stays as it was. |
| The stock America map | `AMER2.MP` | read as today. It is the player's own copy and is never rewritten. |

Names stay 8.3 (`COLONY03.SVX`), so the game's own name handling and the DOS layer need no change. The browsed, named saves that `limits-plan.md` plans can come later on the same format.

The stop-gaps are deleted (decided). `.SVX` must therefore land before the next release, and before the limits are raised for players (decision 15).

### What changes for players

- **Gained:** raised limits, bigger maps, rule options, Portugal and hotseat arrive without another format change. Damaged saves are caught, and autosaves cannot be destroyed by a crash. The load menu can say why a save does not load. Map authors can place resources, rumours, villages, start positions and units, and their maps play the same way every time.
- **Lost:** an OpenCol save no longer moves back to the 1994 game under DOSBox, and an OpenCol map no longer opens in the 1994 editor. Today a Classic OpenCol save does both. Community save editors that read `.SAV` will not read `.SVX` until they add support. A published specification softens this. There is no export to `.SAV` (decided).
- **Unchanged:** every `.SAV` and `.MP` a player owns keeps loading.

## Balance

None. A file format changes no rule. A map with placed resources or units changes that map's game, which is the author's intent.

## Breaking changes

- **The earlier decision.** Three places say a Classic game writes the original's file, and each must change:
  - `rules-plan.md` ("A Classic game with no extra state writes no OpenCol part at all");
  - `limits-plan.md` ("a Classic game's save is the original's"), whose implementation is `tables.cpp:102-103`;
  - `map-size-plan.md`'s "write the oldest format that can hold the game".

  The analyse-issue skill's "Saves" checklist says the same and needs the same change. The projection rule keeps what these rules protected: the gate's byte-for-byte proof.
- **The gate and the tests:**
  - `keep_save` copies only names that end in `.SAV` (`dos.cpp`). It must also take `.SVX`.
  - `compare_saves` and `view_bytes` (`tools/lockstep.py`) must read the rebuilt `.SAV`.
  - The golden hashes (`tests/golden/*.json`, `"saves"`) hash the rebuilt `.SAV`, so every golden file stays valid.
  - The rules tests that read `.SAV` files:
    - `test_the_originals_game_saves_the_originals_file` (`test_limits.py:154`) becomes "the original's game projects to the original's file".
    - The test that loads and saves a big map again (`:617`) compares `.SVX` files.
    - `test_sound.py:68-78` saves through `save_game` and needs only the new name.
- **The oracle is unchanged.** DOSBox-X runs the original, which writes `.SAV`, and that is what the rebuilt file is compared with.
- **Test scenario files** are copied in as `COLONY%02d.SAV` (`lockstep.py`, `golden.py`, `ui_shots.py`). They keep working.
- **OPENCOL.INI:** no change.
- **Older OpenCol releases** never list `.SVX` in their menus, so they cannot misread one. This also closes problem 2 for good: a raised-limit game is never written as a 0x0049 file.

## Technical limits

- **The 1 MB is no longer the file's concern.** Split tables, native planes and native regions already hold what the 1994 memory cannot. `.SVX` carries whatever the port holds, up to each table's room (`*_MAX` in `dgroup.h`).
- **Byte coordinates.** The original's records hold x and y as bytes. Values from 0xE4 up mean Europe or at sea, so a map side is at most 228 (`MAP_SIDE_ROOM`, `game_limits.h`). `.MPX` coordinates are u16 so they need no new version later, and the game refuses what it cannot hold.
- **Units placed by a map** are made with `create_unit`, so the stack links, `UnitExt` and the counts stay consistent. A map never copies raw 28-byte records.
- **Villages placed exactly** skip `start_indians`' jitter (`settle.cpp:140-195`). Each still gets its brave and the silver check, from the same code (`:262-298`).
- **The editor is C** (`src/mapedit`, through `msc_runtime.c`). The container library needs a C interface, and the editor's file menu must list two extensions. The editor still has the original's 12,000-square limit, which `map-size-plan.md` plans to lift separately.

## What needs to be done

Each step is proven before the next. Steps 1 to 4 change nothing a player sees except the file extension. Done already, by the limits and bigger-maps work: one read and one write per table, count checks, `UnitExt` with its hooks, the wide counts, the typed OpenCol part, and the big map's planes and blocks.

0. **Decide** (below). Rewrite the save sections of `rules-plan.md`, `limits-plan.md`, `state-plan.md`, `map-size-plan.md`, `16-unit-colony-caps.md`, `portugal.md` §5, `hotseat.md` and the analyse-issue skill, so they all point at the container.
1. **The container** (done, 39fd510). `src/port/ocf.{h,cpp}` (with a C interface) and `tools/ocf.py` (`dump`, `check`, `to-sav`, `from-sav`). *S-M.*
   - `to-sav` and `from-sav` are for the tests only, and are not shipped (decision 12).
   - **Proof:** unit tests and a fuzz run. Truncated files, bad CRCs, huge counts, unknown REQUIRED chunks and unknown optional chunks are each refused or skipped as specified, and none of them crash.
2. **`.SVX` writing and reading** (done). *M.*
   - **How it was built: an envelope around the original's stream** (`src/port/svx.{h,cpp}`). The game still writes and reads its saved game as the original did, one stream of records through its `FILE`. Saving writes that stream to a scratch file, then cuts it into the `.SVX` chunks and renames the new file into the slot's place. Loading joins an `.SVX`'s chunks back into the stream in a scratch file, and the game reads that. Every call, local and random draw of the original's save and load stays as it was. That matters because the original's save writes 4 bytes of uninitialised stack (record 15), so a save or load that skipped the original's calls would leave different stack values, and a later save would differ. A rules test loads every byte of memory the same from an `.SVX` as from its `.SAV`.
   - **Names:** the game keeps naming its slots `COLONYnn.SAV` in its own memory, as the original did. The slot's file is `COLONYnn.SVX`, and a slot with no `.SVX` loads its `.SAV`.
   - **Proof:**
     - The gate, with `keep_save`, `compare_saves`, `view_bytes` and golden reading the rebuilt `.SAV`. Every recording is identical, and every save byte for byte.
     - Every oracle `.SAV` in `build/oracle` goes through `from-sav` then `to-sav` and comes back identical.
     - `test_limits.py`'s raised-limit and big-map games are saved and loaded back through `.SVX`. Saving a loaded `.SVX` again writes identical bytes.
3. **The stop-gaps out of the files** (done, with step 2). No file is ever written with version 0x0100 or the OpenCol part, and a `.SAV` holding either is not read as one: version 0x0100 is refused, and nothing after a `.SAV`'s routes is read, as the original reads nothing there. The two forms live on only inside the stream between the game's code and an `.SVX` (`svx_streaming`), where `UEXT`, `WIDE`, `PLAN` and `GRID` hand them over. Removing them from the stream too would mean the game's own loader reading chunks, which step 2's envelope avoids. That waits for the first table that has to leave the original's records (Portugal). *S.*
4. **The menus** (done). *S-M.*
   - **A refused slot says why, in every program:** "(DAMAGED)", "(NEWER OPENCOL)" or "(NOT A SAVED GAME)" in place of "(EMPTY)". Choosing it tells why, with the OpenCol that wrote it and what the file needs ("COLONY03.SVX was saved by OpenCol 0.9.0 (it needs: portugal). This OpenCol cannot load it."). No recording has such a file, so the gate's screens stay the original's.
   - **The player's program only** (`settings_offered`, as the main menu and Settings): a slot that loads a `.SAV` is marked "(1994)", and the load menu ends with "Import 1994 save...", a list of every `*.SAV`. The tests' program shows the original's load menu, which the recordings open and compare.
   - **`INFO`** comes last, not first: the features it names are known once the stream is cut, and readers skip it by its flag wherever it is. Lines `writer=OpenCol 0.6.0` and `features=limits,map:big`.
   - **`ORIG`** waits for the replays (`replay-plan.md`), which are what it is for.
   - **Proof:** `tests/rules/test_svx.py` (each refusal's words and sentence, the import, `INFO` written alike by both implementations), and the screens seen in the player's program.
5. **`RULE`, `LIMT`, `STAT` and `MULT`** as their features arrive (`rules-plan.md` steps 1 and 5, raising the limits for players, hotseat). *S each.*
   - **`RULE`** (done, 2026-10-21): the game's rule options that differ from the original's, record 6 of the stream's OpenCol part; REQUIRED when one changes the simulation, and an entry this build cannot play refuses the file by name (`rule:NAME` in `INFO`'s features). `docs/proposals/rule-options.md`.
6. **`.MPX` version 1** (done). `HEAD`, `TERR`, `FEAT`, `CONT`, `VILL`, `INFO` (`src/port/mpx.{h,cpp}`). *M.*
   - **Names, as for saves:** the editor and the game name a map `NAME.MP`, as the original did. The file is `NAME.MPX`, else the original's `NAME.MP` and `NAME.MPP`. Lists show a `.MPX` map as `NAME.MP`, once.
   - **The game:** when it reads `NAME.MP` or `NAME.MPP` and `NAME.MPX` is there, the DOS layer serves the `.MPX`'s bytes as those files, from memory (`dos.cpp`). The game's map loading, its `file_exists` probe and its village placing read what they always read, and nothing of the game's memory changes. An `.MPX` without villages hides a `.MPP` beside it.
   - **The editor** saves `NAME.MPX` (`src/mapedit/port/mpx_files.c`, through its own run-time), and opens either. Opening `NAME.MP` reads `NAME.MPP` too, and the villages go into the `.MPX`'s `VILL`. A new map has none.
   - **`VILL` version 1 is the `.MPP`'s text**, as the game reads it, one section per tribe named by its adjective. Placing villages exactly, by tribe number, is step 7's version 2, with the editor's village tool.
   - **Proof:** `tests/rules/test_mpx.py`. Both implementations cut the America map alike and join it back. The DOS layer serves the planes and the villages, hides a stale `.MPP`, lists each map once, and refuses an `.MPX` it cannot read. The game's own `load_map_file` and `start_indians`, each in a process of its own, leave every byte of memory the same from `TEST.MPX` as from `TEST.MP` and `TEST.MPP`, with all eight villages placed, and a different one from an `.MPX` with no villages (serving no villages fails it). The editor's file code, run through its own run-time in a small harness, saves an `.MPX` and reads it back, and reads a `.MP` with its `.MPP`.
7. **`.MPX` version 2:** `RSRC`, `RUMR`, `STRT`, exact villages, and the editor's tools for them: start the resource map from a seed, paint a square, place a village or a start square. *L.*
   - **The game's side** (done): `src/port/map_layers.{h,cpp}` holds a map's layers in the port's memory, loaded by `start_new_game` from the map's `.MPX` before `build_map`. `resource_at` and `lost_city_at` read a layer when the map has one, and the hash otherwise; the start rows take the map's squares; `start_indians` places `VILL` version 2's villages exactly (tribe 0-7, decided), each where a village can stand, with its brave and silver as before. A saved game carries the resources and rumours (the stream's OpenCol part, records 3 and 4: the `.SVX`'s `RSRC` and `RUMR`, INFO `features=map:layers`). A map without layers, and every game without a map, plays by the original's rules.
   - **The editor's side** (done): the Place menu, as sketched and decided in `docs/proposals/mpx-editor.md` (*As built* there), in OpenCol's copy of the editor (`src/mapedit/editor/layers.c`). The editor writes and reads the layers with `mpx_from_map` and `mpx_read_layers` (`src/port/mpx.h`), the game's reader too; `tests/rules/test_mpx.py` holds them to `tools/ocf.py` byte for byte.
   - **Proof:** rules tests: a placed resource produces, an empty square does not, a placed rumour can be explored. A map without `RSRC` gives the hash's resources.
8. **`.MPX` version 3:** `UNIT` and `IMPR`, with the editor's unit tool. *M.*
   - **Proof:** rules tests, and headless AI games on such a map that neither crash nor hang.
9. **`.MPX` as a scenario:** colonies (buildings, colonists, goods), the nations' and tribes' state and the start year, with the map editor becoming the scenario editor straight away (decided). It gets a colony tool, a nation panel (gold, tax, Founding Fathers, relations) and a tribe panel. *L*, the largest step.
   - **Proof:** rules tests: a placed colony produces and is listed in the nation's reports, the nation's gold and Founding Fathers hold at turn 1, a nation the scenario leaves out gets the standard start. Headless AI games on a scenario neither crash nor hang. A scenario started twice with the same seed gives the same `.SVX`.
10. **Publish the specification.** `docs/formats/svx.md` and `mpx.md`, and on the docs site beside the original's asset formats, so community tools can follow.

## Decisions

### Decided (Daniel, 2026-10-19)

1. **Write only `.SVX` and `.MPX`**, Classic games included. This reverses `rules-plan.md`, `limits-plan.md` and `map-size-plan.md`.
2. **No way back.** There is no export to `.SAV` or `.MP`, in the game or as a tool for players.
3. **Delete the stop-gaps.** Version 0x0100 and the OpenCol part go before any release writes them.
4. **The load menu:** a slot's `.SVX` over its `.SAV`, and "Import 1994 save..." listing every `.SAV`.
5. **The extensions** are `.SVX` and `.MPX`, as asked.
6. **One container** for both files, with different magics.
7. **Resources: a full resource map** per square, not a seed with overrides.
8. **`INFO` text is ASCII** for now.
9. **No compression.**
10. **The AI's 705 bytes** are one opaque chunk in version 1, split when a feature needs it.
11. **`.MPX` is a full scenario format.**

12. **A test-only join.** The gate rebuilds the original's `.SAV` from an `.SVX` and compares it with the oracle's. The tool is never shipped.
13. **Rumours are a full per-square map** (`RUMR`), like resources.
14. **A square's resource is its terrain's bonus or none.** No other kinds, so no rule change.
15. **The order.** `.SVX` lands before the next release and before the limits are raised for players. The raised-limit and big-map rules tests move to `.SVX`.
16. **One definition.** The scenario part of `.MPX` reuses `.SVX`'s chunks.
17. **A scenario is a starting point**, started as a new game, with no turn history.
18. **No goals.** No victory conditions and no scripted events.
19. **A scenario locks nothing.** The player chooses the difficulty, the nation and the options. A scenario that needs raised limits says so in `INFO`, and is refused where they cannot be had.
20. **The map editor becomes the scenario editor straight away.** No text-first stage.

### Open

None. The two questions below would help order the work.

## Questions for the proposer

- Which map features matter most to the map authors you know: resources, rumours, start positions, villages, units or colonies? This orders steps 7 to 9.
- Are there existing scenarios (from the community, or from the 1994 game's own "@SCENARIO" positions) that `.MPX` should be able to express? They would make good test cases for the scenario step.

## Related issues and prior art

- OpenCol: #16 raise the caps (its table work is done, see `limits-plan.md`), #21 map editor (done), #24 bigger maps (steps 1-5 done), #25 hotseat, #26 replays.
- **PNG** chunks: the critical/ancillary and safe-to-copy bits are the model for REQUIRED and KEEP.
- **RIFF/IFF**: the 4-character id plus length layout. 8SVX is itself an IFF file.
- **FreeCol** saves games and maps as versioned XML, and a map is a saved game with only the map in it (*unverified* in its current release).
- **Civilization IV: Colonization**'s WorldBuilder files are text, with sections for the map, units, cities and players, so map and scenario share one format (*unverified*).

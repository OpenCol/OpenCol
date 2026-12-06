# Plan: bigger maps

The original plays on one map size: 58 x 72 squares, 56 x 70 of them playable. This plan lets
OpenCol play larger maps. Players can generate one at a size they choose, or load one of the
community's larger maps. It also covers what happens to saved games.

Like the wide view (`docs/resolution-plan.md`), the classic size stays the contract. A bigger
map is an option on top of it. Every change this plan makes must leave a 58 x 72 game exactly
as it is today. The existing gate proves that: every recording stays identical and every save
stays byte-identical.

## Decided (2026-10-19)

- **The code is made ready; the limits are raised later, together** (docs/limits-plan.md). The
  map's limits are named with the tables' in `src/port/game_limits.h` (a new world's 58 x 72, the
  12,000 squares a map may have) and keep the original's values; nothing asks the player yet.
  The rules tests raise them for a run and prove the code.
- **A big map's planes live outside the 1 MB in native regions** (`mem_native_alloc`,
  src/port/mem.h), not canvases: a far pointer into a region, and the drawing code's
  `seg_byte`, reach them unchanged, so the planes' accessors, the generator's port operations,
  saving and loading need no branch of their own.
- **OpenCol's own data in a saved game goes in the OpenCol part** (docs/rules-plan.md) instead
  of an "OCXT" trailer. A big map's save still takes a new version, so the original refuses it
  cleanly. *Superseded the same day by docs/proposals/svx-mpx.md: saves become `.SVX` (below).*
- **A side is at most 228 squares, not 236:** the units on the voyages to and from Europe stand
  at x = y = 0xE4 + nation and 0xE8 + nation (measured on the recordings; the ship report names
  them), so the off-map markers start at 0xE4 (`UNIT_OFF_MAP_X`), not 0xEC. Below, "236" reads
  228; the catalog's maps with a side of 229-236 stay out with those over 236.
- The plan's 15 + 15 regions and its density scaling stand.

## Status (2026-10-19)

Done, each step proven by the gate on the classic game and by rules tests on bigger ones
(tests/rules/test_limits.py):
- Step 1: the map's limits named; a map past 12,000 squares has its planes in native regions,
  which the drawing code reaches too (its pointer normalisation and segment carries keep a
  region's tag); the map file saved and loaded.
- Coordinates: off the map is x >= 0xE4 (`UNIT_OFF_MAP_X`), the plans' bytes read through
  `map_coord`, the generator's bounds wide.
- The grids at the map's size (`BlockGrid`), the long search's queue, the village grid; a bigger
  map's saved game (version 0x0100, a stop-gap until `.SVX`) with its blocks.
- Continents past 23,616 squares, region sizes past 32,767 (saturated in `g_region_size`).
- Step 2's generator scaling (land, hills, rivers, the polar rows, the climate bands), exact at
  58 x 72; a new world of any size up to 228 x 228 is made, played (40 turns tested), saved and
  loaded byte for byte, the same for the same seed.
- The view and the minimap draw a bigger map unchanged.
- Since docs/memory-plan.md's step 8 (2026-10-23) every map's planes are native: a bigger map's
  in native regions as above, the original's map's in native regions whose projection is the four
  DOS blocks the game allocates (the lockstep compares those, at their addresses). The map's
  accessors read either through one path (`plane_byte`, dgroup.h).

Loaded maps (Daniel, 2026-10-20: a downloaded 80 x 160 map, 12,800 squares): the player's
program plays any map a map can be (`port_open_maps`, main.cpp), a custom map and its saved games;
the tests' program keeps the original's 12,000, as the recordings do. A new world stays 58 x 72.
Custom Scenario tells the player about a map past 228 a side before the game begins (the
original's error 9999 ended the program after the King's speech), and the loader refuses a map
larger than its planes. The map editor opens and saves the same maps: its planes, undo, layers
and Find Continents (32-bit region sizes) hold 228 x 228 (`src/mapedit/ORIGIN.md`). Proven by
tests/rules/test_limits.py (a new game on an 80 x 160 `.MP`, twenty turns, saved and loaded byte
for byte; the tests' program refusing it) and in the window on the downloaded map.

Open: the new-game choice itself (a new world's size stays the original's until raised
together), and the minimap's clamp on maps smaller than the original's.

## What the code shows

### The size is already data

- `g_map_size` (`MapSize { int16 w, h }`) is written in the header of every saved game and
  every `.MP` map file, before anything that depends on it.
- The four map planes (`g_plane0`..`g_plane3`, one byte per square, indexed `y * w + x`) are
  allocated from it (`allocate_map_memory`, `map/map_memory.cpp`).
- Nearly every whole-map loop, edge test (`on_map`, `move_rules.cpp`) and random square
  (`game_loop.cpp`, `generate.cpp`) uses `g_map_size`. So do the main view
  (`ComputeViewParameters`) and the map centre.
- The size of a random map is chosen in exactly one place: `start/game.cpp`, the new game
  (`g_map_size.w = 0x3a; g_map_size.h = 0x48`).

The planes hold these fields (`include/game/terrain.h`):

| Plane | Contents |
|---|---|
| 0 | terrain: id in bits 0-4, hills, river, mountains / major river |
| 1 | unit, settlement, depleted, road, claimed, west high seas (`MAP1_BIT5`), plowed |
| 2 | low nibble: region id; high nibble: owner (0-14, 15 none) |
| 3 | low nibble: site value; high nibble: one explored bit per European nation. Not in `.MP` files. |

### Where the size is fixed

These are the limits a growing map runs into, the most consequential first.

1. **Grids of 4 x 4 blocks, 15 x 18, with no bound check.** They cover squares x < 60, y < 72.
   - `g_coarse_grid_land`/`_sea` (`uint8_t[15][18]`) record which neighbouring blocks connect.
     - They are built by `compute_moves` (`map/map_blocks.cpp`), which has fixed loops
       `i < 15`, `j < 18`.
     - Long-distance pathing (`find_4`, `far_move` in `units/pathing.cpp`) searches them
       breadth-first, with `g_grid_depth[15][18]` and a 256-entry ring queue
       (`g_queue_x`/`_y`, `& 0xff`).
     - `find_4` indexes `[x >> 2][y >> 2]` unchecked. Past x = 60 it reads `g_view_x1` and
       `g_nations`. `far_move` writes `g_grid_depth` at those indexes, into the queues that
       follow it.
     - Both grids are saved in every game, 2 x 0x10e bytes.
   - `g_sketch`, the AI's occupancy sketch, is also `[15][0x12]`, indexed `[x >> 2][y >> 2]`
     unchecked. It is written at `ai/foreign.cpp:518, 685` and read at `:2199, 2482`.
   - Village placement (`natives/settle.cpp`) reuses `g_sketch` with 5 x 5 blocks. Its writes
     go out of bounds past 75 x 90, and its spread loop clamps to that corner.
2. **Coordinates are bytes, and part of the byte range means "off the map".**
   - These store x and y as `uint8_t`: `Unit.x/y/dest_x/dest_y`, `Colony.x/y`,
     `Settlement.x/y`, `Tribe` and `Nation.start_x/y`.
   - A unit in Europe has x = y = 0xEC + nation (`UNIT_EUROPE_X`). A unit sailing to or from
     Europe has 0xF4 + nation. `top_unit_in_square` matches squares by byte, so no real
     square may have a coordinate of 0xEC or more.
   - Some code tests "off the map" by the sign: `(int8_t)g_units[u].x < 0`
     (`units/units.cpp:761, 833`), and `(char)` compares in `ai/foreign.cpp`. A unit at
     x >= 128 counts as off the map there.
   - The AI's `Plan { int8_t x, y, ... }` (`g_plans`, `g_strategies`) goes negative above 127.
3. **The original refuses maps over 12,000 squares.** `map_check` sets `g_map_oversize`. The
   original's planes fit in 48 KB of DOS memory. The `0x2eb4`-byte "oversize" allocation and
   the window it implies (`view/terrain.cpp`) are never filled. They look like an unfinished
   streaming mode, and this plan does not use them.
4. **Continent numbering.**
   - `map_find_continents` (`map/continents.cpp`) keeps a 16-bit label per square in
     `g_work_buf` (80,000 bytes) at offset 0x8000. That leaves room for about 23,600
     squares.
   - Its label index is computed in 16-bit `int`, which goes negative above 32,767 squares.
   - The merge loop rescans every row above the current one, so it is slow on large maps.
5. **Region ids are 4 bits, and region 1 carries a rule.**
   - The id is plane2's low nibble, so there are at most 15 land regions and 15 sea regions.
     Further continents are merged into id 15, and the function reports the overflow.
   - The region tables are sized for 16 ids, and all of them are saved:
     - `g_region_size` and `g_region_farmland`;
     - `g_region_*` (16 bytes, or 4 nations x 16 ids);
     - `g_tribe_region` (8 tribes x 16 ids).
   - The generator adds islands until 15 land regions exist.
   - Sea region 1 is taken to be the open ocean that reaches Europe:
     - ships path only on `continent_at == 1` (`pathing.cpp`);
     - colony sites need a coast on it (`map_analysis.cpp`, `foreign.cpp`).
6. **Plane offsets are 16-bit.**
   - `allocate_map_memory` casts the area to `int16_t`, so a 50,000-square map allocates
     nothing.
   - `map_alloc` and `do_rivers` cast it to `uint16_t`.
   - `far_ptr` arithmetic and `port_pixel` wrap at 64 KB. A plane block starts at offset 0,
     so one plane holds at most 65,535 squares.
7. **The generator's amounts are absolute, not per square.**
   - The land target is `(c0 + c1 + 1) * 320` squares. The river target, the 0x320-per-step
     hill loop and the 40 arctic squares per polar row are fixed too.
   - **The climate bands are 4 rows wide around `h/2 + 8`.** Beyond about ±24 rows every
     square becomes tundra. On a 150-row map most of the land would be tundra.
   - The village search (`tries < 12000`, capital spacing `90 - tries/4`) was tuned for 58 x 72.
   - The edges scale with the map (`g_x_lo = 3`, `g_x_hi = w - 6`, the polar rows, the high
     seas from x = w - 1 inwards), and so does fertility (`h >> 2`). On a large map, start
     positions are spread over the height (`y = h/5 * (i+1)`).
8. **Record capacities are fixed in DGROUP:** 300 units, 48 colonies and 84 settlements. These
   limits do not depend on the map, but a big map reaches them sooner.
9. **A save of another size cannot load once the planes exist.** `load_game_file` allocates the
   planes only when none are allocated (`g_map_bytes == 0`). Otherwise a different area gives
   `LOADSIZE`, "does not match the current map size".
10. **The minimap is a 56 x 39 window** that scrolls over the map (`view/minimap.cpp`). Its
    clamp `[1, w - 57] x [1, h - 40]` is inverted on maps narrower than 58 or shorter than 41.
    The original has this bug too.
11. **Memory.** Everything lives in the 1 MB DOS image, with no UMB or XMS. This is an estimate
    from the program's size and its known allocations, not a measurement: about 200 KB is free
    when the map is allocated. That holds four planes of 120 x 150 (72 KB), but not of
    200 x 250 (200 KB). The debug popup's `far_mem_free()` can measure it.
12. **Other places that hold sizes or coordinates.**
    - **The map editor** (`src/mapedit`):
      - allocates 12,000-byte planes and a 12,000-byte undo buffer;
      - makes new maps at 58 x 72;
      - has a continent buffer of about 16,000 squares;
      - has the same minimap clamp.
    - **Companion files** give absolute coordinates: `TRIBE.TXT` or a custom map's `<map>P`
      villages, and the scenario's start positions.

Not limits:
- `g_routes` (colony indexes, not coordinates);
- the local search `g_near_depth` (a ±8 window);
- the radius-limited AI scans;
- the scenery hashes (`x >> 2`, `y >> 2`, any size).

`save_write_blocks`/`save_read_blocks` (`AMERICA.MOV`) are never called.

### The maps people already have

The community map catalog has 36 maps.
- 11 are the classic 58 x 72.
- 23 are other version-4 `.MP` maps, from 30 x 120 to 180 x 300. Two more files do not have
  a version-4 header.
- 8 of the 23 are over 12,000 squares, so the original refuses them.
- Most of the rest are taller than 72 rows. The original loads them, but its pathfinder and
  AI then read and write past their 15 x 18 grids.
- 14 are narrower than 58, so their minimap clamp is inverted.
- 4 have a side over 236: 58 x 261 twice, 68 x 256 and 180 x 300.
- The other 19 have both sides at most 236 and are at most 128 wide.

## The design

### Limits

The rest of the original's model stays as it is:
- byte coordinates below the off-map markers;
- one plane per 64 KB segment;
- 15 + 15 regions.

That gives these limits:
- **each side 3..236 squares, w * h <= 65,535.** That is 19 of the 23 non-classic maps.
- **up to 15 land and 15 sea regions.** On a big map, continents are bigger rather than
  more numerous.
- **the original's 300 units, 48 colonies and 84 settlements.**

Raising the region and record limits, or the 236-square side, changes record layouts and the
AI's tables. That is a later step (step 4), and it happens only if play on big maps shows the
limits hurt.

### Rule: identity at the classic size

Each generalisation below gives the original's values whenever the original's code covers
the map. At 58 x 72 that is a proof obligation, and the gate already discharges it.

- **Grid size.** `GW = max(15, (w + 3) / 4)`, `GH = max(18, (h + 3) / 4)`, and the same for the
  5 x 5 village grid. This is 15 x 18 for every map up to 60 x 72, including the smaller ones
  (`compute_moves` builds 15 x 18 there today).
- **"Off the map" tests.** The sign tests become `x >= 0xEC`. On a map up to 128 wide, which
  includes every map whose grids are 15 x 18, a real square's x is below 128, so both tests
  give the same answers there.
- **Scaling the generator.** `count * cells / 4176` in 32-bit arithmetic, and climate bands of
  `4 * h / 72` rows. Both are exact at 58 x 72. Any random draw they add or remove happens
  only on another size.
- **Memory.** A map up to 12,000 squares keeps its planes, grids and labels exactly where the
  original puts them. Only a larger map uses the new storage.

### Step 1: load and play any map within the limits

- **`map_check`:** the cap becomes 65,535 squares and each side 3..236, refused otherwise with
  the original's error. This changes nothing for classic games.
- **Coordinates:**
  - the sign tests in `units.cpp` and `foreign.cpp` test the marker range instead;
  - `Plan`'s x and y are read as `uint8_t`. The record layout is unchanged, so this is
    identical below 128.
- **The grids at GW x GH.** Up to 60 x 72 they stay the original's DGROUP arrays. Above that,
  the coarse grids, `g_grid_depth`, `g_sketch` and the village grid become native arrays.
  - The BFS queue holds GW x GH entries.
  - `find_4`, `far_move`, `foreign.cpp` and `settle.cpp` take their bounds from GW/GH
    instead of 15/18.
  - The unchecked indexes get bound checks, which never fire on a classic map.
- **Planes as canvases.** A map over 12,000 squares gets its four planes outside the 1 MB, the
  way the wide view's screens do. Each plane is a `Canvas` named by an ordinary `DosPort`
  whose bits are a tag (`port/canvas.h`).
  - The generator reaches the planes through port operations (`buffer_get`/`put`,
    `port_fill`, `fill_rect`, `frame_rect`), and the canvas layer already has flat versions
    of all of them.
  - Everything else goes through the accessors in `map/map.cpp`, the save and load functions,
    `view/terrain.cpp` and the minimap. Those learn one branch: a tagged plane is indexed
    natively.
  - `OPENCOL_CANVAS_TRAP=1` finds any use that addresses a plane by its segment, the first
    time it runs.
  - Planes in DOS memory up to about 18,000 squares would also work, if the free-memory
    measurement allows. Canvases are proposed because they have no ceiling below 65,535 and
    leave the original's allocation order alone.
- **Index arithmetic:**
  - square indexes and sizes are 32-bit (the same values below 32,768);
  - over 23,000 squares the continent labels go in a native buffer, not at
    `g_work_buf + 0x8000`.
- **Loading another size:** OpenCol frees and reallocates the planes when a save names a
  different area. The original gives `LOADSIZE` here. OpenCol behaves the same when the size
  is equal, which is every classic recording.
- **Minimap:** the clamp handles a map narrower than 58 or shorter than 41.
  - This is drawing and click mapping only. But the wide view showed that the display can
    reach the rules (the sidebar sorts stacks), so the change gets the wide view's
    treatment: the full lockstep must stay identical.
  - A classic map never takes the new branch.
- **`.MP` files:** their format already holds any size, so they need no change. The 1994 game
  keeps refusing what it cannot hold (error 9999).

### Step 2: choose the size of a new game

- A new-game option, plus `--map WxH` for the tests. The default is 58 x 72, and so is every
  recording.
- The generator scales by area:
  - the land target, the rivers, the hill passes and the polar arctic squares;
  - the village search and its spacing.
  - Climate bands scale by height.
  - The 15-region target stays. Native settlements stay within the 84 cap. With 8 tribes,
    that cap is what bounds a huge map's native population.
- The open ocean must stay one sea region (region 1). The generator already joins the high
  seas from the east edge. On a big map that rule is checked after generation, and the map
  is rejected and regenerated if it fails.
- The map editor gets the same limits: planes sized to the map, an undo buffer of w * h, new
  maps at a chosen size, and the native continent buffer.

### Step 3: saved games (below)

### Step 4, later and only if needed

This step covers more than 15 regions, more than 300 units / 48 colonies / 84 settlements,
and sides over 236. It moves these out of DGROUP and widens them:
- the records' coordinates, with new off-map markers;
- the region nibble and the AI's region tables.

Each of these changes the save sections in a way only an OpenCol save can carry (see below).

## Saved games and compatibility

**Decided (Daniel, 2026-10-19): docs/proposals/svx-mpx.md.** OpenCol writes only `.SVX`, a
chunked file, Classic games included. A big map is a `PLAN` chunk with its own w and h, and a
`GRID` chunk at the map's block size. No save version marks it. The rule this section first
gave ("write the oldest format that can hold the game") and the "OCXT" trailer are withdrawn.
Version 0x0100 (`SAVE_VERSION_BIG`, start/game.cpp) lives on only inside the stream between the
game and an `.SVX` (src/port/svx.cpp): no file is written with it, and a `.SAV` of it is refused.

What stays:
- **1994 saves load in OpenCol unchanged, forever.** Version 0x0049 takes the original's code
  path. The original's own saves of a taller map keep their 270 bytes of blocks, which OpenCol
  builds again for the map (`compute_moves`).
- **The gate keeps comparing saves byte for byte.** For a game the original can hold, the
  `.SVX` chunks join into the original's `.SAV`, and that join is compared with the oracle's
  saves (a test-only tool).
- **No converter down.** A big map's game has no `.SAV` form, and no `.SVX` is converted back
  (decided: no way back).
- `g_sketch` is not saved: the AI clears and rebuilds it (`foreign.cpp:455`). The 5 x 5 village
  grid is only used at generation. So the coarse grids are the only grids in the format.

### Tools that read saves and maps

- **Save editors** read `.SVX` from its published specification (docs/proposals/svx-mpx.md,
  step 10).
- **`coldos map-preview`** reads `.MP` files and the planes, so it needs only the size limits.
  `.MPX` maps carry the same terrain plane in their `TERR` chunk.

## Proofs

- **Classic, unchanged:** the full gate. Every AI and human recording must be identical at
  every checkpoint, in the classic and the wide view, and every save byte-identical.
- **The 15 x 18 envelope:** a lockstep recording on the catalog's 48 x 48 map. It proves that
  version 0x0049 is right for small maps, that the grid formula and the minimap change keep
  the original's behaviour there, and that the original really handles such a map.
- **Big maps have no oracle,** so they get their own checks:
  - a headless AI game on a generated 120 x 150 map and on each catalog map that fits, for
    N turns, with `OPENCOL_CANVAS_TRAP=1` and ASan;
  - determinism: the same seed twice gives the same saves;
  - a round trip: load each autosave and save it again, and the bytes must be equal;
  - no new bound check fires;
  - no continent overflow is reported unless the map really has more than 15 land regions;
  - the open ocean is region 1.
- **The 1994 game never loads a big map's game:** it is saved only as `.SVX`, which the
  original's menus do not list.

## Decisions for the maintainer

1. **The 236-square side.** It keeps four catalog maps out (58 x 261 twice, 68 x 256,
   180 x 300). Widening coordinates is step 4's size of work.
2. **Fifteen regions on big maps.** The plan keeps the limit and generates bigger continents.
   The alternative is to widen the regions now (step 4).
3. **Generator scaling.** The plan scales to the same density of land and natives as classic.
   The alternative is to keep the classic amounts of land on a wider ocean, as an "Atlantic"
   variant.
4. **The version number and the message** for a save from a newer OpenCol. *Decided
   2026-10-19: no save version marks a big map; `.SVX`'s container and its `INFO` chunk say
   who wrote a file and what it needs (docs/proposals/svx-mpx.md).*
5. **Fixing the original's bugs on the maps it loads.** On tall maps the grids run out of
   bounds, and on narrow maps the minimap clamp is inverted. OpenCol fixes both. A
   40 x 100 game in OpenCol then plays differently from the same game in the 1994 game, which
   was reading past its arrays.

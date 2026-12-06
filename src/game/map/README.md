# map: the New World's map, its making and its exploring

The map is four byte planes the size of the map (58 x 72 squares in a new game): plane 0 the terrain (the terrain type, hills or mountains, a river and its size), plane 1 the features (a unit, a colony or village, a road, ploughing, a depleted resource, the Pacific), plane 2 the region (land or water body) in the low nibble and the nation that holds the square in the high nibble, plane 3 the computer's site values in the low nibble and, in the high nibble, which European nations have seen the square. This folder allocates the planes, loads a map file (the map of America), makes a New World for a new game, numbers its continents and oceans, builds the coarse movement grid the pathfinder uses, and answers every question about a square (`terrain_at`, `is_colony`, `owner_of`, `resource_at`, ...). In play it does two things: a unit's move reveals the squares around it (`explore_square`), and a unit entering a Lost City Rumour gets its outcome (`lost_city_exploration`).

A new game runs, in start's `start_new_game`: `map_startup` (the planes), `load_map_file` for America, `build_map` (the New World, or the borders and features of a loaded map), then `compute_moves` and `map_analysis`. Start from `build_map` for the world, `map_get`/`feature_get`/`terrain_at` for reading a square, `explore_square` for what a unit sees, and `lost_city_exploration` for the rumours.

## Files

- `map.cpp`: the planes' readers and writers, the square tests (unit, colony, village, hostile), resources and rumours by their hash (root_037f).
- `terrain.cpp`: a square's terrain type from its plane-0 byte (root_03e4).
- `geometry.cpp`: clamp, swap, distances and adjacent bearings (root_024c).
- `continents.cpp`: numbering the continents and oceans into plane 2 (ovl20_63880).
- `generate.cpp`: making a New World: land, hills, climate, forests, rivers, the Arctic, the sea lanes, the nations' start squares (ovl20_64154); also the map editor's Generate random map. build_map's New World block is its own function, `generate_new_world`, which a generator chosen through src/port/mapgen.h can replace. `MAPGEN/classic/generator.lua` is the same block in Lua, proven the same (tests/rules/test_mapgen_lua.py): change one, change the other.
- `exploration.cpp`: revealing squares to a nation, de Coronado's sight of colonies (root_03f1).
- `lost_city.cpp`: the Lost City Rumours (ovl18_61454).
- `map_analysis.cpp`: each land square's value as a colony site, for the computer players (ovl20_63f3c).
- `map_blocks.cpp`: the coarse movement grid of 4 x 4 blocks, and each continent's size and farmland (ovl20_63bd8).
- `map_memory.cpp`: allocating the planes, reading and writing map files (ovl25_70fa0).
- `map.h`: the declarations of the functions the folder defines, and the squares' accessors.

## Main data

- `g_plane0`, `g_plane1`, `g_plane2`, `g_plane3` (far pointers, dgroup.h): the four planes; allocated by `allocate_map_memory`, written all over this folder and by units, colony, natives and combat through `feature_set`, `owner_set` and `site_loc`. The planes' bytes are native (docs/memory-plan.md, step 8): a bigger map's in native regions, the original's map's in native regions whose projection is the DOS blocks these pointers keep (src/port/projection.h); the accessors in map.cpp read a square through `plane_byte` (dgroup.h), and `set_plane_ports` tells the projection where the blocks are (`planes_rebase`).
- `g_plane0_port` .. `g_plane3_port` (`DosPort`): the same planes as bitmaps, so the generator reads and writes them with gfx's `buffer_get`/`buffer_put`/`fill_rect`; set by `set_plane_ports`.
- `g_map_size` (`MapSize`), `g_map_cells`: the map's width, height and squares; written here and by start (a new game's size), read everywhere.
- `g_map_load_error`, `g_map_version`, `g_map_oversize`: the map file's error code, version, and whether the map is too big; written by `map_check`, `map_startup`, `load_map_file`, `save_map_file`.
- `g_scenery_seed`: the seed of the resource and rumour hashes; written by `build_map` (and kept in the saved game), read by `resource_at` and `lost_city_at`.
- `g_region_size` (`int16_t[16]`): each land region's squares; written by `map_find_continents` and again by `compute_moves`, read by ai.
- `g_region_farmland` (`int16_t[16]`): each continent's farmable squares; written by `compute_moves`, read by ai.
- `g_coarse_grid_land`, `g_coarse_grid_sea` (`uint8_t[15][18]`): which neighbouring 4 x 4 blocks a land or sea unit reaches; written by `compute_moves`, read by units' pathfinding.
- `g_land_count`, `g_x_lo`, `g_x_hi`, `g_y_lo`, `g_y_hi`: the generator's land count and the box the land is raised in; written by `build_map`.
- `g_rumours_seen`, `g_treasures_found`: how many rumours were entered and treasures found; written by `lost_city_exploration`, they gate its outcomes.
- `g_hint6_shown`: whether the Pacific's woodcut was shown; written by `explore_around_square`.
- `g_custom_choice`: the custom New World's choices (land mass, land form, temperature, climate, and a fifth that sets the length of the hills pass); read here, written by start's setup screens (and by `map_generate_for_editor`).

## Functions

### The planes and the squares (map.cpp)
- `on_map`: whether a square is inside the map's playable area (not the outer border).
- `near_enough`: whether an offset is near, by one of four measures, each wider: 1 a side neighbour, 2 any of the eight, 3 also two squares in a straight line, 4 any offset with one side under 2.
- `on_screen`: whether a square is in the map view.
- `map_loc`, `map_get`: a square's terrain byte (plane 0), its address or its value.
- `feature_loc`, `feature_get`, `feature_set`: a square's feature bits (plane 1): address, value, set or clear a mask.
- `continent_loc`, `continent_get`: a square's plane-2 byte, its address or its value.
- `continent_at`, `continent_set`: a square's region number (the low nibble).
- `owner_of`, `owner_set`: the nation held in the high nibble (-1 for none); setting a European nation on a village's square shows a debug popup and calls `fatal_error`.
- `land_region_at`: the continent of a land square, -1 for water or off the map.
- `site_loc`, `site_get`: a square's plane-3 byte (site value and the nations that have seen it).
- `is_unit`: the nation of the units on a square, -1 for none.
- `is_colony`, `is_village`, `is_city`: the nation of a colony, of a village (natives' nations are 4 and up), or of either, on a square; -1 for none.
- `is_anything`: a settlement's nation, else a unit's, else -1.
- `is_hostile`: the other European nation recorded on a road or ploughed square, when `me`'s relation to it has the 0x40 bit; else -1.
- `resource_at`: the square's special resource (fish, ore, ...) from the scenery hash or the map's own placement, -1 for none (always on a village's square); a depleted one is gone, or turned into another for one kind.
- `lost_city_at`: whether a Lost City Rumour lies on the square, from the scenery hash or the map's own placement; none on water, Arctic or held squares.
- `frame_terrain`: the terrain number drawn for a square under the map's frame mode (mode 2 shows both forest bands as the first, mode 3 shows forests as their open land).

### Terrain (terrain.cpp)
- `terrain_type`: the terrain type of a plane-0 byte, hills and mountains included.
- `terrain_at`: the terrain type at a square, ocean off the map.
- `terrain_is_ocean`: whether a square is ocean or sea lane.
- `terrain_8_to_23`: whether a square is forested.

### Geometry (geometry.cpp)
- `minimax`: clamps a value between two bounds.
- `swap`: swaps two ints.
- `xy_dist`, `map_dist`: the game's distance (the longer side plus half the shorter), from an offset or two squares.
- `xy_dist_max`, `map_dist_max`: the longer side of an offset or between two squares.
- `bearing_adjacent`: whether two of the eight directions are next to each other.

### Continents (continents.cpp)
- `map_find_continents`: numbers the oceans and then the land masses into plane 2 (15 regions at most each; the rest share 15), fills `g_region_size` with the land masses' sizes; returns a bit per kind that overflowed. It works in the loading pool's memory and reloads the pool's icon sheets after (`pool_setup`).

### Making the New World (generate.cpp)
- `generate_per_area`, `generate_per_width`: the generator's amounts, set for 58 x 72, scaled to the map's squares or width (exact at 58 x 72); for a generator through mapgen.h.
- `build_map`: (start here) makes the whole New World for a new game (land, hills and mountains, climate bands, forests, rivers, the Arctic rows, the sea lanes and the coast), or for a loaded map only its borders; then numbers the continents, marks the Pacific, hides fish far from land, and places the four nations' start squares on the east edge (the human's in one of the middle two on a new map).
- `elevate`: raises one land mass (a blob, or with `pick_land` one to three islands from a water square) on the scratch plane (plane 3) and adds it to the height counts in plane 1.
- `blob`, `blob2`: a random walk that raises land; `blob2`, for the highest land form choice, also raises the diagonal squares now and then.
- `island`: a short random walk that raises a small island.
- `bloop`: raises one square and its east and south neighbours on the scratch plane.
- `ocean`: turns a square into ocean unless a diagonal neighbour already is (a lake from a mountain); returns 1 when it did.
- `do_rivers`: draws rivers from random inland heads to the sea or another river, some major, and grows forest around their heads; the number depends on the land mass and climate choices.
- `generate_new_world`: build_map(0)'s block, the New World's making, taken out of build_map as it was (OpenCol): the land, the climate, the hills, the forests, the rivers, the Arctic and the sea lanes; build_map's DOS_LOCAL x is passed in, so the block keeps the original's stack. build_map calls it through `mapgen_new_world` (src/port/mapgen.h), which runs it, or the generator chosen in its place.
- `build_map_block`: the tests': build_map(0)'s block alone, by the generator chosen, on build_map's DOS_LOCALs, so the memory can be compared where the block ends (tests/rules/test_mapgen.py).
- `map_generate_for_editor`: OpenCol's: the map editor's Generate random map, runs `build_map` quietly with the editor's four choices and copies the terrain and region planes out.

### Exploring (exploration.cpp)
- `explore_square`: (start here) reveals the squares a unit sees from where it stands: radius 1, 2 for a galleon, privateer or frigate and (with de Soto) for land units, one more for scouts.
- `explore_area`: reveals a unit's surroundings with a given radius.
- `explore_around_square`: reveals the squares around a square to a European nation: the inner ring always, the outer ones only on the same continent (or, for a ship, only water); shows the Pacific's woodcut the first time a human sees it.
- `explore_map_square`: reveals one square to a nation: marks it seen, records the nation as holder of an unheld square without a rumour, spots the units there (on an outer square only a European's) and the colony.
- `coronado_colony`: reveals the 11 x 11 squares around a colony to a nation and marks every colony there as known to it (colony and politics call it, for de Coronado).

### Lost City Rumours (lost_city.cpp)
- `lost_city_exploration`: (start here) a unit entering a rumour: rolls the outcome (the Fountain of Youth, a treasure train, gold, a burial mound, an angered tribe, a free colonist, nothing, or the unit lost), with scouts, seasoned scouts and de Soto shifting the odds; tells a human player, plays the music, pays the gold.

### The computer's map (map_analysis.cpp, map_blocks.cpp)
- `map_analysis`: scores every land square as a colony site from the 21 squares around it (resources, terrain, rivers, coast), halved away from the main ocean or on hills, zero on mountains; stores 0 to 15 in plane 3.
- `compute_moves`: builds the coarse grids (which neighbouring 4 x 4 blocks a land unit, or a ship on the main ocean, reaches in fewer than 8 steps, by units' `move_dist`), then counts each continent's squares and farmland.
- `get_valid_square_2`: finds in a 2 x 2 square a land square, or a water square of the main ocean (region 1); returns its region, -1 when no square of the kind is there.
- `save_write_blocks`, `save_read_blocks`: write or read the coarse grids and the farmland counts to a file; nothing in the port calls them.

### Memory and map files (map_memory.cpp)
- `map_startup`: sizes the planes (from the map file's header when there is one, else 120 x 75, unless a new game set no map file) and allocates them.
- `allocate_map_memory`: allocates the four planes and sets the map view's size (OpenCol: outside the 1 MB for a map past the original's size).
- `set_plane_ports`: points the four plane bitmaps at the planes.
- `map_check`: whether the map's size fits; sets `g_map_oversize` and the error code when not.
- `load_map_file`, `save_map_file`: read or write a map file (size, version, planes 0 to 2); only the tests call `save_map_file`.
- `map_alloc`: sets a map's size, fills plane 0 with ocean and clears planes 1 and 2; only the tests call it.
- `map_return_one`: returns 1; nothing calls it.

### Accessors (map.h)
- `road_at`: a square's road bits: its road, or its settlement (a colony or a village is a road too); zero when it has neither.

## Careful here

- A generator in place of the original's block (src/port/mapgen.h) replaces `generate_new_world` and nothing else: the scenery seed's draw before it and everything after it (the frame, the continents, the Pacific to w/2, the start slots drawn as on a New World) stay build_map's. `generate_new_world` has no DOS_LOCAL of its own and must keep none: the functions it calls find their frames where the original's did, under build_map's three.
- `MAPGEN/classic/generator.lua` (Classic (Lua)) is `generate_new_world` and the functions it calls, line for line, in Lua. A change to the block here needs the same change there: `tests/rules/test_mapgen_lua.py` (no game needed) compares the two for every CUSTOMIZE choice and says where they part.
- Map generation is a rand_range hot spot: `build_map`, `elevate`, `blob`, `blob2`, `island`, `do_rivers` draw hundreds of numbers, many inside conditions (`rand_range(0, 1) == 0 && ...`), and the per_area/per_width scaling must stay exact at 58 x 72. Any added, removed or reordered draw makes a different New World. `lost_city_exploration` likewise draws in a loop that rerolls with de Soto. A new feature that needs chance uses src/port/random_streams.h, not rand.
- `lost_city_exploration` begins with `random_activate`, and start calls it just before `build_map`: it reseeds rand from the clock (lib's random.cpp), so their draws depend on when they run.
- `build_check` is called all through generation, `map_find_continents`, `compute_moves` and `map_analysis`: each call reads the clock (one tick on the tests' clock) and may show the next demo slide or read a key; keep their number and places.
- Screen and popups inside rule code: `explore_around_square` shows a woodcut the first time a human's unit sees the Pacific; `lost_city_exploration` shows its texts, asks about a burial mound and plays music for a human only, but its draws happen for every player; `owner_set` shows a debug popup and calls `fatal_error` when a European nation is set on a village; `map_find_continents` prints a message and waits for a key when it runs out of numbers.
- `build_map` writes `g_scenery_seed` as 32 bits (`g_scenery_seed__i32`), so it also writes 0 into the first entry of `g_terrain_bonus` after it; keep the width.
- DOS_LOCAL locals (stored in the original's memory): `is_hostile`, `resource_at`, `terrain_8_to_23`, `do_rivers`, `build_map`, `get_valid_square_2`, `compute_moves`, `lost_city_exploration`, `map_find_continents`' numbering; never move, reorder or remove them.
- `map_analysis` writes the whole plane-3 byte, which also clears every nation's seen bits: it runs once, before anything is explored.

## Calls and callers

- Calls: ui (`build_check`, the rumour's texts and popups), lib (rand_range, random_activate, file_open, fatal_error), units (create and delete units, spot stacks, `move_dist` for the coarse grid), gfx (the planes as bitmaps: `buffer_get`, `buffer_put`, `fill_rect`, `port_fill`), port (the map's own resources, rumours and start squares; memory past 1 MB), colony (`find_colony`, `water_access`), data, sound, politics (`has_father`, treaties), view (redraws after a rumour), natives, europe, screens (woodcuts), combat (`free_galleon`), start.
- Called by: units, natives, colony, ai, view, ui, combat, politics, start, europe, port, turn, screens, the map editor.

# Plan: one map code for the game and the editor

The map editor (src/mapedit) began as a copy of OpenCol/mapedit, linked into the player's
program. Its map code is its own: its planes, its map accessors, its continent numbering, its
limits, its map files, its checks, its terrain renderer and minimap. The game has all of these
too, and the two copies have drifted. **Decided (Daniel, 2026-10-20): the editor shares
everything with the game** -- map rules, files, limits, renderer and minimap -- and
src/mapedit/ORIGIN.md's rule (OpenCol's edits in eight files only) no longer holds.

## How they differ today (inventory, 2026-10-20)

| | Editor | Game |
|---|---|---|
| Planes | four `u8 *` from calloc, 51,984 bytes each (`core/mapfile.c:58`) | `g_plane0..3`, far pointers: DOS memory, or native regions past 12,000 squares |
| Limits | `MAP_SIDE_ROOM` 228, `MAP_CELLS_ROOM` 51,984 (`include/map.h:32`), sides >= 3 as a literal | 228, 65,535, `g_limits.map_cells` (src/port/game_limits.h) |
| Constants | `include/terrain.h`: the same values as `src/include/game/terrain.h`, the same include guard | |
| `is_village` | no off-map test (`core/map.c:186`) | refuses off the map (`map.cpp:199`) |
| `lost_city_at` | the placed rumour before the owner test (`map.c:248`) | refuses owned squares (`map.cpp:288`) |
| Continents | 32-bit sizes always, its own scratch (`core/continents.c`) | 16-bit in `g_work_buf` up to 60 x 72, native past it |
| Village and start rules | `layers.c:mxl_place`: no border test, 255 villages | `settle.cpp`, `voyages.cpp:exact_start` |
| Map files | `.MPX` via `mpx_files.c` (already the game's `src/port/mpx.cpp`) | `.MP`, the `.MPX` served by the DOS layer |
| Checks | `checks.c` restates what `build_map(loaded)` does to a loaded map | `build_map` |
| Renderer, minimap | `ui/mapview.c`, `ui/minimap.c`: the game's `view/terrain.cpp` and `view/minimap.cpp` line for line, renamed (gone: step 6) | |
| Tables | `resource_index`, the direction tables, the nations' colours: copies (gone: step 7) | the data segment's |

The editor's own parts stay its own: its menus and input, the brush and fill, undo and redo,
the Place menu's layers model, the PNG export, its screens.

## The design

- **The editor edits the game's planes.** It holds no planes of its own: `map`, `feature`,
  `continent`, `site` are the game's (`g_plane0..3`), allocated by the game's map code at the
  map's size (native regions past 12,000 squares, as the game's own maps). Play This Map and
  Return to Map Editor then hand over nothing: it is one map.
- **A C interface to the game's map code** (`src/port/map_api.h`, C-compatible, `extern "C"`):
  the accessors, the rules (`on_map`, `is_village`, `lost_city_at`, `resource_at`, the
  continents, the village and start square rules), the files (`.MP`/`.MPX` load and save, the
  checks `build_map(loaded)` makes), the limits. The editor's C calls it; its own copies go.
- **One set of constants**: `terrain.h` once, C-compatible, and the map's limits in a C header
  `game_limits.h` includes.
- **One renderer**: once the drawing is pure (docs/render-plan.md), the editor draws its map and
  minimap with the game's draws, given a port and a view.

## Steps

1. **Shared headers**: `terrain.h` and the map limits, one copy each, C-compatible; the editor's
   copies go. Its 51,984-square ceiling becomes the game's room.
2. **The planes** (done, as a bridge): the editor keeps its four planes; for each call into the
   game's map code (`src/port/map_api.h`) the game takes them as its own -- `g_plane0..3` point at
   them as native regions, `g_map_size` is the editor's -- and gives its own back. Where the
   game's rules differ from the editor's copy, the game's win (Daniel, 2026-10-20).
3. **The map rules**: `is_village` (done: -1 off the map, the game's) and the continent numbering
   (done: the game's code on the editor's planes) call the game's. The accessors stay the editor's
   (the same index arithmetic as the game's, on the drawing's path). The resource and rumour
   tests answer from the editor's placed layer first, then the seed; with the seed 0 in the editor
   and the owners cleared by a new game, what they show is what the game plays.
4. **Files and checks** (checked: nothing to move). The `.MPX` files are the game's code already
   (`src/port/mpx.cpp`); the plain `.MP` is the same four planes the game reads. The save checks
   restate one load-time rule of the game's -- columns 1 and w - 2 become sea lane (build_map's
   frame_rect), the top and bottom rows arctic, on the border ring the check does not count --
   and they say exactly what the game does; moving it into a function would rewrite build_map's
   original drawing calls for nothing. Find Continents' scratch block is gone (the game's code
   needs none of the editor's).
5. **Placement** (done): villages and start squares by the game's own tests
   (`exact_village_square`, `exact_start_square`, which the game's placement calls too): on the
   map, the square free, land below the arctic or at sea; at most the game's villages (84, or the
   raised limit), each refusal named in the Place menu.
6. **The renderer and minimap** (done): the editor's view and minimap are the game's
   `ComputeViewParameters`, `GenerateTerrainMapRegion` and `mini_redraw` (`map_api_view`,
   `map_api_draw_region`, `map_api_minimap`). Each runs in an `EditorView` scope: the editor's
   planes as the game's, as a new game makes the map (`map_init` clears the owners; no unit or
   settlement: the game places its own) -- copies of the feature and continent planes, so the
   editor's map is untouched; the editor's screens as the game's ports, canvases over the
   editor's pixels (`canvas_wrap`: the screens pass 64 KB at a wide view's size); the seed 0 and
   the shown layers lent to `map_layer_at` (`map_layers_lend`); and, after it, the game's data
   segment as it was. The draws are pure (`PURE_DRAW`; the editor's tests run under
   `OPENCOL_DRAW_CHECK=1`). The villages' and starts' marks stay the editor's, drawn over the
   region afterwards and clipped to their square (the next square's terrain covered the icons'
   overhang when each square was drawn with its marks). Proof: before the copies went, the
   tests drew the same map with both renderers, every zoom, the layers and the marks, pixel for
   pixel equal; the pixels are kept as goldens (tests/editor). One difference found: on a map
   smaller than the minimap (58 x 41), both minimaps read the bytes before the planes; the
   game's now draws the squares off the map black (`BlastMiniRegion`, a path the classic game
   never takes: `classic_check`).
7. **The copies go** (done): the editor's `resource_at`, `lost_city_at`, `resource_index`,
   `owner_of`, `terrain_fix_2`, `on_colony_map`, the direction tables (`core/compass.c`) and the
   nations' colours. From a Seed asks the game where its seed puts them (`map_api_seeded`: the
   game's `resource_at` and `lost_city_at` on the map as a new game makes it); "No resource here"
   and the panel ask the game's table (`map_api_resource_kind`, `g_terrain_bonus`); the start
   squares' colours are the game's (`map_api_nation_colour`). The editor's NAMES.TXT reader for
   the tribes stays: it reads the data file (the game keeps no levels until a game). Proof: From
   a Seed on two maps at four seeds, depleted squares among them, gives the editor's copy's
   resources exactly; its rumours too, less those on the map's border ring, which the game never
   has (`terrain_at`: off the map is ocean) -- so a rumour placed there is refused now, as a
   village or start is. And one test makes the whole trip: a map made with every layer and
   saved, a new game started on it (as Play This Map does) with those villages, start square,
   resources and rumours, played to turn 3, and opened again in the editor as it was saved.

## Proof

The editor has no recordings. Its tests are the rules tests' kind: a test library with the
editor's objects linked beside the game's (`libmapedit_test`), driving the editor's functions from Python: a map made, edited, saved, loaded,
checked, played, and returned to, with the planes compared byte for byte. And the gate, for the
game itself, unchanged at every step.

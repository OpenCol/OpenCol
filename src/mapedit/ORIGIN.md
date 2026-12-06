# The map editor in opencol

This folder holds the 1994 *Colonization* map editor (`MAPEDIT.EXE`), built into `opencol`:
the main menu's Map Editor runs it in the game's window.

## What is copied, and from where

From [OpenCol/mapedit](https://github.com/OpenCol/mapedit) at commit `f2fa016`
("Exit choice: Exit to Main Menu and Exit Game for Exit to DOS, behind an option"), as committed there:

| here | there |
| --- | --- |
| `core/`, `editor/`, `ui/`, `sys/`, `include/` | `src/` |
| `port/msc.h`, `port/msc_runtime.c`, `port/port_records.h` | `port/` (MSC 6's run-time) |
| `port/png.c`, `port/png.h` | `port/` (Export Map as PNG's file writer) |
| `platform/host.h` | `platform/host.h` (the machine the editor needs) |
| `LICENSE`, `NOTICE.md` | the repository's: what is whose |

Nothing in them is changed: opencol is built on SDL3, as the editor is, so its run-time's
SDL3 calls (files, directories) are SDL3's. The editor's improvements are off in its code
(`include/options.h`); `run.cpp` turns them on.

Not copied: the editor's own `main` and SDL3 window (`port/main.c`, `platform/host_sdl.c`),
its game-folder finder, its tests and tools. Fixes to the editor belong in OpenCol/mapedit
first; then copy the files again, and update the commit above.

**Except OpenCol's own features (Daniel, 2026-10-19): they are made here, and stay here.** The
.MPX map and the Place menu (docs/proposals/svx-mpx.md, mpx-editor.md) changed these copied files,
each change marked `opencol:` in the code -- copying the files again must keep them:

| file | what OpenCol changed |
| --- | --- |
| `core/mapfile.c` | a map's file is NAME.MPX, else NAME.MP and its NAME.MPP (`port/mpx_files.c`); the layers loaded, saved and cleared with the map |
| `editor/mapedit.c` | the file menu lists a NAME.MPX as NAME.MP, once; the Place menu (F5-F9, From a Seed..., Clear Layer...) and View > Show All Layers |
| `core/map.c` | `resource_at` and `lost_city_at` answer from the shown layer |
| `ui/mapview.c` | the villages' and start squares' marks after each square |
| `ui/infopanel.c` | the current layer's panel |
| `editor/input.c` | Shift-clicks, Space, Enter and Backspace in a layer; Tab, - and +; a click on the panel's list |
| `core/editstate.c` | the undo history keeps the layers too |
| `editor/checks.c` | the layers' checks before saving |

And the screen (Daniel, 2026-10-19: "should respect size similar as game"): the editor's screen is
the game's -- the wide view's canvas, or the original's 320 x 200 -- fixed when the editor starts
(`host_init`, `sdl_window_screen`). Every `SCREEN_W`, `SCREEN_H`, `SCREEN_RIGHT(n)` and
`SCREEN_BOTTOM(n)` (`port/msc.h`) is OpenCol's: a place the 1994 code put at 320 x 200's x or y n,
kept as far from the right or bottom edge. The view holds as many whole squares as fit beside the
info window; the rest is the backdrop. At 320 x 200 everything is as it was.

| file | what OpenCol changed |
| --- | --- |
| `platform/host.h`, `port/msc.h` | `host_w` x `host_h` and `host_vga` the screen's size and pixels; the palette the editor kept at A000:FC00 is `host_vga_pal` |
| `sys/video.c`, `sys/screen.c`, `sys/buffer.c`, `sys/mouse.c` | the screen's width for 320, offsets in 32 bits (a screen past 64 KB: the cursor's view port and its place in the work screen too), the cursor clipped to the screen |
| `editor/mapedit.c` | the work screens at the screen's size; View's zoom levels name this view's squares |
| `core/mapfile.c`, `ui/mapview.c`, `ui/mapimage.c` | the view in pixels and squares from the screen; the margins in the backdrop; Export Map as PNG by views of that size |
| `ui/infopanel.c`, `ui/minimap.c`, `editor/input.c` | the info window and minimap at the right edge, as tall as the screen |
| `ui/menu.c`, `ui/popup.c`, `ui/tilepicker.c`, `editor/edit.c` | the menu bar across the screen, drop-downs and popups kept on it and centred on it |

And the maps the game plays (Daniel, 2026-10-20), past the 1994 editor's 12,000 squares: up to
`MAP_SIDE_ROOM` (228) a side, as the game (`include/map.h`, `MAP_CELLS_ROOM`).

| file | what OpenCol changed |
| --- | --- |
| `include/map.h`, `core/mapfile.c` | the planes `MAP_CELLS_ROOM` bytes each; `map_check` refuses a side past 228 instead of a map past 12,000 squares |
| `core/editstate.c`, `editor/mapedit.c` | the undo steps and the original's undo buffer hold that many squares |
| `editor/layers.c` | the resource and rumour planes too; the count of placed ones in 32 bits |
| `core/continents.c`, `editor/edit.c`, `editor/checks.c` | Find Continents: the game's own (below), needing no scratch block; its picture clipped to the screen; the land count in 32 bits |
| `core/mapfile.c`, `editor/mapedit.c`, `editor/input.c`, `port/mpx_files.c` | a map that does not load or save says why (`map_error_text`: missing, cut short, another version, too big, a damaged `.MPX`, not written), where MAPEDIT.TXT's ERROR said "An error has occurred."; a side below 3 is not a map |

**And one map code with the game (Daniel, 2026-10-20: "Everything").** The editor shares its map
code with the game: its constants, limits, planes, map rules, files, checks, placement rules,
renderer and minimap become the game's, step by step (docs/editor-plan.md). From here on its copied
files are OpenCol's to change, and "fixes belong in OpenCol/mapedit first" no longer holds.

| file | what OpenCol changed |
| --- | --- |
| `include/terrain.h` | the game's `src/include/game/terrain.h`, included: one copy |
| `include/map.h`, `core/mapfile.c` | the map's limits are the game's (`src/include/game/map_limits.h`): 65,535 squares, sides 3 to 228 |
| `core/map.c`, `core/continents.c` | `is_village` and Find Continents are the game's code on the editor's planes (`src/port/map_api.h`) |
| `editor/layers.c` | villages and start squares where the game places them, at most its villages (`map_api.h`) |
| `ui/mapview.c` | a square redrawn only once the work screen exists (the editor's tests call its code without a session) |
| `ui/mapview.c`, `ui/minimap.c` | the view's geometry, its terrain and the minimap are the game's renderer (`view/terrain.cpp`, `view/minimap.cpp`) on the editor's planes and screens (`map_api.h`); the editor's copies of it are gone |
| `editor/layers.c` | the villages' and starts' marks clipped to their square (drawn after the region now, not square by square); the shown layers' planes lent to the game's renderer (`mxl_plane_shown`) |

And a map's size (2026-10-23, the `map_size` option, `include/shape.h`): a new empty map asks for
its width and height with MAPEDIT.TXT's own XS and YS sections, which the 1994 editor had and
never showed; Generate random map offers the sizes the game's generator is tested at; Map >
Resize Map... changes the map's, and Undo takes it back. And OpenCol's own words in the editor
come from the game's catalogue (`src/port/i18n.h`, `src/port/text/opencol.pot`, keys `editor.*`).

| file | what OpenCol changed |
| --- | --- |
| `editor/edit.c` | Create Map asks for the size (`shape_ask_size`) |
| `editor/mapedit.c` | Generate random map's Size row; Map > Resize Map...; Undo and Redo across a resize |
| `core/editstate.c` | an undo step holds the map's size, and puts it back |
| `editor/layers.c` | the layers move with a resize (`mxl_resize`); From a Seed's Type a seed... |
| `ui/popup.c` | `popup_ask_lines`: an entry field with the port's own text |
| `include/options.h`, `run.cpp` | the `map_size` option, on in opencol |

And the mouse (2026-10-23, `include/pointer.h`): the wheel zooms at the pointer, the middle button
drags the map (a middle click centres it), the pointer at the window's edge scrolls it -- each as
the game's Settings > Input has it -- and Map > Paint Without Shift makes a click paint (kept in
OPENCOL.INI, `[Editor] click-paint`).

| file | what OpenCol changed |
| --- | --- |
| `platform/host.h`, `host.cpp`, `test_window.cpp` | `host_wheel`, `host_middle`, `host_pointer_edge`: the game's window's (`sdl_window.h`) |
| `editor/input.c` | the loop hands the mouse to `pointer_point` first; a stroke with Paint Without Shift is a Shift one |
| `ui/infopanel.c`, `editor/layers.c` | the panels' "Shift-..." words without "Shift-" while a click paints |
| `editor/mapedit.c` | Map > Paint Without Shift |
| `include/options.h`, `run.cpp` | `wheel_zoom`, `middle_drag`, `edge_scroll` from the game's settings; `click_paint` in and out |
| `editor/mapedit.c` | no minimap colours of its own (the game's) |
| `core/map.c`, `core/compass.c`, `editor/layers.c` | no rules or tables of its own: `resource_at`, `lost_city_at`, `resource_index`, `owner_of`, the direction tables and the nations' colours are gone; From a Seed, "No resource here" and the start squares' colours ask the game (`map_api_seeded`, `map_api_resource_kind`, `map_api_nation_colour`); no rumour on the map's edge, as the game has none there |

OpenCol's own files of the editor: `editor/layers.c`, `include/layers.h`, `editor/shape.c`, `include/shape.h`, `editor/pointer.c`, `include/pointer.h`, `editor/scenario.c`, `include/scenario.h`, `port/mpx_files.c`, `port/mpx_files.h`.

**What it is now** (docs/editor-plan.md, all seven steps): the 1994 editor's menus, input, brush
and fill, undo and redo, Find Continents' picture, PNG export and screens, with OpenCol's Place
menu; everything about the map itself -- its limits, constants, rules, placement, the resources
and rumours a seed places, the view and the minimap -- is the game's code, through
`src/port/map_api.h`. The editor's map is one the game plays as the editor shows it.

## opencol's own files

| | |
| --- | --- |
| `embed.h`, `prefix.h` | put before every source of the editor: its global names become `mapedit_NAME` (made by `tools/mapedit_prefix.py`), and its fatal `exit` returns to the game |
| `host.cpp` | `platform/host.h` on opencol's window (`src/platform/sdl_window.h`) |
| `run.cpp`, `mapedit_run.h` | one session of the editor: its options, its folders (the game's read, opencol's written), and its ways back to the game (a failure to report, a map to play) |

And the scenario's layers (2026-10-23, `include/scenario.h`, docs/proposals/mpx-scenario.md step 8):
Place > Roads (F10) paints the feature plane's road and plowed bits, Place > Units places the
European nations' units; the `.MPX` keeps them as `IMPR` and `UNIT`, and a new game makes them.

| file | what OpenCol changed |
| --- | --- |
| `include/layers.h`, `editor/layers.c` | two more layers handed to scenario.c: placing, the panel, the steps, Clear Layer, the undo snapshot, load and save, resize, the checks, the units' marks; `mxl_village_here`, `mxl_nation_name` |
| `editor/mapedit.c` | the Place menu's Roads (F10) and Units; Start Year... and Nations... (step 9: the `.MPX`'s `SCEN`) |

And the maps' names (Daniel, 2026-10-26), past DOS's 8.3: up to `MAP_NAME_MAX` - 1 (31) characters, as
the game's own menus list them (`src/port/dos.h`, `DOS_NAME_MAX`). With `long_names` off, the 1994 editor's.

| file | what OpenCol changed |
| --- | --- |
| `include/options.h`, `run.cpp` | `long_names`, `MAP_NAME_MAX`; `play_map` and the `M:` flag that long |
| `port/msc.h`, `port/msc_runtime.c` | `_A_LONGNAME`: the file search also finds longer names, its whole name in `msc_dos_found_name` |
| `editor/mapedit.c`, `editor/edit.c`, `include/mapedit.h` | the file menu lists them; Save Map As and a new map's name take them; Play This Map plays them |
| `ui/popup.c` | an entry field longer than 20 characters is drawn 20 wide, its text shown by its end |
| `ui/mapimage.c` | Export Map as PNG names the picture by the whole name |

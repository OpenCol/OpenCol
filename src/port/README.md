# port: the machine the game runs on

The 1994 game does not run on a PC here: it runs on this folder. `src/port` is the port's own code, the 16-bit machine and the parts of DOS and Microsoft C the game used, so that the decompiled code in `src/game/` reads and writes the original's memory as it did. `g_mem` is the machine's 1 MB; `port_load` fills it from the player's VICEROY.EXE as DOS would, and `port_run` calls the game's main on it. Every global of the game is a field of the data segment at its 1994 offset, every pointer the game stores keeps the bytes the original stored (`far_ptr`, `near_ptr`, `code_ptr` in mem.h), DOS's memory chain hands out blocks where the original got them, and `rand()` keeps its state where Microsoft C kept it. That is what lets the tests compare the port with the original byte for byte at every checkpoint (docs/port.md).

Around that machine sit OpenCol's own additions, each built so that the classic game stays the original's: the wide view's canvases and its map and page modes (canvas.h, docs/resolution-plan.md), the Settings menus and OPENCOL.INI (settings.cpp, docs/settings-plan.md), Quick Save and the autosaves kept (saves.cpp), the map's edge scroll, drag and wheel zoom (map_pan.cpp), pure draws that give the game's state back (draw_check.h, docs/render-plan.md), the side tables and random streams (docs/state-plan.md), the typed handles new code reads the game through (api.h, docs/memory-plan.md), the raised limits (game_limits.h, tables.h, docs/limits-plan.md), the .SVX saved game and .MPX map in the OCF container (docs/proposals/svx-mpx.md), the map editor's access to the game's map code (map_api.h), and the fiber that lets the host own the loop (fiber.h). Start from mem.h and `port_run` to see how the game runs, from `screen_mode_map` for the wide view, from `settings_menu` for Settings, from `map_layers_load` for what an .MPX adds to a new game, and from `port_yield` for how the game hands the host its turn.

## Files

- `port.h`: what every file of the port and the game includes: mem.h, dos.h, msc.h, the records, dgroup.h, platform.h, load.h, canvas.h, game_limits.h, tables.h, draw_check.h, and Microsoft C's `max`/`min`.
- `mem.cpp`, `mem.h`: the original's memory (`g_mem`, `g_dgroup`), native pointers converted to the segment:offset the original stored, string literals in the data segment (`LIT`), the shadow stack of `DOS_LOCAL`, native regions, `classic_check`.
- `code_table.cpp`: the table of every game function's far code address in the original, so a stored code pointer (`code_ptr`) calls the port's function; generated once, edited by hand since.
- `load.cpp`, `load.h`: VICEROY.EXE loaded into `g_mem` as DOS loads it (PSP, relocations, the data segment's initial bytes); load.h also declares run.cpp's calls for starting and stopping a run.
- `run.cpp`, `run.h`: running the game's main (`port_run`), the checkpoints and the count of `rand()` calls, the tests' scenario hook, the restart and map-editor requests, and `port_yield`, a polling place's turn for the host.
- `dos.cpp`, `dos.h`: the DOS services the game used: the memory chain, file handles over the game's and the write folder, find first/next; serves an .MPX as the NAME.MP and NAME.MPP the game opens, and the built-in OPENCOL.TXT.
- `dos_files.h`: the port's own whole-file read and atomic replace in the game's folders, outside the game's memory (svx.cpp, map_layers.cpp).
- `msc.cpp`, `msc.h`: Microsoft C 6.00A's run-time library as the game used it: `rand()` bit for bit, printf's 16-bit formats, stdio with FILEs at `_iob` in the data segment, itoa and friends.
- `ocf.cpp`, `ocf.h`: OpenCol's file container: a header and CRC-checked chunks, the .SVX's and the .MPX's format.
- `svx.cpp`, `svx.h`: the .SVX saved game: the game's own save stream cut into chunks on save and joined back on load, the .SAV of an older save still read.
- `mpx.cpp`, `mpx.h`: the .MPX map: an .MP's planes and villages, and the layers (resources, rumours, start squares, exact villages), converted to and from the .MP the game reads.
- `map_layers.cpp`, `map_layers.h`: what a new game takes from its map's .MPX beyond the planes, and what a saved game carries of it.
- `map_api.cpp`, `map_api.h`: the game's map code for the map editor: its rules and its renderer run on the editor's planes, the game's state given back.
- `projection.cpp`, `projection.h`: the tables moved out of the original's memory (the settlements, the trade routes, the tribes and the colonies, the units, the game record, the nations and their texts): their rows native, the truth; their projection into the 1 MB written and read back at the sync points; the address map that sends a stored address inside a projection to the rows; OPENCOL_PROJECTION_TRAP (docs/memory-plan.md). And the 19 counts the original kept in bytes, native values whose low bytes are their projection (`Count`, dgroup.h). And the map's planes: four native planes, the DOS blocks the game allocated for a map the original's memory holds their projection; the views `plane_byte` (dgroup.h) keeps.
- `tables.cpp`, `tables.h`: the moved tables' rows, a bigger map's blocks, the units' native fields, the native counts' values, the square index of units, and the OpenCol part of the save stream; tables.h also declares the side tables' hooks (defined in side_tables.cpp).
- `api.h`: the game's state for new code (docs/memory-plan.md): typed handles over the units, colonies, settlements, tribes, nations and trade routes, the game record, a map square and the display, read by field name through the tables' names, and `OC_SIDE_TABLE`, a side table by its row type; what the features in src/features include, and nothing else of the 1 MB (tools/api_check.py).
- `numbers.h`: typed numbers for the port's own interfaces (`NationNum`, `VillageNum`, `UnitNum`, `GoodsNum`, `JobNum`, `FatherNum`), a struct of one int16_t each, so the compiler refuses one passed for another: an entry's index now, not an id; plain C, for the game's files.
- `side_tables.cpp`, `side_tables.h`: OpenCol's side tables: rows kept beside the units, colonies and settlements, their registry, their hooks and their records in a saved game; the entities' ids.
- `rules.cpp`, `rules.h`: the rule options (docs/proposals/rule-options.md): their table, the game's values that `rule()` answers and the chosen ones a new game takes (OPENCOL.INI's `[Rules]`), and their RULE record in a saved game.
- `random_streams.cpp`, `random_streams.h`: OpenCol's own random numbers, PCG32 streams kept in a side table, so a feature never draws from the original's `rand()`.
- `script.cpp`, `script.h`: Lua scripts in a sandbox (docs/scripting.md): five of Lua's libraries and nothing that reaches files, the system or other code, text only, memory capped, a time limit per run (watchdog.h), `print` to the log, and an rng of the script's own; for a map generator the table `classic` (the original's generation calls, through mapgen.h); the only file that includes Lua's headers (third_party/lua). Nothing in the classic game calls it.
- `watchdog.cpp`, `watchdog.h`: a time limit on what a thread runs: a thread of its own that, when the time is up, stops the armed thread where it is (a signal on POSIX, suspended on Windows) and calls back, as script.cpp's scripts need without a count hook slowing every instruction; the game's own waits paused out.
- `mapgen.cpp`, `mapgen.h`: the New World's generator, chosen: build_map(0)'s block by the original's code (the default), by the same code through the generators' interface (`classic-cpp`), or by a Lua script; the interface hands a generator the planes, the original's `rand()` (its state taken and handed back with its count), the calls the original's block makes, and writes back what the block leaves in the memory (docs/proposals/map-generators.md). Chosen by OPENCOL_MAP_GENERATOR only, for now.
- `game_limits.cpp`, `game_limits.h`: the game's limits named once (`g_limits`), each table's room, and the calls that raise them.
- `canvas.cpp`, `canvas.h`: the wide view: canvases larger than 64 KB named by a tagged port, map mode and page mode, the screen size and its safe point, the display settings the window reads, the flat rectangle operations, and the canvas selftest; canvas.h also declares settings.cpp's, saves.cpp's and map_pan.cpp's calls.
- `canvas_draw.cpp`: the original's icon, tile and text drawing run unchanged on a band of a canvas's rows staged in DOS memory.
- `settings.cpp`: opencol's Settings (Display, Sound, Input, Interface, Saves), its popups and slider panel, the map and file lists, and OPENCOL.INI; the menu's own layout is text/OPENCOL.TXT, its words from the catalogue (i18n.h).
- `i18n.cpp`, `i18n.h`: OpenCol's own words in the player's language: a gettext catalogue (text/opencol.pot, the English under stable keys; a LANG.po per language, built in or read from the game's or the write folder), and OPENCOL.TXT's keys replaced in the language chosen (docs/text.md).
- `saves.cpp`, `saves.h`: Quick Save and Quick Load on the map, the autosaves kept turn by turn, and the list Load Game shows of them.
- `village_notes.cpp`, `village_notes.h`: what each European nation was told at a native village (the skill, the goods it sells and wants, when), copied where the game says it, drawn in the sidebar's village block, and their VNOT record in a saved game (docs/proposals/village-notes.md).
- `village_advisor.cpp`: the Village Adviser (REPORTS, Shift+F9): every village the nation knows with its note, the tribe's mood, a mission and the nearest colony; a click takes the map there.
- `colony_names.cpp`, `colony_names.h`: the die in the box that names a new colony: another random free name of the power's list (COLONY.TXT) on a click or Tab, the human's suggestion counted only when taken, a computer player's colony named at random (Settings > Interface, on by default).
- `route_notice.cpp`, `route_notice.h`: a human's unit that leaves its trade route says so on the message line, and why: no way to the stop, the way blocked, the stop gone (Settings > Interface, on by default; issue #32).
- `save_browser.cpp`, `save_browser.h`: the save browser: every .SVX gets a THMB chunk, the minimap of the whole map as the human knew it, drawn at save time as a pure draw; Load Game and Save Game show the slots as a page, the chosen one's picture (a placeholder for a 1994 .SAV or an older .SVX) beside its nation, leader, difficulty, year, turn, colonies and gold (Settings > Saves, on by default; docs/proposals/save-browser.md).
- `turn_report.cpp`, `turn_report.h`: the Turn Report (REPORTS, Shift+F10): the colonies' messages at the start of a human nation's turn, kept from `possible_popup` in place of a popup each, on one page by colony, the worst first; a click opens the colony (docs/proposals/turn-report.md).
- `combat_detail.cpp`, `combat_detail.h`: the full Combat Analysis: every step of a fight's two strengths as the game applies them (noted by `get_combat`, `get_defense` and `combat_fight`'s modifiers, in the port's memory), each by its share, the combat strengths and the attacker's chance to win, in place of the original's list of bonuses.
- `congress_choice.cpp`, `congress_choice.h`: the Founding Father choice's cards (docs/proposals/congress-choice.md): each candidate's face (cut from his CC-nn.SS, read here: MADSPACK, FAB and the sprite's RLE), what he does and what he would change now, drawn as the original's popup over what it puts back, answering its question with its keys.
- `scroll_list.cpp`, `scroll_list.h`: OpenCol's scrolling list: a window of rows onto a longer list, its bar (arrows, track, thumb) drawn from the game's frame and fill, and the wheel, the bar and the keys that move it (docs/proposals/scrolling.md).
- `scroll_popup.cpp`: a popup whose items scroll inside it at a page's size, in place of pages with "(More)" items (scroll_list.h's `popup_scroll`).
- `sidebar_units.cpp`, `sidebar_units.h`: the map sidebar's units on the cursor's square as a list the wheel scrolls (status_redraw draws its rows), not cut off with "+ More +".
- `map_pan.cpp`: opencol's map scrolling: edge scroll, middle-button drag and wheel zoom.
- `action_cursor.cpp`, `action_cursor.h`: the action cursors (docs/proposals/cursors.md): while a move is dragged, the pointer over the square next to the unit names what the move does (talk, attack, landfall); a pure classifier of the move, the shape chosen when the pointer is drawn (machine.cpp's `cur_shape`), the pictures cursors/*.png built in (or a file of the same name beside the game's), and OPENCOL_CURSOR_SELFTEST.
- `png_read.cpp`, `png_read.h`: a PNG file's pixels without a library (inflate, the row filters, every colour type at 8 bits a sample or fewer): the action cursors' pictures.
- `path_preview.cpp`: the go-to route on the map: the game's own `move_to` stepped inside a pure draw, the squares kept here and drawn by the window over its frame.
- `world_view.cpp`, `world_view.h`: the world view (docs/proposals/world-view.md): the whole map drawn by the game's own map code, as a pure draw, into a picture of its own, kept up to date square by square; the camera the window shows it through (any pixel, any zoom); the game's view following the camera a square at a time, and the camera gliding to the game's view when the game moves it.
- `world_compose.cpp`, `world_compose.h`: what the window shows over the map while the world view is on: the game's pixels there by their tags (the world, a menu's or popup's pixels in place, an effect through the camera), the blink's square, and the same blended on the CPU for the self-test.
- `decisions.cpp`, `decisions.h`: the player's choices asked through one door: `DECIDE` around the original's popup call, an answerer (the rules tests', later a replay's or another seat's) that may answer in its place, what a popup not shown leaves, and the log of every question (docs/decisions-plan.md).
- `questions.h`: the questions the game asks the player, one line each: an id in the game's words, a number never reused, the kind of answer, and where it is asked.
- `draw_check.cpp`, `draw_check.h`: pure draws (drawing that gives the game's state back) and OPENCOL_DRAW_CHECK, which proves a draw changed nothing.
- `ini.cpp`, `ini.h`: OPENCOL.INI's lines: [Sections], `key = value` and `;` comments, read and changed in place (a key set takes its line, or its commented-out line, or goes last in its section), the skeleton a new one starts from with every key explained, and OpenCol 0.6's bare OPENCOL.CFG converted.
- `log.cpp`, `log.h`: OPENCOL.LOG: the run's lines kept in memory and written to OpenCol's folder (the build, the game's messages, its output, the port's warnings), the two runs before kept, the home folder written as ~.
- `crash.cpp`, `crash.h`: crash reports: CRASH-*.txt and the player's dialog when a run stops on an error (`port_fatal`, a stall, the game's error, an exception), and OPENCOL.RUN, which finds a run that ended without one.
- `host_os.cpp`, `host_os.h`: what the log and the reports ask the system (its name and version, a process alive, the native stack as module+offset), apart from port.h because windows.h defines near and far.
- `debug_env.cpp`, `debug_env.h`: every environment switch the port reads, named once, and the table `--help-env` prints.
- `fiber.cpp`, `fiber.h`: fibers (Windows's own, else ucontext) so the game runs on a stack of its own and the host keeps the loop.
- `opencol_version.cpp`: OpenCol's version string, as the build gives it.
- `platform.h`: the declarations of what the game's assembly did (timer, mouse, VGA, sound driver, decompressor); its functions are defined and listed in src/platform/README.md.

## Main data

- `g_mem` (`uint8_t[0x110000]`, mem.h): the 16-bit machine's 1 MB and the HMA past it; load.cpp fills it, the game and DOS's chain write it.
- `g_dgroup`, `g_ds` (mem.h): the data segment's start (DS:0) and its segment; every `g_` global of dgroup.h is an offset from `g_dgroup`.
- `g_regions` (`uint8_t *[15]`, mem.h): native regions, the port's memory the game reaches by far pointers with segments FFF0 and up (the editor's planes, a big map's planes).
- `g_limits`, `g_limits_original` (`Limits`, game_limits.h): the units, colonies, settlements, routes and map size the game allows; the original's unless a test (`port_set_limits`, `port_set_map`), opencol's `port_open_maps` and `port_open_routes`, or the rule option raised-limits (`limits_follow_rules`, the units' and colonies' `g_limits_raised`) raise them.
- `g_terrain_and_units` (`TerrainAndUnits`, tables.cpp): the 29 terrain rows and every unit, in one block as the data segment has them (`g_terrain_rows` at DS:2F74, `g_units` right after at DS:3144, which hold the projections, written at the sync points); the units a native table (`UnitTable`, dgroup.h), the terrain rows a `FixedTable` (a row past the 29th is in the units'), both the truth. A unit below 0 (`top_unit_in_square`'s -1 for none) is the terrain rows' last bytes, reached through the address map; in one block a field run past it (the cargo functions' hold of unit -1, indexed by the terrain row's bytes) reaches unit 0's row, as in 1994. The projection's changes taken back, or the rows given back after a pure draw, tell the square index (`units_moved`).
- `g_game_and_settlements` (`GameAndSettlements`, tables.cpp): the game record, the four European nations' texts, the 14 order letters and every settlement, in one block as the data segment has them (`g_game` at DS:5380, `g_nation_text` at DS:540E, `g_order_letter` at DS:54DE, `g_settlements` at DS:54EC, which hold the projections, written at the sync points), the truth, behind their names (`g_game` a plain record, `g_nation_text` a `FixedTable` of `NATIONS_CLASSIC` rows, the settlements a native table, `NativeTable`, dgroup.h, the first 84 projected). They are one block because the 1994 code reaches from one into the next: a settlement below 0 (a unit's home of -1: `menace`; `delete_village(-1)`'s copy) is nation 3's text's last bytes and the order letters, a text past the fourth the order letters and the settlements, a text below 0 the game record's last bytes, unit type 24 (`g_unit_types`, a `FixedTable` over the 1 MB, read through unit -1's type) its first. Such reads by index go through the address map, and land in the block where they landed in 1994.
- `g_route_rows` (`RouteRec[512]`, tables.cpp): every trade route, a native table; the program's far data segment (load + 1B22h) holds the projection of the first 12. The far pointers to the current route and stop (`g_cur_route_rec`, `g_cur_route_stop`) are `FarRecRef`s (dgroup.h): the 1994 seg:off for the first 12, FFEFh and the byte past the 12th beyond them.
- `g_tribes_and_colonies` (`TribesAndColonies`, tables.cpp): every tribe and every colony, two native tables in one block, the 8 tribes' rows right before the 1,000 colonies', as the data segment has them (`g_tribes` at DS:5AD6, `g_colonies` at DS:5D46, which hold the projections). The 1994 code reaches from one into the other: tribes 8 to 11 (a nation's index read as a tribe's) and tribe 7's anger with a nation past the fourth (`pissed`, `piss_off`) are bytes of colonies 0 and 1. The near pointer to the current colony (`g_cur_colony_rec`) is a `NearRecRef`: the 1994 offset for the first 48, F000h + n past them; the current tribe's (`g_cur_tribe_rec`) keeps its 1994 offset, which reaches the row through the address map.
- `g_nation_rows` (`Nation[4]`, tables.cpp): the European nations, native, the truth, behind `g_nations` (a `FixedTable` of `NATIONS_CLASSIC` rows, dgroup.h); the data segment's `g_nations` at DS:8808 holds their projection, written at the sync points. A block of its own: nothing runs a field past a nation, and no index leaves 0-3. The near pointer to the current nation (`g_cur_nation_rec`) keeps the row's 1994 offset and reaches the row through the address map, as the popups' default text does (`g_dialog_default`: a leader's or a country's 1994 offset).
- the projections (projection.cpp's `s_tables`): each moved table's rows, the size of its original entries, its place in the 1 MB and what was last written there; `g_projected_lo`, `g_projected_span` (mem.h): the linear bytes they cover, which the address map tests.
- the map's planes (projection.cpp's `s_plane_rows`, four native regions of 64 KB, and `s_planes`: the four DOS blocks they are projected to, the plane's bytes, what was last written there); `g_planes_lo`, `g_planes_span` (mem.h): the linear bytes from the first block to the end of the last, the address map's second window (0 when no planes are projected: before a game, a bigger map's planes, the unit checks' planes laid by hand); `g_plane_views` (dgroup.h's `PlaneView`): per plane, the native address its far pointer reaches, which `plane_byte` reads.
- the native counts (`NAME_native`, `int16_t` arrays in tables.cpp, one per count of `PROJECTED_COUNTS` in dgroup.h; projection.cpp's `s_counts`): the 19 per-nation, per-region and per-tribe counts the original kept in bytes (a nation's units, ships, colonies, the unit tallies, a region's units, colonies and villages, a tribe's villages, the generator's bounds, the trade route list's last route), each value the truth, read and written whole through `Count` (dgroup.h). The data segment holds their low bytes, written with every write of a value, since the 1994 code reads those bytes past its own arrays' ends (`preassign_colonist_to_field`'s tribe regions reach the unit tallies); a byte written there by address is taken into the value at the next sync point. Outside the address map: nothing stores their address.
- `g_unit_ext` (`UnitExt[4000]`, tables.h): the units' native fields (a route's and a home's high bytes), the rows of the side table `UNITEXT`, which the side tables' hooks move with the units; saved as their own `UEXT` record (`SIDE_OWN_RECORD`), not a `STAT` chunk. `g_villages_burned_hi` (tables.cpp): the high byte of a nation's villages burned, past the 1994 record's byte (the native rows keep the 1994 layout, a block in the save and in the projection, so it stays beside them, as `UnitExt` beside the units). Both 0 in the original's game, written by the game through `unit_home`, `set_unit_route` and `villages_burned`.
- the side tables (side_tables.cpp's registry; `UNITID`, `COLONYID`, `SETTLID` there, `RANDOM` in random_streams.cpp, `UNITEXT` in tables.cpp, `CARRIER` in src/game/units/passengers.cpp, `PLANTING` in src/game/units/planting.cpp): rows beside the units, colonies and settlements, moved by the hooks the game calls where it creates and deletes.
- `g_code_table` (`CodeEntry[]`, code_table.cpp): each game function's far address in the original, for `code_ptr` values (mem.cpp's `mem_code`, `mem_code_of`).
- `g_rand_calls` (run.cpp): the count of `rand()` calls; msc.cpp's `msc_rand` adds to it, every checkpoint carries it, a pure draw gives it back.
- `g_draw_check`, `g_draw_pure` (draw_check.cpp) and `g_classic_check` (mem.cpp): OPENCOL_DRAW_CHECK's mode and OPENCOL_CLASSIC_CHECK, each read once at start; the depth of pure draws now running.
- the canvases (canvas.cpp's statics `s_canvas` and `s_front`): the wide view's screen and Europe canvases and the front copy the window shows; `screen_mode_map` and `screen_mode_page` swap `g_screen_port` and `g_europe_port` (dgroup.h) between them and the original's 320 x 200 ports.
- the settings (settings.cpp's statics, `s_keep` in saves.cpp): what OPENCOL.INI holds, read by `settings_enable`, written by `settings_save`.
- the map layers (map_layers.cpp's statics): the .MPX's resources, rumours, start squares and villages for the game in progress, or the editor's while lent.
- The original's stack area in DGROUP (DS:A8B0 to DS:E940, unused by the port's native code): the string pool from A8B0 up (mem.cpp), `DOS_LOCAL` frames from D540 down (mem.cpp), and ten 512-byte FILE buffers from D540 up (msc.cpp).
- Microsoft C's data in DGROUP (msc.h, msc.cpp): rand()'s state at DS:28EE, the 20 FILEs of `_iob` at DS:290E, `errno`, `_ctype`, `_psp`, `_osmajor`.

## Functions

### canvas.h: the wide view's canvases

Canvases and the screen's modes (canvas.cpp):

- `port_is_canvas`: true when a port's bits are a canvas's tag (segment FFFF, offset 0010 and up) and not DOS memory.
- `canvas_of`: the canvas a port names, or null.
- `canvas_wrap`, `canvas_unwrap`: pixels the caller owns (the map editor's screens) named as a canvas for a while; false when both such slots are taken.
- `wide_configure`: the wide view's size from the command line or OPENCOL.INI: 0 x 0 the classic game, -1 x -1 the window's size; at least 320 x 200.
- `wide_on`, `wide_w`, `wide_h`: whether the wide view is on, and its size (a fitted size worked out from the window).
- `screen_is_map`, `screen_mode_map`, `screen_mode_page`: the screen's two modes: map mode makes the canvases if needed and puts them in `g_screen_port` and `g_europe_port`, sets the map's pixel size, keeps the menu bar's right titles at the right edge and renames the VIEW menu's zoom levels by the canvas's squares; page mode puts the original's 320 x 200 ports back. (start here)
- `page_depth`: PageScope's count of pages open; a new size waits until none is.
- `wide_ports_created`: game_main's original screen and Europe ports, kept for page mode.
- `wide_restart`: the program is run again (Exit to Main Menu): back to page mode, the ports forgotten.
- `screen_request`, `wide_request_fit`: a new screen size (chosen in Settings, or the window resized while the canvas fills it), applied at the map's safe point.
- `wide_resize_point`: the map's safe point, in human_input's loop: a pending size is applied when no page is open, and the map screen redrawn in it by `main_screen_draw`.
- `screen_set_now`: a size set at once, where no map is shown (the main menu).
- `screen_current`: the size chosen, pending or shown: 0 x 0 the original's, and whether it fills the window.
- `classic_view`: the squares the original's 320 x 200 view would show around the map's centre; the wide view decides where to recentre by it, so the cursor and the sorted stack under it stay the original's.
- `wide_view_has_margin`: true when the wide map leaves less than a square over at its right or bottom edge, which `map_draw_view` fills.

The window's settings (canvas.cpp; the backends read them):

- `display_set_scale`, `display_scale`, `display_scale_chosen`: the UI scale (the window's points to a game pixel, 1 to 16), and whether the player chose it.
- `display_fit_scale`: before the first window, unless a scale was chosen: the largest whole scale (1 to 6) whose window fits the display, or, filling the window (opencol's default), the largest that leaves the display 360 game rows tall.
- `cursor_overlay`: the software cursor's place and shape, for a window that draws it over the canvas (defined in src/platform/machine.cpp).
- `cursor_hot_spot`: the software cursor's hot spot in its shape, for a window that draws it at the pointer itself (the world view; src/platform/machine.cpp).
- `display_set_tall_pixels`, `display_height`: 4:3 pixels, each shown 6/5 as tall as wide, and a height as shown.
- `display_set_stretch`, `display_stretch`: Stretch: the picture as large as the window holds, its shape kept.
- `display_set_pages_over_map`, `display_pages_over_map_setting`, `display_pages_over_map`: the colony, Europe and report pages shown over the dimmed map or alone: the setting, and whether it applies now (the wide view, a game, a page shown).
- `display_frame`: what the window shows: the front canvas in map mode, else the 320 x 200 screen at A000.
- `display_write_ppm`: that frame through the DAC's colours, as a PPM screenshot.
- `canvas_front`, `canvas_to_front`: the front canvas the window shows in map mode, and a port's rectangle copied onto it, clipped (screen_update's and refresh_map's copy).
- `canvas_layer`: the tag the operations write beside each pixel of the screen canvas and the front from now (a CanvasLayer scope names it for the map's own drawing: `UpdateTerrain`, `UpdateTerrainRegion`, `GenerateUnitStack`, `cursor_toggle`, `slide_icon`; `TAG_UI` for `DrawMap`'s caption at zoom 3); with none named, `TAG_UI` while a menu or popup is open, else `TAG_GAME`.
- `canvas_saved_under`, `canvas_open_under`: `port_save_under` keeps the rectangle's tags and opens a menu or popup (`port_restore_under` puts them back through a CanvasRestore, writing no tags while it puts back the pixels); the menus and popups open now.
- `canvas_tag_changed`: `canvas_band`'s: the pixels an operation run on a band changed take the tag (an icon's see-through pixels keep theirs).
- `canvas_front_tags`, `canvas_front_gen`, `canvas_front_watch`: the front's tags, copied with its pixels; a count of the copies to it (the window makes its layers again when it changed); a function called after each copy (the world view's self-test).
- `screen_w`, `screen_h`: `g_screen_port`'s width and height: the canvas's in map mode, else 320 x 200.
- `layout_r`, `layout_b`, `layout_cx`, `layout_cy`: a position of the original's 320 x 200 screen kept at its distance from the right edge, the bottom edge or the centre (the `LAYOUT_R`... macros); each is n itself at 320 x 200.

Settings (settings.cpp):

- `settings_enable`: opencol's start (main.cpp): reads OPENCOL.INI and applies the screen size, pixels and scale (unless the command line gave them), the pages, a new game's options and rule options (`[Rules]`, a line each and every option's line added when missing: `ini_rules_lines`, rules.h), the volumes, the input switches, Stretch and the autosaves kept; Settings are offered from then on.
- `settings_offered`: true once `settings_enable` ran: opencol, never the tests' program; Quick Save, the autosaves and the map's panning ask it first.
- `settings_save`: OPENCOL.INI written again in place (ini.h), the lines it does not know and the comments kept.
- `ini_new`, `ini_load`, `ini_entries`, `ini_section_entries`, `ini_get`, `ini_set`, `ini_remove`, `ini_rules_lines`, `ini_save`, `ini_convert`: OPENCOL.INI's skeleton, its lines read (all, or one section's), a key's value read, set, removed, [Rules] given a line for each rule option at its default (0.7's `rules=` line split into them), the file written (beside it first), and an OPENCOL.CFG made an OPENCOL.INI.
- `settings_menu`: the Settings menu (its words from OPENCOL.TXT): Display, Sound, Input, Interface, Saves; 0 from the main menu, 1 from the GAME menu, where a new size changes the screen at once. (start here)
- `settings_new_game`: a new game takes the player's sound switches and the Game and Colony Report Options chosen in Settings.
- `settings_loaded_game`: a loaded game takes the player's sound switches over those the save holds.
- `settings_ask`, `settings_choose`, `settings_tell`: a Yes or No question, a question with its own answers, and a sentence with OK, in the game's popup.
- `settings_edge_scroll`, `settings_middle_drag`, `settings_wheel_zoom`: Input's three switches, which map_pan.cpp reads.
- `settings_left_drag`: Input's "Left button drags the map" (OPENCOL.INI `left-drag`), which world_view_left_pans reads.
- `settings_edge_scroll_speed`: Input's Edge scroll speed, 1 to 10 (5 the first): how fast map_pan.cpp and the world view's camera scroll at the window's edge.
- `settings_list_wheel`: the pixels a notch of the wheel moves a long list (OPENCOL.INI `list-wheel-pixels`, 4 to 64), which scroll_list.cpp reads.
- `settings_path_preview`: Input's "Show go-to routes", which path_preview.cpp reads.
- `settings_editor_click_paint`, `settings_set_editor_click_paint`: the map editor's Paint Without Shift, kept in OPENCOL.INI (`[Editor] click-paint`; src/mapedit/run.cpp).
- `settings_action_cursors`: Interface's "Action Cursors", which action_cursor.cpp reads.
- `action_cursors_on`: whether the action cursors show: Settings, or OPENCOL_ACTION_CURSORS=1 in a program without them.
- `action_cursor_classify`: what moving a unit to a square would do (none, talk, attack, landfall), read from the map's planes and the records without changing anything.
- `action_cursor_shape`: the pointer's 16 x 16 shape at a position, or NULL for the original's own; machine.cpp asks whenever it draws the pointer.
- `action_cursor_game_sprite`: the cursor sprite the game shows (drag_stop's and drag_start's call): only "TO" gives way to an action cursor.
- `action_cursor_move_begin`, `action_cursor_move_end`: OPENCOL_CURSOR_SELFTEST's view of every move (move_unit): classified first, move_is_legal asked on the side, compared after.
- `action_cursor_seen`, `action_cursor_seen_village`, `action_cursor_seen_question`: OPENCOL_CURSOR_SELFTEST: what a move did (a scout's talk, a village's menu, a battle, a battle's question first), from the game's own functions.
- `png_read_rgba`: a PNG's pixels as RGBA, or why it cannot be read.
- `settings_choose_file`: a file of the game's folders matching a pattern, chosen from a list ten to a page (the main menu's import of a 1994 save); its names may be longer than 8.3 (`dos_list`).
- `settings_choose_map`: Custom Scenario's list: every .MPX and every .MP without one, but the America map, long names too; says so when there is none.
- `settings_has_more_saves`, `settings_choose_more_saves`: Load Game's extra item: whether a quick save or an autosave exists, and the one chosen from their list.

Saves (saves.cpp):

- `saves_map_key`: Ctrl+S and Ctrl+L on the map: Quick Save into slot 11 (told on the message line) and Quick Load from it; false for any other key, or in the tests' program.
- `saves_autosaved`: after the original's autosave into slot 8 or 9, a copy kept as this turn's AUTOnnnn.SVX; the copies of this turn and later (another game's) are replaced, and the oldest past the count kept deleted.
- `saves_set_keep`, `saves_keep`: how many turns' autosaves are kept (0 to 99, 10 by default).

Map panning (map_pan.cpp):

- `path_preview_point`: at human_input's loop beside `map_pan_point`, opencol only (or OPENCOL_PATH_PREVIEW): the route of the unit dragged to the pointer's square, else of the player's unit on its way under the pointer (or the view cursor), else of the active unit's goto a click woke; worked out again only when the unit, its target or its moves changed.
- `path_preview_woken`: unit u's goto kept before orders_activate's click ends it, shown on the unit while it is active and has not moved.
- `path_overlay_draw`: the route drawn over the window's frame (ARGB) inside the map's view, a pixel wide and see-through (green for a goto, brown for a trade route's leg; where the goto's route reaches the fog, that route as far as it is seen and on from there the route the player would plan from what its nation has seen, grey on the fog's squares, to a "?"): a line with a dot a square, the turn's number where a turn ends, a frame on the target (yellow where something happens there: it boards, lands, meets a rumour or another nation) or a red cross where the goto stops short; nothing once human_input's loop is away (a popup, a menu, a page).
- `map_pan_point`: at human_input's loop, opencol only: the wheel chooses the VIEW menu's Zoom In or Zoom Out, the middle button drags the map, and the pointer resting at the window's edge scrolls it a square at a time, each step by `set_center` as a minimap click would. With the world view shown, the window's camera does all three and this returns.

The world view (world_view.cpp):

- `world_view_setting`, `world_view_set`: OPENCOL.INI's `world-view=on|off` (Display > World View).
- `world_view_follow`, `world_view_set_follow`: OPENCOL.INI's `follow-unit=on|off` (Display > Follow the Active Unit): the camera centres on the active unit each time it is chosen or moves.
- `world_view_wood`, `world_view_set_wood`, `world_view_wood_tile`: OPENCOL.INI's `outside-map=wood|black` (Display > Outside the Map), and the wood tile the window fills past the map's edges with (the game's `g_wood_tile`, drawn once by `fill_rect_tiled`).
- `world_view_point`: at human_input's loop, opencol only: the world drawn again where the game's data changed (all of it when the loop was away a second or more), the game's zoom and centre moved to the camera's, or, when the game moved its view or its cursor, the camera set gliding to that square if it is not well on screen (not to the middle of the game's view, which stops at the map's edges).
- `world_view_hidden_begin`, `world_view_hidden_frame`, `world_view_hidden_done`: Show Hidden Terrain (`map_frames`): begin starts a new showing, replacing any H restore still playing, and only once the world view is drawn and placed; each `g_map_frame` stage is queued for the world view, which dissolves it into its own whole-map picture at its own camera; done(false) shows the world again at once (any other key), done(true) lets the queued H stages put the layers back first. While the restore plays and the game takes input again, `world_view_point` keeps the loop live, so the pointer and the map's controls stay on the world's camera; only `world_view_cursor` suppresses the blink. If the view is put away during the dissolve, it abandons the animation and draws the whole world from the game's data when it returns.
- `world_view_frame`: at each of the window's frames: the same while the loop is away (a popup, the other nations' turns), the camera gliding to the game's view; the game's view is never moved there. The game's data is a key a square (its four planes' bytes, the records of the units, colony and settlement on it) and one for what every square depends on (the viewing nation, the selected unit, the view mode); a changed square is drawn again, in boxes of nearby squares.
- `world_view_slide_step`, `world_view_slide_sprite`: `slide_icon`'s unit (a `WorldSlide` while it slides): while it slides the world is drawn without it, and its picture (piece_draw at zoom 0, drawn once) moves between its two squares at the step the slide is at, timed between steps.
- `world_view_shown`, `world_view_live`, `world_view_animating`: the world is shown (the map screen of a game); human_input's loop waits for the player (the pointer goes through the camera); a unit slides, or did a moment ago (the pointer still goes through the camera).
- `world_view_map_rect`, `world_view_game_rect`: the game's map rectangle on its screen, and the world's pixels it shows.
- `world_view_picture`: the world's indexed pixels and the draw's generation.
- `world_view_cursor`, `world_view_background`, `world_view_cursor_icon`: the cursor's blink as the window draws it from the world's own pictures while the loop waits: the square bare (the world's background, no units) in the unit's off phase, or view mode's cursor (icon 19, drawn once at zoom 0) over it.
- `world_show`, `world_layers`: how the window shows a game pixel over the map by its tag (canvas.h): the world (`TAG_MAP`), the game's pixel in place (`TAG_UI`), or the game's pixel through the camera (`TAG_GAME`: an effect); the map rectangle as those two layers, each with the box holding its pixels (the window uploads that box alone, nothing when it is empty).
- `world_blink`: the square the window draws over the world for the cursor's blink, from `world_view_cursor`, `world_view_background` and `world_view_cursor_icon`.
- `world_compose`: the self-test's: the map as the window shows it through a camera at zoom 1, blended on the CPU from the same layers.
- `world_view_camera`, `world_view_pan`, `world_view_zoom_at`, `world_view_tick`: the camera, moved by the player, zoomed at a point, and its glide.
- `world_view_to_game`: a point on the map through the camera, as the point on the game's own map that shows the same place (the game's mouse).
- `world_view_left_pans`: a left press on the world's map while the loop waits, and Input's Left button drags the map: a drag from there pans the camera (the window holds the press back from the game), but from the active unit's square, the original's go-to drag.

Drawing on a canvas (canvas.cpp, canvas_draw.cpp; the game's drawing functions call these when their port is a canvas):

- `canvas_draw_icon`, `canvas_draw_icon_under`, `canvas_draw_icon_scaled`, `canvas_draw_icon_scaled_under`, `canvas_draw_icon_shadow`: the original's icon drawing, run on a band of the canvas's rows the icon covers.
- `canvas_tile_draw`: the same for the four terrain tile drawings (whole and small, over and under).
- `canvas_draw_text`: the same for a line of text, a band the font's height.
- `canvas_fill_rect`, `canvas_hline`, `canvas_vline`, `canvas_replace_colour`: flat versions of the rectangle operations, clipped to the port.
- `canvas_blit`: a copy between two ports, a canvas on either side, clipped, in the original's word order, so a port copied over itself smears as it did.
- `canvas_row_out`, `canvas_row_buffer`, `canvas_row_in`: one row of a canvas copied into DOS memory at C000:0000 for the original's file and string functions, and back.
- `canvas_unsupported`: an operation the canvases do not have: said once with its callers, and skipped.
- `canvas_stage_mem`: the staging area, C000:0000 in `g_mem`, memory the game never has.
- `canvas_band`, `canvas_band_void`: a canvas's rows copied into the staging area in bands of at most 64 KB, the original's operation run on each as a port of the canvas's width, then copied back (with or without a result).

### map_api.h: the game's map code for the map editor

Each call puts the editor's planes and size in place of the game's, runs the game's own code, and gives the game's back; the view, drawing and seeding calls also keep the data segment's globals and give them back.

- `map_api_planes`: the editor's four planes and its map's size, registered as native regions.
- `map_api_is_village`: the game's `is_village` on the editor's map: the tribe whose village a square holds, or -1.
- `map_api_find_continents`: the game's `map_find_continents`: the continent plane numbered, the regions' sizes and the overflow flags.
- `map_api_village_square`, `map_api_start_square`: the game's tests for where it places its own village and a nation's start square.
- `map_api_villages_room`: the most villages the game makes (`g_limits.settlements`).
- `map_api_resource_kind`: the resource a terrain carries (`g_terrain_bonus`, 0 read as 6 as `resource_at` does), -1 for no such terrain.
- `map_api_seeded`: the resources and rumours the game places from a seed on the editor's map.
- `map_api_nation_colour`: a European nation's colour.
- `map_api_unit_name`, `map_api_job_name`, `map_api_unit_icon`, `map_api_unit_holds`, `map_api_units_room`, `map_api_father_name`: the units a scenario places and the fathers it gives, from the game's tables (NAMES.TXT, loaded at start): a type's words, an expert's words, the icon the map draws (as `unit_icon`), the holds, the units a game holds.
- `map_api_view`: the view's squares, corners and tile size for a centre, zoom and pixel size (`ComputeViewParameters`).
- `map_api_draw_region`: squares rendered into the editor's screen as the game's map view draws them (`GenerateTerrainMapRegion`), as a pure draw.
- `map_api_minimap`: the game's minimap drawn into the editor's screen (`mini_redraw`), as a pure draw.

### map_layers.h: what an .MPX adds to a new game

- `map_layers_clear`: no layers: the game's own rules decide.
- `map_layers_load`: the layers of a new game's map's .MPX (resources, rumours, start squares, villages), for a map of the game's size: 1 when it has any, 0 none (or no .MPX), -1 when they cannot be read for a map of that size. (start here)
- `map_mpx_refusal`: why a map's .MPX cannot be read, in words for the player, or null.
- `map_layer_at`: a layer's value on a square: 0 or 1, or -1 when the map has no such layer (the lent layers' while lent).
- `map_layers_lend`, `map_layers_unlend`: the map editor's layers in place of the game's for a while (map_api.cpp).
- `map_layer_start`: a European nation's start square when the map places it (the new world's generation in map/generate.cpp, and voyages.cpp, where a ship sent to the map's own start square lands on it).
- `map_layer_villages`, `map_layer_village`: the map's exact villages: how many, and each one's tribe, square and capital flag (natives/settle.cpp places them).
- `map_layer_improvements`: the map's roads and plowed squares (IMPR), which a new game puts into its feature plane (start/game.cpp).
- `map_layer_units`, `map_layer_unit`, `map_layer_units_instead`: the units the map places (UNIT), each one's nation, type, job and square, and whether a nation's replace its standard start (start/game.cpp places them).
- `map_layer_year`, `map_layer_nation`: the scenario's start year and what a European nation starts with (SCEN): its gold, tax and Founding Fathers where the map sets them (start/game.cpp's scenario_start).
- `map_layer_plane`, `map_layer_set_plane`: a layer's bytes for a saved game, and a loaded game's back.

### mpx.h: the .MPX map file

- `mpx_error`: an .MPX or OCF error in words for the player.
- `mpx_from_planes`, `mpx_from_map`: a map written as an .MPX (its size, terrain, features and continents when any byte is set, the villages' text, the layers when given, the writer's name).
- `mpx_read_layers`, `mpx_free_layers`: an .MPX's layer chunks read for a map of a given size, and freed.
- `mpx_from_mp`: an original .MP (and its .MPP's text) converted to an .MPX.
- `mpx_to_mp`: an .MPX turned back into the .MP bytes and .MPP text the game reads, as dos.cpp serves them when the game opens NAME.MP.

### saves.h: the saves Load Game lists

- `saves_list`: the quick save and the autosaves kept, the latest first: their file names and their words (season, year and nation, read from each save's header).

### draw_check.h: pure draws

PURE_DRAW, GiveBack, BorrowedRecords and DrawCheck (classes and macros in the header) build on these.

- `draw_may_ask`: false inside a pure draw: a drawing update that would ask the player (a popup) runs only in the original's own drawing.
- `decide`: a question asked (the `DECIDE` macro wraps the call): the answerer's answer if it gives one, else the original's call, made there and once; logged either way.
- `decision_answered`, `decision_asked`: decide()'s halves: the answerer's turn, with what a popup not shown would have left (no speaker, no help, the text file closed, the name or number typed); and the log with the popup's answer.
- `decision_answerer`, `decision_logger`: register the one answerer and the one logger, returning the one before.
- `question_name`: a question's name by its number, for the log.
- `draw_check_begin`, `draw_check_end`: OPENCOL_DRAW_CHECK's copy of the game's state before a draw and the comparison after it: each changed range told once, and the run stopped in mode 1.
- `game_state_keep`, `game_state_give_back`: a pure draw's state kept and restored: the data segment's globals but the display's own, the map's planes, the port's native memory, the side tables and the count of `rand()` calls; the square index is built again when units moved.

### debug_env.h: the environment switches

- `debug_env`: a switch's value, or null when unset.
- `debug_env_on`: true when a switch is set, and neither empty nor "0".
- `debug_env_help`: the table of every switch, the programs that read it and what it does (`--help-env`).

### log.h: the run's log

- `log_open`, `log_path`: OPENCOL.LOG in the player's folder (main.cpp), the two before kept as .1 and .2; its first lines name the build and the system. (start here)
- `log_msg`: a line of a kind (game, date, out, port, warn, error) from any thread; warn and error also on stderr, as before.
- `log_popup`: Popup_exec's read-only hook: a message shown while a game is played, with the choice taken, under the date.
- `log_game_output`, `log_text_mode`, `log_game_output_lines`: the game's writes to its standard output and error, a line at a time, and how many since it last set the text mode (an error's text when it exits with 3).
- `log_tail`, `log_game_output_tail`: the last lines of the log and of the game's output, for a report.
- `log_build_line`: "OpenCol VERSION (system, architecture, compiler)".
- `log_shorten`: text with the home folder written as ~.

### crash.h: crash reports

- `crash_open`, `crash_closed`: the run's marker OPENCOL.RUN written (a marker left behind is reported from its run's log first), and removed at a clean exit. (start here)
- `crash_folders`, `crash_note_save`: the game's and the saves' folders, and the last save written, for the report.
- `crash_report`: the run stops on an error: logged, CRASH-YYYYMMDD-HHMMSS.txt written, the player told (`backend_crash_message`); once a run.
- `port_fatal`: a failed check (the memory checks, the classic, index, table and draw checks): its text on stderr with the native stack, a report, abort().

### host_os.h: the system, for the log and the reports

- `host_os_name`: the system and its version ("Darwin 25.5.0", "Windows 10.0.19045").
- `host_pid`, `host_pid_alive`: this process's id, and whether another still runs (a marker of a run still going is not a crash).
- `host_backtrace`: the native stack, a frame a line as module+offset, which the release's symbols name.

### fiber.h: the game on a stack of its own

- `fiber_create`, `fiber_destroy`: a fiber that will run a function on its own stack (outside Windows, a guard page below it), and its end.
- `fiber_resume`, `fiber_yield`: from the host, run the fiber until it yields (1) or returns (0); from the fiber, back to the host.
- `fiber_running`: 1 when called on a fiber, so `port_yield` knows whether to switch or do the host's work in place.

### run.h: the run's clock, keys and yields

- `port_configure`: the tests' clock (each tick read adds one) and the seed (defined in src/platform/machine.cpp).
- `port_keys`: the keyboard script (defined by the backends: headless.cpp's pairs of polls and key, sdl.cpp's `--keys`, milliseconds and key).
- `port_yield`, `port_yield_wait`: a polling place's turn for the host: on a fiber, a switch back to the host's loop with the wait the game asked for; without one, `backend_host` done in place. (start here)

### game_limits.h: the game's limits

- `port_set_limits`: the tests' only: units, colonies, settlements and routes raised for a run, refused past what each table can hold.
- `port_set_map`: the tests' only: a new world of another size, and maps up to its squares loaded.
- `port_open_maps`: opencol's start: a loaded map or saved game may be as big as a map can be; a new world stays 58 x 72.
- `port_open_routes`: opencol's start: up to 100 trade routes (`ROUTES_PLAYER`), not 12; not in a recorded session.

### random_streams.h: OpenCol's own random numbers

- `random_stream`: a stream's next 32 bits (PCG32, its state a row of the side table RANDOM, seeded for a new game from `rand()`'s state without a draw).
- `random_stream_range`: an integer from lo to hi, without bias.

### script.h: Lua scripts in a sandbox

- `script_new`, `script_close`: a sandboxed Lua state with its limits (memory, milliseconds per run, print; 0 the defaults) and its rng's seed, and its end. (start here)
- `script_load`: a script's text (never bytecode) loaded under its chunk name and its top level run; a table it returns is where `script_call` looks first.
- `script_call`: a function of the script called by name with integers.
- `script_results`, `script_result_type`, `script_result_int`, `script_result_number`, `script_result_string`: the last load's or call's results.
- `script_error`: its error for the player, one line ("pangaea.lua:12: ..."); the log has the stack.
- `script_memory`: the bytes the state uses.
- `script_open_classic`: the table `classic` opened in a state, for a map generator: the original's generation calls, which work only while build_map runs that generator, and C's integer arithmetic (`i16`, `i8`, `div`, `mod`, `sar`).

### watchdog.h: a time limit on what a thread runs

- `watchdog_arm`, `watchdog_disarm`: this thread armed for so many milliseconds, a callback called once when they are up, with the thread stopped wherever it is (only what is safe in a signal handler); and the arming ended. One thread at a time. (start here)
- `watchdog_pause`, `watchdog_resume`: the time between them not counted (the game's own work inside a script's run).

### mapgen.h: the New World's generator, chosen

- `mapgen_new_world`: build_map(0)'s block by the generator chosen; a script that fails is logged and the original's block runs from `rand()` as it found it. (start here)
- `mapgen_use`, `mapgen_using`: the generator by name (`original`, `classic-cpp`, a `.lua` path), in place of OPENCOL_MAP_GENERATOR, and the one build_map(0) runs now.
- `mapgen_active`: whether a generator runs (1), or the tests' session without a map (2).
- `mapgen_width`, `mapgen_height`, `mapgen_choice`: the map's size and the CUSTOMIZE choices 0 to 4.
- `mapgen_get`, `mapgen_set`: a byte of plane 0, 1 or 3, addressed as `buffer_get` does, within the original's reach (one square past each edge).
- `mapgen_fill`, `mapgen_fill_rect`, `mapgen_frame_rect`, `mapgen_copy`: `port_fill`, `fill_rect`, `frame_rect` on a plane, and a plane's bytes copied over another as do_rivers copies them.
- `mapgen_rand_range`: rand_range on the original's `rand()`, its state held by the generator and handed back, with its count, before any call into the game and at its end.
- `mapgen_stopped`: whether a game call threw under the generator (the player quit): the script is stopped and the exception thrown again after it.
- `mapgen_find_continents`, `mapgen_region_size`, `mapgen_water_access`, `mapgen_build_check`, `mapgen_ocean`, `mapgen_on_map`, `mapgen_is_ocean`, `mapgen_terrain_at`: the game's calls the original's block makes.
- `mapgen_per_area`, `mapgen_per_width`: the generator's amounts scaled to the map's size, as generate.cpp scales them.
- `mapgen_dir`: the direction tables (`g_dir_dx/dy`, `g_ortho_dx/dy`, `g_ring_dx/dy`) by number.
- `mapgen_leave`: what the original's block leaves: `g_land_count`, the land's box (`g_x_lo`, `g_y_lo` bytes; `g_x_hi`, `g_y_hi` counts, whole on a bigger map) and build_map's x.
- `mapgen_rivers_begin`, `mapgen_rivers_end`: do_rivers' two DOS_LOCALs (move, ni) pushed where do_rivers keeps them, and popped with their last values.
- `mapgen_last_block`: the tests': `rand()`'s state and count where the last block began and ended.
- `mapgen_test_open`, `mapgen_test_close`: the tests': the calls open without a map (the rand session), and closed, `rand()` handed back.
- `mapgen_planes_copy`: the tests': the four planes' squares, as `buffer_get` reads them.

### i18n.h: OpenCol's words in the player's language

- `i18n_set_language`, `i18n_language`: the language by its code ("de", "pt_BR"; "en" or "" for English): 1 when its catalogue was found, else 0 and English; and the one chosen.
- `i18n_folders_set`: the game's folders are known (`port_run`): the language is read again at its next word, so a translator's LANG.po there is found.
- `tr`, `tr_n`: the text under a key in the game's characters (the key itself when the catalogue has none), and its plural form for n.
- `trf`, `trf_n`: the same, formatted with the arguments its conversions name (positional `%1$d` too, so a translation may reorder them); returns the length written. (start here)

### port.h

port.h declares no function of its own: it is the include every file of the game and the port starts with.

### mem.h: the original's memory and the pointers stored in it

The game runs on a copy of the 16-bit machine's memory, `g_mem`. Code holds native pointers; records hold `far_ptr`, `near_ptr` and `code_ptr` values, which convert through these functions.

- `mem_set_ds`: sets the data segment (DS) and `g_dgroup`, and empties the string pool, the shadow stack and the pointer-form records; `port_load` calls it.
- `mem_far_of`: a native pointer as the seg:off the original would have stored: a native region's tag segment, a function's code address, the DOS block's own segment, the far data segment, DGROUP, or the screen at A000; a port string is copied into DGROUP first (by its text, as `mem_near_of`).
- `mem_near_of`: a native pointer as its offset in DGROUP; a port string is copied in by its text, once per text, so a string whose text has changed since (a colony's name past the 48th, renamed) gets a copy of its new text; a pointer outside the data segment stops the run.
- `mem_far_peek`: the seg:off a pointer reads as without storing it (a native local reads as DS and its low bits); behind `FP_SEG` and `FP_OFF`.
- `mem_at`: the byte at seg:off, in the original's memory (a moved table's row for a projected byte) or in a native region.
- `mem_lin`, `mem_mapped`: the address map: a linear address, or a pointer into `g_mem`, as the game reaches it: a byte of a moved table's projection is its native row's, a byte of a projected map plane its native plane's, any other the 1 MB's (two comparisons).
- `planes_native_at` (projection.cpp): the address map's slow path for the map's planes: the native plane's byte for a linear address in a projected plane's DOS block (the bytes between two blocks stay the 1 MB's).
- `projection_native_at` (projection.cpp): the address map's slow path: the row byte for a projected linear address.
- `projection_before` (projection.cpp): a native table's entry below 0 (the units' -1: the terrain rows), the bytes before its projection as the address map reads them; out of line, so that the table's `[]` stays small enough to inline.
- `mem_far`, `mem_near`: a stored far value or near offset back to a native pointer (0 gives NULL), through the address map.
- `mem_load_rel`: the address of a far data segment given relative to the load segment, as the link map gives it.
- `seg_byte`: the byte at seg:off as a reference, for the code ported from assembly (offsets wrap inside the segment): the drawing's inner loops, outside the address map (its comparison there cost a fifth of a turn).
- `mem_planes_redirect`, `planes_redirect` (projection.cpp): a seg:off inside a projected map plane turned into its native region's tag and offset, once per port operation (`fill_rect`, `hline`, `vline` and the blits' `pixel_normalized`), so that the generator's operations on `g_plane0_port`..`g_plane3_port` write the native planes through `seg_byte`.
- `mem_literal`: a string literal of the game's code (`LIT`) as the original had it: found by content in the data segment as loaded, or copied into DGROUP once.
- `mem_literal_at`: the same at a fixed DGROUP offset (`LIT_AT`), where the data segment holds several copies; stops the run if the bytes there are not the literal.
- `mem_snapshot_initial`: keeps the data segment as loaded, which `mem_literal` searches.
- `mem_copy_string`: copies a string into the original's stack area in DGROUP and gives its offset (the program's arguments, literals the data segment lacks).
- `mem_normalized`: a pointer normalized as Microsoft C's huge pointers are; far pointers stored at or past it, in the same 64 KB and DOS block, take its segment from then on.
- `mem_formed`: the same with a given segment (a pointer handed out from an arena keeps the arena's segment).
- `mem_forget`: drops those segment records for a range of memory; called when DOS frees a block.
- `mem_code`, `mem_code_of`: a far code address to the port's function and back, through the generated code table; an address or function the table lacks stops the run.
- `mem_bad_int`: stops the run when an integer other than 0 is stored as a pointer.
- `mem_callers`: writes the names of the calling functions to a log, by the native symbols (not on Windows).
- `classic_check`: on a path only a raised limit needs, stops the run when OPENCOL_CLASSIC_CHECK is set, so the corpus replays prove the classic game stays on the original's paths.
- `classic_check_failed`: prints which path was taken and stops the run.
- `mem_region`, `mem_region_drop`: registers a block of the port's own memory (at most 64 KB) as a native region reached by far pointers with segment FFF0 + n, and frees its slot again.
- `mem_region_projected`: the same for a projection's native rows (a projected map plane): `seg_byte` reaches them by the tag, but `mem_far_of` stores a pointer into them as the projection's 1994 address.
- `mem_region_size`: a region's size in bytes (0 for a free slot).
- `mem_native_alloc`, `mem_native_free`: a new zeroed 64 KB native region (a bigger map's planes) as a far pointer, and gives it back.
- `mem_native_hash`: continues a hash over the bytes of every allocated native region.
- `mem_native_size`, `mem_native_keep`, `mem_native_give_back`: the allocated regions' bytes saved into a buffer and restored, for a pure draw.

### projection.h: the tables moved out of the original's memory

A moved table's rows are native and the truth; the 1 MB holds its projection (the original's entries, layout and address), written at the sync points, where the tests compare that memory. Between them nothing reads or writes the projection by address (docs/memory-plan.md).

- `projection_rebase`: the address map for the data segment set now (`mem_set_ds`).
- `projection_address_of`: the 1994 address of a native byte inside a moved table's original entries (`mem_near_of`, `mem_far_of` and `mem_far_peek` store it); false for any other pointer.
- `projection_read`, `projection_write`: the projections read whole into the rows (`port_load`: the EXE's bytes), and the rows' original entries written whole to their places; for the native counts, whose projection is written with every write, both take the bytes that differ from their values' low bytes.
- `projection_take_changes`: the projections' bytes that differ from what was last written there, taken into the rows: what a test or the original's machine code wrote by bytes.
- `projection_run_start`, `projection_checkpoint_before`, `projection_checkpoint_after`, `projection_run_end`: the sync points of a run (`port_run`, `port_checkpoint`): a checkpoint writes the projections before its callback and takes back what the callback wrote; with OPENCOL_PROJECTION_TRAP the projections are poisoned between sync points and the poison must be intact at the next one, or the run stops naming the table. (start here)
- `projection_keep_size`, `projection_keep`, `projection_give_back`, `projection_hash`: the moved tables' original entries kept and given back by a pure draw, and hashed by the draw check (the rows past them are `port_native_keep`'s).
- `port_memory_changed`: the tests: the 1 MB was written by bytes while the game waits (a test's writes, a state loaded): the projections' changes taken into the rows and the square index built again.
- `port_memory_sync`: the tests: the projections written, so that the 1 MB shows what a call into the game did to the moved tables.
- `planes_rebase`: the projection of the map's planes follows the four DOS blocks `g_plane0`..`g_plane3` point at (`set_plane_ports`, and every sync point): begun on them (their bytes read into the native planes), moved, or left as it is when the pointers are no DOS blocks of the game's (a bigger map's regions, the editor's planes).
- `projection_plane_address_of`: the 1994 address of a projected plane's native byte (`projection_address_of`, `mem_normalized`).
- `planes_views_reset`: the per-plane views of `plane_byte` (dgroup.h) made again at their next use; called when a region or the planes' projection changes.
- `projection_dos_block_changing`: DOS frees or resizes a block (dos.cpp): a projected plane's block is written back first and the planes are the 1 MB's until the game allocates them again.

### msc.h: Microsoft C's run-time library as the game used it

Random numbers and formatting:

- `msc_rand`: Microsoft C's rand() bit for bit, with its state in the original's memory; counts every call for the checkpoints and can log each one (PORT_RANDLOG).
- `msc_srand`: sets the rand() state from a seed.
- `msc_rand_state`: reads the rand() state without drawing a number (random streams).
- `msc_rand_restore`: sets the rand() state back without counting a draw (a map generator hands it back, mapgen.cpp).
- `msc_sprintf`, `msc_vsprintf`: printf formatting with Microsoft C's widths (%d and %x take 16 bits, the l family 32).
- `msc_printf`, `msc_fprintf`: the same written to standard output or to a FILE.

Files (a FILE is Microsoft C's 8-byte record in the original's `_iob`; buffers are 512 bytes of the original's stack area):

- `msc_fopen`, `msc_fclose`: opens a file through the DOS layer into a free `_iob` slot (text mode unless "b"), and closes it, flushing and freeing its buffer.
- `msc_fread`, `msc_fwrite`: reads and writes items through the FILE's buffer.
- `msc_fgetc`, `msc_fputc`: one byte in or out.
- `msc_fgets`, `msc_fputs`: one line in, a string out.
- `msc_filbuf`, `msc_flsbuf`: refill a read buffer and drain a write buffer; the game's `getc` and `putc` macros call them when the buffer runs out.
- `msc_fflush`: writes out what a FILE has buffered (a read buffer is emptied).
- `msc_setbuf`: gives a FILE the caller's buffer, or makes it unbuffered.
- `msc_fseek`, `msc_ftell`, `msc_rewind`: moves in a file, and tells the position.
- `msc_fgetpos`, `msc_fsetpos`: the position as a 32-bit value, read and set.
- `msc_remove`: deletes a file (only from the write directory).
- `msc_read`: reads from a DOS handle, text mode translated.
- `msc_filelength`: a handle's file length, the position kept.
- `_dos_read`, `_dos_write`: raw reads and writes on a DOS handle.
- `_dos_findfirst`, `_dos_findnext`: lists files matching a pattern, the search state kept in the `find_t`.

Numbers, strings and the rest:

- `msc_itoa`, `msc_ltoa`, `msc_ultoa`: a number as text in a radix (signed in base 10 only, other bases show the bits).
- `msc_atoi`, `msc_atol`: text to a number.
- `msc_strcpy`, `msc_strcat`: copy forward a byte at a time, as Microsoft C did, so the game's overlapping copies (shifting a string left over itself) keep working.
- `msc_strupr`, `msc_strlwr`: a string upper-cased or lower-cased in place.
- `msc_stricmp`, `msc_strnicmp`: case-insensitive comparisons; a NULL near pointer reads DS:0, as the original's did.
- `msc_memmax`: the largest free near-heap block; always 0 in the port.
- `msc_getenv`: always NULL: the port's environment names nothing the game asks for.
- `msc_time`: the time in seconds: the host's clock, or the virtual clock so a test run repeats.
- `msc_exit`: closes the game's open files and ends the program.
- `msc_execv`: the game starting another program (the debug demo's end): the run stops there.

### dos.h: the DOS services, over the original's memory

Memory (a chain of memory control blocks in `g_mem`, first fit, so blocks land where they did in the original):

- `dos_mem_init`: builds the chain: the program's block after its PSP, then free memory up to the top segment.
- `dos_alloc`: allocates a block of paragraphs (int 21h 48h), or gives 0 and the largest free size.
- `dos_free`: frees a block (int 21h 49h) and forgets its pointer-form records.
- `dos_resize`: grows or shrinks a block (int 21h 4Ah), or gives the largest size it can take.
- `dos_block_of`: the allocated block holding a linear address (`mem_far_of` uses it to pick a pointer's segment).
- `dos_psp`: the program's PSP segment.
- `dos_owned_block_bytes`: the size of the block the program allocated at a segment, read from that block's own header (no walk of the chain), or 0: how `planes_rebase` knows the planes are the game's DOS blocks.

Files (the game's folder is read-only; what the game writes goes to a write folder, which is looked in first):

- `dos_set_dirs`: sets the game's folder and the write folder.
- `dos_set_read_also`: the folders read between them, never written (opencol's `maps/`, then its own folder).
- `dos_open`: opens a file by its DOS name, case-insensitive; a file opened for writing is copied to the write folder first. It also serves OpenCol's built-in text file and an .MPX map as the .MP and .MPP the game asks for.
- `dos_create`: creates or truncates a file in the write folder.
- `dos_close`: closes a handle.
- `dos_read`, `dos_write`: reads and writes on a handle.
- `dos_seek`: moves a handle's position.
- `dos_delete`: deletes a file of the write folder; the game's own files are never deleted.
- `dos_find`: the next file matching a pattern, from both folders, sorted and upper-cased; an .MPX shows as the .MP the game looks for.
- `dos_has_file`: 1 when a file of that exact name is in either folder.

### dos_files.h: the port's own whole-file access

- `dos_read_whole`: reads a whole file, from the write folder or else the game's, without a handle.
- `dos_file_time`: when that file was last written, for the save browser's "Saved" line.
- `dos_replace`: replaces a file in the write folder at once (written to a new file, then renamed over it), optionally keeping a copy for PORT_SAVES; svx.cpp writes the .SVX saves and the load's scratch stream with it.
- `dos_list`: every file matching a pattern, as `dos_find` lists them but of any length up to `DOS_NAME_MAX` (dos.h) less one, where `dos_find` keeps to the 12 characters of DOS's 8.3: the names the port's own menus offer (Custom Scenario, Import 1994 save...).

### load.h: starting and running the game

Loading and running:

- `port_load`: loads the player's VICEROY.EXE into `g_mem` as DOS does (relocations, PSP, DOS version), snapshots the data segment and sets up DOS memory. (start here)
- `port_run`: runs the game's main with its arguments, copied into the original's memory; returns the exit code, or -1000 when the run stalled. (start here)
- `port_stall_reason`: why the last run stalled.
- `port_request_stop`: from a checkpoint callback, ends the run there.
- `port_restart_request`, `port_restart_wanted`: Exit to Main Menu: the game ends and the program is loaded and run again; the flag is read once.
- `port_editor_map_set`, `port_editor_map`: the map a game was started on from the map editor (Play This Map), kept across runs.
- `port_return_to_editor_request`, `port_return_to_editor_wanted`: Return to Map Editor: a restart that goes back into the editor with that map; read once.

Tests and checkpoints:

- `port_set_checkpoint`: sets the callback called at the original's checkpoint places.
- `port_checkpoint`: a checkpoint (1 at the natives' turns, 2 at the new turn's bookkeeping, 3 at input steps): checks the side tables, calls the callback with the rand() count, and stops if asked.
- `port_screens`: turns on kind 3 checkpoints before each scripted key or mouse step (defined in src/platform/headless.cpp).
- `port_rand_calls`: the number of rand() calls so far in this run.
- `port_trace`: with PORT_TRACE naming the function, logs its first argument words as the oracle's trace does.
- `port_scenario`: sets up the test scenario: declare independence, and/or hand every human nation to the computer.
- `port_scenario_hook`: at the mercenaries offer, once: turns autoplay on, runs the declaration if asked, hands the humans' nations to the computer.
- `port_skip_human_turn`: 1, once, after the scenario hook: the human turn then is skipped.
- `port_answer`, `port_answers_clear`, `port_decision_count`, `port_decision_get` (decisions.cpp): the rules tests' answers to questions by id, and the log of the questions asked (tests/rules/game.py's `answer` and `decisions`).

### ocf.h: OpenCol's file container (.SVX and .MPX)

A file is a header and a list of chunks, each with an id, a version, flags (REQUIRED, KEEP) and a CRC. Writer and reader work on memory.

- `ocf_begin`: starts a file in a memory buffer: magic, guard bytes, container version.
- `ocf_chunk`: writes one whole chunk.
- `ocf_open`, `ocf_close`: start and finish a chunk written in pieces (the length and CRC are filled in at the close).
- `ocf_put`, `ocf_put_u16`, `ocf_put_u32`: bytes and little-endian integers into the open chunk.
- `ocf_end`: writes the closing "END " chunk and gives the first error, or OCF_OK.
- `ocf_free`: frees a writer's buffer.
- `ocf_read`: checks a file's header (magic, guard, version) before walking it.
- `ocf_next`: the next chunk, its CRC checked; 0 at the end, -1 on an error.
- `ocf_unknown`: what to do with a chunk the reader does not know: refuse the file if it is REQUIRED, else skip it.
- `ocf_is`: 1 when a chunk has the given id.
- `ocf_fields`: starts reading the fields of one chunk's data.
- `ocf_get_u16`, `ocf_get_u32`, `ocf_get`: the next field; a read past the end gives 0 or NULL and marks the reader short.
- `ocf_crc32`: zlib's crc32, continued.
- `ocf_error`: an error code's text.

### svx.h: the .SVX saved game around the game's own save and load

The game still writes and reads the original's save stream through its FILE; these functions turn that stream into an .SVX and back. For a game the original can hold, the chunks' data in order is the original's .SAV byte for byte.

- `svx_save_begin`: the scratch file name the game opens to write its save stream. (start here)
- `svx_save_end`: after the game closes it, cuts the stream into an .SVX and puts it in the slot at once; the scratch file is deleted either way.
- `svx_load_begin`: the file name the game opens to load a slot: a scratch file with the .SVX's stream rebuilt, or the slot's .SAV when there is no .SVX (an .SVX it cannot read is handed over as it is, and the game refuses it). (start here)
- `svx_load_end`: removes the scratch file after the load.
- `svx_streaming`: 1 while the game reads an .SVX's stream (only then is the OpenCol part read).
- `svx_prefer_sav`: makes the next loads read the slot's .SAV even beside an .SVX (the import of a 1994 save).
- `svx_slot`: what a slot's .SVX is for the load menu: none, fine, damaged, newer, or not a saved game, with the menu's label and a sentence saying why.
- `svx_slot_is_sav`: 1 when the slot loads an original .SAV (it has one and no .SVX).
- `svx_from_stream`: cuts a save stream into .SVX chunks, one per record, the OpenCol part's records as chunks of their own (when the game saves, `svx_save_end` adds the map's picture, a THMB chunk: save_browser.h), and an INFO chunk naming the writer, the features the file needs (`rule:NAME` for each option that changes the simulation) and the game's rule options.
- `svx_to_stream`: joins an .SVX's chunks back into the save stream, refusing chunks out of place, unknown REQUIRED chunks, REQUIRED side tables this build does not have, and a RULE chunk with a REQUIRED option or value this build does not have.

### side_tables.h: OpenCol's own per-entry state beside the original's tables

A side table is native memory with one row per unit, colony or settlement (or a fixed number of rows of its own). It follows the original's table through the hooks in tables.h and is saved as a STAT chunk.

- `side_row`, `side_state`: a table's row at an index, and its own state, as a typed reference. (start here)
- `side_table_find`: the registered table with a name.
- `side_tables`: every registered table.
- `side_tables_keep`, `side_tables_give_back`: every table's rows, state and length saved into a buffer and restored (a pure draw).
- `side_tables_hash`: a hash of every table, for the draw check.
- `side_table_record_size`, `side_table_write`: a table's record in the OpenCol part of the save stream: its size, and writing it. A table whose `kept` says the game has no use for it is not written (`CARRIER`, src/game/units/passengers.cpp, only with its rule option on: a Classic game writes no REQUIRED STAT chunk).
- `side_tables_loading`: before a load: every table marked as not yet read.
- `side_table_read`: reads one table's record into its table; a table this build does not know, or of another version or layout, is skipped (`side_tables_loaded` then gives it its defaults).
- `side_tables_loaded`: after a load: the tables the save did not hold are reset to their defaults.
- `side_table_given`: a table saved by a record of its own (`SIDE_OWN_RECORD`: the units' native fields, the `UEXT` record) was read from it: its length set, and not reset by `side_tables_loaded`.
- `side_table_known`: 1 when a saved table's record matches a table of this build (name, version, layout); an .SVX with a REQUIRED one that does not is refused.
- `entity_id`: the lasting id of a unit, colony or settlement at an index (never reused in a game, kept in saves); 0 when there is none.
- `entity_index`: the index of the entry with an id now, or -1.

### rules.h: the rule options

Each option has a stable number, a name, its values (0 is always the original's rule) and its kind: RULE_CHOICE (it only takes away a choice the player has anyway) or RULE_SIMULATION (it changes what the game does). A game keeps its options from its start to its end.

- `rule`: the game's value of an option; at each change `if (rule(RULE_X)) the option's lines; else the original's lines`. (start here)
- `rule_info`, `rule_named`: the table's k-th option, and the option of a name.
- `rules_text`: the game's options that differ, as `NAME:VALUE,...` ("" for the original's rules), as the log, a crash report and a save's INFO show them.
- `rules_choose`: the options the next new game takes, from OPENCOL.INI's `[Rules]` lines, joined (settings.cpp); a name or value this build lacks is left out and logged.
- `rules_new_game`: a new game takes the chosen options (the original's while OPENCOL_RECORD records a session), and logs them.
- `rules_record`: the game's options as the RULE record's bytes (number, value, flags, name each); none when every option is the original's.
- `rules_loading`, `rules_load_record`, `rules_loaded`: a load resets the game's options to the original's, sets those its saved game's record holds (one this build lacks, not REQUIRED, is logged and played by the original's rule), and logs them.
- `rules_record_known`: whether this build can play a RULE record: 0 when a RULE_REQUIRED entry names an option or a value it lacks (the .SVX is refused).
- `rules_record_required`: whether a RULE record holds a RULE_REQUIRED entry (its chunk is then REQUIRED).
- `rules_record_text`: a RULE record's options as text, or its REQUIRED ones as INFO's features (`rule:NAME`).
- `port_set_rule`, `port_rule`: the tests': an option set by its name in the game being played and for the next new game, and its value read.

### numbers.h: typed numbers

- `nation_num`, `village_num`, `unit_num`, `goods_num`, `job_num`, `father_num`: a plain number as its typed id (`.v` reads it back), where the game's code calls the port's typed interfaces.

### village_notes.h: what a nation was told at a village

A note per European nation and village (keyed by the village's square, checked against its tribe), outside the 1994 memory. The hooks only copy what the game has just said or worked out: no random draw, nothing written in the game's memory.

- `village_note_chief`: the chief's greeting to a human scout (CHIEFHOWDY): the skill, the three wanted goods, and the goods the village sells. (start here)
- `village_note_skill`: the skill named to a colonist who would live there (LEARNSTAY, either answer).
- `village_note_wants`: the wanted goods named to a trader (BRING).
- `village_note_prices`: `village_prices`' goods in price order, copied for the sale list (the game sorts its prices in place).
- `village_note_sells`: the goods named to a trader who sold cargo (BUYWHICH).
- `village_notes_clear`: none: a new game's, or a 1994 .SAV's.
- `village_note_view`: a nation's note at a village, for the Village Adviser.
- `village_refuses`: whether a village would refuse a good now (the good it last bought or sold, or a failed haggle's), or sells nothing (-1): the village's own state; such goods are drawn faded.
- `village_notes_draw`: the sidebar's lines under the village block (Scouted, Teaches, Sells, Wants).
- `village_notes_show`, `village_notes_shown`: opencol's switch (Settings > Interface), and whether the lines are drawn (OPENCOL_VILLAGE_NOTES for the tests).
- `village_notes_size`, `village_notes_put`, `village_notes_load`: the VNOT record's length and bytes for a saved game (tables.cpp, record 7), and a loaded game's back.
- `village_advisor`: the Village Adviser's page and loop: the village chosen, or -1.
- `village_advisor_key`: whether a key is the adviser's (Shift+F9) in opencol.

### congress_choice.h: the Founding Father choice's cards

The cards replace the original's items only when opencol's switch is on; they ask Q_NEXT_FATHER and return what the popup returns. They call no rule function and draw no random number (tests/rules/test_congress_choice.py proves the same keys choose the same fathers as the popup).

- `congress_choose`: the cards and their loop: the category + 1 chosen, -1 for Esc; F1 or a right click sets `g_dialog_help_used`. (start here)
- `congress_summary_text`: a father's one line on what he does (the catalogue's congress.*).
- `congress_now_text`: what a father would change for a nation now, from what the player can see: Fugger's boycotts, La Salle's stockades, Revere's muskets, Pocahontas's tribes, Las Casas's converts, de Brebeuf's missions, Brewster's recruits, Paine's tax; empty for the rest.
- `congress_face`: a father's 20 x 20 face and his picture's palette, read from CC-nn.SS.
- `congress_details_show`, `congress_details_shown`: opencol's switch (Settings > Interface), and whether the cards are shown (OPENCOL_CONGRESS_DETAILS for the tests).

### scroll_list.h: a list that scrolls

A list's state is a `ScrollList`: its count, the rows shown, the rows' area, the chosen row, the view as a pixel offset and where it glides to, the bar's colours, the pointer's grip between turns, and the page kept without its rows.

- `scroll_list_init`, `scroll_list_set_count`: a list over count rows, rows at a time; and a new count, the view and the choice back at the top.
- `scroll_list_text_w`: the width the rows may use beside the bar.
- `scroll_list_first`: the first row any of which shows.
- `scroll_list_row_at`: the row under the pointer, or -1 (the bar's area is not a row).
- `scroll_list_moving`: whether the view is still gliding (the screen's loop then does not wait for the clock's tick).
- `scroll_list_keep`: the page as drawn without its rows, kept.
- `scroll_list_draw`: the kept page, the rows that show at their pixel offsets, the page again over what spilled outside the rows' area and under the bar, then the bar.
- `scroll_list_wheel`, `scroll_list_glide`: for a list that takes only the wheel (the sidebar's): the wheel's turns since the last call, the view moved by them; and the view where its glide is now.
- `scroll_list_input`: one turn of a screen's loop: the keys (Up/Down, PgUp/PgDn a whole window, Home/End), the wheel and a trackpad (`list-wheel-pixels` pixels a notch, fractions kept) and the bar (an arrow's click a row, held a steady scroll a pixel at a time; the track pages; the thumb drags), the glide on the host's clock (at once headless); what moved and whose the key and the click were.
- `popup_scroll`: a popup the caller made, its items shown a window at a time and scrolled inside it (the popup's size: a window of the widest item and the bar); the item taken, from 1, or 0. A list that fits is the popup's own Popup_exec.
- `popup_scroll_items`: the same with each item's key, greyed items (not taken) and lit ones, `|` columns, the item to open on, and F1 or a right click for help when `g_popup_help`; the key taken, or 0.

### combat_detail.h: the full combat analysis

Noting a step reads the game and writes only this file's lists: the fights, their rolls and the AI's estimates are the same with the switch on or off (tests/rules/test_combat_detail.py). The window does to the game what the original's does (the current colony and village, a bit of `g_combat_flags[1]`).

- `combat_note_base`, `combat_note`, `combat_note_defence`: a side's strength begun (its list emptied), a step of it (nothing when it changed nothing), and `get_defense`'s one bonus split into the place's and the fortification's steps. (start here)
- `combat_note_total`, `combat_note_steps`: a side's last strength and its steps, for the tests.
- `combat_detail_window`: the window, from `combat_show_attack` in place of `combat_analysis`: each side's unit, its steps, its combat strength, and the attacker's chance to win.
- `combat_detail_show`, `combat_detail_shown`: opencol's switch (Settings > Interface, Combat Analysis: Full, on by default); the tests' program shows the original's.
- `combat_difficulty_show`, `combat_difficulty_shown`: whether the full analysis lists the difficulty level's steps (Settings > Interface, Combat Difficulty: Shown, on by default); hidden, they still count in the strengths and the odds.

### turn_report.h: the colonies' turn messages on one page

- `turn_report_begin`, `turn_report_end`: around the colonies' turns in `new_turn_bookkeeping`: the list emptied (a human nation's, the report on), and after them the page when they said anything. (start here)
- `turn_report_collecting`: whether `possible_popup` gives its message to the report instead of showing it.
- `turn_report_add`: a colony message kept: its key, the popup's text, the short form from the popup's arguments, the colony's square; then what the popup's end would have left (as `popup_not_shown`).
- `turn_report_page`: the page and its loop (also REPORTS > Turn Report): the last turn's messages, a click opening the colony and coming back.
- `turn_report_key`: whether a key is the report's (Shift+F10) in opencol.
- `turn_report_show`, `turn_report_shown`: opencol's switch (Settings > Interface, off by default), and whether the report is on (OPENCOL_TURN_REPORT for the tests).

### colony_names.h: the die in the founding name box

- `colony_name_pick`, `colony_name_founded`: with the die on, the name `perform_orders_build` founds with (a computer player's random and free, a human's the next free in list order), and the human's suggestion counted when the colony is founded with it. (start here)
- `colony_name_die_begin`, `colony_name_die_end`: around the founding box: the die is in its edit field, the power's list read.
- `colony_name_die_room`, `colony_name_die_draw`, `colony_name_die_hit`: the die's room left of the field (`Popup_edit`), drawn as tall as the field box in its outline's colour (`popup_draw_edits`), and whether a click is on it (`Popup_exec`).
- `colony_name_die_roll`: a roll: another random free name in the field, never the one shown.
- `colony_name_die_show`, `colony_name_die_shown`: opencol's switch (Settings > Interface, on by default), and whether the die is on (OPENCOL_COLONY_NAME_DIE for the tests).

### route_notice.h: a unit that leaves its trade route says why

- `route_notice_left`: from `perform_orders_move_to`, when a unit's orders went from a trade route to none: for the human whose view it is, the message line names the unit, the colony it is at or near, and why. (start here)
- `route_notice_begin`, `route_notice_reason`: the reason forgotten at the step's start, and noted where `move_to` gives up (the first one noted stays).
- `route_notice_show`, `route_notice_shown`: opencol's switch (Settings > Interface, on by default), and whether the notice is on (OPENCOL_ROUTE_NOTICE for the tests).

### save_browser.h: the slots with a picture and facts each

- `save_browser_choose`: from `save_game_dialog` and `load_game_dialog`, in place of the slot popup's `Popup_exec` when the browser is shown: the page, answered with the key the popup would give (the slot + 1, 11 or 12 for Load Game's extra items, 0 for none). (start here)
- `save_browser_thumb`: from `svx_save_end`: the THMB chunk's data, `BlastMiniRegion` over the whole map onto a canvas of the port's (a pure draw), a square a pixel (at most 128 a side), with its own colours.
- `save_browser_show`, `save_browser_shown`: opencol's switch (Settings > Saves, on by default), and whether the page is shown (never in the tests' program).

### sidebar_units.h: the sidebar's units, scrolled

- `sidebar_units_list`: the list for the units on a square, its rows' area in the sidebar; the view kept while the square, its top unit and its count stay, back at the top when they change.
- `sidebar_units_point`: at human_input's loop (map_pan_point): the wheel over the list scrolls it, its glide goes on, the sidebar is drawn again when it moved; whether the wheel was the list's (else it zooms the map).

### api.h: the game's state for new code

A handle (`UnitRef`, `ColonyRef`, `SettlementRef`, `TribeRef`, `NationRef`, `OwnerRef`, `RouteRef`) holds an index and nothing else; its methods read the record by field name through the table's name and return plain ints, bools and std::strings (`u.x()`, `u.attack()`, `c.stock(GOODS_FOOD)`, `c.name()`, `nation(n).gold()`), and another entry as its handle (`u.owner()` an `OwnerRef`, the game's 0-11; `c.nation()`, `s.mission_nation()` a `NationRef`, 0-3; `u.home_colony()`, `u.home_village()`, `s.tribe()`, `route(r).stop_colony(k)`); what takes a nation takes a `NationRef` (`t.anger(n)`, `u.seen_by(n)`), each inline, through the plain accessors where one exists; `id()` is the entity's lasting id, `rec()` the 1994 record, `side<Row>()` a side table's row at the handle's index. Writes keep the port's indexes (`set_xy` is `unit_set_xy`). docs/memory-plan.md, "The accessor API for new code".

- `unit`, `colony`, `settlement`, `tribe`, `nation`, `route`: the handle for an index (a tribe 0-7, a European nation 0-3); `valid()` says whether the index is an entry now. (start here)
- `unit_by_id`, `colony_by_id`, `settlement_by_id`: the handle for an entity's id (side_tables.h), invalid (-1) when it is gone.
- `units`, `colonies`, `settlements`, `tribes`, `nations`, `routes`: every entry, 0 to the count less one, for a range-for.
- `game`: the game record: year, season, turn, the nations whose turn it is and who plays, the counts, independence, the map's size.
- `display`: the display, read-only: the map view's squares, its centre, a square's pixels and the zoom, the mouse as the game last read it, the screen's size.
- `square`: a square of the map: on the map, its terrain, ocean, road, explored by a nation, the colony, village or top unit on it.
- `owner`, `seen_by`, `home_colony`, `home_village`, `mission_nation`, `anger`, `mood`, `relation`, `stop_colony`: the handles' methods that name another entry or take a nation, defined after every handle is whole: a unit's owner (an `OwnerRef`), whether a nation has spotted it, its home (a colony for a European unit, a village for a brave, invalid for the other), a village's mission, a village's or a tribe's anger and mood toward a nation, a nation's treaty with an owner, a route's stop's colony.
- `field_text`, `word`: a record's fixed text field, and a word of the game's text by its number, as std::strings.
- `side_at`: a side table's row at a handle's index, the handle's kind checked against the table's (`side<Row>()` calls it); `OC_SIDE_TABLE(Row, "NAME", version, kind, flags)` registers the table (a macro), and a row type's `static void made(Row &, int)` fills a new entry's row.

### tables.h: the port's state beside the original's tables

Widened fields and the square index:

- `unit_home`: a unit's home colony or village, the record's signed byte widened with a high byte kept beside the unit.
- `map_coord`: a map coordinate kept in a signed byte (computer plans), read as the original did, or unsigned past 127 on a bigger map.
- `villages_burned`: the villages a European nation burned, the record's byte widened.
- `unit_first_at`: the lowest-index unit on a square, from an index instead of the original's scan of every unit; OPENCOL_INDEX_CHECK compares it with the scan. (start here)
- `unit_set_xy`: writes a unit's x and y as the original did, and keeps the square index up to date.
- `units_moved`: tells the index units moved by other means (a deletion's shift, a load); it is rebuilt at the next question.

The port's own memory, hashed and kept:

- `port_native_state`: a hash of the game state kept outside the original's memory: the native tables' rows past the original's entries (the same bytes as the split tables kept apart before they moved), units' extra fields, the native counts' high bytes (in the order their arrays of high bytes had before they were native), a bigger map's blocks and planes.
- `port_native_size`, `port_native_keep`, `port_native_give_back`: that memory saved into a buffer and restored (a pure draw); the give-back says whether the extra units changed.

Side-table hooks, called where the game adds and deletes entries:

- `side_tables_created`: a new row at the end of every side table of that kind, zeroed then filled (a new id).
- `side_tables_deleted`: a row removed from every side table of that kind, the rows after it shifted down, as the original deletes.
- `side_tables_new_game`: every side table cleared and given its defaults for a new game.
- `side_tables_check`: with OPENCOL_TABLE_CHECK, stops the run when a side table's length is not its table's count (at each checkpoint).

The OpenCol part of a saved game:

- `opencol_part_write`: after the original's records, writes the OpenCol part: the units' extra fields and the counts' high bytes when used, the map's own resource and rumour planes, every side table, and the game's rule options when any differs from the original's.
- `opencol_part_read`: resets all those fields and the rule options, then reads the OpenCol part when the stream comes from an .SVX; records this build does not know are skipped.

## Careful here

- The game draws a string through an 80-byte buffer on its own stack (`draw_text`'s `DOS_LOCAL buf[80]`): a string of 80 characters or more overwrites the locals of the game's functions above it (a page drawn from `new_turn_bookkeeping` changed `game_loop`'s nation counter `n`, and the next turn was nation 114's). Cut what a page draws to 79 (turn_report.cpp's `DRAWN_MAX`); a text wrapped to 300 pixels can pass it.
- Drawing can change the game: the sidebar sorts the stack under the cursor, the colony screen computes yields. A redraw the original did not make (the wide view's resize through `wide_resize_point`, the editor's `map_api_draw_region` and `map_api_minimap`) runs inside a pure draw, and `game_state_give_back` restores everything but the display's own globals, listed by hand in draw_check.cpp's `display_spans`. A new global that only drawing writes belongs there; a popup inside drawing must sit behind `draw_may_ask()`. With OPENCOL_DRAW_CHECK=1 (the replays set it) a pure draw that changed anything else stops the run.
- In map mode `g_screen_port` and `g_europe_port` are canvases whose bits are a tag in the HMA, not pixels: code that turns a port's segment into an address reaches nothing there. Draw through the port functions (they divert to `canvas_band` and the flat operations), run a page inside a `PageScope`, and write positions with `LAYOUT_R`, `LAYOUT_B`, `LAYOUT_CX`, `LAYOUT_CY`; OPENCOL_CANVAS_TRAP=1 (not on Windows) stops at the first offender with its callers.
- A rule option (rules.h) keeps the original's lines beside its own at each change, as the else of `if (rule(RULE_X))`, and its value 0 is the original's rule: with every option at 0 the game is the original's, which the gate proves. The values are the game's from its start to its end: only `rules_new_game` and a load set them, never Settings or OPENCOL.INI during a game. A new option takes the next number, never a reused one.
- Settings, Quick Save, the autosaves kept and the map's panning return at once unless `settings_offered()`: only opencol calls `settings_enable`, so the tests' program and the recordings stay the original's. `map_pan_point` moves the map's centre, which is game data the saves hold: keep any new such feature behind the same test.
- `rand()`'s count `g_rand_calls` is compared at every checkpoint: a feature that needs chance draws from `random_stream`, never from `rand()`, and a new stream takes a new number, never a reused one (random_streams.h).
- A map generator (mapgen.h) is the one place a script reaches the original's `rand()`, and only through `classic.rand_range` while build_map runs it: its draws are counted in `g_rand_calls` when the state is handed back, not one by one, and PORT_RANDLOG does not list them. A call the interface adds into the game hands `rand()` back first. The interface's game calls run on the original's stack where the generator stands: a call made from inside a port of do_rivers goes between `mapgen_rivers_begin` and `mapgen_rivers_end`, so that its DOS_LOCALs sit below do_rivers' as in the original.
- The original's stack area in DGROUP holds what the game stores pointers to. A `near_ptr` or `far_ptr` given a pointer to an ordinary C++ local stops the run (`mem_near_of`, `mem_far_of`); a local whose address the original stored is a `DOS_LOCAL` (saves.cpp's `describe` keeps the save header and the nation names there for `read_save_header`), and its address, and every pointer stored to it, depends on the frames before it: do not move, reorder, resize or remove one. `LIT` finds a literal by content in the data segment as loaded; where the data segment holds the same bytes more than once the code uses `LIT_AT` with the original's offset. A string the data segment lacks is copied into the pool: it works, but it moves the later pool offsets, and when pool and frames meet the run stops.
- Arithmetic on a `far_ptr` moves only its 16-bit offset and wraps inside the segment, as Microsoft C's did. The segment a stored pointer gets depends on the `mem_normalized`/`mem_formed` records and on the DOS block it is in (`mem_far_of`), and the tests compare those bytes. Likewise a FILE is Microsoft C's 8-byte record in `_iob`, and the game's `getc`/`putc` macros read `_ptr` and `_cnt` directly: its layout and the buffers stay. `msc_strcpy`/`msc_strcat` must stay forward byte copies: the game copies strings over themselves.
- Side tables and saves: every place the game adds or deletes a unit, colony or settlement must call `side_tables_created`/`side_tables_deleted` (a wrong call is only logged; OPENCOL_TABLE_CHECK stops at the next checkpoint), and every write of a unit's x and y goes through `unit_set_xy`, or the square index answers wrong (OPENCOL_INDEX_CHECK). A table's new row layout needs a new version: an older save then gets the defaults, or is refused when the table is SIDE_CHANGES_GAME. Every path only a raised limit needs calls `classic_check` first (OPENCOL_CLASSIC_CHECK stops there), and the OpenCol part goes only into the .SVX's stream (`svx_streaming`): an original .SAV stays byte-identical.
- A moved table (projection.h: the settlements, the trade routes, the tribes and the colonies, the units) lives in its native rows; the 1 MB holds its projection only at the sync points. A native count (`Count`, dgroup.h) lives in its value; reach it by its name, never by its byte in the 1 MB, which the game writes with the value for the 1994 code's own reads past its neighbours' ends. Reach it by its name or through a stored pointer (the address map: `mem_at`, `mem_near`, `near_ptr`'s `->`), never by `g_dgroup` plus an offset, a typed view or a block copy of the data segment. A test that writes or reads the 1 MB by bytes outside a checkpoint calls `port_memory_changed` before and `port_memory_sync` after. OPENCOL_PROJECTION_TRAP (the replays set it) poisons the projections between sync points. The map's planes are native too (step 8): reach a square through the map's accessors (`map_get`, `feature_loc`, ...) or a far pointer the game stores (`g_cur_p0`, through the address map); a native pointer from `map_loc` .. `site_loc` is good for its own plane's bytes only (the next plane's native bytes do not follow it as the DOS blocks follow each other); code ported from assembly that draws on a plane port takes its segment through `mem_planes_redirect`.
- api.h is the features' door (src/features, tools/api_check.py): a method there only reads (no call that draws, sounds, rolls, asks or writes, so a feature reading through it leaves the Classic game as it was: tests/rules/test_api.py), returns plain values and std::strings, never a pointer into the 1 MB, and reaches a table through its name, never by address, so it keeps working when a table moves out of the 1 MB. A write goes through what keeps the port's indexes (`unit_set_xy`).
- code_table.cpp lists every game function with its 1994 address: a function renamed in src/game is renamed there too. A new environment switch is a line in debug_env.h's enum and in debug_env.cpp's table, read through `debug_env`, never a `getenv` of its own. On a fiber an exception must not leave the entry function: `port_run` catches `PortExit` and `PortStall`, and main.cpp keeps what else is thrown for the host.

## Calls and callers

- Calls: game/ui (Settings' and Quick Save's popups and messages: `Popup_exec`, `ask_text_resource`, `AddStringToMessage`); game/gfx (the original's icon, tile and text drawing run on a canvas's staged bands); platform (the backend's host work, pointer, wheel and clock for the fiber and map panning; the DAC for screenshots); game/view (`ComputeViewParameters`, `GenerateTerrainMapRegion`, `mini_redraw`, `main_screen_draw`, `set_center`); game/start (`viceroy_main`, `save_game`, `load_saved_game`, `read_save_header`); game/data (the game's text reader for OPENCOL.TXT and GAME.TXT, the palette); game/map (`is_village`, `map_find_continents`, `resource_at`, `lost_city_at` for the editor); game/politics (`revolution`, the tests' declaration scenario); game/natives and game/europe (the exact village and start square tests); game/sound and game/lib (a few).
- Called by: every file of the game, through mem.h's pointers, `LIT`, `DOS_LOCAL` and the globals of dgroup.h; by declared function: platform (the window and backends read the display, the canvases and the switches), game/start (DOS files, .SVX saves, the map layers, the Settings menu, the checkpoints), game/gfx (the canvas operations), main (the fiber, `port_load`, `port_run`, `settings_enable`, `wide_configure`), game/ui (`map_pan_point`, `saves_map_key`, `wide_resize_point`, Settings), game/units, game/view, game/lib, game/natives, game/data, then the rest; and the map editor (src/mapedit) through map_api.h and mpx.h.

# view: the map screen

This folder draws the main map screen: the terrain squares with their coasts, rivers, roads, hills and forests, the colonies and native villages on them, the units and stacks, the minimap in the top right corner, the status panel (the sidebar) below it, and the menu bar's message line. It also keeps the view itself: which square is the centre, the zoom, the map cursor, and when the map recentres because a unit came near the view's edge. Nothing here runs a rule of its own, but the turn's code calls it all the time: a unit's move slides its piece (`slide_icon`), an AI turn centres the map on what happens (`force_map`), the cursor blinks while the player gives orders (`cursor_toggle`).

The map is drawn in layers into an offscreen port (`g_europe_port`, named for its other use) and copied to the screen port (`g_screen_port`): `map_draw_view` and `GenerateTerrainMapRegion` draw the terrain square by square (`draw_square`), then `DrawVillages` and `DrawColonies` draw the settlements onto it, `UpdateTerrain` copies it to the screen, `GenerateUnits` draws the units over that, and `ShowMap` shows the result. Start from `main_screen_redraw` (the whole screen), `DrawMap` and `DrawMapRegion` (the map, all of it or a few squares), `status_redraw` (the sidebar) and `possibly_center` (when the map recentres). This is where the wide view (src/port/canvas.h, docs/resolution-plan.md, docs/render-plan.md) meets the game: the panel positions go through `LAYOUT_R`/`LAYOUT_B`, the tile drawers hand a canvas to `canvas_tile_draw`, `possibly_center` decides by the original's 320 x 200 view (`classic_view`), and `main_screen_draw` is the pure draw the wide view redraws with.

## Files

- `draw_map.cpp`: drawing the whole map or a region of it, redrawing the active unit's square, and saving or restoring a nation's view (ovl21_67644).
- `draw_units.cpp`: the villages, colonies and units visible in the view, and the piece drawn for a unit or a stack (ovl21_67082).
- `icon_rows.cpp`: rows of icons squeezed into a width, with counts, used by the colony screen and the reports (root_0097).
- `main_screen.cpp`: the map cursor, centring the map, the turn box in the bottom right corner, the menu bar's messages, and redrawing the whole map screen (root_02d6, root_0984).
- `minimap.cpp`: the minimap: its terrain colours, its origin, and drawing it (ovl21_66850).
- `pieces.cpp`: the icons of units, colonies (`FortDraw`) and villages (`TeepeeDraw`), and the sliding animation of a moving piece (root_012b).
- `show_map.cpp`: clipping a region to the view, copying the drawn map to the screen, and the dissolve that reveals it (ovl21_66e0c).
- `status_panel.cpp`: the status panel beside the map: the date, gold and tax, the selected unit, the square under the cursor, its colony or village, and the units of its stack (ovl09_42c50).
- `terrain.cpp`: the view's geometry, and drawing each terrain square from the map planes with its seams and neighbours (ovl21_6787c).
- `tiles.cpp`: the 16 x 16 terrain tiles: allocating them and drawing them full size or shrunk, over a picture or only into its colour 0 pixels (root_0101).
- `view.h`: the declarations of the functions the folder defines.

## Main data

- `g_view_x0`, `g_view_y0`, `g_view_x1`, `g_view_y1`, `g_view_cols`, `g_view_rows` (`int16_t`): the squares the map view shows; written by `ComputeViewParameters`, read by every drawer and by the wide view.
- `g_tile_w`, `g_tile_h`, `g_map_scale`, `g_map_scr_x`, `g_map_scr_y` (`int16_t`): a square's size in pixels at the zoom, the zoom as a percentage, and the offset in squares when the map is smaller than the view; written by `ComputeViewParameters`.
- `g_zoom`, `g_map_center_x`, `g_map_center_y` (`int16_t`): the zoom (0 to 3) and the square at the view's centre; written into every saved game. The centre is written by `set_center`, `restore_map_view`, the player's keys (ui), start and turn; the zoom by `restore_map_view`, the zoom keys (ui, units) and `ComputeViewParameters` (zoom 0 for the colony screen's map).
- `g_nation_views` (`MapView[4]`, records.h `MapView`): each nation's saved centre and zoom; written by `save_map_view`, read by `restore_map_view` around the colony and Europe screens.
- `g_cursor_x`, `g_cursor_y`, `g_cursor_visible` (`int16_t`): the map cursor and its blink; written by `set_cursor_pos`, `cursor_toggle` and ui, read by the status panel.
- `g_mini_x`, `g_mini_y` (`int16_t`): the minimap's top-left square; written by `mini_recenter`.
- `g_terrain_colour` (`uint8_t[30]`): the minimap's colour for each terrain; written once by `init_terrain_colours`.
- `g_gen_x`, `g_gen_y`, `g_gen_w`, `g_gen_h` (`int16_t`): the part of the map planes the square drawer walks (the whole map, or a window when `g_map_oversize`); written by `ComputeViewParameters`.
- `g_cur_p0`, `g_cur_p1`, `g_cur_p3`, `g_cur_x`, `g_cur_y`, `g_cur_px`, `g_cur_py`, `g_sq_terr`, `g_sq_feat`, `g_sq_site`, `g_sq_class`, `g_vis_mask`, `g_coast_mask`, `g_coast_count`, `g_corner`, `g_icon_dx`, `g_icon_dy`, `g_parity`: the square drawer's scratch: the square being drawn, its planes' bytes and pixel position, and its neighbours; written and read only in terrain.cpp.
- `g_redraw_mode` (`int16_t`): nonzero while the colony screen draws the land around a colony (`redraw_map_in_mode`): a 5 x 5 view at zoom 0 with the squares out of range hidden.
- `g_multi_pic`, `g_multi_a`, `g_multi_b`, `g_multi_count` (`int16_t[9]`, `int16_t`): the groups of a multi-icon row; written by `reset_multi_icon` and `add_multi_icon`.
- `g_end_turn_y` (`int16_t`): where the status panel last drew its end-of-turn line; written by `status_redraw`, read by `status_title`.

## Functions

### draw_map.cpp
- `DrawMap`: draws the whole map: terrain, villages, colonies, units, the country's name at zoom 3, and the minimap; shows it when asked. (start here)
- `DrawMapRegion`: the same for a few squares (clipped to the view), with the minimap's part. (start here)
- `redraw_active_unit_tile`: redraws the selected unit's square with the unit on it.
- `save_map_view`, `restore_map_view`: store and take back the turn nation's map centre and zoom (around the colony and Europe screens).

### draw_units.cpp
- `DrawVillagesRegion`, `DrawVillages`: draw every native village in a region (or the view) that the viewing nation has seen.
- `DrawColoniesRegion`, `DrawColonies`: draw every colony in a region (or the view) the viewing nation can see, with its size and name at zoom 0 when no colony window is open.
- `unit_stack_icon`: the icon to show for a unit's stack (the last ship in it, else the unit's own), or -1 (in a colony, or in its ships-only mode when there is no ship to show); no caller in the port.
- `GenerateUnitStack`: draws a stack's piece on its square unless a colony stands there; the active unit is drawn only in its blink's on phase, and then even in a colony.
- `GenerateActiveUnit`: draws the selected unit's piece: while it blinks, only when the flag asks for the on phase; otherwise as a plain stack.
- `GenerateUnit`: draws a stack, as the blinking active unit when it shares the selected unit's square during a human player's move.
- `GenerateUnitsRegion`, `GenerateUnits`: draw every stack in a region (or the view) that the viewing nation can see.

### icon_rows.cpp
- `compute_icon_row`: works out the spacing (and the halving shift, when even one pixel apart is too wide) of a row of icons squeezed into a width, and centres it.
- `icon_count_label`: draws a count above zero in a colour, on a small box or not.
- `draw_icon_row`: draws a row of icons with its last ones marked by an overlay icon, and the two counts when labels are on or the row is packed tight.
- `in_icon_row`: which icon of such a row is under the mouse, -1 for none.
- `draw_multi_icon_row`: draws the collected groups of icons in one line, shrinking gaps and icons until they fit, with counts.
- `reset_multi_icon`, `add_multi_icon`: start a multi-icon row and add a group (an icon, a count, a marked count) to it.

### main_screen.cpp: the cursor and centring
- `set_cursor_pos`: moves the map cursor to a square on the map.
- `cursor_toggle`: blinks the cursor: in move mode it puts the cursor on the selected unit and blinks its piece, in view mode it blinks the cursor frame; it also redraws the cursor's minimap dot and the end-of-turn line.
- `set_center`: centres the map on a square and redraws it; in view mode it moves the cursor there.
- `possibly_center`: recentres the map on the first of two squares when either comes within two squares of an edge of the original's view (unless that edge is already at the map's edge); returns whether it did. (start here)
- `force_map`: centres the map on a square if it is not well inside the view.
- `move_cursor`: moves the map cursor one square in a direction if that stays on the map, first recentring on the old square when it is near the view's edge.

### main_screen.cpp: the screen
- `refresh_map`: copies the whole screen to the display (the original dissolved it in, at the pace given).
- `minimap_cell`, `minimap_pixel`: fill a 4 x 4 cell or one pixel of the minimap's own port; no caller in the port.
- `bottom_box`: fills the small box in the bottom right corner with a colour (the nation's or tribe's whose turn runs).
- `bottom_box_column`: fills one column of that box (the foreign AI's turn shows its progress so).
- `viceroy_activate_message`, `viceroy_message`, `viceroy_do_message`: show a message in the menu bar line, add a word to it, or clear, fill and show one in one call.
- `tell_unit_to_europe`, `tell_unit_in_europe`, `tell_unit_from_europe`: the menu bar message that a unit sails for Europe, arrives there or leaves it.
- `menu_bar_redraw`: redraws the menu bar, or the message shown in its place.
- `main_screen_redraw`: redraws the whole map screen: menu bar, map, minimap and status panel. (start here)
- `main_screen_draw`: the same picture as a pure draw, changing nothing: the wide view's redraw.

### minimap.cpp
- `icon_centre_colour`, `tile_centre_colour`: the colour of a map icon's or a terrain tile's centre pixel.
- `init_terrain_colours`: picks each terrain's minimap colour from its tile (hills and mountains from their icons).
- `mini_zero`: returns 0; no caller in the port.
- `mini_recenter`, `mini_recenter_far`: place the minimap's origin around the map's centre, kept on the map.
- `BlastMiniRegion`: draws minimap squares: unseen ones black, settlements and seen units in the colour of the square's owner (a foreign privateer grey), the rest in their terrain's colour; all white for the cursor's blink.
- `mini_draw`: draws the whole minimap.
- `mini_update_region`: redraws a few squares of the minimap (white for the cursor's blink) and the view's frame on it.
- `mini_redraw`: redraws the minimap's panel, the minimap and the frame of the view.

### pieces.cpp
- `ColonistIcon`: the icon of a colonist by its specialty.
- `unit_icon`: a unit's icon, by type and specialty (a non-expert pioneer, soldier, scout or missionary, a damaged artillery).
- `pick_ship_in_chain`: the unit to show for a stack (its first ship, when asked) and that unit's icon.
- `piece_icon_draw`: draws a piece's icon, its shadow, or both.
- `piece_draw`: draws a unit's piece: the icon with a box in its nation's colour and a letter (its orders, a foreign ship's cargo count, a hidden mark for a foreign privateer, a number for a damaged unit), and a second box behind for a stack; zoomed out, only a small coloured box (and the shrunk icon at half size).
- `TeepeeDraw`: draws a native village: its kind, the capital mark, bars for the nation that presses it most (`village_anger`: coloured by the village's anger when that is the viewing nation), the mission's cross.
- `FortDraw`: draws a colony: its stockade level, flag, size and name; for another nation's colony it shows what the viewer last saw of it.
- `slide_icon`: animates a piece moving to the next square, at the speed of the fast piece slide option.

### show_map.cpp
- `ConformToView`, `ConformToViewSize`: clip a rectangle of squares to the view, as corners or as a position and size.
- `UpdateTerrainRegion`, `UpdateTerrain`: copy the drawn map (a region, or all of it) from the offscreen port to the screen port.
- `show_map_dissolve`: reveals the map square by square in a random-looking order (a shift register), slowly when the view is small.
- `ShowMap`, `ShowMapRegion`: show the screen port's map (all of it, or a region) on the display.

### status_panel.cpp
- `status_clear`, `status_flush`: clear the status panel to its wood and show it.
- `InfoTerrain`, `InfoTerrain2`: write a terrain's name, or a word for a feature (a river, the unexplored), as the panel's next line.
- `status_title`: draws the end-of-turn line, lit or dark with the blink.
- `InfoCargo`: draws a unit's cargo as goods icons, in rising order of worth (muskets, tools and horses count as nearly worthless, so they come first).
- `say_where`: writes where a place is: a colony's name, Europe, the high seas or the coordinates; it sets the current colony index as it looks.
- `say_special`: writes a unit's specialty (or veteran, expert) when it has one worth saying.
- `status_redraw`: redraws the sidebar: date, gold and tax, then the selected unit or the square under the cursor, its terrain, its colony or village, and the units of its stack; it sorts that stack first and makes its colony the current one. (start here)
- `status_draw`: the same picture as a pure draw, changing nothing; no caller in the game (the draw tests call it).

### terrain.cpp: the view and the neighbours
- `ComputeViewParameters`: works out the view from the centre and zoom: its squares, the square size, the planes' window, the scroll step.
- `coast_scan`: for a water square, which of its eight neighbours are land, and the coast corners they make.
- `range_count`, `range_scan`: a 4-bit mask of the square's four neighbours whose terrain byte lies in a range (`range_count` tests one neighbour); no caller of `range_scan` in the port.
- `nb_mask_p0`, `nb_match_p0`, `nb_land_seam`, `nb_mask_p1`, `nb8_mask_p1`: masks of the square's neighbours (four or eight) with a terrain bit, a hills or mountains match, a land seam, or a feature bit (roads), each up to a zoom.
- `is_land_seam`: whether a neighbour's terrain is a land kind that draws a seam.

### terrain.cpp: drawing squares
- `draw_map_icon`, `draw_map_icon2`: draw a map icon at the current square, over the picture or only into its empty pixels, scaled to the zoom.
- `draw_map_tile`, `draw_map_tile2`: the same for a terrain tile.
- `draw_seams`: draws the blends between the square and its four neighbours' terrain.
- `draw_square`: draws one square: hidden, or its base tile, seams, rivers, hills, mountains, forest, plowing, roads, resources, rumours and coast.
- `GenerateTerrainMapRegion`: draws the terrain of a region of the view as one nation sees it, square by square.
- `map_draw_view`: draws the terrain of the whole view, filling the room around a map smaller than the view.
- `redraw_map_in_mode`: draws the small map of the land around a colony for the colony screen.
- `map_init`: sets every square's owner to none at the start of a game.

### tiles.cpp
- `tiles_alloc`: allocates room for n 16 x 16 tiles.
- `tile_index`: maps a terrain's tile number to its place in the tile sheet.
- `tile_draw`, `tile_draw_under`: draw a full-size tile, over the picture or only into its colour 0 pixels.
- `tile_draw_small`, `tile_draw_small_under`: the same shrunk to the zoom.

## Careful here

- The display writes game state, and the wide view must keep it where the original had it: `status_redraw` sorts the stack under the cursor (`sort_stack_by_class`) and makes its colony the current one (`set_colony`), `say_where` writes `g_cur_colony_idx`, and in debug the panel loops `set_tribe`. Any change to when the sidebar is redrawn changes the order of stacks, and so the game: run the lockstep with `--wide` (CONTRIBUTING.md).
- Recentring moves the map cursor and the saved centre: `possibly_center`, `set_center`, `cursor_toggle` (which puts the cursor on the selected unit), `move_cursor` and `slide_icon` (which recentres first) write `g_cursor_x/y` and `g_map_center_x/y`. `possibly_center` decides by `classic_view`, the original's 320 x 200 view, so the wide view recentres exactly where the original did.
- Drawing a settlement writes its record: `TeepeeDraw` clamps a negative anger to 0 for the viewing nation, and `FortDraw` sets a foreign colony's last-seen size to 1 when it was 0. Both are marked as updates; a pure draw gives them back.
- `main_screen_draw` and `status_draw` are pure draws (`PURE_DRAW`): they run the original's drawing and give the state back. Keep the updates in `main_screen_redraw` and `status_redraw`, where the original made them; the `DRAW_SURVEY` marks report what other draws change.
- `draw_square` reads `(&g_vis_mask)[2]`, which is `g_sq_site`, the next globals over: keep the globals' order in dgroup.h. `piece_draw` indexes `(g_tribe_colour - 4)[nation]`, before the array's start.
- `piece_draw` clears its 0x20 flag on entry, so its small-box path for foreign pieces never runs, though `GenerateUnitStack` and `status_redraw` pass it: the picture the original draws.
- The tile drawers in tiles.cpp do their own 16-bit pointer arithmetic (offsets wrap inside their segment), and `tile_draw_small_under` keeps the original assembly's quirk that each kept pixel shifts the rest of the row one to the left. A canvas port (the wide view) goes to `canvas_tile_draw` instead.
- `BlastMiniRegion` has a classic_check path: a map smaller than the minimap (OpenCol only) fills the squares off the map black. Many locals here are `DOS_LOCAL` (`status_redraw`, `draw_square`, `GenerateUnitsRegion`, the region drawers): do not move or remove them.

## Calls and callers

- Calls: ui (the menu bar's messages, string building, text drawing), map (the planes, terrain, features, resources and rumours of a square), gfx (icons, rectangles, text, ports), port (the wide view's canvas and layout, `classic_view`, `classic_check`), colony (`find_colony`, `set_colony`, `can_see`, cargo), units (`top_unit`, `next_unit`, `sort_stack_by_class`, `move_rate`), natives (village anger, `find_village`, `set_tribe`), politics (nation names), platform (the mouse, the screen copy), lib (memory, the fast clock), data (strings).
- Called by: colony (the colony screen's map and icon rows), ui (the player's moves, the cursor, centring), screens (the reports' icon rows, the map), combat (redraws and slides), units (slides and messages), port (the wide view's redraw), europe (the view around Europe, sailing messages), ai (centring on AI moves, the turn box), politics, turn (the turn box, centring), natives, start (the tiles, the owner plane), map.

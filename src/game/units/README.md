# units: units, their stacks, moves, orders and trade routes

This subsystem owns the units of every nation: colonists, soldiers, pioneers, wagon trains,
ships, the natives' braves and the Crown's troops. It keeps the unit table and the stacks on each
square, decides whether a step is allowed and carries it out (entering a village or a foreign
colony, starting a battle, docking a ship, exploring), and carries out the standing orders a unit
is given: clear forest or plow, build a road, found a colony, fortify, go to a square, follow a
trade route, load and unload. It also finds the way for units that go somewhere (a short search
around the target and a long one over 4 x 4 blocks of the map), holds the trade-route editor, and
makes the throwaway units other code needs for a moment (a colony's stand-in defender, a fort's
gun).

In a turn, the player's input loop (ui) and the computer players (ai, natives) pick a unit, then
call into here: `execute_move_unit` for a step the player asks for, `move_unit` for any other
step, `move_to` for the next step toward a destination, and the `perform_orders_*` functions for
the unit's orders. Units come and go through `create_unit` and `delete_unit`. Trade routes start
at `route_create` and `route_edit` (the editor) and run, one stop at a time, in
`perform_orders_route`.

## Files

- `units.cpp`: the unit table and its stacks: placing and sorting units on a square, creating and deleting units, who has spotted a unit, the zones of control, the active unit (1994 module root_0427).
- `move.cpp`: one step of a unit, from the checks to the arrival, battles and diplomacy included (ovl07_3ecf0).
- `move_rules.cpp`: whether a step is legal, room on the ships, and the player's step with its questions (ovl07_3f946).
- `orders.cpp`: carrying out orders: clear or plow, road, build a colony, go to, fortify, trade route, load, unload (ovl08_404b0).
- `pathing.cpp`: finding the way to a destination: the short search, the long search over the map's blocks, the next step (ovl19_61e10).
- `trade_routes.cpp`: the trade routes: their stops and cargo lists, the port lists, the route editor screen, creating and deleting routes (ovl18_5fe60).
- `fake_units.cpp`: the temporary units other code makes for a moment and removes (ovl07_40002).
- `planting.cpp`: OpenCol's own: a pioneer plants forest, for the rule option pioneers-plant-forest (src/port/rules.h, issue #58), marked in the side table PLANTING.
- `passengers.cpp`: OpenCol's own: the ship each land unit sails on, for the rule option passengers-stay-aboard (src/port/rules.h, issue #8), in the side table CARRIER.
- `units.h`: the declarations of the functions the folder defines, and the unit record's accessors.

## Main data

- `g_units` (`Unit[301]`, records.h `Unit`; the port's `UnitTable`, a native table: all its rows, up to 4,000, in the port's memory, the original's 301 projected into the data segment, docs/memory-plan.md): every unit; created and deleted only here (`create_unit`, `delete_unit`, `make_fake_unit`), its `link`/`link2` stack chain kept here; its fields are also written by ai, europe and combat.
- `g_game.unit_count`, `g_game.selected_unit`, `g_game.trade_route_count` (records.h `GameState`): the number of units, the player's active unit, the number of routes; counted up and down here.
- `g_unit_types` (`UnitType[24]`): read here (moves, holds, size, attack); its last row (`UNIT_TEMPORARY`, 23) is rewritten by `make_fake_type` for each temporary unit.
- `g_routes` (`RouteRec`, records.h `RouteRec` and `Stop`; the port's `RouteTable`, a native table: all its rows in the port's memory, the original's 12 projected into the far data segment, docs/memory-plan.md): each route's name, land or sea, and up to 4 stops, each with up to 6 goods to unload and 6 to load; written here only.
- `g_cur_route`, `g_cur_route_rec`, `g_route_stop`, `g_cur_route_stop`: the route and the stop being worked on, chosen by `set_dest` and `set_route`; the cargo-list functions read them. The two far pointers are `FarRecRef`s (dgroup.h): the 1994 seg:off for the original's 12 routes, a tag past them.
- `g_route_unit`, `g_route_editing`, `g_last_route`: the route editor's temporary unit, its running flag, and the route last edited.
- `g_move_reason`, `g_move_reason_unit`: why `move_is_legal` refused a step, for `execute_move_unit`'s question.
- `g_grid_x`, `g_grid_y`, `g_path_result`, `g_path_unit_type`, `g_moving_nation`: the pathing's target or waypoint, its result, and the kind and nation of the unit looking for a way.
- `g_near_depth` (`uint8_t[16][16]`), `g_near_last_x`, `g_near_last_y`, `g_queue_x`, `g_queue_y`, `g_queue_head`, `g_queue_tail`: the short search's costs around its target and its queue (the queue is shared with natives).
- `g_grid_depth` (`uint8_t[15][18]`, the port's `BlockGrid` on a bigger map), `g_far_start_x`, `g_far_start_y`: the long search's depths over the map's blocks; `g_coarse_grid_land` and `g_coarse_grid_sea` (which blocks connect) are read here, written by map.
- `g_foreign_owner`: the foreign nation the last zone-of-control check found next to a square (also read by natives).
- `g_boarding_in_progress`: set while `stack_ship` gathers a ship's passengers, so its nested calls (through `find_orphan_cargo_units`) skip the trade-route check and the sort.
- `g_nation_unit_count` (`uint8_t[4]`): each European nation's unit count: counted by ai's tally, lowered by `delete_unit`, checked by `create_unit` against the limit.

## Functions

### Stacks (units.cpp)
- `top_unit`, `bottom_unit`: the top and the bottom of the stack a unit is in.
- `next_unit`: the unit below it in its stack, or -1.
- `top_unit_in_square`: the top unit on a square, or -1; if the map says a unit is there and none is found, it shows an error popup.
- `nth_in_chain`: the n-th unit of a stack from the top.
- `place_in_stack`: how many units are above a unit in its stack.
- `nth_noncarrier_in_chain`: the n-th unit of a stack that carries nothing (no holds).
- `unit_chain_count`: the number of units in a stack.
- `count_units_of_type`: how many units of one type a stack holds (no caller in the port).
- `pick_up_unit`: takes a unit out of its stack and off the map, clearing the square's unit bit when it was alone.
- `put_down_unit`: puts a unit on top of a square's stack; on an empty square it marks the square as holding a unit and owned by the unit's nation (not for a native unit on a Lost City Rumour).
- `relocate_unit`: picks a unit up and puts it down on a square, on top.
- `move_to_top`, `move_to_bottom`: moves a unit to the top or the bottom of its own stack.
- `relocate_stacked_units`: moves a whole stack to a square.
- `unit_swap_links`: swaps two units' places in a stack (no caller in the port).
- `sort_stack_by_class`: orders a stack: ships on top, then treasure trains, then the rest by size, largest first; by role, scouts, dragoons and continental cavalry count as size 2 and artillery as 3.
- `master_unit_in_stack`: sorts a stack and returns its top unit.

### Creating, deleting, moving rate (units.cpp)
- `move_rate`: a unit's moves per turn, in thirds; ships gain 3 (one square) with Ferdinand Magellan.
- `create_unit`: makes a new unit of a type and nation on a square, at the end of the table: refuses past the unit limits (telling the player), sets its home colony and starting fields, places it and explores around it. (start here)
- `delete_unit`: removes a unit: every unit after it moves down one place in the table, the stacks' links and the selected unit follow; lowers its nation's unit count; a native unit marks its home village.
- `kill_stack`: deletes every unit of a stack.
- `unit_activate`: makes a unit the player's active unit: puts it on top of its stack, explores, centres the map or redraws around it.
- `end_unit_turn`: uses up a unit's moves for this turn.

### Spotting and zones of control (units.cpp)
- `unspot_unit`, `unspot_stack`: forget which nations have seen a unit, or every unit of a stack.
- `spot_unit`, `spot_stack`: mark a unit, or a stack, as seen by a nation.
- `zoc_4`: whether a foreign settlement, or a foreign unit on the square's kind of terrain (land or sea; any, from inside a settlement), stands next to a square; sets `g_foreign_owner`; `move_unit` uses it to start meetings between nations.
- `zoc_1`: whether a foreign unit stands next to a square (no caller in the port).
- `zoc_2`: whether a foreign unit or colony stands next to a square on the same kind of terrain.
- `zoc`: `zoc_2`, outside colonies and villages only.
- `in_view`: whether a nation has a unit or a colony next to a square.
- `additional_spotting`: adds seen-by bits to a unit and the units below it.
- `get_spotting`: the seen-by bits a unit on a square gets: the land's owner (for a European unit) and every European nation with a unit or colony next to it.
- `possibly_spot_stack`: marks a stack as seen by every European nation next to it.
- `set_owner`: changes the nation a unit belongs to.

### Questions about units and stacks (units.cpp)
- `stack_check`: counts over a stack by a kind code: hammers, units, pioneers, soldiers, scouts, land units able to attack, combat strength, artillery, ships' holds (the total or the largest).
- `get_unit_region`: the land region a unit stands in.
- `get_unit_route`, `set_unit_route`: a unit's trade route, kept in the low half of its `spec` byte (and, past the original's 16 routes, in the port's own unit fields).
- `get_unit_dest`, `set_unit_dest`: the stop of its route a unit heads for, kept in the high half of `spec`.
- `is_horse`: whether a unit rides (dragoons, scouts, mounted braves).
- `is_armed`: whether a unit carries arms (soldiers, dragoons, artillery, armed braves).
- `any_ship_in_stack`: whether a stack holds a ship.
- `issue_stack_orders`: gives every unit of a stack the same orders.
- `find_my_close_unit`: a nation's unit nearest to a square, skipping one; the distance goes to `g_nearest_unit_dist`.

### Boarding (units.cpp)
- `stack_units`: before a step, gathers what moves: a ship with the units it carries, or the unit alone, on the off-map square of a stack in motion.
- `stack_ship`: gathers a ship with the units that go with it (sentried ones, ones at sea, ones off the map outside Europe) as far as its holds allow; a trade-route ship takes none, unless at sea outside a colony with units no other ship there holds. With passengers-stay-aboard, its own passengers first, then those of no ship (`stack_own_passengers`, passengers.cpp).
- `find_orphan_cargo_units`: has every ship on a square take its passengers, and returns the top unit left over, or -1 (`stack_ship` asks it for a trade-route ship).

### The active unit (units.cpp)
- `unit_is_active`: whether a unit of the nation whose turn it is can still move on the map (not sentried or fortified, moves left).
- `enemy_is_active`: the same test without the orders, for the computer players.
- `unit_special_active`: the player's version: also counts a trade-route ship waiting in Europe.
- `get_next_active_unit`: the next unit after one that can still move, going round the table; -1 when none.

### One step (move.cpp)
- `move_unit`: moves a unit and its stack one square: the cost from terrain, roads and rivers, entering a village or a foreign colony, attacks with the diplomacy around them (angering a tribe, breaking a peace treaty, privateers), the chance to complete a step with too few moves left, spotting, the slide animation, docking, exploring, Lost City Rumours, first meetings, the treasure galleon offer; a computer unit stopped 20 times ends its turn. (start here)
- `move_a_unit`: `move_unit` one step in a direction 0 to 7.

### Move rules (move_rules.cpp)
- `cargo_check`: whether the ships on a square, once the land units there are aboard, still have room for one more of a size; returns the room of the first ship that has it (or of the bottom ship only, when asked), or 0.
- `move_is_legal`: whether a unit may step to a square: the map's edge, boarding a ship at sea, ships entering land only into a colony or village, lakes, foreign units in a non-warship's way, sailing east on the sea lane, landing next to a foreign unit; a refusal may leave its reason in `g_move_reason`.
- `execute_move_unit`: the player's step of the active unit: on a refusal asks or tells why (make landfall, sail to Europe, no ship combat, lake, land first), else moves, puts the cursor on the new square and announces the first sight of land; returns 1 when it did not call `move_unit`. (start here)

### Orders (orders.cpp)
- `get_colony_name`: the next unused colony name of a European nation, from the game's text file; counts it as used.
- `buy_this`: a computer nation buys a square's land from a village if it has half the price to spare after paying; returns 1 when bought (never for the player).
- `use_tools`: a pioneer spends 20 tools; with fewer than 20 left he becomes a colonist (or missionary) and the player is told.
- `perform_orders_clear`: a turn of clearing forest or plowing (with pioneers-plant-forest, a unit marked as planting plants instead: `perform_orders_plant`); when done, the forest becomes open land (the nearest own colony within 3 squares gets lumber) or the land is plowed, and the pioneer uses tools; clearing a tribe's land angers it unless Peter Minuit is in Congress or a computer nation buys the land. (start here)
- `perform_orders_road`: a turn of building a road; when done, the road is laid, the nearest colony, if it is the unit's nation's, gets 10 hammers, the pioneer uses tools, and a tribe whose land it is grows angry, a little less than for clearing, unless the land is bought or Peter Minuit is in Congress.
- `perform_orders_build`: founds a colony where the unit stands: names it (the player is asked), creates it, gives it its basic buildings, and for the player plays a sound, shows the woodcut and opens the colony screen.
- `perform_orders_move_to`: one step toward the unit's destination (the player's through `execute_move_unit`); arriving on a sea lane, a ship sails on to Europe; on arrival, or with no way, the orders end (not a trade route's at its stop); a human's unit whose route so ends says why (route_notice.h).
- `ocean_tile_yield`: 0 on land, 1 on the sea lane, 2 on ocean, 5 on ocean with a resource (no caller in the port).
- `perform_orders_fortify`: fortifies a unit and ends its turn.
- `in_port`: whether a unit stands at a colony, or (colony 999) is in its nation's Europe.
- `perform_orders_route`: a turn of a trade-route unit: heads for its stop, or at the stop unloads the stop's goods, loads its goods (buying them in Europe, taking the most valuable stock in a colony), and moves on to the next stop; a route whose stops are all one place shows a message and ends the unit's turn. (start here)
- `perform_orders_unload`: unloads one hold, the least valuable cargo first (muskets and tools before all, then horses), into the colony (asking when the warehouse overflows) or sells it in Europe (asking to end a boycott); returns 0 when it unloaded, 1 when not.
- `perform_orders_load`: loads up to 100 of the colony's most valuable goods (muskets, tools and a small stock of horses last) onto the unit; returns 0 when it loaded, 1 when not.

### Pathing (pathing.cpp)
- `get_valid_square`: finds in a 2 x 2 corner a square of the wanted kind: ocean that is not a lake for a ship, land otherwise.
- `which_move`: the direction (0 to 7) of a step; 8 when there is none.
- `close_move`: the short search: the costs from a target (`g_grid_x`, `g_grid_y`) over the 16 x 16 squares around it, from terrain, roads and rivers, skipping foreign-held squares (hostile ones cost more for the player and are skipped for the others); returns the direction to step from a square, or -1; it reuses the last search when the target is the same; with a debug flag it shows the costs on the map.
- `move_dist`: the cost of the way between two squares fewer than 8 apart, for a land unit or a ship; -1 when there is none within a limit.
- `find_4`: the block of the map (4 x 4 squares) to head for from a square: its own if reachable, else the nearest reachable neighbour; returns 0 when there is none.
- `far_move`: the long search, over the map's blocks from the target's back to the start's; sets the next block's square as the waypoint; with a debug flag it shows the depths.
- `move_to`: a unit's next direction toward its destination: one step when next to it, the short search when near, the long search then the short one when far; a European unit with no way takes the most direct free square; a unit that would turn back ends its turn, or, on a mission, tries random directions first. (start here)

### Trade routes (trade_routes.cpp)
- `set_dest`: chooses the route to work on (despite its name).
- `set_route`: chooses the stop of that route to work on (despite its name).
- `dest_name`: the name of a stop: its colony, or the nation's Europe.
- `valid_port`: whether a colony (999: Europe) can be a stop for a unit: the turn's nation's own, and for a ship a coastal colony (or Europe) on the same ocean, for a land unit one on the same land.
- `ask_port`: the list of the stops a unit may go to, in pages of 10, Europe first for a ship, the colony it stands in greyed or left out, with an optional item to delete the stop; returns the colony, 999 for Europe, 1000 for delete, or below 0. In opencol the same items in one popup that scrolls, 11 at a time (src/port/scroll_list.h, `popup_scroll_items`).
- `orders_pointer`: the byte that holds a cargo slot of the current stop (slots 0 to 5 unload, 6 to 11 load).
- `get_num_orders`, `set_num_orders`: how many goods the current stop unloads (0) or loads (1).
- `get_order`, `set_order`: the goods in one cargo slot of the current stop.
- `new_dest`: sets the current stop's colony and empties its cargo lists.
- `kill_dest`: removes a stop from the current route; units heading for a later stop follow it.
- `route_remove`: removes a route of the turn's nation and frees its units; for units on later routes it lowers their stop, not their route (no caller in the port; `route_delete` is the one used).
- `route_get`: the list of the routes (all, land or sea) to choose one; pages of 10 past the original's 12 (in opencol one popup that scrolls, 12 at a time); tells the player when there are none; -1 when cancelled.
- `dest_get`: the list of the current route's stops to choose one.
- `route_draw`: draws the route editor: the name, land or sea, and each stop with its unload and load goods.
- `route_name`: the editor's click on a stop's place: change it, add a stop, or delete it.
- `choose_cargo`: the list of the 16 goods to choose one.
- `route_order`: the editor's click on a stop's goods: removes the goods clicked, or adds one (up to 6).
- `route_box_parse`: sends a click in the stops' table to its column.
- `route_click`: the editor's click: the table, the name (rename the route), or OK.
- `route_edit`: the route editor: chooses the route if none is given, and runs the screen until OK, Enter or Escape closes it, with a temporary unit to judge the ports; a page of the wide view (`PageScope`), its 320 x 200 in the middle of the window and its clicks in its own pixels. (start here)
- `route_create`: makes a new route (refused at the route limit): the first stop, land or sea, a name drawn at random from the game's list for the player to edit, the second stop, then the editor.
- `route_delete`: asks which route to delete, confirms, frees the units on it and renumbers the units on later routes.

### Temporary units (fake_units.cpp)
- `make_fake_type`: fills the scratch unit type (`UNIT_TEMPORARY`) with an icon and one strength for attack and defence.
- `make_fake_unit`: adds a temporary unit of that type for a nation on a square: a colony's or village's stand-in defender in combat, a fort's gun, a computer colony's stand-in pioneer that lays a road.
- `make_fake_unit_2`: adds a plain colonist or caravel for a nation on a square, without filling its other fields: the route editor's and the Colonopedia's.
- `blow_fake_unit`: deletes the last unit of the table if it is a temporary one.

### Passengers on their own ship (passengers.cpp)
OpenCol's own, for the rule option passengers-stay-aboard; the game calls each only with the option on.
- `passenger_ship`, `passenger_set`: the ship recorded for a land unit (by its id, so a deletion that shifts the units changes nothing), -1 for none or a ship no longer in the game.
- `passenger_room`: a ship's holds less its goods' and its own passengers' on its square.
- `passenger_of_pass`: `stack_ship`'s two passes: a ship's own passengers, then the units of no ship (never another ship's on the square).
- `passengers_gathered`, `passengers_moving`: `stack_ship` gathered a ship's stack; `relocate_stacked_units` moving it to another square makes the units it took the ship's (none into a colony, where they land) and those it left no longer. Put back on its own square (`move_is_legal`'s question, the disband check) it changes nothing.
- `passenger_boarded`: a land unit that moved by itself: at sea it takes the first of its nation's ships there with room, not on a trade route; anywhere else it is of no ship.
- `passengers_work_out`: each ship at sea or in a crossing takes the units on its square as the original's `stack_ship` would (the treasure, then the largest), the ships in the stack's order and those on a trade route last: a game loaded without the table.
- `ship_passengers`: the land units aboard a ship on its square, moving nothing: its own, then those of no ship, with the option on; at 0 those the original's `stack_ship` would take. Asked by combat.cpp for a ship beaten at sea, which loses them with it (issue #31), with this option on or not.
- `passengers_loading`, `passengers_loaded`: a load's start and end (src/port/tables.cpp); the table worked out when the save had none and the option is on.

### Planting forest (planting.cpp)
OpenCol's own, for the rule option pioneers-plant-forest; the game calls each only with the option on. Planting works under the plow order (`ORDERS_PLOW`), so the unit's letter, its status line and every caller that carries out orders stay the original's; the side table PLANTING marks the units whose plow order plants.
- `unit_planting`, `unit_planting_set`: the mark, 0 with the option off. `orders_clear` (the human's plow order) clears it, and so does the end of the orders.
- `plant_forest_land`: open land, tundra to swamp, without a colony or village: where Plant Forest is offered.
- `perform_orders_plant`: a turn of planting, called by `perform_orders_clear` for a marked unit; done after the turns clearing that forest takes (its `work_turns` + 2, halved for a Hardy Pioneer), the terrain byte gets 8 (the forest of its land, the river and the road kept) and the pioneer uses 20 tools. Plowed land, or land no longer open, ends the orders.
- `orders_plant`: the human's Plant Forest (Orders menu, or N), refused on plowed land with the original's NOPLOW.
- `plant_forest_key`: 1 when the key is N, the option is on and a unit is active: `human_input` gives Plant Forest after the menus' own hotkeys had no use for it.

### Accessors (units.h)
The unit record read in the game's words, each exactly the expression it names:
- `unit_nation`: the nation that owns a unit, the low nibble of its flags.
- `unit_is_ship`: whether a unit is a ship, a caravel up to a man-o'-war.
- `unit_type_of`: a unit's type record (`g_unit_types[type]`): its name, strengths, moves, holds.

## Careful here

- Deleting a unit renumbers every unit after it (`delete_unit`): a unit index kept across a call that may delete is stale. `move_unit` and `perform_orders_move_to` compare `g_game.unit_count` before and after for this, and `kill_stack` corrects its next index; keep those checks.
- A unit's x and y are written only through `unit_set_xy` (`pick_up_unit`, `put_down_unit`, `move_to_bottom`, `create_unit`, `make_fake_unit_2`): the port keeps an index of who stands where on it, which `top_unit_in_square` reads. Off-map x values are meaningful: -2 is a stack in motion (`stack_units`), -3 and -4 are scratch squares (`sort_stack_by_class`, `stack_ship`), `UNIT_EUROPE_X` + nation is that nation's Europe (`in_port`, `unit_special_active`).
- `stack_ship` is also a question: `move_is_legal`, `orders_disband` and `find_orphan_cargo_units` gather a ship's stack and put it back on its square. Who boards a ship (passengers-stay-aboard) is therefore recorded only when the stack lands on another square (`passengers_moving`), never in `stack_ship` itself.
- A stack's order is game state, not display: `sort_stack_by_class` is called by the status panel and the reports when they draw, and it decides the stack's top unit (`master_unit_in_stack`, which `move_unit` leads with).
- Popups and drawing inside the rules: `move_unit` asks about attacking natives and breaking treaties, slides the icon and redraws the map; `perform_orders_clear` tells of the lumber; `perform_orders_route` shows a message for a one-place route; `top_unit_in_square` shows an error popup; `close_move` and `far_move` wait for keys when the debug flags are on.
- `rand_range` call order: `move_unit` (the chance of a step with too few moves, a privateer's attack), `move_to` (a mission unit's random directions) and `route_create` (the route's name) draw from the random numbers; every call must stay in its order and count.
- `DOS_LOCAL` locals in `cargo_check`, `move_is_legal`, `execute_move_unit`, `delete_unit`, `zoc_4`, most `perform_orders_*` functions, the pathing and the route editor live in the original's memory: never move, reorder or remove one (`perform_orders_fortify` keeps an unused one for its place).
- Paths past the original's limits call `classic_check`: `cargo_check` with more than 64 ships on a square, `route_get` with more routes than the original's 12.
- `move_to` scores a river step as `(river && ... && same column) || same row`, unlike `close_move`'s same-row-or-column test; that is the code as compiled, keep it.

## Calls and callers

- Calls: ui (popups, the message line, input in the route editor), map (terrain, features, regions, colonies and units on squares, exploring), colony (finding colonies, cargo, founding a colony, the colony screen), the port's tables (the unit index, the port's own unit fields), view (redrawing and centring the map, the slide animation, the cursor), gfx (the route editor's drawing, sorting), natives (tribe anger, villages), europe (sailing to and from Europe, trade there, boycotts), politics (treaties, Founding Fathers), data (text files), lib (random numbers, debug output), combat (battles, the treasure galleon), sound, ai (first meetings, entering a foreign colony), screens (the woodcut of a new colony).
- Called by: ui (the player's moves, orders and route menu), ai (the computer players' units), combat, colony, europe, natives, politics, screens, view, map, turn, start, lib.

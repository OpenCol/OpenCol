# colony: colonies, their production and the colony screen

This subsystem is the colony: founding and losing one, who works where, what the colony
produces each turn, what it builds, and the colony screen where the player moves colonists and
goods. At the start of each nation's turn, `turn` calls `new_turn_colony` for every colony of
that nation, from the last to the first. That one function is the colony's whole turn. It counts
production, sells through the custom house and pays the Crown its tax, adds liberty bells and
updates the Sons of Liberty and the Tory penalty, lets teachers train pupils, grows a new colonist
from 200 food or starves one, finishes the build item, and wastes goods the warehouse cannot hold.
Most steps report to the human player through popups.

Almost everything here works on the current colony that `set_colony` chooses (`g_cur_colony_rec`).
`compute_colony_parameters` fills the production tables (`g_prod` and the others) that the turn,
the screen and the AI read. A colonist is a number: numbers 0 to pop-1 are the colonists inside
the colony (its `jobs[]` and `spec[]`), and higher numbers are the colonist units standing on the
colony's square. Jobs 0 to 8 are worked on the land around the colony, jobs 9 to 18 in buildings,
and jobs 19 to 24 are the roles a unit takes (colonist, pioneer, soldier, scout, dragoon,
missionary); the numbers past them are only specialties (servant, criminal, convert). The land
around the colony is a 5 x 5 grid with the colony at (2, 2); its 20 ring tiles are the colony's
`slots[]`. Start from `new_turn_colony` for the rules, `set_job` and
`compute_colony_yield` for jobs and production, `create_colony` for founding, and `colony_show`
for the screen.

## Files

- `colony.cpp`: founding, growing and losing colonies, and a colony's new turn (decomp/src/ovl03_2cfd0).
- `colony_rules.cpp`: the colony's rules: buildings, jobs, the fields, production, cargo and what can be built (decomp/src/root_05eb).
- `colony_screen.cpp`: the colony screen: its rules for job changes, its drawing, its mouse and keys (decomp/src/ovl02_25900).
- `colony.h`: the declarations of the functions the folder defines.

## Main data

- `g_colonies` (`Colony[48]`, records.h `Colony`): every colony; a native table since docs/memory-plan.md's step 4 (the port's rows, in `g_tribes_and_colonies` after the tribes'; the data segment holds the projection of the first 48 at the checkpoints). Written here by `create_colony`, `delete_colony`, `new_turn_colony` and the screen; the AI, combat, units, natives, europe and politics write fields too.
- `g_cur_colony_rec`, `g_cur_colony_idx`, `g_cur_colony_is_players`: the current colony, its index, and whether it is the human player's. Set by `set_colony` (view's status panel also sets the index); read by nearly every function here and by the AI.
- `g_prod`, `g_consumption`, `g_deficit`, `g_shortfall` (20 entries each; the 16 goods, then hammers, crosses, bells): the current colony's production per turn, what it uses, and what it lacks. Written by `compute_colony_yield` and the cash-flow helpers; read by `new_turn_colony`, the screen and the AI.
- `g_center_food`, `g_center_kind`, `g_center_amount`, `g_fish_food`, `g_bells_extra`, `g_depletion_rolls`: by-products of `compute_colony_yield` and `compute_yield` (the colony square's own yield, the fishermen's food, the chances that a mine runs out). `g_bells_extra` is only ever set to 0.
- `g_grid_marks`, `g_tile_tribe`, `g_cell_claim` (5 x 5): what blocks each tile of the surroundings (`colony_field_table`) and the native tribe that claims it (`colony_indian_table`).
- `g_tile_first_unit`, `g_tile_colonists`, `g_tile_noncarriers`, `g_tile_units`: the units on the colony's square, counted by `reset_colony_units`.
- `g_msg_seen`: set when the player chose, in one of this colony's turn messages, to open the colony. Later messages stop offering it, and the turn ends by opening the colony screen.
- `g_new_building`, `g_abandon_flag`, `g_open_flag`, `g_colony_window_open`: a building just finished (the screen shows it being built), a colony left empty (deleted when the screen closes), whether the screen's loop goes on, and whether the colony screen is open.
- `g_site_slot`, `g_site_building`: where each building stands on the colony screen (`make_building_table`).
- `g_cargo_amount`: the amount the last cargo operation moved. Written here and by `europe`, `natives` and `ai`.
- `g_selected_colonist`, `g_row_colonist`, `g_panel_mode`, `g_colony_mode`, `g_selected_carrier`, `g_carrier_count`, `g_tile_sel`, `g_colony_market_goods`: the colony screen's state (the selection, the panel the keyboard works in, the bottom-right panel's mode). The AI's scout visit and units' orders also set `g_colony_mode`.

## Functions

### A colony's life (colony.cpp)
- `create_colony`: founds a colony for a nation at a tile, with the unit that founds it (or a free colonist when none is given on the square) as its first farmer. It sets the defaults (custom house goods, carpenter's shop and town hall, the first build item, the coast bit), applies Coronado, and refuses past the colony limit. (start here)
- `delete_colony`: removes a colony and moves the later ones down. It clears the map's settlement bit and fixes the trade routes' stops, the European units' home colonies and OpenCol's side tables to match.
- `colony_add_unit`: makes the colony current and puts a colonist unit standing in it to work as a farmer, through `try_to_set_job` (its checks and popups).
- `colony_add_unit_2`: the same through `set_job` directly, without the checks.
- `set_see`, `can_see`: record the colony's size and stockade level as a nation last saw them; whether a nation knows the colony at all (its own, all revealed, or seen before).

### The colony's new turn (colony.cpp)
- `new_turn_colony`: the colony's whole turn. It runs the fort's fire, production, custom house sales (taxed for the Crown), bells and Sons of Liberty with their messages, the Tory penalty (bad government), teaching, the free chance to become an expert, a new colonist or starvation, shortage warnings, hammers and the build item, crosses, warehouse overflow (a computer player sells it), the cargo-ready messages and mine depletion. A colony whose last colonist starves is deleted. At the end it opens the colony screen if the player asked to. (start here)
- `possible_popup`: shows one of the colony's turn messages, only for the human player's colony. Unless the colony screen is open it centres the map on the colony (or a given tile) and, when asked, offers to open the colony. It returns 1 when the player chose to open it, and then sets the screen's panel mode when given.
- `produce_something`: finishes the build item. It sets the building (the warehouse and capitol expansions are only counted; no third warehouse level), or creates the unit (no more wagon trains than colonies), resets the hammers and reports it. With hammers-and-bells-carry-over (src/port/rules.h), `new_turn_colony` then puts back those past the cost, at most the turn's.
- `colony_depletion`: marks as depleted the ore or silver resource under each ore or silver miner and reports it.
- `colony_fortress`: a fort or fortress (stronger with artillery in the colony) fires on the first foreign ship of each ocean tile next to the colony (not on a nation at peace, unless a privateer), through a temporary unit and `combat_fight`.
- `ai_sell`: which goods a computer player's custom house sells: not food, lumber, horses, tools or muskets, and no ore while the colony makes tools or muskets or has an armory.

### The current colony, finding colonies
- `set_colony`: makes a colony the current one and notes whether it is the viewing human player's. It also clears the abandoned flag and the blocked-tile table's done flag. (start here)
- `find_colony`: the colony at a tile, or -1.
- `find_close_colony`: the nearest colony (of a nation, or any), optionally in a given land region, or on the same land and on the coast. It makes that colony current and leaves its distance in `g_nearest_dist`.
- `colony_region`: the land region a colony stands on.
- `water_access`: whether a tile has ocean next to it. It leaves an ocean tile of the lowest-numbered sea in `g_ocean_x` and `g_ocean_y`.

### Gold
- `check_gold`, `add_gold`, `subtract_gold`: a nation's treasury; adding keeps it between 0 and 999999.
- `say_my_bucks`, `AddMyBucksToMessage`: write a nation's gold into a string or the message line.

### Buildings
- `colony_has_building`, `has_building`: whether a colony (or the current one) has a building.
- `set_building`: gives or takes a building from the current colony.
- `building_level`, `colony_building_level`: how many levels of a building's line, from that building up, the colony has.
- `top_building`, `best_building`, `base_building`: the highest level of a line; the highest level the colony has; the line's first level.
- `building_of_job`, `job_of_building`: the building a job works in; the job a building takes.
- `building_site`, `building_site_if_top`: the place on the colony screen where a building's line stands; the same, only when that building is the one shown there.
- `guys_at_building`: how many colonists work in a building. For the stockade's line it gives minus the number of colonist units on the square.
- `job_is_useful`: 0 if the job has no building, 1 if it has one, 2 if that building can be upgraded.
- `get_warehouse`: how much of each goods the colony can store (100, 200 or 300).
- `colony_map_status`, `colony_max_size`: the colony's radius class (2, more with the higher town halls, which cannot be built in play) and the size limit that goes with it.
- `reset_building_sequence`: switches to the event random stream and seeds it from the colony's position, so each colony's buildings always stand in the same places.

### Colonists and jobs
- `set_job`: moves a colonist to a job. It returns the old role's equipment to the warehouse, resets the teaching progress on a change, turns a colonist into a unit or a unit into a colonist (not past 32 colonists), takes the new role's equipment, and returns the colonist's new number. It builds the stockade when La Salle applies, and marks the colony abandoned when it is left empty. (start here)
- `get_job`, `get_specialty`, `set_specialty`: a colonist's job and expertise, inside the colony or as a unit on its square (a dragoon's expertise is kept as soldier).
- `job_transfer_type`: which kind of move a job change is: inside to inside, unit to unit, inside to unit, or unit to inside.
- `delete_colonist`: removes a colonist from the colony, frees its field and renumbers the others.
- `job_cargo`: the goods a unit role carries (muskets, tools, horses).
- `job_available`: for the profession menu, whether a job can be chosen, cannot, or lacks the equipment.
- `any_spec`: whether a specialty is a real expert (not a free colonist, servant, criminal or convert).
- `job_index`, `job_name`, `job_desc`: the specialty table's row for a specialty, its name, and its expert title.
- `is_colonist`, `job_of_unit`, `unit_of_job`: whether a unit is a colonist; the role its type stands for; the unit type for a role.
- `nth_unit_with_job`, `guy_number_of_unit`: the nth colonist unit on the colony's square; a unit's colonist number.
- `reset_colony_units`: counts the units on the colony's square.
- `job_count`, `specialty_count`, `count_experts`, `nth_guy_in_job`: count the colonists in a job, with a specialty, or working at their own specialty; the nth colonist in a job.
- `get_progress`, `set_progress`, `progress_stage`: a colonist's teaching progress (4 bits each), and its stage 0 to 3.
- `get_icon`: the picture for a colonist in its job (expert or not, Continental Army).

### The land around the colony
- `field_index`: the ring slot (0 to 19) of a cell of the 5 x 5 grid, or -1.
- `get_field`, `set_field`: the colonist working a ring tile. Placing one (outside a trial placement) claims the tile for the nation and marks its native claim settled. On land a tribe still claims, a computer player pays the tribe when it can afford it; otherwise the tribe is angered.
- `get_indian`, `set_indian`: whether a tile's native claim is settled (bought or taken).
- `colonist_find`, `pick_up_colonist`: where a colonist works on the grid; take it off its tile.
- `colony_owns_tile`: whether a map tile is the colony's square or within its radius.
- `colony_field_status`: what blocks a tile: outside the radius or unexplored, a foreign European soldier fortified on it (which is spotted), a rumour, a village, another colony or its worker, or the centre.
- `colony_field_table`: fills `g_grid_marks` with `colony_field_status`, once per `set_colony`.
- `colony_indian_table`: which tribe claims each free land tile (none with Peter Minuit, or without the treaty bit for that tribe), and gives unblocked claimed tiles to that tribe on the map.
- `pick_up_invalid_colonists`: takes colonists off blocked tiles.
- `preassign_colonist_to_field`: chooses the best tile and outdoor job for a colonist, or the best tile for a given job, by yield, food need, goods value and native claims. It tries each choice through `set_job` and `set_field`, places the best (not when asked with -2), and returns 0 when it found one. A human colony of 3 or more with no carpenter gets this colonist as its carpenter instead.
- `preassign_colonists_to_fields`: gives a tile to every outdoor colonist without one; one that finds none becomes a carpenter.
- `get_yield_type`: the job and specialty of the colonist on a tile.

### Production
- `compute_colony_yield`: the colony's production for one turn into `g_prod`. It covers the colony square, every tile, every building, crosses and bells with their founding fathers and buildings, horse breeding, and the food and raw materials used. (start here)
- `compute_yield`: what the colonist on a tile produces: terrain, coast, rivers, roads, plowing, resources, expert, Sons of Liberty or Tory penalty, docks, Hudson, converts. It also counts the mine depletion rolls.
- `compute_colonist_yield`: what a colonist produces in a building: expert, servant, criminal or convert, building level, lumber mill, cathedral, Penn, Tory penalty.
- `resource_bonus`: the extra a tile's resource gives to a goods.
- `terrain_between`, `scan_for_terrain`, `tile_has_feature`, `count_feature_around`: whether a tile's terrain is in a range, and how many neighbours are; the same for a map feature.
- `net_cargo_change`: a goods' net change per turn, less what its raw material lacks.
- `set_shortfall`, `simple_cash_flow`, `factory_cash_flow`: record a goods' use, deficit and shortfall; for factories (at the factory level only two thirds of the output needs raw material).
- `cargo_free`: whether the stock and production of a goods cover its use.
- `food_box_size`: the food a new colonist needs (200), and how the screen draws the food row.
- `colony_rebel`: the colony's Sons of Liberty percentage (Bolivar adds 20 for the human player).
- `custom_sell`, `custom_set`: whether the custom house sells a goods.
- `custom_held`: opencol's: whether the current colony's Custom House keeps a ticked good in store under the rule option custom-house-obeys-boycotts (rules.h): a human's good Parliament boycotts, before the Declaration; its callers ask `rule()` first.

### Cargo on ships and wagons
- `colony_cargo_units`, `nth_cargo_vessel`: how many units with holds are in the colony; the nth one.
- `get_cargo`, `set_cargo`, `get_cargo_amount`, `set_cargo_amount`: a hold's goods (4 bits each) and amount.
- `stow_cargo`, `unload_cargo`: add goods to a unit's holds, filling partial holds first; take a hold out (its amount in `g_cargo_amount`).
- `cargo_holds_free`, `find_cargo`: free holds and room for a goods; the hold carrying a goods.
- `cargo_to_ship`, `colony_unload_slot`: load goods from the colony's warehouse onto a unit; unload a hold into the warehouse.

### What to build
- `get_production_class`: whether a build item is nothing, a building or a unit, and which.
- `get_production_name`, `get_production_cost`: a build item's name; its hammers and tools.
- `eligible_to_build`, `count_eligible_builds`, `nth_eligible_build`: whether the colony may build an item (size, previous level, docks and drydocks need the coast, founding fathers, warehouse limit, shipyard, lumber mill, armory, wagon limit; never the higher town halls or the capitol; the current item stays allowed); the list of those it may build.

### Recomputing a colony
- `compute_colony_parameters`: the base parameters, then the dynamic ones. (start here)
- `compute_colony_base_parameters`: blocked tiles, colonists taken off them and placed again, and the units with holds.
- `compute_colony_dynamic`: the units on the square and the production.

### Rules of the colony screen (colony_screen.cpp)
- `try_to_set_job`: a job change the player asked for. It checks it with `job_change_legal` and shows why not (some reasons ask instead, as abandoning the colony). For a tile chosen through `arm_indians` that a tribe claims, it asks whether to pay the tribe. Then it sets the job, taking a colonist moved indoors off its tile. It returns 0 when done.
- `job_change_legal`: why a job change is refused: the stockade keeps 3 colonists (not with the rule option colonists-may-leave-stockades), a siege, the last colonist, the colony full, no docks, teachers and schools, a fourth worker in a building (not checked for distillers).
- `siege_check`: how much the strength of foreign European stacks next to the colony (not of nations at peace) exceeds the colony's own, and which nation is strongest.
- `arm_indians`: remembers the tile a colonist is being placed on, so `try_to_set_job` checks its native claim.
- `sort_colonists_by_profession`: orders the colonists by job, keeping their specialties, progress and fields.
- `colony_select_profession`: the menu of professions for the selected colonist (or only the unit roles), with what each would produce and the equipment it needs. It also offers to clear the specialty, keeps a Continental soldier Continental, and opens the Colonopedia on help.
- `colony_map_click`: a click or Enter on a tile of the surroundings: place the selected colonist on a free tile (an indoor worker as farmer or fisherman), select the one there, or open its profession menu.

### The screen: opening, loop, input
- `colony_show`: opens the colony screen and runs it until the player leaves. It shows a just-finished building being built and the tutorial hints, and deletes the colony at the end if it was left empty. A scout's visit only waits for a key; in debug mode (autoplay) it closes after a while, or on input, which stops the demo. (start here)
- `colony_mouse_poll`, `colony_mouse`, `colony_mouse_area`: each frame, the panel under the mouse and its handler (with the button up, only the labels the options allow); labels removed when the mouse leaves.
- `colony_key`: the screen's keys: leave, the Colonopedia, the reports, the panels and modes, the icon numbers, loading and unloading, cargo, buy and change the build item, the cheat keys, and the arrows in each panel.
- `colony_mouse_colonists`, `which_colonist`: the colonists row (select, drag, the profession menu, the Colonopedia); the colonist under the mouse.
- `colony_mouse_buildings`: the buildings: labels, choosing a worker, putting the selected colonist to work, the Colonopedia, the custom house.
- `custom_house`: the custom house's dialog, one check box per goods.
- `colony_mouse_map`: the surroundings: labels, dropping a dragged colonist, dragging one, the Colonopedia.
- `colony_mouse_buttons`: the three mode buttons of the bottom-right panel.
- `colony_mouse_misc`, `toggle_icon_counts`: the bottom-right panel by mode; showing the numbers on icon rows.
- `colony_mouse_units`, `colony_click_units`: the units panel; the orders popup for a unit (to the front, clear, sentry, fortify).
- `colony_mouse_ships_area`, `colony_mouse_ships`, `colony_mouse_cargo`, `colony_click_ship`: the ships panel: choosing a ship or wagon, dropping dragged goods on one, dragging goods from its holds, its orders popup (to the front, clear orders, sentry, fortify, unload all).
- `colony_mouse_market`: the warehouse row: labels, dropping goods unloaded from a ship, dragging goods onto a ship, the Colonopedia.
- `colony_rename`, `colony_exit_click`: rename the colony from the title line; leave from the exit corner.

### Dragging and moving goods
- `drag_colonist`, `drag_goods`, `drag_end`: start dragging a colonist or goods; stop.
- `attempt_cargo_to_ship`, `attempt_cargo_to_colony`, `unit_transfer_cargo`: move goods from the colony to a unit, from a unit to the colony (asks when the warehouse would overflow), or between two units. Each can ask the amount, and reports on the message line.

### Build panel
- `colony_hammer_change`: the menu of build items, in pages, with the Colonopedia on help. A new choice clears the build-done mark.
- `colony_hammer_buy`: offers to pay for the hammers and tools still missing (twice the price when no hammers are in) and pays; the bought hammers are also counted in `bonus_hammers`.
- `colony_mouse_buy_change`, `build_list_add`: the buy and change buttons; one line of the build menu.

### Drawing
- `colony_load_backdrop`, `colony_restore`: load the screen's background picture into the back port; copy a part of it back onto the screen.
- `make_building_table`, `compute_colony_screen`: place the colony's buildings on the 15 sites, at random from the colony's own seed.
- `generate_colony_base_map`: draws the surroundings map with resources into the back port.
- `draw_colony_map`: the surroundings panel: yields, colonists, native claims, enemy units, selection frames.
- `colony_draw_title`: the title line: name, season, year and gold (for a computer colony outside a scout's visit and debug mode, its AI state instead).
- `draw_buildings`, `draw_a_building`, `draw_a_tree`: the buildings panel; one building with its workers and output; an empty site.
- `output_of_building`: what a building shows it makes, and the picture for it.
- `draw_individual`, `draw_fort`: a building's workers; the colonist units on the square, drawn at the stockade.
- `draw_colonists`: the colonists row, food, crosses and bells, the Sons of Liberty and Tory percentages.
- `draw_miscellaneous`: the bottom-right panel for its mode: `draw_make_list`, `draw_colony_units` or `draw_production`.
- `draw_make_list`: what the colony makes and lacks.
- `draw_colony_units`: the units without holds on the colony's square.
- `draw_production`: the build item, its hammers and the tools it needs.
- `colony_button_size`, `colony_draw_button`, `colony_draw_buttons`, `colony_draw_exit_button`: the buy and change buttons; the last redraws the change button as the cursor blinks, when the build is done.
- `draw_colony_ships`, `compute_colony_cargo_box`: the ships and wagons in the colony, and the selected one's holds.
- `draw_market`, `market_frame`: the warehouse row with each goods' stock; the frame on the chosen goods.
- `draw_mode_panel`, `draw_mode_buttons`, `icon_box_size`: the three mode buttons.
- `label_building`, `label_cargo`, `label_map`: the label shown under the mouse for a building, a goods, a tile.

### Redrawing
- `colony_panels_reset`: recomputes the colony, sorts the colonists and draws every panel.
- `colony_screen_draw`: the same drawing, changing nothing (a pure draw).
- `colony_reload_screen`: loads the background again and redraws (after the Colonopedia or a report).
- `colony_change_selected`, `colony_refresh_panels`: recompute production and redraw the panels after a change.
- `colony_cursor_update`: blinks the frame of the panel the keyboard works in.

### Messages
- `viceroy_activate_message_2`, `AddCMessageToMessage`, `colony_error`: show the message line; add one of the colony's words to it; show an error there.
- `map_goods_flag_message`: names the goods the player starts to drag on the message line (one wording from a hold, another from the warehouse).

## Careful here

- Rules show popups and ask questions. `new_turn_colony`, `produce_something` and `colony_depletion` report through `possible_popup`, which only shows for the human player's colony. `colony_fortress` centres the map and announces the fire before `combat_fight` when the player can see it. `try_to_set_job` (and so `colony_add_unit`) shows why a change is refused, and after `arm_indians` asks about native land and can spend gold. `find_colony` shows a dialog when the map marks a colony that no record matches, only when `draw_may_ask()`.
- rand_range order: `new_turn_colony` draws for the pupil each teacher trains, for each free colonist's chance to become an expert, for whether a colony starves on the easy levels, for the colonist who starves and for mine depletion. Before starvation it calls `random_activate(g_random_seed)`. `make_building_table` draws from the event stream after `reset_building_sequence` reseeds it, so opening the colony screen (or `produce_something` while it is open) draws random numbers too.
- Recomputing is not read-only. `compute_colony_parameters` takes colonists off blocked tiles and places them again (`preassign_colonists_to_fields`, through `set_job` and `set_field`, which can anger a tribe or pay it). `colony_panels_reset` also reorders the colonists (`sort_colonists_by_profession`). `colony_select_profession` puts the colonist through every job (`set_job`, `preassign_colonist_to_field`) and lends its equipment to the stock while the menu is built. Only `colony_screen_draw` is a pure draw (it gives back what the drawing changed). The others are marked `DRAW_SURVEY` as updates.
- DOS_LOCAL locals are in many functions: `new_turn_colony`, `set_job`, `compute_yield`, `compute_colony_yield`, `preassign_colonist_to_field` (its `kind` is written by the static `preassign_result`), `colony_select_profession`, `colony_show` and most drawing functions. Never move, reorder or remove them.
- Reads past a field on purpose: `preassign_colonist_to_field` reads `flags[0x10]`, past `flags[6]`, as shipped. `colony_mouse_colonists` reads `g_row_colonist` as `(&g_selected_colonist)[1]`. `colony_draw_title` reads the four bytes from `ai_idle_turns` as one array.
- Returns never set: `colony_add_unit_2`, `cargo_to_ship`, `colony_unload_slot`, and `stow_cargo` (when the goods fit the holds already used) return 0. That stands for the original's uninitialised stack slot, zeroed in the tests.
- Indices move. `delete_colony` shifts `g_colonies` down and fixes trade routes, unit homes and OpenCol's side tables: any other colony index held across it is stale. `new_turn_colony` deletes a colony that starves out, and `colony_show` one left empty. `delete_colonist`, `set_job` and `sort_colonists_by_profession` renumber colonists. `set_colony` with a bad index (a failed `find_close_colony`) points `g_cur_colony_rec` at colony 0 while `g_cur_colony_idx` stays -1.
- 16-bit arithmetic: the `(int16_t)` casts in `new_turn_colony`, `compute_yield`, `compute_colony_yield`, `preassign_colonist_to_field` and the screen's layout code are where `int` was 16 bits. Keep them.

## Calls and callers

- Calls: `ui` most (popups, the message line, input), `map` (terrain, features, tile owners), `units` (creating, deleting and stacking units, the fort's temporary unit), `view` (icon rows, colonist pictures, the surroundings map), `screens` (the Colonopedia and the reports), `gfx` (drawing), `lib` (rand_range and the random streams, the clock), `natives` (villages, bribes, anger), `politics` (founding fathers, treaties, liberty), `sound` (music mood, sounds), `data` (strings, text files, the background picture), `europe` (prices and trade totals for the custom house), `combat` (the fort's fire), `start` (stopping the demo).
- Called by: `ai` most (managing its colonies: jobs, production, cargo), `combat` (defences, Sons of Liberty, capturing and destroying colonies), `units` (founding a colony, entering one, loading cargo), `screens` (the reports recompute colonies' production), `ui` (the player opens a colony or joins it), `europe` (gold, holds), `natives` (colonies near villages, cargo), `view` (what a nation can see), `politics` (fathers that give buildings or specialties), `turn` (`new_turn_colony` each turn), `map`.

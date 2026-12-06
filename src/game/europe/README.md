# europe: Europe, its market, the King and the voyages

Europe is each colonial power's home port. This folder holds the Europe screen (the docks, the market, the ships in port and at sea, the Recruit, Purchase and Train buttons), the market's prices and their drift as every nation buys and sells, the boycotts and the King's taxes and wars, the immigrants that crosses bring to the docks, and the ships' crossings between the New World and Europe. Every nation has one `Nation` record of this (`g_nations`); most functions here act on the current nation, the one `set_europe` chose (`g_cur_nation`, `g_cur_nation_rec`).

Each nation's turn calls `europe_new_turn` (start here) for the prices, the immigrants and the King's tax events, then `process_off_board_ships` (start here) to move the ships at sea and land the arrivals on the map. The player opens the screen with `europe_show` (start here); the AI trades through `cargo_from_europe` and `cargo_to_europe` without it.

Units in Europe and at sea are off the map: a unit's x and y are both a fixed square per nation and stage (the code writes `g_cur_nation - 20`, units.h `UNIT_EUROPE_X`). For nation n: n-12 sailing to Europe, n-16 about to arrive, n-20 the docks, n-24 and n-28 sailing to the New World, n-32 arrived and waiting to be placed on the map. `top_unit_in_square` on one of these lists that stage's units.

## Files

- `europe.cpp`: the 1994 module ovl04_30550: the Europe screen, the market and its prices, recruiting, purchasing and training, the King's taxes and wars, the start of a nation's Europe turn, a new game's Europe.
- `voyages.cpp`: the 1994 module ovl08_41832: sailing to Europe and back, and placing arriving ships on the map.
- `europe.h`: the declarations of the functions the folder defines.

## Main data

- `g_nations` (`Nation[4]`, records.h `Nation`): each power's Europe: tax, gold, prices and their drift, boycotts, the three recruits on the docks, crosses and the crosses needed, trade totals, the King's flags; set up by `europe_init`, written mostly here, also by ai/ and politics/.
- `g_cur_nation`, `g_cur_nation_rec` (`int16_t`, `near_ptr<Nation>`): the nation `set_europe` chose; written only by `set_europe`, which every subsystem calls; read by nearly every function in the folder.
- `g_goods_value` (`uint8_t[4][16]`): each nation's selling price of each goods, kept by `europe_adjust_prices` (and rebuilt by turn/ after a load); read by colony/, units/, combat/, natives/ and ai/.
- `g_units` (`Unit[301]`, records.h `Unit`): the units in Europe and at sea live at the off-map squares above; created, moved and deleted here through units/.
- `g_goods` (`DosGoods[16]`), `g_recruit` (`Recruit[6]`), `g_spec_recs` (`SpecRec[28]`): the game's tables of goods (price limits, drift, start prices), units for sale, and specialists with their training prices; read here.
- `g_show_europe`, `g_europe_arrival_unit` (`int16_t`): ask the turn to open the Europe screen, announcing that ship; the flag set by `process_off_board_ships` and `europe_new_turn` (and by turn/'s ship repairs), the ship only by `process_off_board_ships`; read and cleared by turn/.
- `g_nation_ships_in_transit`, `g_europe_land_units` (`uint8_t[4]`): per-nation counts of ships heading for Europe and land units there; adjusted by the voyages, counted by ai/ statistics.
- `g_europe_screen_open`, `g_modal_active`: the Europe screen is open and its loop runs; `g_modal_active` cleared ends the loop (screens/' reports use it too).
- `g_selection_kind`, `g_market_goods`, `g_europe_selected_ship`, `g_europe_ship_highlight`, `g_land_unit_index`: what the screen has selected (the market, a ship in port, a docks unit) and which one; the screen's own state.
- `g_ships_in_port`, `g_damaged_in_port`, `g_land_unit_count`: counts of the current nation's docks, recomputed by `compute_europe_parameters` and `reset_europe_units`.
- `g_drag_mode`, `g_drag_goods`, `g_selected_goods`, `g_goods_drag_from_market`, `g_goods_drag_slot`, `g_goods_drag_amount`, `g_drag_unit`, `g_drag_from`: the mouse area pressed and what is being dragged (goods from the market or a hold, a ship).
- `g_big_y`, `g_market_label`, `g_market_locked`, `g_blink_time`: the trade receipt's line, the goods whose label the market shows and whether the mouse is over the market, and the selection's next blink.

## Functions

### Prices and the market (europe.cpp)
- `set_europe`: makes nation n the current one (`g_cur_nation`, `g_cur_nation_rec`); every subsystem calls it before a Europe function.
- `europe_ask_price`, `europe_bid_price`: the market's price to buy a goods (price plus its spread) and to sell it (price less one), never below 0.
- `europe_adjust_prices`: the market's drift: all nations' sales push prices up or down, with a message to the player for each change; with reset, sets the manufactured goods' prices from the sales; with a goods, adjusts only that one (after a trade); caps a computer nation's prices of muskets, tools and horses; keeps `g_goods_value`.
- `boycott`: whether the current nation's goods is boycotted.
- `market_price_rise`, `market_price_fall`: one step up or down of a goods' price (nothing calls them).
- `cargo_diff_adjust`: the extra price pressure of a trade, by difficulty for the player.
- `traffic_from_europe`, `traffic_to_europe`: record a purchase or a sale: the price pressure on every nation's market (the Dutch feel two thirds of a sale), and the nation's trade totals (net of tax on a sale).
- `cargo_from_europe`, `cargo_to_europe`: buy into a ship's hold (pays, at most 100) or sell from a hold (returns the gross); the AI's and the screen's trade.
- `free_boycott`: asks the player to pay to lift a boycott (a computer nation's boycotts are all lifted at once).

### The docks' units (europe.cpp)
- `num_cargo_vessels`: counts the ships in port with holds, and the damaged ones.
- `nth_europe_vessel`, `nth_land_unit`: the n-th ship with holds, or the n-th land unit, on the docks.
- `unit_from_docks`: creates a unit on the docks for a recruit's job (pioneers with tools, sometimes dragoons for a soldier), sentried.
- `reset_europe_units`, `compute_europe_parameters`: recount the docks' land units and ships, resetting the selection.

### Drawing the screen (europe.cpp)
- `europe_show`: the Europe screen: draws it, announces an arriving ship, the tutorial's first visit, then the screen's loop of keys, mouse and blinking until exit; in the debug demo it closes by itself after a time, and a key or click there ends the demo. (start here)
- `draw_europe_screen`: draws the whole screen from the backdrop (and recounts the docks).
- `europe_screen_draw`: the same drawing as a pure draw that changes nothing (the wide view and the tests).
- `europe_reload_screen`: loads the backdrop picture again and redraws (after the Colonopedia or a report).
- `europe_load_backdrop`, `europe_restore`: load the Europe picture into its own port; copy a rectangle of it back to the screen.
- `europe_draw_title`: the top line: nation, season and year, tax and gold.
- `europe_draw_market`: the market row: each goods' icon, its bid and ask prices, boycott marks and the selection frame.
- `europe_label_cargo`: the label under the market for the goods the mouse is over: its name and prices, or its boycott.
- `europe_draw_ships`, `compute_europe_cargo_box`: the ships in port and the selected ship's holds; one hold's box.
- `europe_draw_inbound`, `europe_draw_outbound`, `europe_draw_transit`: the panel of ships sailing to the New World, the panel of ships expected in Europe, and both.
- `get_transit_loc`, `europe_draw_transit_unit`: a ship's place in a ship panel (three rows of shrinking icons); draw one ship there.
- `get_unit_loc`, `europe_draw_land_unit`, `europe_draw_units`: a land unit's place on the docks; draw one; draw them all with the selection frame.
- `europe_button_size`, `europe_draw_button`, `europe_draw_buttons`: the Recruit, Purchase and Train buttons.
- `europe_blink`, `europe_change_mode`: blink the selection; redraw the ships, market, title and docks after a change and restart the blink.

### Messages (europe.cpp)
- `europe_activate_message`, `europe_message`, `europe_error`: show the top-line message, add a word to it, show an error.
- `europe_market_message`: the top-line message for goods picked up to buy or sell: the total price and the treasury.
- `europe_unit_message`: the top-line message naming a dragged ship and where it would go.
- `europe_clear_big`, `europe_big_newline`, `europe_show_big`: the large trade receipt over the picture.

### Trading and sailing from the screen (europe.cpp)
- `attempt_cargo_from_europe`: buys up to 100 of a goods into a ship: checks that a ship is in port, its holds and the gold (asks the amount when the caller says: Shift on a drop, or a shifted key), pays, shows the receipt, adjusts that price.
- `attempt_cargo_to_europe`: sells up to 100 of a goods from a ship's holds: the King's tax to the crown, the rest to the treasury, the receipt, the price.
- `attempt_europe_ship2ship`: moves goods between two ships in port.
- `attempt_to_set_sail`: asks whether a ship (with the docks' units it takes) sails for the New World, and sends it; when it was the last seaworthy ship in port, the screen closes.
- `europe_click_ship`: a ship's menu: to the front, set sail, sell all its cargo.

### Mouse and keys (europe.cpp)
- `europe_mouse`, `europe_mouse_area`: the second says which part of the screen the mouse is on; the first limits where a drag may drop and dispatches to the handlers below.
- `europe_poll_mouse`: one mouse step of the screen's loop, clearing the market's price label when the mouse leaves.
- `europe_mouse_market`: the market: hovering shows a goods' label, a press picks up 100 to drag (bought only when dropped on a ship), a dropped hold sells, a click on a boycotted goods offers to lift it, a right click opens the Colonopedia.
- `europe_mouse_dock`, `europe_mouse_ships`, `europe_mouse_cargo`: the ships in port and the holds: select or drag a ship, open its menu, take cargo, drop goods to buy or move.
- `europe_mouse_transit`: the ship panels: sail a dragged ship, turn a ship at sea around, or pick one up.
- `europe_mouse_units`, `europe_select_unit`, `europe_click_unit`: the docks' units: select one (its name and specialty shown), and its menu: sentry or not, to the front, buy or sell muskets, tools or horses with it, make it a missionary or a colonist again.
- `europe_mouse_buttons`, `europe_mouse_exit`: the three buttons; the exit corner.
- `europe_pick_goods`, `europe_drag_port_ship`, `europe_drag_transit_ship`, `europe_drop`: start dragging goods, a ship in port or a ship at sea; end a drag.
- `europe_key`: the screen's keys: exit, the Colonopedia and the reports, buy and sell, unload, the buttons, the arrows over the selection, and the cheat menu's gold and tax keys.

### Recruits, purchases and the King (europe.cpp)
- `europe_recruit`: the Recruit button (its price falls with crosses), William Brewster's choice of the next immigrant, or the Fountain of Youth's free colonists; creates the unit and refills the docks.
- `fill_docks`: picks the next recruit for a docks slot: unless told to take from the pool, by difficulty a criminal, a servant (free colonists with Brewster) or a free colonist; else a specialist not on the docks, from the nation's own seed (`crc`).
- `europe_purchase`: the Purchase button: artillery (dearer each time) and ships, created on the docks.
- `europe_recruit_any`: the Train button: specialists by price, created on the docks.
- `raise_taxes`: changes the tax (capped at 75); for the player, announces it, and on a raise may offer to refuse: the coastal colony with the most of one goods dumps up to 100 of it, the goods is boycotted and the raise is cancelled.
- `king_meeting`, `king_welcome`, `king_grant_funds`, `king_adjust_tax`: an audience with the King (once a turn): his greeting, a grant of money for a tax rise, a tax change; nothing calls `king_meeting`.

### A nation's Europe turn (europe.cpp)
- `europe_new_turn`: a nation's Europe at the start of its turn (none after independence is declared): prices drift, crosses add up, an immigrant appears on the docks when they pass the need (a choice with Brewster; for the player, the Europe screen is asked for when a seaworthy ship waits), then a tax event, or if none a war. (start here)
- `europe_religious_threshold`: the crosses needed for the next immigrant (from the nation's colonists and units, by difficulty for a computer nation, less for England), and the crosses' change this turn (negative while immigrants wait on the docks).
- `europe_new_taxes`: the King's periodic tax event, for every nation with a colony: a lowering after a victory, or a rise for a wedding, a war, a navigation act or a stamp act; returns whether one happened.
- `europe_new_wars`: the King may declare war on a European power at peace with the player (never with Franklin), with gold and soldiers on the docks.
- `europe_init`: a new game's Europe: every nation's record reset, gold and docks by difficulty, Spain's missionary, the starting prices rolled.

### Voyages (voyages.cpp)
- `process_off_board_ships`: the turn's voyages: ships at sea move a stage, the player hears of arrivals in Europe (a woodcut when one brings cargo), treasure in Europe is cashed (the crown takes its cut, at most half), the Europe screen is asked for an arrival (`g_show_europe`), then arrivals are placed on the map. (start here)
- `get_voyage_delay`: a crossing's turns: 1, or 2 on a rare roll for a nation with three ships or more and no Magellan.
- `send_unit_to_europe`: the selected ship's stack sails off the map for Europe; its square becomes the nation's return point.
- `set_course_for_europe`: gives a ship orders to the nearest High Seas square not held by another nation.
- `set_course_for_new_world`: a ship in port sails for the New World with its stack.
- `transit_class`: one stage of a crossing: units count down and move to the next off-map square.
- `arrivals_to_mapboard`, `stack_to_board`: every ship that finished the crossing is placed on the map with its stack: on its destination when that is the map's own start square (OpenCol), else on the nearest free High Seas square to its destination; if there is none, the units on the destination are killed and the stack lands there.
- `square_ok`: a High Seas square on the map, free of other nations' units.
- `exact_start_square`: a square a map's start can be: on the map, at sea (OpenCol; the map editor uses it too).

## Careful here

- The current nation: most functions read `g_cur_nation` and `g_cur_nation_rec`, not a parameter. Call `set_europe` first; a missing call silently acts on the last nation set (`game_loop` leaves nation 3 after a load).
- `rand_range` order and count: `raise_taxes` draws a number and throws it away, and `get_voyage_delay` computes an edge-of-map score it never returns; both calls stay. `fill_docks` (and its `crc` seed), `unit_from_docks`, `europe_new_turn`, `europe_new_taxes`, `europe_new_wars` and `europe_init` draw in a fixed order, several after `random_activate(g_random_seed)`.
- `europe_new_wars` keeps a 1994 bug (commented): the military power sums add on every pass of its loop, where the original meant to test a region's colony count.
- Popups inside rule code: `europe_adjust_prices` (price changes), `raise_taxes` (the tax and the tea party), `europe_new_turn` (immigrants, tutorial), `europe_new_taxes`, `europe_new_wars`, `process_off_board_ships` (treasure, a woodcut) and `stack_to_board` (recentres the map). Most show only for a human nation (`stack_to_board` for the viewed one); a rule change can change what the player sees and when.
- DOS_LOCAL locals are everywhere here (`europe_adjust_prices`'s `sold2` and `good`, every drawing function's coordinates and labels, the mouse handlers, `fill_docks`'s `r2`, `europe_new_turn`'s `gainedak`). Never move, reorder or remove them.
- `europe_mouse_transit` reads `g_units[-1]` when a left press on a ship panel hits no ship (not commented); `cargo_to_europe` returns 0 for an empty hold where the original returned its stack slot (commented); `europe_recruit` reopens its dialog after the Colonopedia without freeing the first (commented). Keep them.
- `draw_europe_screen` recounts the docks and resets the selection (`compute_europe_parameters`), an update the pure draw `europe_screen_draw` gives back; and `europe_show` is a page of the wide view (`PageScope`).
- 16-bit arithmetic: `cargo_diff_adjust`, `traffic_to_europe`, `europe_religious_threshold`, `europe_new_taxes` keep their `int16_t` casts.

## Calls and callers

- Calls: ui/ (the top-line messages, popups, dialogs and number questions), units/ (creating, moving, stacking and deleting units), screens/ (the Colonopedia, the reports, final score), colony/ (gold, cargo holds), gfx/ (icons, text, rectangles), view/ (the map view around the screen, telling the player of ships), map/ (High Seas squares, exploring), sound/, lib/ (`rand_range`, `crc`), politics/ (founding fathers, treaties), data/ (pictures and texts), start/ (the debug demo's save), the port's map layers (a map's start squares).
- Called by: ai/ (trade, recruits, sailing), units/ (unloading in Europe, sending ships), turn/ (`europe_new_turn`, `process_off_board_ships`, `europe_show`, `raise_taxes`, `get_voyage_delay`), ui/ (the player's orders to sail and the Europe key), colony/ (custom house sales, prices), screens/ (prices in the reports), map/ (the Fountain of Youth), start/ (`europe_init`), politics/ (`set_europe`), the port's map interface (`exact_start_square`).

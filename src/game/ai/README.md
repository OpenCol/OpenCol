# ai: the computer players

This folder plays the European nations the computer controls, and holds the meetings between nations. Each turn a computer nation runs its colonies (who works where, what they build, the goods they ask for, the defenders they want), does its business in Europe (ships, recruits, soldiers, tools, cargo), draws up its plans for the map (colonies to defend, attack, blockade or found, villages to attack, regions to settle) and then moves every unit it has. The same folder also decides what happens when a unit meets another nation's unit or colony: first contact, treaties, native demands and gifts, the envoys who talk to the human player, warships slowing each other at sea, and a human scout or trading ship entering a foreign colony. The statistics every nation's turn starts from (strength, population, regions) are counted here too.

Start from `foreign_turn`: the game loop (src/game/turn) calls it for each nation the computer plays, and it calls `colony_plan` for each colony, `foreign_country` for Europe, `plan_strategy` for the plans and `foreign_unit` (then `plan_move`) for each unit. Meetings start in `treaty_encounters`, which the move code (src/game/units) calls after every step; it hands over to `negotiate_tribe` or `negotiate_europe`. A unit that enters a foreign colony goes through `foreign_city`.

## Files

- `colony_plan.cpp`: the computer's colony planning, one colony at a time (1994 module ovl14_53820).
- `diplomacy.cpp`: first meetings, treaties, the natives' and the envoys' talks, warships slowing ships at sea (ovl15_56a10).
- `foreign.cpp`: the computer's European nations: their plan tables, Europe purchases, strategy and unit moves (ovl13_4c1f0).
- `foreign_scout.cpp`: a human scout or cargo unit entering a foreign European colony (ovl15_5a20e).
- `stats.cpp`: the per-nation and per-tribe statistics (ovl08_42120).
- `ai.h`: the declarations of the functions the folder defines.

## Main data

- `g_plans` (`Plan[4][64]`, records.h `Plan`): each nation's list of map targets (square, kind, priority), sorted by priority; rebuilt by `clear_plan` and `plan_strategy` every turn, given to units by the static `assign_plan`. The ui folder only shows it in a debug view.
- `g_strategies` (`Plan[4][16]`): the longer-lived targets that `clear_plan` copies back into `g_plans` each turn; written here only.
- `g_cargo_pickups` (`Pickup[16]`, records.h `Pickup`): the colonies with goods or troops for a ship to fetch, best first; filled by `plan_strategy`, read by the ships in `plan_move`.
- `g_region_state` (`uint8_t[4][16]`): each nation's view of each land region (0 full, 6 room, 4 hostile rivals it outweighs or nothing of its own there, 3 hostile rivals at least as strong); written by `plan_strategy`, read by `colony_plan` and `plan_move` (and debug lines of the colony screen and of ui).
- `g_goods_wanted` (`int8_t[16]`): the goods the nation's colonies ask for, less what its ships already carry; counted by `foreign_turn`, spent by `foreign_country` when it loads ships in Europe.
- `g_colonies` (`Colony[48]`, records.h `Colony`): `colony_plan` writes the computer's colonies' `ai_flags`, `wanted_goods`, `want_defenders`, `item`, `ai_idle_turns` and the colonists' jobs.
- `g_nations` (`Nation[4]`, records.h `Nation`): the computer spends and receives `gold` here, keeps `muskets`, `horses` and the docks' `recruit` slots, and `foreign_turn` and the talks run the treaty `timer` and `rel` bits.
- `g_unit_tally` (`uint8_t[4][0x13]`), `g_military_power` (`uint16_t[4]`), `g_nation_population`, `g_nation_colony_count`, `g_nation_cargo_capacity`, `g_nation_armed_ships`: each nation's counts, written by `collect_stats` at the start of its turn and read all over the AI.
- `g_region_flags` (`uint8_t[16]`), `g_region_colony_count`, `g_region_unit_count`, `g_region_attack` (`uint8_t[4][16]`): who is in each land region; written by `collect_stats`.
- `g_colonies_besieged`, `g_colonies_blockaded`, `g_pop_besieged`, `g_pop_blockaded`: the nation's colonies with enemy warships within five moves; written by `collect_stats`, read by `foreign_country` and the turn code.
- `g_rank` (`uint8_t[4]`), `g_rank_ids` (`uint8_t[4]`): the European nations ranked by gold, colonies, population and military power; written by `set_ranks`.
- `g_tribe_strength` (`uint8_t[8]`), `g_tribe_pop`, `g_tribe_region`: each tribe's strength and size, by region; written by `collect_indian_stats`.
- `g_sketch` (`int8_t[15][0x12]`), `g_land_claim`, `g_sea_claim`, `g_region_pop`: the planner's scratch for one nation's turn (a coarse map of where its units and colonies are, the regions claimed for landings); written and read by `plan_strategy` and `plan_move`; natives' village placement reuses `g_sketch`'s memory as its grid.

## Functions

### The computer's turn (foreign.cpp)
- `foreign_turn`: one computer nation's turn: plans every colony, counts the goods they want, runs out treaty timers, does its Europe business, redraws its plans, then moves its units (wagon trains, treasure and artillery first) until none acts. (start here)
- `foreign_colony`: runs `colony_plan` for one colony.
- `foreign_country`: the nation's Europe business: free gold by difficulty, year and colonies, ships bought (warships when its colonies are blockaded), recruits from the docks, colonists armed as soldiers or dragoons or given tools, missionaries, artillery, and ships in Europe that sell their cargo, load wanted goods and sail.
- `try_to_purchase`: buys the unit of a row of `g_recruit` for the nation whose turn it is, when the gold allows; it appears in Europe with the nation's starting square as its destination. The second argument is not used.
- `purchase_available`: always says yes.
- `plan_strategy`: the nation's plans for the turn: marks its units, then adds plans for its own colonies, the other colonies, the villages and each region (`g_region_state`), and gives its units the plans they can serve.
- `plan_move`: decides one unit's orders for the turn, in a fixed order of steps (defend, go home, visit a village, found or join a colony, load and sail ships, pick up cargo, sail for Europe, wagon and treasure trains, missionaries, explore, build roads, or pick the best square to move to); returns 1 when the unit is gone or joined a colony.
- `foreign_unit`: one unit's move: a unit already under way on a mission keeps its orders (for some unit types, only while no other nation's units are near), else `plan_move` decides; then the orders are carried out (plow, road, build a colony, move).
- `order_to`: gives a unit a mission (the AI's numbered goal) and a destination square.

### Plan tables (foreign.cpp)
- `add_plan`, `add_strategy`: insert a target (square, kind, priority) into the nation's sorted plan or strategy list, unless an equal or higher one is there.
- `add_pickup`: inserts a colony's cargo (value, loads, troops) into `g_cargo_pickups`, best value first.
- `push_plan`, `push_strategy`, `push_pickup`: shift a list down one place from an index, to make room for an insert.
- `kill_plan`: empties one plan slot.
- `kill_strategy`: empties every strategy of one kind within a radius of a square.
- `at_plan`: the highest priority the nation has for a kind of plan at a square, 0 when none.
- `clear_plan`: empties the nation's plans and copies its strategies back in.
- `clear_strategy_row`: empties the nation's strategies.
- `clear_pickup`: empties `g_cargo_pickups`.

### Weighing the map (foreign.cpp)
- `build_another_colony`: how many more colonies the nation wants, from its population per colony, its leader's trait, its cargo room and its colonies' average size (0 at the game's colony limit, 8 with no colony or none with room).
- `region_build_factor`: how inviting a land region is for a new colony: room left for its size, no European there yet, none of the nation's own there.
- `unit_build_factor`: a score held at 0 or less for a unit founding a colony: its distance to the nation's nearest colony, the turns since the nation last founded one, and its kind (pioneers weigh for; soldiers, dragoons and colonists against, experts and converts more).
- `unit_build_another`: the sum of the three above for a unit, at least 0: how much it should found a colony.
- `passenger`: in a stack, the unit of the highest type among those whose type serves colony-site plans (type bit 0x40), -1 when none.
- `find_beach`: the direction from a square to the best land square next to it to put units ashore on (free, or held by one lone unit of the nation's own), by the terrain's defence and the colony sites around it; 8 (the square itself) when none scores better.
- `menace`: whether another nation's unit threatens the nation: a European always, a tribe only when asked to count tribes and it (or the unit's village) is angry enough.
- `menaced`: the nation of the first unit or colony next to a square (on the same land or sea) that threatens the nation, -1 when none (at sea a stack counts only with an armed ship); also notes in `g_adjacent_colony_nation` a European colony next to it.

### Colony planning (colony_plan.cpp)
- `colony_plan`: a computer colony's turn: the threat around it and the defenders it wants, its land, the colonists who join or leave it, the goods it asks for, pioneer work, every colonist's job, what it builds, and the experts it trains or buys. (start here)
- `try_connect`: now and then lays one square of road on the way from the colony to another of its nation's colonies in the same region, with a pioneer made for it and removed; 1 when it did.
- `try_to_build`: sets the colony to build a building, or the level below it first, and returns 0 when it set one (clearing the colony's 0x80 status bit); 1 when the colony already has it, or cannot build it and has the level below (or there is none).
- `needs_a_building`: whether the colony lacks the level of one `g_build_needs` building that the production or stock of its goods calls for.
- `build_me_a`: clears the colony's 0x80 status bit and returns the build item number of a unit.
- `ask_for_cargo`: sets the goods the colony asks its nation's ships for, or clears the request when it has room for none, makes them, or no longer needs them.

### Meetings and diplomacy (diplomacy.cpp)
- `treaty_encounters`: after a unit moves, checks the eight squares around it: enemy warships (and forts) slow ships at sea, sentried units wake, and on land each tribe or European nation met (once per call) goes to `negotiate_tribe` or, outside the War of Independence, `negotiate_europe`; two tribes that meet share their horse herds. (start here)
- `negotiate_tribe`: a European unit meets a tribe (or a native unit meets a colony or wagon train): first contact and peace, then the tribe may beg for food, give gifts, or demand goods, by its mood and its village's grudge.
- `indian_make_peace`: makes peace between a nation and a tribe, telling the human player when it is theirs.
- `negotiate_europe`: two European nations meet: between computer players `negotiate_ai` decides; with the human, the other nation's envoy weighs the balance of the land, complains, demands tribute or goods, threatens or offers a treaty, and at peace hears what the human asks (withdrawal, gifts, mercenaries).
- `negotiate_ai`: two computer nations sign a treaty, cancel one or declare war, by `is_enemy` both ways, with a popup to the human player.
- `is_enemy`: whether a computer nation wants war with another, from turn 40 on: by the human player's rank and treaties, the treaties it already has, and the strength of the two in the regions they share.
- `unfortify`: unfortifies the armed land units of one nation that stand next to the colonies of another; called when the two are at peace.
- `siege_check_2`: the strength of one nation's troops on the eight squares around the current colony, and the colony's own defence.
- `set_ranks`: ranks the four European nations by gold, colonies, population and military power (`g_rank`, `g_rank_ids`).
- `great`, `meek`: put an entry of the game's text into a popup name slot: `great` the entry chosen by a nation's number, `meek` the envoy's meek or manly tone.
- `blockade_speed`: how fast a ship escapes or chases at sea: its moves, more for a privateer or galleon, less for each hold of cargo.

### A unit at a foreign colony (foreign_scout.cpp)
- `foreign_city`: a unit enters another European nation's colony: a scout goes to `foreign_scout`, a unit with holds to `foreign_cargo`; in the War of Independence a human unit is stopped at a computer nation's colony (not the Crown's). (start here)
- `foreign_scout`: a human scout at a foreign colony chooses to meet its leader (`negotiate_europe`) or to spy on it, and may be caught (the colony keeps his horses) or see the colony screen.
- `foreign_cargo`: a human ship or wagon train trades its cargo with a foreign colony (with de Witt, and at peace): the colony offers goods in exchange, or gold less tax and a cut (random, or fixed for the intervention nation).

### Statistics (stats.cpp)
- `collect_stats`: counts a nation's units, ships, strength, population, colonies and regions, and marks its colonies besieged or blockaded by enemy warships within five moves.
- `collect_stats_1`: counts the nation's colonists by specialty (`g_specialty_tally`).
- `collect_indian_stats`: counts a tribe's villages, population and strength, by region.
- `plus`: adds to a byte counter, held at 255.

## Careful here

- DOS_LOCAL locals: `colony_plan`, `plan_move`, `plan_strategy`, `negotiate_tribe`, `negotiate_europe`, `foreign_country` and `foreign_turn` keep many locals on the original's stack. `ColonyPlan` and `MovePlan` hold references to them and the static step functions write them; keep them where they are, in order. The other locals start at zero as the original's did (`foreign_country`'s `got` is read unset when the purchases are skipped).
- 1994 bugs kept on purpose, each commented at its place: `is_enemy` adds the address of a table row instead of a count; in `colony_plan`, `send_out_a_colonist` reads the last colonist's specialty, `improve_tile` leaves `nation_v` on another owner for the later steps, `choose_late_build` counts artillery on the wrong square, `train_an_expert` and `buy_a_food_expert` use the wrong index; in `negotiate_europe`, `europe_demand_goods` moves furs instead of the goods named and `europe_ask_mercenaries` reads another tribe's data; `foreign_turn` tests `key_ready`'s address in debug mode. One has a rule option beside it (src/port/rules.h): `load_goods` (in `plan_move`) plans how much of a good a ship or wagon train takes, then takes up to 100 whatever it planned; with ai-loads-what-it-plans it takes what it planned.
- Out-of-bounds reads kept: `buy_horses` (in `colony_plan`) reads `g_units[-1]` when the colony's square is empty; `foreign_country` reads `g_units[uw].flags2` right after a loop that leaves `uw` at -1; `europe_ask_mercenaries` reads past the eighth tribe into the next globals.
- Popups and drawing inside rule code: `negotiate_ai` shows the human a popup for a treaty or war between two computer nations; `treaty_encounters` tells of ships slowed or escaping; `treasure_train` (in `plan_move`) announces loot; `buy_a_food_expert` raises taxes through `raise_taxes`; `foreign_turn` draws its progress in the bottom box, polls input, redraws the status line and waits 30 ticks a unit when autoplay shows the nation. A rule change here can change what the player sees and when.
- rand_range order: `foreign_country`'s purchase chain draws only while `got == 0` (the `&&` order decides which draws happen); `direction_value` (in `plan_move`) draws once for each direction it scores; `treaty_encounters` draws per enemy warship next to a ship; `try_connect` per colony. `foreign_turn` and `foreign_scout` call `random_activate(g_random_seed)` before they draw.
- `plus` holds a byte counter at 255, while the static `plus_wide` adds to the counters widened past their byte (`g_unit_tally`, `g_nation_ship_count`, native counts: Count in dgroup.h) without that cap: keep each counter on the helper it uses.
- `g_region_state`: the comment over the static `rate_region` gives 4 and 3 the other way round; the code sets 4 where the nation outweighs its hostile rivals (or has nothing there) and 3 where it does not. Trust the code (and `ColonyPlan`'s comment, which agrees with it).
- Plans are `int8_t` squares and priorities: `add_plan` and `at_plan` compare through `(int8_t)` casts, and `kill_strategy` reads the squares back through `map_coord`; keep those casts.

## Calls and callers

- Calls: colony (the current colony, its jobs, buildings, goods and warehouse), units (stacks, creating and deleting units, moving and ending turns), map (terrain, regions, owners of squares, roads), ui (popups and dialogs of the talks and trades), europe (prices, buying and selling, ships to and from Europe, the docks), natives (villages, tribe moods and anger), view (map redraws, the bottom box, the status line), politics (treaties, founding fathers, nation names), lib (rand_range and the random streams), sound (music and moods of the meetings), data (game text), combat (unit strength), start, gfx and screens (one call each: stopping the demo, sorting, the woodcut of a first meeting).
- Called by: turn (`foreign_turn`, `set_ranks`, `collect_stats`, `collect_stats_1`), units (`treaty_encounters` and `foreign_city` from the move code), natives (`treaty_encounters`, `collect_indian_stats`), politics (`collect_stats` at the War of Succession), combat (`blockade_speed`).

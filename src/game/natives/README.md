# natives: the tribes, their villages and their anger

The eight native tribes are nations 4 to 11. Each has villages (`g_settlements`), a level (nomadic
to civilized) and a stock of muskets and horses, and holds an anger toward each European nation,
0 to 100 (`pissed`, changed by `piss_off`). Each village also keeps its own grudge against each
nation. Once a turn the game loop calls `indian_turns`. Each living tribe takes its turn
(`indian_turn`): its villages grow and train braves, missions calm the tribe, and nearby colonies
and soldiers anger it (`indian_village`). Then its braves move, each to the best-scored square
around it (`indian_move`): a visit, a raid, an attack, or home. The attacks themselves are
combat's.

When a European unit enters a village (units/move.cpp), `tribe_village` offers the visit's
choices: trade, found a mission, denounce another's mission, incite the tribe to war, speak with
the chief, live among the natives to learn a skill, demand tribute, or attack. A computer
player's unit chooses by its type. At the start of a game `start_indians` places the villages.
Start from `indian_turns`, `tribe_village`, `piss_off` and `start_indians`.

## Files

- `anger.cpp`: the current tribe and village, and the tribe's anger levels (from decomp/src/root_05dc).
- `natives.cpp`: villages made and removed, the natives' turn and moves, a village's supply and demand, and a European unit's visit to a village (from decomp/src/ovl12_46de0).
- `settle.cpp`: placing the villages and their first braves in a new world (from decomp/src/ovl20_65d26), with the port's exact placement of a map's own villages.
- `villages.cpp`: missions burned, anger changed, villages found, the nation a village feels threatened by, the price of native land (from decomp/src/ovl11_45d00).
- `natives.h`: the declarations of the functions the folder defines.

## Main data

- `g_settlements` (records.h `Settlement`; a native table: every village in the port's rows, in `g_game_and_settlements`, the truth, room for 1,000; the original's 84 projected into the data segment at DS:54EC at the checkpoints, docs/memory-plan.md): the villages: square, tribe, size, mission, flags (capital, taught, chief spoke, extorted, a brave lost), what it last sold, bought and refused, and its anger with each European. Created and deleted here. Units' `delete_unit` marks a lost brave; combat shrinks a struck village and clears grudges; ai's diplomacy raises and clears grudges; politics changes missions (congress, independence).
- `g_tribes` (`Tribe[8]`, records.h `Tribe`; a native table since docs/memory-plan.md's step 4, its rows before the colonies' in the port's memory): each tribe's level, muskets, horses and herds, anger and calm counters per European, goods drift, moods and flags (extinct, joined the Crown). Written here, by combat (captured muskets and horses, a village destroyed by a player), by ai's diplomacy (moods, arms), and by colony, ui and units when land is taken from the tribe (its land count).
- `g_cur_tribe`, `g_cur_tribe_nation`, `g_cur_tribe_rec`: the current tribe (0 to 7), its nation (4 to 11) and its record. Set by `set_tribe`; most functions here work on it.
- `g_cur_settlement`, `g_cur_settlement_rec`: the current village and its record. Set by `set_village`, which also makes its tribe current.
- `g_tribe_settlement_count` (`uint8_t[8]`): each tribe's number of villages. Recounted each tribe turn by ai's `collect_indian_stats`; `start_indians` clears it and counts the random capitals; `delete_village` lowers it.
- `g_native_sell`, `g_native_buy` (`int16_t[16]`): the current village's supply of and demand for each goods. Written by `indian_supply_and_demand`; read by trade, `tribe_live` (as the weights of its skills), `tribe_camp`, `tribe_extortion` and ai's diplomacy.
- `g_nearest_dist` (`int16_t`): the distance `find_close_village` found (colony's `find_close_colony` writes it too).

## Functions

### The current tribe and its anger (anger.cpp)
- `set_tribe`: makes a tribe current (index, nation, record); an index outside 0 to 7 points at tribe 0's record.
- `set_village`: makes a village current, and its tribe with it; a negative index only sets the index.
- `tribe_radius`: how far a village's land reaches by its tribe's level: 1, 2 or 3 squares.
- `piss_factor`: an anger of 0 to 100 as a step of 0 to 3 (by 25s).
- `pissed`: a tribe's anger with a nation.

### Villages and tribes (natives.cpp)
- `base_defenders`: the size a village grows to, by its tribe's level, more for a capital.
- `create_village`: a new village of a tribe on a square: its record, the map's mark and the land's owner.
- `delete_village`: removes a village, its braves and its record, renumbering the other braves' homes. The tribe loses a share of its horses; with its last village gone it is extinct, and the player is told.
- `kill_tribe`: deletes every village of a tribe (a menu command).

### The natives' turn (natives.cpp)
- `indian_turns`: once a turn: the tribes' moods are cleared, each living tribe takes its turn, then the colonies take the native land their colonists work. (start here)
- `indian_turn`: one tribe's turn. In the war it may take the Crown's side against the rebels. Its villages act, its goods drift back, its horses breed, then its units move until none can (a unit that tried more than 20 times ends its turn).
- `indian_village`: one village's turn. Its growth fills by its size; when full, the village grows by one toward `base_defenders`, or, when it has lost a brave, trains a new one, armed and mounted from the tribe's stock. Before independence, contact calms the tribe by chance (more when it is angrier); its mission calms the village. The nation that threatens it most (`village_anger`) angers it. The tribe's calm and anger counters turn into `piss_off` steps.
- `indian_unit`: moves a native unit in the direction `indian_move` chose, or ends its turn.
- `indian_move`: scores each square around a native unit and its own: attacks and raids by the tribe's anger, visits to colonies, the distance from home, enemies' land, a small random part. Returns the direction, 8 to stay, or -1 when the unit had no village and was deleted.

### Supply and demand (natives.cpp)
- `indian_supply_and_demand`: the current village's supply of and demand for each goods. It weighs the land around the village that no colony works, the village's size and its tribe's level, the tribe's muskets and horses, and its goods drift; a capital asks and offers more.

### A European unit at a village (natives.cpp)
- `tribe_village`: a unit enters a village: the player picks from the visit's popup (its choices depend on the unit and the treaty), a computer player's unit by its type. Returns 0 when the unit attacks, 2 when it is gone, else 1. (start here)
- `tribe_trade`: trade with the current village: the village sets its prices, the unit sells one cargo, then may buy one of the village's goods if it has room, haggling over both. With nation -1 only the prices are set.
- `tribe_hostile`: a wagon train or ship at a village whose tribe is at war with its nation: by the anger and a roll, it is destroyed (returns 1), turned away, or allowed to trade.
- `tribe_mission`: a missionary founds a mission. The tribe's alarm grows with the nation's missions in its villages (doubled with Sepulveda; halved with Las Casas, with Pocahontas, and for France), with the tribe's anger, and in a capital; it may be negative, and it goes to `piss_off`. A human player is told. A Jesuit's mission (or any with de Brebeuf) is marked expert. The unit is used up.
- `tribe_heresy`: a missionary denounces another nation's mission. The two nations are weighed over the tribe's villages (`village_anger`'s threat, missions, the tribe's anger, chance in a capital); the mission changes hands, or the missionary is burned. The unit is used up either way, and both nations' anger changes. The denouncer counts as an expert only when its specialty is the cotton planter's (value 3), as the original reads.
- `tribe_live`: living among the natives: the village's skill, fixed by its square and the game's seed, is taught to a free colonist or a servant who accepts, once per village (a capital teaches again). A tribe at 50 or more refuses and grows angrier; a mildly angry one may refuse by chance; a criminal, a convert or an expert is not taught. With `just_skill` it only returns the skill.
- `tribe_camp`: a unit speaks with the chief. With enough anger, or by chance (an extra chance among the Arawaks), the unit is killed, unless Coronado is in the congress. Otherwise the player hears the village's skill and wanted goods, Unless the roll is under the anger, once per village the chief makes a non-scout an expert scout, shows the land around, or gives gold. Returns 1 when the unit is gone.
- `tribe_extortion`: a demand for tribute: the nation's force in the region against the tribe's. The tribe laughs, refuses, is too poor (already paid, or not afraid), or gives the nation's nearest colony the goods it has most of. The anger grows, except when it is too poor.
- `tribe_incite`: a missionary pays the tribe to go to war with another European. The cost rises with the anger, the tribe's villages, strength and arms; it is lower for France, with the nation's missions, a Jesuit and a capital (at least 500). The tribe must have met the enemy and not be at war with it already. In the war of independence a human player's enemy is the Crown; a computer player only incites against the human player.

### New world (settle.cpp)
- `start_indians`: the tribes' records reset, each with a random anger toward each European. The villages are placed from the map's own list (the port's), or from the map's village file (America or a custom map), or at random: each tribe's capital first, then spreading over a grid of 5 x 5 squares. Each village then gets a brave, and each mountain within 2 squares of a village adds the tribe's level to its silver. (start here for a new game)
- `exact_village_square`: whether a map's own village can stand on a square: on the map, no unit or settlement, land below the arctic (the map editor uses it too).

### Missions, anger, villages (villages.cpp)
- `tribe_burn_missions`: a tribe burns every mission of a nation in its villages; a human player is told.
- `mission_burned`: tells a human player by a text key, clears treaty bit 0x40 between the tribe and the nation, and burns the nation's missions with that tribe; nothing in the port calls it.
- `piss_off`: changes a tribe's anger with a nation by a delta, within 0 to 100. A rise is halved for France and with Pocahontas. A fall clears treaty bit 4 (and bit 2 below 75), and when the anger crosses a multiple of 5 it caps the grudges of the tribe's villages against the nation. At 100, while treaty bit 0x40 holds between them, the tribe may burn the nation's missions, by chance. (start here for anger)
- `find_village`: the village on a square, or -1.
- `find_close_village`: the nearest village (of one tribe, on one land region, or any), made current; its distance goes to `g_nearest_dist`.
- `village_anger`: the European nation a village feels most threatened by. Each colony within 6 squares counts by its colonists, its buildings and its distance (and, for a human player, the difficulty), halved on another land region, plus the nation's soldiers within 2 squares of the village; halved for France and with Pocahontas. Another nation's mission in the village raises the result, the winner's own lowers it. Returns the nation (or -1) and the strength through the pointer.
- `village_bribe`: despite its name, the price the natives ask for land near a village: by distance, the tribe's level and the land already taken from it, the difficulty, the nation's colonists (few lower it), a resource on the square, the tribe's anger (for a human player), a capital. The computer pays less. Free with Peter Minuit.

## Careful here

- Random streams: `indian_turn` and the trade's prices (`village_prices`) call `random_activate(g_random_seed)`. `tribe_live` switches to the event stream and reseeds it from the village's square, so a village's skill is its own; it then switches back. `indian_move` draws while it scores the squares (`score_square`, `score_attack`, `score_move_or_stay`), and `stay` draws for the muskets. `tribe_extortion` writes out its two draws because C++ leaves the order of a comparison's operands open (its comment). Every call must stay, in its order and count.
- Out-of-bounds read kept on purpose: when a computer player buys at a village, `choose_goods` (a static step of `tribe_trade`) reads one past `order` on the first pass. In the original's frame that byte is `round`'s low byte, and the port reads it there (its comment).
- DOS_LOCAL: `indian_move`'s `IndianMove` and `tribe_trade`'s `TribeTrade` hold references to their DOS_LOCAL locals, in their order. `piss_off` keeps an unused buffer only for its place on the original's stack. `start_indians`, `indian_village`, `indian_supply_and_demand`, `village_anger`, `tribe_mission`, `tribe_heresy`, `tribe_camp`, `tribe_extortion`, `tribe_live` and `tribe_village` have DOS_LOCALs too. Never move, reorder or remove them.
- Popups and drawing inside the rules: `delete_village` (a tribe extinct), `piss_off` (missions burned), `indian_turn` (a tribe joins the Crown) and `make_move` (a raid, with the map recentred) show messages during the natives' turn. The visit functions ask the player, and the answers decide the outcome. `tribe_camp` waits on the clock after showing the land. The debug views (`DBG_INDIAN_AI_MOVEMENT`, `DBG_SUPPLY_AND_DEMAND_INDIANS`) stop for a key.
- Kept 1994 quirks, each commented: `make_move` ends a unit's turn twice, as the original did; in `tribe_camp`, a scout whose roll would make him a scout hears the chief's second answer (the fall-through); `survey_square` leaves `angry` as the previous square set it on another tribe's land.
- `start_indians`: a village placed by the spreading pass goes to the tribe of the nearest village (`find_close_village` makes it current), not to the tribe drawn. Keep that call where it is.
- The settlements live in the port's rows, not in the data segment: reach them by `g_settlements[i]` or `g_cur_settlement_rec`, never by an address in the data segment (`g_dg`, `g_dgroup` plus an offset), which holds only their projection, written at the checkpoints. OPENCOL_PROJECTION_TRAP (the lockstep, golden and rules replays) poisons it in between: a read by address parts from the original, a write stops the run.
- Port additions: `create_village` and `delete_village` keep OpenCol's side tables in step (`side_tables_created`, `side_tables_deleted`). In settle.cpp, the village grid past 75 x 90 squares is the port's (a `classic_check` path), and so is placing a map's own villages exactly (`place_exact_villages`).

## Calls and callers

- Calls: map (terrain, owners, regions, exploring), units (creating, deleting and moving units, ending turns), ui (popups, the visit's menu), colony (the nearest colony, its worked land and warehouse), port (side tables, the turn's checkpoint, map layers, `classic_check`), lib (random streams), politics (names, treaties, founding fathers), view (redraws, the debug views), data (the tribes' text files), sound (music moods), combat (strengths, for a native unit's attack), gfx (sorting), ai (`collect_indian_stats`, `treaty_encounters`), screens (woodcuts).
- Called by: units (a unit's visit, a move's anger), ai (anger, nearest village, supply and demand), ui (the player's commands: land, a tribe removed), combat (villages struck, anger), colony (land claims and their price), screens and view (reports and the status panel read the anger), politics, map (a lost city), start (`start_indians`), turn (`indian_turns`), port (`exact_village_square`).

# combat: fights, raids and captures

This folder decides every fight. When a unit attacks a square, `combat_fight` finds the defender
(or makes one: a colonist for a colony with no soldiers, braves for a village). It computes both
strengths with every modifier: veterans, fortification, terrain, the colony's walls, difficulty,
artillery in the open, the War of Independence's bombardment and unrest. Then one roll decides,
and the outcome follows. The loser dies, is demoted, captured or damaged (`special_kill`); the
winner may be promoted (`try_to_improve`); a colony may burn or change hands; a village may shrink,
be destroyed and give up its treasure; a village with the attacker's mission may give converts;
and the tribes' anger moves. Braves that lose a fight at a colony raid it all the same
(`resolve_raid`). Fights start from a unit's move into an enemy (units/move.cpp), from a colony's
fort firing on a foreign ship next to it (colony), and from the computer players, who call
`combat_fight` with `real` 0 to get the odds without fighting.

Start from `combat_fight`, then `get_combat` and `get_defense` for the strengths. A rules test for
combat starts from `tests/rules/test_combat.py`: it sets up units in a seeded game and checks the
strengths `get_combat` computes.

## Files

- `combat.cpp`: fights, their outcomes, raids, promotions and captured treasure (from decomp/src/ovl16_5af70).
- `combat_analysis.cpp`: the combat analysis window, which shows the odds of a fight and each modifier (from decomp/src/ovl17_5e9b0).
- `defense.cpp`: a unit's attack and defence strengths (from decomp/src/root_057e).
- `combat.h`: the declarations of the functions the folder defines.

## Main data

- `g_combat_flags` (`int16_t[2]`): a bit for every modifier applied in the current fight, [0] the attacker's and [1] the defender's. Written by `get_combat`, `get_defense` and `combat_fight`'s steps; `combat_analysis` lists the modifiers from it.
- `g_combat_flags2` (`int16_t[2]`): more such bits (a partial move, a colony's unrest, artillery against a raid). Written by `combat_fight`'s steps.
- `g_combat_str` (`int16_t[2]`): each side's strength from its unit type alone. Written by `get_combat`, shown by `combat_analysis`.
- `g_terrain_defence` (`int16_t`): the terrain bonus that goes to the attacker as an ambush. Written by `get_defense`, read by `combat_fight`.
- `g_defence_colony`, `g_defence_village` (`int16_t`): the colony or village the last defender stood in. Written by `get_defense`, passed to `combat_analysis`.
- `g_cargo_captured` (`int16_t`): set by `capture_cargo` when the goods taken are to be reported.
- `g_units` (`Unit[301]`, records.h `Unit`): the units killed, demoted, captured, damaged and promoted here (mostly written by units and ai).
- `g_unit_tally`, `g_nation_armed_ships`, `g_nation_cargo_capacity`: each nation's ship counts, which `special_kill` lowers when a ship sinks (built by ai's statistics).
- `g_nation_colony_count`, `g_pop_by_nation` (`uint8_t[4]`): moved from the loser to the winner when a colony is captured.
- `g_settlements` (`Settlement`, a native table: the port's rows, docs/memory-plan.md) and `g_tribes` (`Tribe[8]`): written here when a village is struck or a tribe takes muskets and horses (owned by natives).

## Functions

### Fights (combat.cpp)
- `combat_fight`: unit u attacks the square (x, y). It finds or makes the defender, computes both strengths, and with `real` 0 returns the odds (attack * 8 / (defence + 1)). Otherwise it rolls and applies the outcome: deaths, promotions, a colony burned or taken, a village struck or destroyed, loot, converts, anger and the messages, and returns 0. (start here)
- `best_defender`: the unit of a square's stack that defends: the strongest by `get_defense`, ties going to the lower base defence (then the lower in the stack). Artillery outside a colony counts for less unless it is fortified, and for double in a colony against natives. Only units with an attack defend a colony, and only ships at sea, only land units on land.
- `special_kill`: what happens to a beaten unit. A beaten armed or mounted brave may return its muskets or horses to its tribe. A European land unit that wins on land captures a treasure train, colonists or a wagon train. Soldiers, dragoons, cavalry and the Continentals are demoted, and artillery is damaged the first time. A ship that beats a ship takes its cargo. A beaten ship is sunk or sent for repair to the nearest colony with a drydock (or to Europe; a rebel's ship with none is lost). Returns 1 when the unit was deleted.
- `special_kill_stack`: `special_kill` for every unit of a stack, keeping the indices right as units are deleted. OpenCol's fix (issue #31): a ship beaten at sea is no longer killed with its whole square, as in the original: only it and its passengers (`ship_passengers`, units/passengers.cpp) die, and the winner moves onto the square only when nobody is left there.
- `capture_cargo`: which hold of a beaten ship the winner takes: the first when the winner has room for all; else the player picks in a popup and the computer takes the most valuable. Returns -1 for none.
- `try_to_improve`: after a win, a soldier or dragoon who is not an expert may be promoted, by chance, less likely for the player and more for a computer the higher the difficulty (always with George Washington). A criminal becomes a servant, a servant a free colonist, and a free colonist a veteran. In the war, a veteran of the player's may become Continental Army.
- `next_improve`: the specialty a promotion leads to from a given one (-1: Continental Army, for a veteran in the war; a convert's own: no promotion).

### Raids and treasure (combat.cpp)
- `resolve_raid`: braves raid a colony. Against the colony's stockade and the difficulty (or always, when forced), they steal goods (the tribe gains stolen horses or muskets), burn a building, damage a ship in port (sent for repair), take gold, or get nothing; the raid spends the village's anger, and the tribe's anger with the nation falls unless a treaty bit says otherwise.
- `free_galleon`: empty, as in the original; called after a treasure is found (a Lost City Rumour, a looted village).
- `free_galleon2`: the player's treasure train reaches a coastal colony (`move_unit` calls it when he has no galleon, has Hernan Cortes, or is at war with the Crown). The Crown offers to carry it home for a share (less with Hernan Cortes) and the player accepts or keeps the train; in the war the treasure is cashed at once.

### The odds (combat_analysis.cpp)
- opencol's full analysis (src/port/combat_detail.h) is drawn in its place when its switch is on: `get_combat`, `get_defense` and `combat_fight`'s modifiers note each step of the two strengths for it (in the port's memory, changing nothing of the fight).
- `combat_analysis`: draws the combat analysis window: each side's unit and base strength, and a line for each modifier in `g_combat_flags` and `g_combat_flags2` (with a game flag, also the final strengths and the roll). It waits for a key and redraws the main screen.

### Strengths (defense.cpp)
- `get_combat`: a unit's attack (or defence) times 8: veteran soldiers and dragoons and Drake's privateers +50%, ships less 1 for each hold used, damaged artillery less 2 before the times 8. (start here)
- `get_defense`: a unit's defence on its square, from `get_combat`. A village adds by its tribe's level and capital, a colony by its walls, the open field by its terrain (in some fights the attacker gets the terrain as an ambush instead), and fortifying adds 50% when the other bonuses are small. It also records the colony or village the defender stands in.
- `get_colony_defense`: the current colony's walls: 0 none, 1 stockade, 2 fort, 3 fortress.

## Careful here

- rand_range order: `combat_fight` with `real` 0 (a computer player's estimate) still draws a number when a colony with no soldiers is attacked (`combat_make_defender` picks the colonist), so an estimate moves the random stream. `special_kill`, `resolve_raid` (which also calls `random_activate`), `try_to_improve` and the static steps `combat_roll`, `combat_evades`, `combat_take_converts` and `combat_loot_village` all draw. Keep every call, in its order.
- `best_defender`'s second parameter is the attacking unit, but `combat_start` passes the attacker's nation, as the original did (its comment says so). `get_defense` then reads that nation's number as a unit index.
- DOS_LOCAL: `combat_fight`'s locals are referenced by the `Fight` struct in their declared order. `capture_cargo`, `special_kill`, `resolve_raid`, `free_galleon2`, `combat_analysis` and `get_defense` have DOS_LOCALs too. Never move, reorder or remove them.
- Fake units: a settlement with no soldiers gets a fake defender (`make_fake_unit` in `combat_make_defender`), removed by `blow_fake_unit` before the outcome. A village's fake unit also gets the braves' name written into its row of `g_unit_types`. `special_kill` returns at once for an index at or past the unit limit (its comment: a fake one).
- Popups and drawing inside the rules: `special_kill`, `try_to_improve`, `resolve_raid` and `free_galleon2` show messages, and `free_galleon2`'s answer decides the outcome. The static steps `combat_report` and `combat_loot_village` show theirs even when `show` is 0. `combat_start` asks the player before an attack with less than a full move. A rule change here can change what the player sees, and when.
- Kept 1994 quirks, each commented: `combat_hand_over_colony` stops at unit 0 when the Crown's units take a captured colony as their home, and `combat_loot_village` computes a chance at level 1 that it never uses.
- Stale indices: `g_defence_colony` and `g_defence_village` are set only when the defender stands in a colony or a village, and are never cleared. `combat_show_attack` passes the last ones to `combat_analysis`, which makes them the current colony and village (`set_colony`, `set_village`). `combat_analysis` also clears a bit of `g_combat_flags[1]` while drawing.
- Out-of-bounds read kept: `resolve_raid` damages a ship through `special_kill` with no winner (-1), and the ship-damage step still reads `g_units[winner]`, the bytes before the table, as the original did.
- 16-bit arithmetic: the strengths are int16_t with `(int16_t)` casts at each product and shift, and `best_defender` compares its scores unsigned. Keep the types and casts.

## Calls and callers

- Calls: colony (buildings, a colony's rebels, removing a colonist, the colony screen after a capture), units (stacks, cargo, creating, deleting and fake units, ending turns), ui (popups, the analysis window's text), map (squares, owners, distances), view (map redraws, the attacker's slide, settlement drawings), natives (finding and deleting villages, the tribes' anger: `piss_off`), sound (effects and music), politics (names, treaties, founding fathers), gfx, lib (`rand_range`, `bad_defense`), screens (woodcuts), data, ai (`blockade_speed` for a ship's escape).
- Called by: units (a move into an enemy: `combat_fight`; a treasure train in a coastal colony: `free_galleon2`), natives (a native unit's move weighs `best_defender`, `get_combat` and `get_defense`), ai (estimates through `combat_fight` and `get_combat`), colony (a fortress fires on a ship), politics (`get_combat` in the war), map (a lost city's treasure: `free_galleon`), units also through a stack's strength (`stack_check` calls `get_combat`).

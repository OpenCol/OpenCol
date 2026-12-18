# politics: the Continental Congress, independence and the nations

This subsystem decides how liberty bells become Founding Fathers, how the colonies move towards independence, and how the War of Independence is fought from the Crown's side. Bells made in the colonies are added through `add_liberty`: when a nation's bells reach `freedom_level`, the father chosen by `choose_freedom` joins its Congress (`give_me_liberty`) and his effect is applied at once. Once a turn, the turn code calls `rebel_check` for each nation. Before the war it records each nation's rebel support and, for the player, adds to the King's treasury and army (`royal_edicts`) and tracks the rebel sentiment. During the war, on the player's and the Crown's turns, it runs the Crown's landings, the Tory uprisings, the intervention and the mercenaries (`revolution_check`). The player declares from the menu (`liberty_declared`), which runs `revolution`.

The folder also holds the small helpers the whole game uses for the nations: their names and adjectives (which become Rebels and Tories during the war) and the treaty bits between any two nations or tribes. Start reading at `add_liberty`, `rebel_check` and `revolution`.

## Files

- `congress.cpp`: liberty bells and the Founding Fathers: which fathers a nation has, choosing the next one, the Congress screen, each father's effect.
- `independence.cpp`: the rebel sentiment, the War of Succession, the declaration and its signing screen, the King's forces and landings, Tory uprisings, the intervention, mercenaries.
- `nations.cpp`: nations' names and adjectives, and the treaty bits between two nations.
- `politics.h`: the declarations of the functions the folder defines, and the nations' accessors.

## Main data

- `g_nations` (`Nation[4]`, records.h `Nation`): each European nation's `father_bits`, `fathers`, `next_father`, `bells`, `bells_total`, `royal_gold`, `support`, its war-time `flags` bit 8 and treaty bytes `rel`; written here for all of these (`rel` also by ui and combat).
- `g_game` (`GameState`, records.h): `rebel_sentiment`, `rebel_step`, `mother_country_idx` (the nation that became the Crown), `intervention_nation`, `merc_nation`, `royal_forces[4]` (the King's army, by kind), `force[4]` (the intervention force), `father_owner[25]`, and the `GAMEFLAG_INDEPENDENCE`, `GAMEFLAG_INTERVENTION`, `GAMEFLAG_ADVICE_GIVEN` bits of `game_flags`; written here, set up for a new game by start.
- `g_merc` (`int16_t[4]`): the mercenaries on offer, by kind; written by `buy_mercs` and `revolution_check`, read by `allied_invasion`.
- `g_nation_colour` (`uint8_t[4]`): the nations' flag colours; loaded by start, the Crown's set to white by `revolution_setup` and all four reset by `anti_revolution` (start calls one of the two after loading a game).
- `g_nation_text` (`NationText[4]`): read for names, leaders and who is human; `control` set to defeated by `intern` and `conquest`, and to computer for the Crown by `revolution`.
- `g_fathers` (`Father[25]`): each father's name, category and weight per century; read here, filled by start's `load_data`.
- `g_tribes` (`Tribe[8]`): the tribes' treaty bytes, read and written through `get_treaty` and `set_treaty`; `give_me_liberty` also reads each tribe's anger for Pocahontas.
- `g_units`, `g_colonies` (records.h `Unit`, `Colony`): `conquest` hands the loser's units, colonies and missions to the winner; `revolution_mobilize` turns veteran soldiers into Continentals.

## Functions

### congress.cpp: liberty bells and the Founding Fathers
- `has_father`: whether a nation has a father (always yes for a negative father, never for a non-European nation). Used all over the game for the fathers' effects.
- `set_father`: gives or takes away one father's bit.
- `nation_flag_is_clear`: the opposite of `has_father`.
- `Century`: 0 before 1600, 1 before 1700, 2 after; the column of the fathers' weights.
- `avail_of_father`: how many fathers of a category the nation does not have yet and can get this century.
- `count_fathers_owned`: how many fathers of a category the nation has.
- `freedom_name`: builds a name from the sixth founding word and a number, for `give_me_liberty` when no father is given.
- `best_freedom`: the category with the most fathers still available (5 once the nation has all 25).
- `draw_congress`: draws the portraits of the nation's fathers into the Congress hall, in a fixed order, each at the place its picture gives.
- `show_fathers`: the Continental Congress screen; with a father given, it shows the hall without him, then with him.
- `give_me_liberty`: a father joins: for a human, the announcement, the Congress screen and the father's Colonopedia page; then his effect at once (Fugger ends the boycotts, La Salle gives stockades, Jones a frigate, Pocahontas calms the natives, Bolivar raises the sentiment, Brebeuf makes missions expert, Las Casas frees converts, Coronado reveals the land around every colony, Brewster changes the recruits).
- `choose_freedom`: draws one candidate per category, weighted by the century; a human picks from a popup (help opens the Colonopedia), the computer takes `best_freedom`'s category; stores the result in `next_father`.
- `freedom_level`: the bells the next father costs, from the difficulty, the year and the fathers already had; during the war, the bells that bring the intervention.
- `add_liberty`: adds a nation's bells; chooses the next father when none is chosen; at `freedom_level`, the father joins or, during the war, the intervention begins. (start here) The bells go to 0; with hammers-and-bells-carry-over (src/port/rules.h) a father leaves those past his cost, at most the turn's.

### independence.cpp: the declaration and the War of Independence
- `rebel_level`: a nation's rebel percentage, its colonies' rebels weighted by their population.
- `type_of_army`: the unit type for a force kind (0 infantry, 1 cavalry, 2 man-o-war, 3 artillery): a human gets dragoons before the war and Continentals during it, others regulars and cavalry.
- `intern`: takes a European nation out of the war: treaties set, all its units deleted, marked defeated.
- `kill_offboard`: deletes a nation's units that are off the map (in Europe or sailing to or from it), telling which ships were seized.
- `conquest`: the War of Succession: the weakest computer nation's land, units, colonies and missions go to the next weakest computer nation, and the loser's slot becomes the Crown.
- `purge_square`: deletes every unit on a square that is not the Crown's, telling a human of the seizure.
- `revolution_setup`, `anti_revolution`: the Crown's flag colour turned white; all four nations' colours back to their own.
- `get_strength`: the current colony's defence: its muskets, its land units' combat, doubled by a fortress or raised by a fort.
- `tory_unrest`: by chance, picks the player colony with the most Tories, the least defence and open land around it, and lands Crown soldiers beside it (a Tory uprising, once per colony).
- `king_invasion`: the Crown's landing: ranks the rebels' coastal colonies by Tories and population less their defenders, takes the best one its forces are big enough for, places a man-o-war on a sea square beside it and lands regulars, cavalry and artillery on the land around it.
- `allied_invasion`: brings the intervention force (or, with mercs set, the bought mercenaries) by man-o-war into a coastal rebel colony picked at random by population; the mercenaries' ship is removed afterwards.
- `intervention`: announces that the intervention nation joins the war, and sets `GAMEFLAG_INTERVENTION`.
- `declaration_of_independence`: the signing screen: the leader's name written letter by letter from sprites; a key or click hurries it.
- `revolution`: the declaration: the War of Succession if not yet fought, the signing screen, the intervention and mercenary nations chosen, the intervention force sized, the other Europeans interned, the war flag set, the Crown turned against the player. (start here)
- `royal_edicts`: before the war, adds the King's gold for the turn (more as the years pass); once it reaches 1800, spends it on one more unit for his army and says so.
- `revolution_mobilize`: on the war's first turn, turns veteran soldiers and dragoons in colonies above 50% rebels into Continental army and cavalry.
- `revolution_check`: a war turn: for the Crown, a landing while it has troops, else a Tory uprising; for the rebels, the mobilization first, then the intervention force's landings, else a chance of a mercenary offer.
- `buy_mercs`: before the war, by chance, a European nation offers mercenaries for gold; bought, they land with `allied_invasion`.
- `rebel_check`: each nation's turn: before the war, the nation's rebel support; for the player also the King's edicts, the sentiment, the War of Succession at 50%, and a message at each step of 10% up or down; during the war, `revolution_check` for the player and the Crown. (start here)
- `liberty_declared`: the menu's Declare Independence: refused during the war or under 50% sentiment, asks to confirm, then `revolution`. (start here)
- `independence_bars_colonies`: opencol's: whether the Declaration keeps the human from founding or joining a colony (`orders_build`): from the Declaration on in the original; with the rule option colonies-after-independence (src/port/rules.h, OPCOL-102) only until the war is won.
- `independence_bars_europe`: whether the Declaration keeps a nation's ships from Europe (EUROPENOTLEAVE). The original: to the end of the game; with the rule option europe-after-independence a human's only until the war is won. (opencol, OPCOL-103)

### nations.cpp: names and treaties
- `get_treaty`, `set_treaty`: the treaty bits one nation or tribe holds towards another.
- `treaty_on`, `treaty_off`: set or clear treaty bits on both sides at once, reporting through `bad_defense` when the two sides disagree.
- `say_country`: appends a nation's name to a string, with the article the Dutch take.
- `get_name`, `get_adjective`: a nation's or tribe's name and adjective (as 16-bit text pointers); for a European nation both read the same table, except that during the war the player's and the Crown's are the Rebels' and the Tories'.
- `get_true_name`, `get_true_adjective`: the same without the war's names.
- `get_america_name`: a nation's country name; during the war the Crown's is the player's.

### Accessors (politics.h)
- `nation_is_human`: whether a nation is played by a person (its control is `CONTROL_HUMAN`); unlike the macro `HUMAN`, it does not check that the nation is European.

## Careful here

- Popups and screens inside rule code: `add_liberty` shows the war's hint popups, and through `give_me_liberty` the Congress screen and the Colonopedia; `rebel_check`, `tory_unrest`, `kill_offboard`, `purge_square` and `revolution_mobilize` tell the player; `king_invasion` and `allied_invasion` centre the map and slide each landed unit (`slide_icon`). A rule change here changes what the player sees and when.
- rand_range order: `choose_freedom` draws once for every category with a father available, before the human picks; `tory_unrest`, `revolution_check` and `buy_mercs` draw several times on paths that depend on the result of earlier draws; `allied_invasion` draws the colony. Keep every call, in order and count.
- `buy_mercs` starts with `port_scenario_hook`, the point where the tests' oracle acts on its scenario: keep it there.
- DOS_LOCAL locals in `draw_congress`, `show_fathers`, `give_me_liberty`, `choose_freedom`, `conquest`, `tory_unrest`, `king_invasion`, `allied_invasion`, `declaration_of_independence`, `revolution` (whose unused `pal` keeps the others in place), `revolution_mobilize`, `revolution_check`, `buy_mercs`, `treaty_on`: never move, reorder or remove them.
- `choose_freedom`: once a computer nation has all 25 fathers, `best_freedom` returns 5 and the code reads `cand[5]`, one past the array, on the original's stack.
- `king_invasion`: while counting the Crown's units around each colony, it reads `g_units[unitk_]` before setting `unitk_` for that square (the index left from before). `tory_unrest` lands as many Tories as the last colony's `score`, not the best one's. Both are as written; keep them unless an option changes the rule.
- `king_invasion` and `allied_invasion` keep the colonies' whole indexes (`colonies_kn`, `colonies_x`) beside the original's byte arrays, for raised colony limits: both arrays must be filled (and in `king_invasion` sorted) in step.
- `royal_edicts` returns at once during the war, so its second branch (the King's mobilization message) is never reached as written, though `revolution_check` still calls it. `get_treaty`/`set_treaty` reach a tribe's treaty bytes by a raw byte offset into `g_tribes`.

## Calls and callers

- Calls: ui (popups, messages and string building), map (squares, land regions, ocean tests), units (creating, deleting and stacking units), view (redrawing the map, centring, sliding units), gfx (the Congress and declaration screens), colony (rebel percentages, buildings, specialties), data (pictures and sprites), lib (rand_range), natives (Pocahontas, Brebeuf), sound (the mood music), screens (a father's Colonopedia page), europe, combat, ai (statistics after the War of Succession).
- Called by: ui (the menu's declaration, the war's popups), screens, turn (`rebel_check`, `buy_mercs` each turn), units, ai, natives, colony (`add_liberty`), europe, combat, start, map, view; nearly all for the names, the treaties and `has_father`.

/* questions.h -- the questions the game asks the player (docs/decisions-plan.md).
 *
 * Each place where a rule of the game waits for the player's choice asks it through decide()
 * (decisions.h) under one of these ids. An id is a number for good: a log or a replay names the
 * question by it, so a number is never reused, and a new question takes the next one.
 *
 * Q(name, number, kind): the kind says what the answer is.
 *   DECIDE_CHOICE  the number of the item chosen, as the original's popup returns it: the items
 *                  in the game's text count from 1; 0 when none was chosen; a list built by the
 *                  code gives each item its own number (below)
 *   DECIDE_TEXT    a name typed: the answer is 0 (taken) or -1 (Esc), the name in the text
 *   DECIDE_NUMBER  a number typed: the answer is 0 (taken) or -1 (Esc), the number in number
 *
 * The comment above each says where it is asked (file, function, the game's text key) and what
 * its answers mean. */
#ifndef PORT_QUESTIONS_H
#define PORT_QUESTIONS_H

// clang-format off: one question per line, the table the tests read
#define QUESTIONS(Q) \
    /* map/lost_city.cpp, lost_city_exploration, LOSTCITY4: burial mounds. 1 search them, 2 stay clear */ \
    Q(Q_LOST_CITY_BURIAL, 1, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, tribe_first_meeting, INDIANWELCOME: the tribe offers peace. 1 accept, 2 refuse */ \
    Q(Q_NATIVES_WELCOME, 2, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, tribe_beg_food, INDIANBEGFOOD: the tribe begs food of a colony. 1 refuse, 2 give it */ \
    Q(Q_NATIVES_BEG_FOOD, 3, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, tribe_demand_goods, INDIANCITY: the tribe demands goods of a colony. 1 refuse, 2 hand them over */ \
    Q(Q_NATIVES_DEMAND_GOODS, 4, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, tribe_demand_cargo, INDIANWAGONS: the tribe demands a wagon train's cargo. 1 hand it over, 2 refuse */ \
    Q(Q_NATIVES_DEMAND_CARGO, 5, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, europe_complain_of_ally, APOSTATES/HEATHEN: an envoy asks the player to turn on its enemy. 1 refuse, 2 agree */ \
    Q(Q_ENVOY_TURN_ON_FRIEND, 6, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, europe_complain_of_piracy, PIRACY: an envoy complains of privateers. 1 deny, 2 recall them to Europe */ \
    Q(Q_ENVOY_RECALL_PRIVATEERS, 7, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, europe_complain_of_sieges, SIEGES: an envoy complains of troops by its colonies. 1 stay, 2 withdraw them */ \
    Q(Q_ENVOY_WITHDRAW_TROOPS, 8, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, europe_demand_tribute, TRIBUTE: an envoy demands money. 1 refuse, 2 pay */ \
    Q(Q_ENVOY_TRIBUTE, 9, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, europe_demand_goods, WANTSTUFF: an envoy demands goods. 1 refuse, 2 hand them over */ \
    Q(Q_ENVOY_DEMAND_GOODS, 10, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, europe_offer_treaty, WORTHY: an envoy at war offers peace. 1 make peace, 2 refuse */ \
    Q(Q_ENVOY_PEACE, 11, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, europe_offer_treaty, GIVECASH: an envoy offers money for peace. 1 accept, 2 refuse */ \
    Q(Q_ENVOY_PEACE_FOR_MONEY, 12, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, europe_peace_dialog, PEACE...: what the player asks of an envoy at peace. 1 nothing, 2 a withdrawal, 3 gifts, 4 an alliance */ \
    Q(Q_ENVOY_REQUEST, 13, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, europe_ask_withdrawal, MAYBEWITHDRAW: the envoy's price to withdraw. 1 pay, 2 threaten, 3 never mind */ \
    Q(Q_ENVOY_WITHDRAWAL_PRICE, 14, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, europe_ask_mercenaries, MILITARY: the nation or tribe to ally against. its number + 1 (nations 0-3, tribes 4-11), 0 none */ \
    Q(Q_ENVOY_ALLIANCE_TARGET, 15, DECIDE_CHOICE) \
    /* ai/diplomacy.cpp, europe_ask_mercenaries, SMITEINDIANS/SMITEEUROPE: the envoy's price for the alliance. 1 pay, 2 never mind */ \
    Q(Q_ENVOY_ALLIANCE_PRICE, 16, DECIDE_CHOICE) \
    /* ai/foreign_scout.cpp, foreign_scout, SCOUTCOLONY: a scout at a foreign colony. 1 meet the mayor, 2 infiltrate, 3 attack, 4 nothing */ \
    Q(Q_SCOUT_FOREIGN_COLONY, 17, DECIDE_CHOICE) \
    /* ai/foreign_scout.cpp, foreign_cargo, TRADEWHICH: the hold to trade at a foreign colony. hold + 1, 99 nothing */ \
    Q(Q_FOREIGN_TRADE_HOLD, 18, DECIDE_CHOICE) \
    /* ai/foreign_scout.cpp, foreign_cargo, TRADEWITH: a foreign colony's offer. 1 take its goods, 2 take the money, 3 refuse */ \
    Q(Q_FOREIGN_TRADE, 19, DECIDE_CHOICE) \
    /* combat/combat.cpp, capture_cargo, PICKACARGO: the cargo to take from a beaten ship. hold + 1, 99 none */ \
    Q(Q_CAPTURE_CARGO, 20, DECIDE_CHOICE) \
    /* combat/combat.cpp, free_galleon, KINGGALLEON2/3: the Crown offers to carry a treasure for a share. 1 accept, 2 refuse */ \
    Q(Q_TREASURE_TRANSPORT, 21, DECIDE_CHOICE) \
    /* combat/combat.cpp, combat_start, HALF: attack with part of a move. 1 attack, 2 rest */ \
    Q(Q_ATTACK_PARTIAL_MOVE, 22, DECIDE_CHOICE) \
    /* europe/europe.cpp, free_boycott, KISSUP: back taxes to lift a boycott. 1 refuse, 2 pay */ \
    Q(Q_BOYCOTT_BACK_TAXES, 23, DECIDE_CHOICE) \
    /* europe/europe.cpp, raise_taxes, KINGRAISE/KINGTAX: the King raises the tax. 1 accept, 2 refuse (the goods' party, and their boycott) */ \
    Q(Q_TAX_RAISE, 24, DECIDE_CHOICE) \
    /* europe/europe.cpp, king_grant_funds, KINGFUND: the King offers money. 1 accept, 2 never mind */ \
    Q(Q_KING_FUNDS, 25, DECIDE_CHOICE) \
    /* europe/europe.cpp, king_meeting, AUDIENCE: what the player asks of the King. 1 a blessing, 2 recruits, 3 money, 4 the tax, 5 nothing */ \
    Q(Q_KING_AUDIENCE, 26, DECIDE_CHOICE) \
    /* europe/europe.cpp, europe_recruit, LOSTCITY0: the Fountain of Youth, a colonist from the docks. 1-3 the docks' place */ \
    Q(Q_YOUTH_RECRUIT, 27, DECIDE_CHOICE) \
    /* europe/europe.cpp, europe_recruit, RECRUITCHOOSE: Brewster, the next immigrant from the docks. 1-3 the docks' place */ \
    Q(Q_IMMIGRANT_CHOICE, 28, DECIDE_CHOICE) \
    /* europe/europe.cpp, europe_recruit, RECRUIT: recruiting in Europe for a price. 1-3 the docks' place, 0 none */ \
    Q(Q_EUROPE_RECRUIT, 29, DECIDE_CHOICE) \
    /* natives/natives.cpp, choose_cargo, TRADEWHICH: the hold to sell at a village. hold + 1, 99 nothing */ \
    Q(Q_NATIVE_SELL_HOLD, 30, DECIDE_CHOICE) \
    /* natives/natives.cpp, haggle_sale, TRADE0/1/2...: a village's offer for the cargo. 1 accept, 2 haggle, then a gift (TRADE0 only) and never mind */ \
    Q(Q_NATIVE_SELL_PRICE, 31, DECIDE_CHOICE) \
    /* natives/natives.cpp, choose_goods, BUYWHICH: the goods to buy at a village. 1-3 the goods offered, 4 nothing */ \
    Q(Q_NATIVE_BUY_GOODS, 32, DECIDE_CHOICE) \
    /* natives/natives.cpp, haggle_purchase, BUY0/1...: a village's price for its goods. 1 pay, 2 haggle, 3 never mind */ \
    Q(Q_NATIVE_BUY_PRICE, 33, DECIDE_CHOICE) \
    /* natives/natives.cpp, tribe_live, LEARNSTAY: a village offers to teach its skill. 1 learn it, 2 not now */ \
    Q(Q_LEARN_SKILL, 34, DECIDE_CHOICE) \
    /* natives/natives.cpp, tribe_incite, INDIANWARPATH: the nation a missionary incites the tribe against. its number + 1 */ \
    Q(Q_INCITE_TARGET, 35, DECIDE_CHOICE) \
    /* natives/natives.cpp, tribe_incite, INDIANWARPATH2: the tribe's price for the war. 1 pay, 2 never mind */ \
    Q(Q_INCITE_PRICE, 36, DECIDE_CHOICE) \
    /* natives/natives.cpp, tribe_village: what a unit does at a village. a VILLAGE_ACTION_* */ \
    Q(Q_VILLAGE_ACTION, 37, DECIDE_CHOICE) \
    /* politics/congress.cpp, choose_freedom, WHICHFREEDOM: the next Founding Father. the offer's place + 1, 0 none */ \
    Q(Q_NEXT_FATHER, 38, DECIDE_CHOICE) \
    /* politics/independence.cpp, revolution_check and buy_mercs, MERCENARIES: mercenaries offer their service. 1 refuse, 2 pay */ \
    Q(Q_HIRE_MERCENARIES, 39, DECIDE_CHOICE) \
    /* politics/independence.cpp, liberty_declared, MULTIREV: in a game of several humans, this one declares. 1 declare, 2 never mind */ \
    Q(Q_DECLARE_IN_MULTI, 40, DECIDE_CHOICE) \
    /* politics/independence.cpp, liberty_declared, DECLARE: declare independence. 1 no, 2 yes */ \
    Q(Q_DECLARE_INDEPENDENCE, 41, DECIDE_CHOICE) \
    /* turn/turn.cpp, new_turn_bookkeeping, KINGFRIGATE: the King offers a frigate against pirates. 1 accept, 2 refuse */ \
    Q(Q_KING_FRIGATE, 42, DECIDE_CHOICE) \
    /* turn/turn.cpp end_of_game_check and turn/game_loop.cpp game_loop, SCORED: the game is scored. 1 end, 2 keep playing */ \
    Q(Q_KEEP_PLAYING, 43, DECIDE_CHOICE) \
    /* units/move.cpp, move_unit_go, WHACKINDIANS: attack a tribe. 1 attack, 2 no */ \
    Q(Q_ATTACK_NATIVES, 44, DECIDE_CHOICE) \
    /* units/move.cpp move_unit_go and ui/human_input.cpp orders_fortify, HAVETREATY: the act breaks a treaty. 1 cancel, 2 break it */ \
    Q(Q_BREAK_TREATY, 45, DECIDE_CHOICE) \
    /* units/move_rules.cpp, execute_move_unit, LANDFALL/LANDFALL2: a ship's passengers at a coast. 1 stay aboard, 2 land */ \
    Q(Q_LANDFALL, 46, DECIDE_CHOICE) \
    /* units/move_rules.cpp, execute_move_unit, SAILHOME: a ship at the high seas. 1 sail to Europe, 2 stay */ \
    Q(Q_SAIL_TO_EUROPE, 47, DECIDE_CHOICE) \
    /* units/orders.cpp, perform_orders_build, COLONY: the new colony's name. 0 build it, -1 do not */ \
    Q(Q_COLONY_NAME, 48, DECIDE_TEXT) \
    /* units/orders.cpp perform_orders_unload and colony/colony_screen.cpp attempt_cargo_to_colony, WAREHOUSEFULL: unloading past the warehouse. 1 never mind, 2 unload */ \
    Q(Q_UNLOAD_PAST_WAREHOUSE, 49, DECIDE_CHOICE) \
    /* ui/human_input.cpp, orders_overboard: the cargo to throw overboard. hold + 1, 99 none */ \
    Q(Q_DUMP_CARGO, 50, DECIDE_CHOICE) \
    /* ui/human_input.cpp, clear_claimed_forest, INDIANFOREST: clearing a forest a tribe claims. 1 do not, 2 pay, 3 clear it anyway */ \
    Q(Q_CLEAR_CLAIMED_FOREST, 51, DECIDE_CHOICE) \
    /* ui/human_input.cpp, road_through_claim, INDIANROAD: a road on land a tribe claims. 1 do not, 2 pay, 3 build it anyway */ \
    Q(Q_ROAD_ON_CLAIM, 52, DECIDE_CHOICE) \
    /* ui/human_input.cpp, orders_build, NOPORT/TUTNOSPACES/TUTNOLUMBER: a colony site's shortcoming. 1 cancel, 2 build anyway */ \
    Q(Q_BUILD_COLONY_ANYWAY, 53, DECIDE_CHOICE) \
    /* ui/human_input.cpp, orders_disband, SUREDISBAND: disband the unit. 1 yes, 2 no */ \
    Q(Q_DISBAND, 54, DECIDE_CHOICE) \
    /* colony/colony_screen.cpp, try_to_set_job, INDIANLAND: working land a tribe claims. 1 do not, 2 pay, 3 take it */ \
    Q(Q_WORK_CLAIMED_LAND, 55, DECIDE_CHOICE) \
    /* colony/colony_screen.cpp, try_to_set_job, ABANDON/ABANDON2: the last colonist leaves, the colony is abandoned. 1 abandon it, 2 never */ \
    Q(Q_ABANDON_COLONY, 56, DECIDE_CHOICE) \
    /* colony/colony_screen.cpp, colony_select_profession, LOBOTOMIZE: an expert loses his skill. 1 yes, 2 no */ \
    Q(Q_EXPERT_LOSES_SKILL, 57, DECIDE_CHOICE) \
    /* colony/colony_screen.cpp, colony_hammer_buy, BUYME1: pay to complete the building. 1 never mind, 2 complete it */ \
    Q(Q_BUY_PRODUCTION, 58, DECIDE_CHOICE) \
    /* ui/human_input.cpp, land_ho, LANDHO: the New World's name, at the first landfall. 0 taken */ \
    Q(Q_NEW_WORLD_NAME, 59, DECIDE_TEXT)
// clang-format on

enum DecideKind {
    DECIDE_CHOICE,
    DECIDE_TEXT,
    DECIDE_NUMBER,
};

enum Question {
    Q_MESSAGE = 0, /* a message that decides nothing: the original's popup, never an answerer */
#define QUESTION_ID(name, number, kind) name = number,
    QUESTIONS(QUESTION_ID)
#undef QUESTION_ID
        Q_COUNT
};
#endif

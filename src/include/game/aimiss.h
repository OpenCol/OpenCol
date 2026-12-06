/* aimiss.h -- the AI's mission code, Unit+7 (units.h's "mission byte").
 *
 * WHERE THE VALUES COME FROM: the AI's own code, as with royal.h; no resource lists them.
 * plan_strategy and plan_move (ai/foreign.cpp) write one code per decision -- through order_to
 * with a destination, or alone when the unit stays -- and few places read one back. They are
 * printable because the original draws the byte as the unit's letter in its debug view
 * (piece_draw: cheat menu, debug flag 8); the letter is not the evidence.
 *
 * READ BACK: the first group is named by the code that tests it (prepare_unit, assign_plan,
 * defend_colony, explore_or_return, foreign_unit, orders.cpp's sea lane, hold_or_go). The
 * second group is only ever written: each is named by what the deciding code does when it
 * writes it, and only the debug letter shows it. 52 ('4') and 53 ('5') stay numbers: each is
 * written for several different errands.
 */
#ifndef AIMISS_H
#define AIMISS_H

/* read back */
#define AIM_TO_PLAN 0x31 /* '1' going to a plan (assign_plan); prepare_unit keeps its orders */
#define AIM_TO_SITE 0x32 /* '2' going to the colony site look_for_site chose */
#define AIM_EXPLORE 0x38 /* '8' exploring; explore_or_return keeps its destination */
#define AIM_ROAM    0x39 /* '9' its own step, an attack or the default move (hold_or_go) */
#define AIM_CLAIMED_DEFENDER                                                                                 \
    0x41 /* 'A' claimed this turn by a colony wanting defenders; next turn AIM_DEFENDER */
#define AIM_TO_EUROPE      0x45 /* 'E' sailing for Europe, counted in g_nation_ships_in_transit */
#define AIM_DEFENDER       0x47 /* 'G' staying in its colony as a defender */
#define AIM_ARMY_LANDING   0x69 /* 'i' a ship going to a PLAN_ARMY_LANDING */
#define AIM_SETTLE_LANDING 0x74 /* 't' a ship going to a PLAN_SETTLE_LANDING */

/* only written */
#define AIM_TO_UNIT        0x21 /* '!' a treasure train heads to a unit of its nation */
#define AIM_TEMPORARY      0x2d /* '-' make_fake_unit's UNIT_TEMPORARY */
#define AIM_FORTIFY        0x30 /* '0' a unit with no orders is set to ORDERS_FORTIFY */
#define AIM_JOIN_COLONY    0x33 /* '3' a colonist goes to a colony of its region with room */
#define AIM_TAKE_TOOLS     0x3d /* '=' a colonist in a colony becomes pioneers with 20 tools */
#define AIM_UNASSIGNED     0x3f /* '?' reset each turn before a mission is chosen */
#define AIM_OFF_MAP        0x40 /* '@' in Europe or on a voyage */
#define AIM_ON_STATION     0x42 /* 'B' a warship holds at a PLAN_NAVAL square */
#define AIM_WAIT_BLOCKADED 0x43 /* 'C' a small ship waits in a blockaded colony */
#define AIM_CRUISE         0x44 /* 'D' a ship with passengers and no shore cruises to far ocean */
#define AIM_WAIT_BY_COLONY 0x46 /* 'F' a lone armed unit waits next to a foreign colony */
#define AIM_TO_VILLAGE     0x4a /* 'J' a missionary goes to the best village */
#define AIM_ENTER_VILLAGE  0x4c /* 'L' a scout or a colonist steps into a village */
#define AIM_RETURN_HOME    0x4e /* 'N' a scout or pioneer returns to its colony in a full region */
#define AIM_DELIVER_GOODS  0x50 /* 'P' a ship sails its cargo to the colony that wants it */
#define AIM_BUILD_ROAD     0x52 /* 'R' a pioneer is set to ORDERS_BUILD_ROAD */
#define AIM_WAGON_WAIT     0x55 /* 'U' an empty wagon train waits in its home colony */
#define AIM_STAY_HOME      0x56 /* 'V' a pioneer or soldier in a full region goes home and stays */
#define AIM_REINFORCE      0x57 /* 'W' a soldier returns to a colony flagged COLONY_AI_OVER_LIMIT */
#define AIM_CREATED        0x58 /* 'X' create_unit's first value */
#define AIM_ESCORT         0x65 /* 'e' a fighter stays at a PLAN_ESCORT */

#endif

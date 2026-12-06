/* movefail.h -- why move_is_legal refused a move (g_move_reason).
 *
 * move_is_legal clears it and sets one of these for the refusals it can explain;
 * execute_move_unit switches on it and shows each one's text (NODOCKS, LANDFALL, LANDFALL2,
 * SAILHOME, SHIPCOMBAT, SHIPLAKE, LANDFIRST). The text a value selects is its name. Nothing sets
 * 1 or 6 any more; 6 only redraws, and stays a number.
 */
#ifndef MOVEFAIL_H
#define MOVEFAIL_H

#define MOVE_REASON_NO_DOCKS       1
#define MOVE_REASON_LANDFALL       2 /* a ship onto land */
#define MOVE_REASON_LANDFALL_RIVER 3 /* the same, up a river */
#define MOVE_REASON_MAP_EDGE       4 /* a ship at the east or west edge: SAILHOME */
#define MOVE_REASON_HIGH_SEAS      5 /* east from sea lane to sea lane: SAILHOME */
#define MOVE_REASON_SHIP_COMBAT    7
#define MOVE_REASON_SHIP_LAKE      8
#define MOVE_REASON_LAND_FIRST     9

#endif

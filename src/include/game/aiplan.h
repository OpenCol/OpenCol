/* aiplan.h -- the kind of an AI plan, Plan+2 (g_plans, and g_strategies that clear_plan copies in).
 *
 * WHERE THE VALUES COME FROM: the UNIT resource. Its last column is a bit string, and assign_plan
 * lets a unit take a plan only when its type has bit (1 << kind) -- so the column says who serves
 * each kind: bit 0 the three warships, 1 the cargo ships, 2 the mounted and foot soldiers and
 * scouts, 3 and 4 the land fighters with artillery and braves, 6 colonists, pioneers and scouts,
 * 7 every ship with holds but the privateer. The setters in ai/foreign.cpp say where each kind is
 * placed; assign_plan maps kinds 1 and 7 to AIM_SETTLE_LANDING and AIM_ARMY_LANDING. Kind 5 has a
 * column and no setter; -1 (0xff) is an empty slot.
 */
#ifndef AIPLAN_H
#define AIPLAN_H

#define PLAN_NAVAL          0 /* a watch square for warships: a rival colony, an enemy ship, a siege */
#define PLAN_SETTLE_LANDING 1 /* landing colonists or pioneers (flags2 & 4 aboard) */
#define PLAN_ESCORT         2 /* a guard for a wagon train, treasure train or artillery */
#define PLAN_DEFEND         3 /* a colony that wants defenders (claim_defenders) */
#define PLAN_ATTACK         4 /* a rival colony or a hostile village; taking it adds no weight */
#define PLAN_COLONY_SITE    6 /* a colony site (find_colony_work) */
#define PLAN_ARMY_LANDING   7 /* landing soldiers where a rival outnumbers the nation (flags2 & 8) */

#endif

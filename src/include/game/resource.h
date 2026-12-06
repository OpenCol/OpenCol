/* resource.h -- the special resource a map square shows, and what it adds.
 *
 * Source: the RESOURCE section of NAMES.TXT, fourteen rows that load_data reads in order into
 * g_resource_name[] and g_resource_value[]. resource_at returns the row (or -1), taking it from
 * g_terrain_bonus[terrain], so each terrain has one resource. resource_bonus spells out what each
 * row does to each outdoor job, which confirms the order a second way. Row 0 never sits on a
 * terrain: resource_at reports a worked-out Silver Deposit (12) as Depleted Mine. Row 11 repeats
 * "Prime Timber" and no terrain carries it.
 */
#ifndef RESOURCE_H
#define RESOURCE_H

#define RESOURCE_DEPLETED_MINE  0
#define RESOURCE_OASIS          1  /* food +2 */
#define RESOURCE_WHEAT          2  /* food +2 */
#define RESOURCE_PRIME_COTTON   3  /* cotton doubled */
#define RESOURCE_PRIME_TOBACCO  4  /* tobacco doubled */
#define RESOURCE_PRIME_SUGAR    5  /* sugar doubled */
#define RESOURCE_MINERALS       6  /* ore +3, silver +1; wears out */
#define RESOURCE_FISHERY        7  /* the fisherman +3: the ocean's resource */
#define RESOURCE_BEAVER         8  /* furs +3 */
#define RESOURCE_GAME           9  /* food +2, furs +2 */
#define RESOURCE_PRIME_TIMBER   10 /* lumber +2 */
#define RESOURCE_PRIME_TIMBER_2 11 /* the second "Prime Timber" row */
#define RESOURCE_SILVER_DEPOSIT 12 /* silver +2; RESOURCE_DEPLETED_MINE once depleted */
#define RESOURCE_ORE_DEPOSIT    13 /* ore +2 */
#define RESOURCE_COUNT          14

#endif

/* raid.h -- what a native raid on a colony does (resolve_raid's `what`).
 *
 * resolve_raid rolls 1..4, lets the stockade, fort and fortress demote the result, falls back to 0
 * when there is nothing to take, then shows RAIDSTORES, RAIDBURN, RAIDSHIP, RAIDGOLD or
 * RAIDNOTHING by the value and acts on it. The text each value shows is its name.
 */
#ifndef RAID_H
#define RAID_H

#define RAID_FAILED 0 /* RAIDNOTHING */
#define RAID_STORES 1 /* goods stolen */
#define RAID_BURN   2 /* a building destroyed */
#define RAID_SHIP   3 /* a ship in port damaged */
#define RAID_GOLD   4 /* gold seized */

#endif

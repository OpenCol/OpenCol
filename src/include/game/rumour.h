/* rumour.h -- what a Lost City Rumour turns out to be, and what burial mounds hold.
 *
 * Source: the LOSTCITY1..9 texts in GAME.TXT. lost_city_exploration rolls 1..9, rerolls or demotes
 * the result (scouts, de Soto, early turns, the treasure limit), then shows "LOSTCITY" plus the
 * number. So the text a value selects is its name, and what the function then does (recruits,
 * treasure train, gold, deletes the unit, creates a colonist, angers a tribe) agrees with each one.
 * Outcome 4 asks a question and goes on to BURIAL1..3, its `kind`.
 */
#ifndef RUMOUR_H
#define RUMOUR_H

#define RUMOUR_FOUNTAIN_OF_YOUTH 1 /* eight recruits in Europe */
#define RUMOUR_CIBOLA            2 /* a treasure train */
#define RUMOUR_RUINS             3 /* gold */
#define RUMOUR_BURIAL_MOUNDS     4 /* dig? then a BURIAL_* */
#define RUMOUR_VANISHED          5 /* the unit is lost */
#define RUMOUR_NOTHING           6
#define RUMOUR_TRIBE_GIFT        7 /* a little gold */
#define RUMOUR_HOLY_SHRINES      8 /* the tribe's alarm rises */
#define RUMOUR_SURVIVORS         9 /* a free colonist */

#define BURIAL_EMPTY    1
#define BURIAL_TRINKETS 2
#define BURIAL_TREASURE 3

#endif

/* jobchg.h -- why job_change_legal refuses a colonist's new job.
 *
 * Each value is named by the GAME.TXT popup try_to_set_job shows for it; 0 is legal, and ABANDON
 * is a question whose yes turns into 0. try_to_set_job's switch has nine more arms (1 ONE_LEAVE,
 * 2 ONE_ENTER, 5 GRADUATE, 6 DROPOUT, 10 MEETINGHALL, 11 TOWNHALL, 12 ASSEMBLY, 14 NOMATCH,
 * 15 NOSCHOOL) that job_change_legal never returns and whose keys are in no shipped text file;
 * they stay numbers.
 */
#ifndef JOBCHG_H
#define JOBCHG_H

#define JCHG_OK              0
#define JCHG_ABANDON         3  /* the last colonist leaving: ABANDON */
#define JCHG_FULL            4  /* FULL */
#define JCHG_UNIVERSITY_FULL 7  /* UNIV3 */
#define JCHG_COLLEGE_FULL    8  /* COLLEGE2 */
#define JCHG_SCHOOL_FULL     9  /* SCHOOL1 */
#define JCHG_NO_DOCKS        13 /* NODOCKS: a fisherman needs docks */
#define JCHG_NOT_EXPERT      16 /* NOTEACHER: only experts teach */
#define JCHG_NEED_COLLEGE    17 /* NEEDCOLLEGE */
#define JCHG_NEED_UNIVERSITY 18 /* NEEDUNIVERSITY */
#define JCHG_SIEGE           20 /* SIEGE: soldiers and dragoons only */
#define JCHG_KEEP_STOCKADE   21 /* KEEPSTOCKADE */
#define JCHG_BUILDING_FULL   22 /* MORETHANTHREE */

#endif

/* beginmnu.h -- the answers of the opening menu (BEGINMENU), as begin_game_choose reads them.
 *
 * 1..5 are the rows of GAME.TXT's @BEGINMENU in order (rows count from 1). 6..10 are opencol's:
 * its main menu (popups.cpp) adds Map Editor, Settings and Exit under these keys, and its New Game
 * page Custom Scenario and Back. begin_menu turns Exit into 0, which begin_game_choose's default
 * arm treats as quitting.
 */
#ifndef BEGINMNU_H
#define BEGINMNU_H

#define BEGIN_NEW_WORLD       1  /* "Start a Game in NEW WORLD" */
#define BEGIN_AMERICA         2  /* "Start a Game in AMERICA" */
#define BEGIN_CUSTOMIZE       3  /* "CUSTOMIZE New World" */
#define BEGIN_LOAD            4  /* "LOAD Game" */
#define BEGIN_HALL_OF_FAME    5  /* "View Hall of Fame" */
#define BEGIN_MAP_EDITOR      6  /* opencol */
#define BEGIN_SETTINGS        7  /* opencol */
#define BEGIN_EXIT            8  /* opencol: begin_menu answers 0 */
#define BEGIN_BACK            9  /* opencol: the New Game page */
#define BEGIN_CUSTOM_SCENARIO 10 /* opencol: the New Game page */

#endif

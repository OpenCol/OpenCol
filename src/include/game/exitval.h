/* exitval.h -- what g_exit_value says when the game stops before it starts.
 *
 * startup.cpp prints "Exit value: %d" when it is not 0. game_run (game.cpp) sets 19..30, one per
 * file or buffer it cannot have, in the order it loads them; tiles_load (main_menu.cpp) sets 801
 * and 802 for the terrain tiles. The global also takes g_map_load_error unchanged, so maperr.h's
 * values share this space. 27 follows making the parchment port but tests the wood tile's, so it
 * never happens; the name is the port just made.
 */
#ifndef EXITVAL_H
#define EXITVAL_H

#define EXIT_NO_PALETTE       19 /* viceroy.pal */
#define EXIT_NO_SCREEN_MEMORY 20 /* the slide, screen or Europe port */
#define EXIT_NO_FONTINTR      21
#define EXIT_NO_FONTTINY      22
#define EXIT_NO_CURSOR        23
#define EXIT_NO_POOL_MEMORY   24 /* pool_init */
#define EXIT_NO_POOL_SHEETS   25 /* pool_setup: phys0, icons, building */
#define EXIT_NO_WOODTILE_PORT 26
#define EXIT_NO_PARCH_PORT    27
#define EXIT_NO_WOODTILE      28
#define EXIT_NO_PARCH         29
#define EXIT_NO_OPENTILE      30
#define EXIT_NO_TILE_MEMORY   801 /* tiles_alloc */
#define EXIT_NO_TERRAIN_TILES 802 /* sheet_load("terrain") */

#endif

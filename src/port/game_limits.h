/* game_limits.h -- the game's limits, named once (docs/limits-plan.md).
 *
 * The original's limits are its data segment's: so many units, colonies, settlements, routes.
 * Every place in the game's code that knew one reads it here. Today they are the original's, and
 * the game is the original's. Each table is made ready past its limit (a split table, its
 * pointers, its indexes, the screens that list it), and its room (what it can hold) is separate
 * from its limit; once every table is ready, the limits are raised together, here. */
#ifndef PORT_GAME_LIMITS_H
#define PORT_GAME_LIMITS_H
#include <stdint.h>

struct Limits {
    int16_t units;               /* 300: no unit is created at or past it */
    int16_t units_computer;      /* 292: the computer's and the natives' last (8 kept for the humans) */
    int16_t units_per_nation;    /* 200: a European nation creates no more past it */
    int16_t colonies;            /* 48, all nations' */
    int16_t colonies_per_nation; /* 38: a player's colony is founded only below it (orders_build) */
    int16_t settlements;         /* 84 native settlements */
    int16_t routes;              /* 12 trade routes */
    int16_t map_w, map_h;        /* 58 x 72: a new world's size */
    int32_t map_cells;           /* 12,000: the most squares a map may have (map_check); the
                                    player's program's MAP_CELLS_ROOM (port_open_maps) */
};
#include "game/map_limits.h" /* what a map can be: the game's and the editor's */
extern Limits g_limits;
extern const Limits g_limits_original;
/* the rule option raised-limits' (rules.h): the units' and colonies' limits at 1 */
extern const Limits g_limits_raised;
/* the game's rules set (a new game, a load, the tests' port_set_rule): the units' and colonies'
 * limits follow raised-limits, the raised ones at 1, the original's at 0. At 0 a limit the tests
 * set (port_set_limits) is kept: only the raised ones are taken back. */
void limits_follow_rules(void);

extern "C" {
/* the tests' only: raise the limits for a test run (tests/rules), proving the code ready past the
 * original's. A limit above its table's room (what the table can hold) is refused: 0, nothing set. */
int port_set_limits(int16_t units, int16_t units_per_nation, int16_t colonies, int16_t settlements,
                    int16_t routes);
/* the tests' only: a new world of w x h, and maps up to its squares loaded (at least the
 * original's 12,000); refused past what a map can be: 0, nothing set */
int port_set_map(int16_t w, int16_t h);
/* the player's program (main.cpp): a map loaded -- a custom map, a saved game -- may be any map
 * can be (MAP_SIDE_ROOM a side), not only the original's 12,000 squares; a new world stays the
 * original's 58 x 72. The tests' program keeps the original's limit, as the recordings do. */
void port_open_maps(void);
/* the player's program (main.cpp): up to ROUTES_PLAYER trade routes, not the original's 12. The
 * tests' program keeps 12, and so does a recorded session (OPENCOL_RECORD: the original replays
 * it, and refuses the 13th) */
enum { ROUTES_PLAYER = 100 };
void port_open_routes(void);
}
#endif

/* turn/turn.h -- the turn.
 *
 * The functions src/game/turn/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_TURN_H
#define GAME_TURN_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* turn/game_loop.cpp */
void run_program(char *cmd);
void demo_turn_check(void);
void begin_game_nop(void);
void play_opening(void);
void play_closing(void);
void game_loop(void);

/* turn/turn.cpp */
int16_t unit_rules(int16_t u);
void new_turn_bookkeeping(void);
void end_of_game_check(void);
}
// clang-format on
#endif

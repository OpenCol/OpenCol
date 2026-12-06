/* natives/natives.h -- the native tribes.
 *
 * The functions src/game/natives/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_NATIVES_H
#define GAME_NATIVES_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* natives/anger.cpp */
void set_tribe(int16_t tribe);
void set_village(int16_t s);
int16_t tribe_radius(int16_t tribe);
int16_t piss_factor(int16_t tension);
int16_t pissed(int16_t tribe, int16_t i);

/* natives/natives.cpp */
int16_t base_defenders(int16_t i);
int16_t create_village(int16_t nation, int16_t x, int16_t y);
void delete_village(int16_t s);
void kill_tribe(int16_t tribe);
int16_t indian_move(int16_t u);
void indian_unit(int16_t u);
void indian_village(int16_t s);
void indian_turn(int16_t tribe);
void indian_turns(void);
void tribe_mission(int16_t u, int16_t nation, int16_t named);
void tribe_heresy(int16_t u, int16_t nat, int16_t tribe);
void indian_supply_and_demand(void);
void tribe_trade(int16_t unit, int16_t settlement, int16_t nation, int16_t tribe_nation);
int16_t tribe_hostile(int16_t unit, int16_t settlement, int16_t nation, int16_t tribe);
int16_t tribe_live(int16_t u, int16_t nation, int16_t tribe_nation, int16_t just_skill);
int16_t tribe_camp(int16_t u, int16_t nation, int16_t named);
void tribe_extortion(int16_t u, int16_t nat, int16_t named);
void tribe_incite(int16_t u, int16_t nation, int16_t tribe_nation);
int16_t tribe_village(int16_t unit, int16_t x, int16_t y);

/* natives/settle.cpp */
int16_t exact_village_square(int16_t x, int16_t y);
void start_indians(void);

/* natives/villages.cpp */
void tribe_burn_missions(int16_t tribe, int16_t nation);
void mission_burned(char *key, int16_t tribe, int16_t nation);
void piss_off(int16_t tribe, int16_t nation, int16_t delta, int16_t unused);
int16_t find_village(int16_t x, int16_t y);
int16_t find_close_village(int16_t x, int16_t y, int16_t nation, int16_t land);
int16_t village_anger(int16_t s, int16_t *strength);
int16_t village_bribe(int16_t settlement, int16_t nation, int16_t x, int16_t y);
}
// clang-format on
#endif

/* ai/ai.h -- the European computer players: plans, strategy, colonies, diplomacy.
 *
 * The functions src/game/ai/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_AI_H
#define GAME_AI_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* ai/colony_plan.cpp */
int16_t try_connect(void);
int16_t try_to_build(int16_t item);
int16_t needs_a_building(int16_t idx);
char build_me_a(int16_t n);
void ask_for_cargo(int16_t goods, int16_t flag);
void colony_plan(int16_t colony);

/* ai/diplomacy.cpp */
int16_t siege_check_2(int16_t *best_out, int16_t *own_out, int16_t *total_out, int16_t nation);
void set_ranks(void);
int16_t indian_make_peace(int16_t nation, int16_t tribe);
int16_t negotiate_tribe(int16_t nation, int16_t tribe_nation, int16_t unit, int16_t dir);
void great(int16_t slot, char *name, int16_t n);
void meek(int16_t slot, int16_t flag);
int16_t is_enemy(int16_t nation, int16_t other);
void unfortify(int16_t nation, int16_t owner);
void negotiate_ai(int16_t nation, int16_t other);
int16_t negotiate_europe(int16_t nation, int16_t their_nation, int16_t u, int16_t dir, int16_t flag);
int16_t blockade_speed(int16_t u);
void treaty_encounters(int16_t unit, int16_t x, int16_t y);

/* ai/foreign.cpp */
void kill_plan(int16_t nation, int16_t col);
void kill_strategy(int16_t nation, int16_t kind, int16_t x, int16_t y, int16_t radius);
void push_plan(int16_t nation, int16_t n);
void push_strategy(int16_t nation, int16_t n);
void push_pickup(int16_t n);
int16_t at_plan(int16_t nation, int16_t x, int16_t y, int16_t kind);
void add_plan(int16_t nation, int16_t x, int16_t y, int16_t kind, int16_t priority);
void add_strategy(int16_t nation, int16_t x, int16_t y, int16_t kind, int16_t priority);
void add_pickup(int16_t colony, int16_t value, int16_t loads, int16_t troops);
void clear_pickup(void);
void clear_plan(int16_t nation);
void clear_strategy_row(int16_t nation);
int16_t build_another_colony(int16_t n);
int16_t region_build_factor(int16_t nation, int16_t region);
int16_t unit_build_factor(int16_t nation, int16_t u, int16_t land);
int16_t unit_build_another(int16_t nation, int16_t u);
int16_t passenger(int16_t u);
int16_t find_beach(int16_t nation, int16_t x, int16_t y, int16_t use_status, int16_t artillery);
int16_t menace(int16_t nation, int16_t owner, int16_t flag, int16_t unit);
int16_t menaced(int16_t x, int16_t y, int16_t nation, int16_t flag);
void plan_strategy(int16_t nation);
void order_to(int16_t u, int16_t mission, int16_t dest_x, int16_t dest_y);
int16_t plan_move(int16_t u);
void foreign_unit(int16_t u);
int16_t purchase_available(int16_t kind);
int16_t try_to_purchase(int16_t kind, int16_t unused1);
void foreign_colony(int16_t colony);
void foreign_country(int16_t nation);
void foreign_turn(int16_t nation);

/* ai/foreign_scout.cpp */
int16_t foreign_scout(int16_t u);
int16_t foreign_cargo(int16_t u);
int16_t foreign_city(int16_t u, int16_t colony);

/* ai/stats.cpp */
void plus(uint8_t *p, int16_t delta);
void collect_stats(int16_t nation);
void collect_stats_1(int16_t nation);
void collect_indian_stats(int16_t tribe);
}
// clang-format on
#endif

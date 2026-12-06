/* combat/combat.h -- fighting, raids, captures.
 *
 * The functions src/game/combat/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_COMBAT_H
#define GAME_COMBAT_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* combat/combat.cpp */
int16_t best_defender(int16_t u, int16_t attacker);
int16_t capture_cargo(int16_t loser, int16_t winner);
int16_t special_kill(int16_t loser, int16_t winner, int16_t show, int16_t x, int16_t y);
void special_kill_stack(int16_t u, int16_t winner, int16_t show, int16_t x, int16_t y);
void resolve_raid(int16_t native, int16_t colony, int16_t settlement, int16_t force, int16_t unused);
int16_t next_improve(int16_t job);
void try_to_improve(int16_t unit, int16_t base, int16_t bonus);
void free_galleon(int16_t unused);
void free_galleon2(int16_t u, int16_t n);
int16_t combat_fight(int16_t u, int16_t x, int16_t y, int16_t show, int16_t real);

/* combat/combat_analysis.cpp */
void combat_analysis(int16_t u0, int16_t u1, int16_t unused_a, int16_t unused_b, int16_t x, int16_t y, int16_t nation0, int16_t nation1, int16_t colony, int16_t settlement, int16_t n0, int16_t n1, int16_t n2);

/* combat/defense.cpp */
int16_t get_colony_defense(void);
int16_t get_combat(int16_t unit, int16_t attacking);
int16_t get_defense(int16_t u, int16_t attacker);
}
// clang-format on
#endif

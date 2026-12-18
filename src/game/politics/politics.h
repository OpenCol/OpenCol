/* politics/politics.h -- independence, the Continental Congress, rebels and Tories.
 *
 * The functions src/game/politics/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_POLITICS_H
#define GAME_POLITICS_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* politics/congress.cpp */
int16_t has_father(int16_t nation, int16_t bit);
void set_father(int16_t nation, int16_t father, int16_t on);
int16_t nation_flag_is_clear(int16_t nation, int16_t bit);
int16_t Century(void);
int16_t avail_of_father(int16_t nation, int16_t cat);
int16_t count_fathers_owned(int16_t nation, int16_t cat);
void freedom_name(int16_t nation, char *s);
int16_t best_freedom(int16_t nation);
void draw_congress(int16_t nation);
void show_fathers(int16_t nation, int16_t f);
void give_me_liberty(int16_t nation, int16_t father, int16_t unused);
void choose_freedom(int16_t nation);
int16_t freedom_level(int16_t nation);
void add_liberty(int16_t nation, int16_t bells);

/* politics/independence.cpp */
int16_t rebel_level(int16_t nation);
int16_t type_of_army(int16_t kind, int16_t nation);
void intern(int16_t nation);
void kill_offboard(int16_t nation);
void conquest(void);
void purge_square(uint8_t x, uint8_t y);
void revolution_setup(void);
void anti_revolution(void);
int16_t get_strength(void);
void tory_unrest(int16_t nation);
void king_invasion(int16_t nation);
void allied_invasion(int16_t mercs);
void intervention(void);
void declaration_of_independence(void);
void revolution(void);
void royal_edicts(int16_t nation);
void revolution_mobilize(int16_t nation);
void revolution_check(int16_t nation);
void buy_mercs(void);
void rebel_check(int16_t nation);
void liberty_declared(void);
int16_t independence_bars_colonies(void);
int16_t independence_bars_europe(int16_t nation);

/* politics/nations.cpp */
int16_t get_treaty(int16_t nation_a, int16_t nation_b);
int16_t set_treaty(int16_t nation_a, int16_t nation_b, int16_t flags);
int16_t treaty_on(int16_t nation, int16_t other, int16_t mask);
int16_t treaty_off(int16_t nation, int16_t other, int16_t mask);
void say_country(int16_t nation, int16_t flag, char *s);
int16_t get_name(int16_t nation);
int16_t get_adjective(int16_t nation);
int16_t get_true_name(int16_t n);
int16_t get_true_adjective(int16_t n);
char *get_america_name(int16_t n);
}
// clang-format on

/* The nations' records read in the game's words. */
#include "dgroup.h"
#include "game.h"

/* nation n is played by a person, not the computer (its control is CONTROL_HUMAN) */
static inline bool nation_is_human(long n)
{
    return g_nation_text[n].control == CONTROL_HUMAN;
}
#endif

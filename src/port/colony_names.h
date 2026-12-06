/* colony_names.h -- the die in the founding name box: another random free name from the power's
 * list (COLONY.TXT), as often as the player wants. In the port's memory, outside the 1994's; plain
 * C, for the game's files.
 *
 * The original names a colony from its power's list in order: get_colony_name counts the next
 * name as used before the box opens, so a name the player typed instead is lost to the list, and
 * a computer player's colonies are always the list's first names. With the die on, the founding
 * (perform_orders_build) takes its name here instead:
 *   - a computer player's colony gets a random free name (no colony has it);
 *   - a human's box shows the next free name in list order, not yet counted. The die (a click on
 *     it, or Tab) puts another random free name in the field, never the one shown. The suggestion
 *     is counted only when the colony is founded with it: a rolled or typed name, or Esc, gives it
 *     back to the list.
 * With every name taken, both fall back to the original's get_colony_name.
 *
 * The rolls draw from a random stream of OpenCol's (random_streams.h), never the game's rand(),
 * but the names (and the list's count) are the game's state: with the die on, a computer player's
 * colonies are not the original's names. opencol has the die when Settings > Interface says so
 * (colony-name-die=on, the default); the tests' program does not, unless OPENCOL_COLONY_NAME_DIE=1. */
#ifndef PORT_COLONY_NAMES_H
#define PORT_COLONY_NAMES_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
/* opencol's switch (settings.cpp), and whether the die is on (OPENCOL_COLONY_NAME_DIE for the
 * tests) */
void colony_name_die_show(int on);
int colony_name_die_shown(void);

/* the name of nation's next colony into out (0x50 bytes), with the die on: a random free one for a
 * computer player, the next free one in list order for a human (counted by colony_name_founded) */
void colony_name_pick(int16_t nation, int human, char *out);
/* the human's colony was founded named name: the suggestion counted when it is that name */
void colony_name_founded(int16_t nation, const char *name);

/* the die is in the next edit box (Popup_edit) until colony_name_die_end: perform_orders_build's
 * box, for nation */
void colony_name_die_begin(int16_t nation);
void colony_name_die_end(void);
/* the room the die takes left of the field (Popup_edit, field_h the field box's height), 0 with no
 * die */
int16_t colony_name_die_room(int16_t field_h);
/* draws the die at x, y as tall as the field box, in its outline's colour (popup_draw_edits) */
void colony_name_die_draw(int16_t x, int16_t y, int16_t field_h, int16_t colour);
/* whether the screen's x, y is on the die as last drawn */
int colony_name_die_hit(int16_t x, int16_t y);
/* a roll: buf (len characters at most) holds another random free name, never the one it held; 0
 * when there is no other */
int colony_name_die_roll(char *buf, int16_t len);
#ifdef __cplusplus
}
#endif
#endif

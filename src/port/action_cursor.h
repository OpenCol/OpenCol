/* action_cursor.h -- OpenCol's action cursors (docs/proposals/cursors.md): while the original
 * shows its "TO" pointer (a move dragged on the map), the pointer over a square next to the
 * selected unit says what releasing the button will do there.
 *
 * Presentation only: the shape is chosen when the pointer is drawn and never written into the
 * game's memory (DS:06D4 keeps the original's), and the choice reads the game without changing
 * it. Off, the pointer is the original's exactly. The pictures are the PNGs of
 * src/port/cursors/, built in; a file of the same name beside the game's is used in place of one. */
#ifndef PORT_ACTION_CURSOR_H
#define PORT_ACTION_CURSOR_H
#include <stdint.h>
#include "numbers.h"

/* what a move would do, as far as a cursor shows it */
enum ActionCursor {
    ACTION_CURSOR_NONE,     /* nothing a cursor names: the original's "TO" stays */
    ACTION_CURSOR_TALK,     /* the move opens with words: a scout's at a village or a foreign colony,
                           * or the question before a battle (break a treaty? attack the natives?) */
    ACTION_CURSOR_ATTACK,   /* a battle, at once */
    ACTION_CURSOR_LANDFALL, /* a ship onto land: "make landfall?", its passengers to go ashore */
    ACTION_CURSOR_COUNT
};

#ifdef __cplusplus
extern "C" { /* C names: the tests call them (tests/rules) */
#endif

/* on: opencol's Settings (Interface, Action Cursors; OPENCOL.INI action-cursors=), or
 * OPENCOL_ACTION_CURSORS=1 in a program without Settings (the tests') */
bool action_cursors_on(void);

/* what moving unit u to x, y would do; reads the game, changes nothing */
int action_cursor_classify(UnitNum u, int16_t x, int16_t y);

/* the pointer's 16 x 16 shape (FFh transparent) at x, y (the software cursor's position), or
 * NULL for the original's own; called whenever the pointer is drawn */
const uint8_t *action_cursor_shape(int16_t x, int16_t y);

/* the game's calls: the cursor sprite it shows (drag_stop's n: 1 the arrow, 2 "TO"; 0 an icon) */
void action_cursor_game_sprite(int16_t n);

/* OPENCOL_CURSOR_SELFTEST: every move is classified first and compared with what it did */
void action_cursor_move_begin(UnitNum u, int16_t x, int16_t y);
void action_cursor_move_end(void);
void action_cursor_seen(int what);
void action_cursor_seen_village(UnitNum u);
void action_cursor_seen_question(void); /* a battle's question was asked: talk, not attack */
#ifdef __cplusplus
}
#endif
#endif

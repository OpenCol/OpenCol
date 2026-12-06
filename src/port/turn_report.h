/* turn_report.h -- the colonies' turn messages on one page, in place of a popup each
 * (docs/proposals/turn-report.md). In the port's memory, outside the 1994's; plain C, for the
 * game's files.
 *
 * At the start of a human nation's turn, new_turn_bookkeeping runs every colony's turn
 * (new_turn_colony), and each colony reports through possible_popup: "Hartford has run out of
 * ore", "A new cargo of furs is ready at Boston", a popup each, the map centred on the colony
 * first, each asking Continue Turn or Zoom to Colony. With the turn report on, possible_popup
 * gives the message to turn_report_add instead (it is built as the popup would be, never shown,
 * and the map is not moved), and answers Continue Turn, the answer the player may always give:
 * the game plays on as if the player had clicked through. After the colonies, the page lists
 * the messages, a line each, by colony, the worst first; a click opens the colony on the panel
 * the message would have opened (Zoom to Colony's), and closing it comes back to the page.
 *
 * opencol shows the page when Settings > Interface says so (turn-report=on; off by default); the
 * tests' program does not, unless OPENCOL_TURN_REPORT=1: their recordings answer the popups. */
#ifndef PORT_TURN_REPORT_H
#define PORT_TURN_REPORT_H
#include <stdint.h>
#include "numbers.h"

#ifdef __cplusplus
extern "C" {
#endif
struct DosPopup;

/* the colonies' turns of nation begin (new_turn_bookkeeping): the page's list emptied, and
 * possible_popup gives its messages here when the report is on and nation is human */
void turn_report_begin(NationNum nation);
/* whether possible_popup gives its message to turn_report_add (between begin and end) */
int turn_report_collecting(void);
/* the current colony's message key (GAME.TXT's, "ORE", "CARGOREADY1"), built as pop, with the
 * colony screen's panel Zoom to Colony would open (-1 none) and the square it would have centred
 * (0, 0: the colony's) */
void turn_report_add(const char *key, struct DosPopup *pop, int16_t remember, int16_t x, int16_t y);
/* the colonies' turns are over: the page, when they said anything */
void turn_report_end(void);

/* the page of nation's last turn (REPORTS > Turn Report, Shift+F10); 0 when there is none */
int16_t turn_report_page(NationNum nation);
/* opencol's key for it, Shift+F10: 1 when key is it and opencol offers it */
int turn_report_key(int16_t key);

/* opencol's switch (settings.cpp), and whether the report is on (OPENCOL_TURN_REPORT for the
 * tests) */
void turn_report_show(int on);
int turn_report_shown(void);
#ifdef __cplusplus
}
#endif
#endif

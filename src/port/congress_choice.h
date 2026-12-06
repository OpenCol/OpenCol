/* congress_choice.h -- the Founding Father choice with what each candidate does
 * (docs/proposals/congress-choice.md).
 *
 * When the Continental Congress asks for its next member, opencol shows a card for each candidate
 * in place of the original's one-line items: his face (from his Congress hall picture, CC-nn.SS),
 * his name and category, one line on what he does (OpenCol's words, written from the code), and
 * for eight fathers a line on what he would change in this game now (read from what the player
 * can already see). The keys are the original popup's (Up and Down from the first row, Enter or
 * Space, F1 or a right click for the Colonopedia, Esc starts again), and the answer is the
 * category + 1 as the popup's, asked through the same question (Q_NEXT_FATHER). It draws over
 * the screen and puts back what it covered; it calls no rule function and draws no random number.
 * C, for congress.cpp. */
#ifndef PORT_CONGRESS_CHOICE_H
#define PORT_CONGRESS_CHOICE_H
#include <stdint.h>
#include "numbers.h"

#ifdef __cplusplus
extern "C" {
#endif
/* opencol's switch (Settings > Interface, `congress-details`), and whether the cards are shown:
 * the switch once Settings has read it, else OPENCOL_CONGRESS_DETAILS (the tests) */
void congress_details_show(int on);
int congress_details_shown(void);
/* the cards for nation's candidates (cand[category], -1 for none): the category + 1 chosen, or -1
 * (Esc, as the popup's); g_dialog_help_used set when F1 or a right click chose */
int16_t congress_choose(NationNum nation, const int16_t *cand);
/* father f's one-line summary, and what he would change for nation now ("" for nothing), into out:
 * its length */
int congress_summary_text(int16_t f, char *out, int size);
int congress_now_text(NationNum nation, FatherNum f, char *out, int size);
/* father f's face, 20 x 20 colour indices of his picture's own palette (0xfd transparent) and that
 * palette (6-bit VGA): 0 when his picture cannot be read */
int congress_face(int16_t f, uint8_t *px400, uint8_t *pal768);
#ifdef __cplusplus
}
#endif
#endif

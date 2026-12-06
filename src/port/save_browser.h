/* save_browser.h -- Load Game and Save Game with a picture of the map and the facts of each saved
 * game (docs/proposals/save-browser.md). In the port's memory, outside the 1994's; plain C, for the
 * game's files.
 *
 * Saving: every .SVX gets a THMB chunk, the minimap of the whole map as the human player knew it,
 * drawn by the game's own minimap code (BlastMiniRegion) as a pure draw (draw_check.h): the game's
 * state is given back as it was, and the chunk is optional (no REQUIRED, no KEEP), so a reader
 * that does not know it skips it and the stream, and the .SAV it projects to, are the same.
 *
 * Choosing: with the switch on (Settings > Saves, `save-browser`, on by default) the slot list is
 * a page of its own: the slots on the left, the chosen one's picture and facts (nation, leader,
 * difficulty, year and season, turn, colonies, gold) on the right. A 1994 .SAV or an older .SVX
 * has no picture: a placeholder stands in for it, and its facts are read from its records. Off,
 * the original's popup of text lines. The game's slot menu is still built as the original builds
 * it (build_slot_menu: its memory, g_slot_ok), and the browser answers as its popup would. */
#ifndef PORT_SAVE_BROWSER_H
#define PORT_SAVE_BROWSER_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the THMB chunk's data for the game in memory now, in a buffer the caller frees (free): its
 * length, or 0 (and *data NULL) when no picture can be drawn. svx.cpp writes it into the .SVX it
 * saves. */
uint32_t save_browser_thumb(uint8_t **data);

/* opencol's switch (settings.cpp), and whether the browser is shown: only in opencol's own
 * dialogs (the tests' program keeps the original's popup) */
void save_browser_show(int on);
int save_browser_shown(void);

/* the extra items Load Game may have after the slots, as its popup's keys 11 and 12 */
enum { SAVE_BROWSER_IMPORT = 1, SAVE_BROWSER_MORE = 2 };
/* the slot list as a page: saving (Save Game) or not (Load Game), the slots 0..count-1, the extra
 * items (SAVE_BROWSER_*). The key taken as the popup's would be: the slot + 1, 11 or 12 for the
 * extra items, 0 for none (Esc) */
int16_t save_browser_choose(int saving, int16_t count, int extras);

#ifdef __cplusplus
}
#endif
#endif

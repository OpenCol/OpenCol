/* village_notes.h -- what each European nation was told at a native village: the skill it teaches
 * and the three goods it wants, and when (docs/proposals/village-notes.md). In the port's memory,
 * outside the 1994's; plain C, for the game's files.
 *
 * The game says these things itself, and forgets them: the chief to a scout (CHIEFHOWDY: the skill
 * and the wants), the village to a colonist who would live there (LEARNSTAY, LEARNDONE: the skill),
 * and to a trader (BRING: the wants; BUYWHICH: the three goods it sells). The hooks copy what was
 * just said, for a human nation only. The goods a village sells are noted at the chief's greeting
 * too, from the prices the game has just worked out for it (village_prices, in tribe_camp's
 * tribe_trade): the original says them only to a trader who sold it cargo. The hooks draw no
 * random number and write nothing in the game's memory, so a game plays the same.
 *
 * A note is keyed by the village's square (records are compacted when a village burns), checked
 * against its tribe. Saved as the stream's OpenCol part, record 7 (an .SVX's VNOT chunk, which no
 * reader needs: a game without it plays the same, only the notes are gone). A new game, or a 1994
 * .SAV, starts with none.
 *
 * The sidebar draws a nation's note under the village it has visited (village_notes_draw), when
 * opencol shows notes (settings.cpp: village-notes=on, the default); the tests' program does not,
 * unless OPENCOL_VILLAGE_NOTES=1. */
#ifndef PORT_VILLAGE_NOTES_H
#define PORT_VILLAGE_NOTES_H
#include <stdint.h>
#include "numbers.h"

#ifdef __cplusplus
extern "C" {
#endif

/* what was said, at the current village (g_cur_settlement_rec), to nation */
void village_note_chief(NationNum nation, JobNum skill, GoodsNum want0, GoodsNum want1, GoodsNum want2);
void village_note_skill(NationNum nation, JobNum skill);
void village_note_wants(NationNum nation, GoodsNum want0, GoodsNum want1, GoodsNum want2);
/* the village's goods by their selling price, as village_prices sorted them (the dearest last) */
void village_note_prices(const char *order);
/* a trader was told the three goods it sells (BUYWHICH): from those prices */
void village_note_sells(NationNum nation);

/* none: a new game's */
void village_notes_clear(void);

/* nation's note at village v, for the Village Adviser: 1 and *out, or 0 when it was told nothing.
 * -1 for what it was not told */
typedef struct VillageNoteView {
    int16_t first_year, year; /* first told anything there, last told */
    int16_t scouted;          /* the chief spoke to its scout */
    int8_t skill;             /* JOB_* */
    int8_t sells[3], wants[3];
} VillageNoteView;
int village_note_view(NationNum nation, VillageNum v, VillageNoteView *out);
/* whether village v would refuse goods now (refuse_cargo, natives.cpp): the good it last bought or
 * last sold, or the good of a haggle that failed -- until it is sold something else. goods -1:
 * whether it sells nothing until it is sold something (a purchase's haggle failed, BADHAGGLE3).
 * The village's own state, for every nation alike; drawn grey (ICON_GOODS_PART) */
int village_refuses(VillageNum v, GoodsNum goods);

/* The Village Adviser (village_advisor.cpp): every village nation knows, with its note; the
 * village clicked (or chosen with Return), or -1 */
VillageNum village_advisor(NationNum nation);
/* opencol's key for it, Shift+F9: 1 when key is it and opencol offers it */
int village_advisor_key(int16_t key);

/* the sidebar's lines for village v, as the view nation's note has them, from y; returns the y
 * below them (y itself when nothing is drawn) */
int16_t village_notes_draw(VillageNum v, int16_t x, int16_t y);
/* opencol's switch (settings.cpp) */
void village_notes_show(int on);
int village_notes_shown(void);

/* the saved record (tables.cpp's OpenCol part, record 7): its length (0: no notes), its bytes
 * into out, and read back (a record this build cannot read is skipped) */
uint32_t village_notes_size(void);
void village_notes_put(uint8_t *out);
void village_notes_load(const uint8_t *p, uint32_t len);

#ifdef __cplusplus
}
#endif
#endif

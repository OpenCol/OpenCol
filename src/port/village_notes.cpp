/* village_notes.cpp -- what each European nation was told at a native village (village_notes.h,
 * docs/proposals/village-notes.md). */
#define MSC_IMPL /* the native C library, not the game's */
#include <string.h>
#include <stdio.h>
#include <vector>
#include "port.h"
#include "debug_env.h"
#include "village_notes.h"
#include "i18n.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "ui/ui.h"
#include "view/view.h"
#include "game/jobs.h"
#include "game/settle.h"
#include "game/icons.h"
#include "canvas.h"

namespace {

/* how the nation heard it (Note.how) */
enum { HEARD_CHIEF = 1, HEARD_LEARN = 2, HEARD_TRADE = 4 };

/* one nation's note at one village. -1: not told */
struct Note {
    uint8_t nation, x, y, tribe;
    int16_t year; /* when it was last told anything there */
    uint8_t season;
    int8_t skill;    /* the expert it teaches (JOB_*) */
    int8_t wants[3]; /* the goods it wants, the most first (GOODS_*) */
    uint8_t how;     /* HEARD_* */
    int8_t sells[3]; /* the goods it sells, the most first (GOODS_*) */
    int16_t first;   /* the year it was first told anything there */
};
enum { ROW = 17, ROW_SELLS = 15, ROW_V1 = 12, RECORD_VERSION = 1 };

std::vector<Note> s_notes;
int8_t s_prices[16]; /* village_prices' order, the dearest last; s_prices_set: since the last copy */
bool s_prices_set;
int s_shown = -1; /* -1: not set by opencol, the environment decides */

/* the view nation's (or nation's) note at x, y, of tribe; nullptr when none */
Note *find(int nation, int x, int y, int tribe)
{
    for (Note &n : s_notes)
        if (n.nation == nation && n.x == x && n.y == y && n.tribe == tribe)
            return &n;
    return nullptr;
}

/* the note of the current village for nation, made when there is none, its date now */
Note *here(int16_t nation)
{
    if (nation < 0 || nation >= NATION_EUROPEAN_COUNT)
        return nullptr;
    const Settlement &s = *g_cur_settlement_rec;
    Note *n = find(nation, s.x, s.y, s.owner);
    if (!n) {
        Note fresh = {(uint8_t)nation, s.x, s.y,          s.owner,    0, 0, -1,
                      {-1, -1, -1},    0,   {-1, -1, -1}, g_game.year};
        s_notes.push_back(fresh);
        n = &s_notes.back();
    }
    n->year = g_game.year;
    n->season = (uint8_t)g_game.season;
    return n;
}

void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

/* text in the sidebar's font at x, y: its right edge */
int16_t text(const char *s, int16_t x, int16_t y)
{
    char buf[160];
    snprintf(buf, sizeof buf, "%s", s);
    return draw_string_plain(buf, x, y);
}

int16_t width(const char *s)
{
    char buf[160];
    snprintf(buf, sizeof buf, "%s", s);
    return text_width(0, g_font__far_void, buf);
}

/* a game string, in a native buffer */
void game_text(char *out, size_t size, int16_t id)
{
    snprintf(out, size, "%s", (const char *)strings(id));
}

/* the three goods the village sells, from village_prices' order: choose_goods' choice, which
 * passes over muskets, food, tools and trade goods (natives.cpp, BUYWHICH) */
static bool sells(int8_t out[3])
{
    if (!s_prices_set)
        return false;
    int nd = 0;
    for (int ib = 0; nd < 3 && ib < 16; ib++) {
        int8_t goods = s_prices[15 - ib];
        if (goods == GOODS_MUSKETS || goods == GOODS_FOOD || goods == GOODS_TOOLS
            || goods == GOODS_TRADE_GOODS)
            continue;
        out[nd++] = goods;
    }
    for (; nd < 3; nd++)
        out[nd] = -1;
    return true;
}

extern "C" void village_note_prices(const char *order)
{
    for (int k = 0; k < 16; k++)
        s_prices[k] = (int8_t)order[k];
    s_prices_set = true;
}

extern "C" void village_note_sells(NationNum nation)
{
    if (Note *n = here(nation.v))
        if (sells(n->sells))
            n->how |= HEARD_TRADE;
}

extern "C" void village_note_chief(NationNum nation, JobNum skill, GoodsNum want0, GoodsNum want1,
                                   GoodsNum want2)
{
    if (Note *n = here(nation.v)) {
        sells(n->sells);
        n->skill = (int8_t)skill.v;
        n->wants[0] = (int8_t)want0.v;
        n->wants[1] = (int8_t)want1.v;
        n->wants[2] = (int8_t)want2.v;
        n->how |= HEARD_CHIEF;
    }
}

extern "C" void village_note_skill(NationNum nation, JobNum skill)
{
    if (Note *n = here(nation.v)) {
        n->skill = (int8_t)skill.v;
        n->how |= HEARD_LEARN;
    }
}

extern "C" void village_note_wants(NationNum nation, GoodsNum want0, GoodsNum want1, GoodsNum want2)
{
    if (Note *n = here(nation.v)) {
        n->wants[0] = (int8_t)want0.v;
        n->wants[1] = (int8_t)want1.v;
        n->wants[2] = (int8_t)want2.v;
        n->how |= HEARD_TRADE;
    }
}

extern "C" int village_note_view(NationNum nation, VillageNum v, VillageNoteView *out)
{
    const Settlement *s = &g_settlements[v.v];
    const Note *n = find(nation.v, s->x, s->y, s->owner);
    if (!n)
        return 0;
    out->first_year = n->first;
    out->year = n->year;
    out->scouted = (n->how & HEARD_CHIEF) != 0;
    out->skill = n->skill;
    memcpy(out->sells, n->sells, 3);
    memcpy(out->wants, n->wants, 3);
    return 1;
}

extern "C" int village_refuses(VillageNum v, GoodsNum goods)
{
    const Settlement *s = &g_settlements[v.v]; /* (a pointer: g++-13 takes the row for a temporary) */
    if (goods.v < 0)
        return s->refused == -2;
    return goods.v == s->sold || goods.v == s->bought || goods.v == s->refused;
}

extern "C" void village_notes_clear(void)
{
    s_notes.clear();
    s_prices_set = false;
}

extern "C" void village_notes_show(int on)
{
    s_shown = on != 0;
}

extern "C" int village_notes_shown(void)
{
    return s_shown >= 0 ? s_shown : debug_env_on(ENV_OPENCOL_VILLAGE_NOTES);
}

/* the expert's name, one of them: the game names experts in the plural (NAMES.TXT: "Master Sugar
 * Planters", "Expert Fishermen", "Jesuit Missionaries", but "Master Distiller") */
void expert_name(char *out, size_t size, int16_t job)
{
    game_text(out, size, g_spec_recs[job].expert);
    size_t n = strlen(out);
    if (n > 3 && !strcmp(out + n - 3, "men"))
        out[n - 2] = 'a';
    else if (n > 3 && !strcmp(out + n - 3, "ies") && n + 1 <= size)
        strcpy(out + n - 3, "y");
    else if (n > 1 && out[n - 1] == 's')
        out[n - 1] = 0;
}

/* s at x, y, broken between words to fit w: the y below it */
int16_t wrapped(const char *s, int16_t x, int16_t y, int16_t w, int16_t lh)
{
    char line[80] = "";
    char word[80];
    while (*s) {
        size_t k = strcspn(s, " ");
        snprintf(word, sizeof word, "%.*s", (int)k, s);
        s += k + (s[k] == ' ');
        char longer[160];
        snprintf(longer, sizeof longer, "%s%s%s", line, *line ? " " : "", word);
        if (*line && width(longer) > w) {
            text(line, x, y);
            y = (int16_t)(y + lh);
            snprintf(line, sizeof line, "%s", word);
        } else
            snprintf(line, sizeof line, "%.*s", (int)sizeof line - 1, longer);
    }
    if (*line) {
        text(line, x, y);
        y = (int16_t)(y + lh);
    }
    return y;
}

/* a small arrow, 7 x 5, in the text's colour, its middle at y */
void arrow(int16_t x, int16_t y)
{
    char ink = (char)g_colour_table[0];
    fill_rect(x, y, 5, g_screen_port, 1, ink);
    for (int16_t k = 0; k < 3; k++)
        fill_rect((int16_t)(x + 4 + k), (int16_t)(y - 2 + k), 1, g_screen_port, (int16_t)(5 - 2 * k), ink);
}

int count(const int8_t goods[3])
{
    int n = 0;
    for (int k = 0; k < 3; k++)
        n += goods[k] >= 0;
    return n;
}

/* "Sells" or "Wants" and the goods: a row a good with its name (rows), else their icons in one row.
 * The first wanted is the chief's "badly needed" good. A good village v would refuse now is drawn
 * faded, as the cargo shows a load under 100: a wanted good it would not take, or (sells) every
 * good while it sells nothing (village_refuses) */
int16_t goods_list(const char *label, const int8_t goods[3], int16_t x, int16_t y, bool rows, VillageNum v,
                   bool wants)
{
    if (!count(goods))
        return y;
    char line[80];
    int16_t gh = (int16_t)(g_icons->icon[23].h + 1);
    int16_t xt = (int16_t)(text(label, x, y + (gh - g_font->height) / 2) + 3);
    xt = (int16_t)(x + 25 > xt ? x + 25 : xt); /* both lists' goods in one column */
    for (int k = 0; k < 3; k++) {
        if (goods[k] < 0)
            continue;
        bool grey = village_refuses(v, goods_num(wants ? goods[k] : -1)) != 0;
        int16_t icon = (int16_t)((grey ? ICON_GOODS_PART : ICON_GOODS) + goods[k]);
        draw_icon(icon, (IconSheet__v2 *)(g_icons), &g_screen_port, xt, y);
        if (rows) {
            game_text(line, sizeof line, g_goods_name_word[goods[k]]);
            text(line, (int16_t)(xt + g_icons->icon[icon].w + 2), y + (gh - g_font->height) / 2);
            y = (int16_t)(y + gh);
        } else
            xt = (int16_t)(xt + g_icons->icon[icon].w + 1);
    }
    return rows ? y : (int16_t)(y + gh);
}

} // namespace

/* The lines, under the village's own (status_redraw):
 *     Scouted 1612                     (Visited: a colonist or a trader was told, not the chief)
 *     Teaches [colonist]->[expert]
 *     Master Sugar Planter             (wrapped; "Has taught": a village teaches once, a capital always)
 *     Sells [furs] Furs                (the chief's greeting or a trade: what it sells,
 *           [coats] Coats               a row a good when the sidebar has the room,
 *           [cotton] Cotton             else the three icons in one row)
 *     Wants [rum] Rum
 *           [cloth] Cloth
 *           [horses] Horses
 * Only what this nation was told; nothing when it was told nothing. */
extern "C" int16_t village_notes_draw(VillageNum v, int16_t x, int16_t y)
{
    if (!village_notes_shown())
        return y;
    const Settlement *s = &g_settlements[v.v];
    const Note *n = find(g_game.view_nation, s->x, s->y, s->owner);
    if (!n)
        return y;
    const int16_t W = 78; /* the sidebar's width (status_redraw: x0 = 242 of 320) */
    int16_t lh = (int16_t)(g_font->height + 1);
    char line[80];
    trf(line, sizeof line, n->how & HEARD_CHIEF ? "village.scouted" : "village.visited", n->year);
    text(line, x, y);
    y = (int16_t)(y + lh + 1);
    if (n->skill >= 0) {
        int16_t colonist = ColonistIcon(JOB_COLONIST), expert = ColonistIcon(n->skill);
        int16_t h =
            (int16_t)(g_icons->icon[expert].h > g_icons->icon[colonist].h ? g_icons->icon[expert].h
                                                                          : g_icons->icon[colonist].h);
        int16_t mid = (int16_t)(y + h / 2);
        int16_t xt = (int16_t)(text(tr("village.teaches"), x, mid - g_font->height / 2) + 2);
        draw_icon(colonist, (IconSheet__v2 *)(g_icons), &g_screen_port, xt, y);
        xt = (int16_t)(xt + g_icons->icon[colonist].w + 1);
        arrow(xt, mid);
        draw_icon(expert, (IconSheet__v2 *)(g_icons), &g_screen_port, (int16_t)(xt + 9), y);
        y = (int16_t)(y + h + 1);
        if ((s->flags & SETTLEMENT_TAUGHT) && !(s->flags & SETTLEMENT_CAPITAL))
            snprintf(line, sizeof line, "%s", tr("village.has_taught"));
        else
            expert_name(line, sizeof line, n->skill);
        y = wrapped(line, x, y, W, lh);
        y = (int16_t)(y + 1);
    }
    int many = count(n->sells) + count(n->wants);
    int16_t gh = (int16_t)(g_icons->icon[23].h + 1);
    bool rows = y + many * gh <= LAYOUT_B(184) - 10; /* room for a row a good, and "More" */
    y = goods_list(tr("village.sells"), n->sells, x, y, rows, v, false);
    y = goods_list(tr("village.wants"), n->wants, x, y, rows, v, true);
    return y;
}

/* ---------------------------------------------------------------- the saved record */

extern "C" uint32_t village_notes_size(void)
{
    return s_notes.empty() ? 0 : 6 + (uint32_t)s_notes.size() * ROW;
}

/* version u16, rows u16, row size u16, then the rows: nation, x, y, tribe (u8), year (i16),
 * season (u8), skill (i8), wants (3 x i8), how (u8), sells (3 x i8), first year (i16); a reader
 * takes the fields its row size holds (12: no sells, 15: no first year, taken as the year) */
extern "C" void village_notes_put(uint8_t *out)
{
    put16(out, RECORD_VERSION);
    put16(out + 2, (uint16_t)s_notes.size());
    put16(out + 4, ROW);
    uint8_t *p = out + 6;
    for (const Note &n : s_notes) {
        p[0] = n.nation;
        p[1] = n.x;
        p[2] = n.y;
        p[3] = n.tribe;
        put16(p + 4, (uint16_t)n.year);
        p[6] = n.season;
        p[7] = (uint8_t)n.skill;
        memcpy(p + 8, n.wants, 3);
        p[11] = n.how;
        memcpy(p + 12, n.sells, 3);
        put16(p + 15, (uint16_t)n.first);
        p += ROW;
    }
}

extern "C" void village_notes_load(const uint8_t *p, uint32_t len)
{
    s_notes.clear();
    if (len < 6 || get16(p) != RECORD_VERSION)
        return;
    uint16_t rows = get16(p + 2), size = get16(p + 4);
    if (size < ROW_V1 || 6 + (uint32_t)rows * size > len)
        return;
    for (uint16_t r = 0; r < rows; r++) {
        const uint8_t *q = p + 6 + (uint32_t)r * size;
        Note n = {q[0],
                  q[1],
                  q[2],
                  q[3],
                  (int16_t)get16(q + 4),
                  q[6],
                  (int8_t)q[7],
                  {(int8_t)q[8], (int8_t)q[9], (int8_t)q[10]},
                  q[11],
                  {-1, -1, -1},
                  (int16_t)get16(q + 4)};
        if (size >= ROW_SELLS)
            memcpy(n.sells, q + 12, 3);
        if (size >= ROW)
            n.first = (int16_t)get16(q + 15);
        if (n.nation < NATION_EUROPEAN_COUNT)
            s_notes.push_back(n);
    }
}

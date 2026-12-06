/* village_advisor.cpp -- the Village Adviser: every native village the nation knows (its square
 * explored, as the sidebar's own test), a row each: the village as the map draws it (TeepeeDraw:
 * its level, the capital's mark, the alarm toward the nation, a mission's cross), the tribe and the
 * settlement's level; what its note says (village_notes.h): the expert it teaches, the three goods
 * it sells and the three it wants (faded: refused for now); the tribe's mood toward the nation and
 * the nation's nearest colony. The scouted first (their goods known), then the visited (the skill
 * only), then the rest, each nearest first; or by tribe, or by the nearest colony. A click on a row
 * (or Return on the chosen one) closes the adviser on that village: the map in view mode, its
 * cursor on the village (human_input.cpp, REPORTS > Village Adviser, Shift+F9). The rows scroll
 * (scroll_list.h): the wheel, the bar, the keys. opencol only.
 *
 * It calls no rule function and draws no random number; the page is a pure draw (draw_check.h), so
 * what TeepeeDraw updates (it clamps the anger it shows) is given back. It is drawn as the
 * original's reports are, on REPORT1's picture (the Indian Adviser's), at 320 x 200. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include "port.h"
#include "canvas.h"
#include "village_notes.h"
#include "scroll_list.h"
#include "i18n.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "map/map.h"
#include "natives/natives.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "view/view.h"
#include "game/jobs.h"
#include "game/settle.h"
#include "game/icons.h"

namespace {

enum { KEY_SHIFT_F9 = 0x15c, KEY_RETURN = 13, KEY_ESC = 27 };
/* the scouted first (what they sell and want is known), then the visited (the skill only), then the
 * rest, each nearest first; by tribe; by the nearest colony */
enum { SORT_SCOUTED, SORT_TRIBE, SORT_NEAREST };

/* the page's layout, at 320 x 200: the rows scroll (scroll_list.h), the bar at their right */
enum { TOP = 27, ROW_H = 17, ROWS = 9, BOTTOM = TOP + ROWS * ROW_H };
enum {
    X_PICTURE =
        7, /* the village as the map draws it (TeepeeDraw): a square, a city up to 4 wider each side */
    X_NAME = 30,
    X_TEACH = 74,
    X_SELLS = 100,
    X_WANTS = 147,
    X_MOOD = 193,
    X_NEAR = 219
};
const int SLOT = 15; /* a goods icon's room */

struct Row {
    int16_t v;
    int16_t nearest; /* the nation's nearest colony, -1 none */
    int16_t dist;    /* to it, in squares (diagonals count one) */
    bool noted;
    VillageNoteView note;
};

int16_t s_nation;

void text_at(const char *s, int x, int y, int colour)
{
    char buf[80];
    snprintf(buf, sizeof buf, "%s", s);
    draw_string(buf, (int16_t)x, (int16_t)y, (int16_t)colour);
}

int width(const char *s)
{
    char buf[80];
    snprintf(buf, sizeof buf, "%s", s);
    return text_width(0, g_font__far_void, buf);
}

/* s cut to fit w pixels */
void fit(char *s, int w)
{
    while (*s && width(s) > w)
        s[strlen(s) - 1] = 0;
}

void game_word(char *out, size_t size, int16_t id)
{
    snprintf(out, size, "%s", (const char *)strings(id));
}

void icon(int16_t i, int x, int y)
{
    draw_icon(i, (IconSheet__v2 *)(g_icons), &g_screen_port, (int16_t)x, (int16_t)y);
}

bool known(int16_t v)
{
    const Settlement *s = &g_settlements[v];
    return s_nation >= NATION_EUROPEAN_COUNT || g_game.reveal_all != 0
        || (site_get(s->x, s->y) & (0x10 << s_nation));
}

std::vector<Row> rows_of(int sort)
{
    std::vector<Row> rows;
    for (int16_t v = 0; v < g_game.settlement_count; v++) {
        if (!known(v))
            continue;
        Row r = {v, -1, 0, false, {}};
        const Settlement *s = &g_settlements[v];
        for (int16_t c = 0; c < g_game.colony_count; c++) {
            if (g_colonies[c].nation != (uint8_t)s_nation)
                continue;
            int dx = g_colonies[c].x - s->x, dy = g_colonies[c].y - s->y;
            int d = max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);
            if (r.nearest < 0 || d < r.dist)
                r.nearest = c, r.dist = (int16_t)d;
        }
        r.noted = village_note_view(nation_num(s_nation), village_num(v), &r.note) != 0;
        rows.push_back(r);
    }
    auto far = [](const Row &r) { return r.nearest < 0 ? 9999 : r.dist; };
    auto rank = [](const Row &r) { /* 0 scouted: its goods known; 1 the skill only; 2 nothing */
                                   return !r.noted ? 2 : r.note.sells[0] >= 0 || r.note.wants[0] >= 0 ? 0 : 1;
    };
    std::stable_sort(rows.begin(), rows.end(), [&](const Row &a, const Row &b) {
        const Settlement *sa = &g_settlements[a.v], *sb = &g_settlements[b.v];
        if (sort == SORT_TRIBE && sa->owner != sb->owner)
            return sa->owner < sb->owner;
        if (sort == SORT_SCOUTED && rank(a) != rank(b))
            return rank(a) < rank(b);
        return far(a) < far(b);
    });
    return rows;
}

/* three goods, those village v would refuse now faded (as goods_list); *greyed set when one is */
void draw_goods(const int8_t goods[3], int x, int y, int16_t v, bool wants, bool *greyed)
{
    for (int k = 0; k < 3; k++)
        if (goods[k] >= 0) {
            bool grey = village_refuses(village_num(v), goods_num(wants ? goods[k] : -1)) != 0;
            *greyed |= grey;
            icon((int16_t)((grey ? ICON_GOODS_PART : ICON_GOODS) + goods[k]), x + k * SLOT, y);
        }
}

void draw_row(const Row &r, int y, bool chosen, int right, bool *greyed)
{
    const Settlement *s = &g_settlements[r.v];
    int16_t tribe = s->owner - 4;
    int lh = g_font->height + 1;
    if (chosen)
        frame_rect(1, (int16_t)(y - 1), (int16_t)(right - 1), g_screen_port, (int16_t)(y + ROW_H - 2), 119);
    char buf[80];
    /* the village as the map draws it: its level, the capital's mark, the alarm toward the nation
     * and a mission's cross (TeepeeDraw; its anger clamp is given back with the page's pure draw) */
    TeepeeDraw(r.v, X_PICTURE, (int16_t)y, g_screen_port, 100);
    /* the tribe, and the settlement's level ("Capital" for one) */
    int16_t level = (s->flags & SETTLEMENT_CAPITAL) ? 4 : g_tribes[tribe].level;
    uint8_t colour = g_tribe_colour[tribe];
    game_word(buf, sizeof buf, g_tribe[tribe].adjective);
    fit(buf, X_TEACH - X_NAME - 2);
    text_at(buf, X_NAME + 1, y, 0); /* the Indian Adviser's shadow */
    text_at(buf, X_NAME, y + 1, 0);
    text_at(buf, X_NAME + 1, y + 1, 0);
    text_at(buf, X_NAME, y, colour);
    game_word(buf, sizeof buf, g_level[level].settlement);
    fit(buf, X_TEACH - X_NAME - 2);
    text_at(buf, X_NAME, y + lh, 0);
    /* what the note says */
    if (r.noted) {
        if (r.note.skill >= 0) {
            icon(ColonistIcon(r.note.skill), X_TEACH, y);
            if ((s->flags & SETTLEMENT_TAUGHT) && !(s->flags & SETTLEMENT_CAPITAL))
                text_at("x", X_TEACH + 10, y + lh, 0); /* taught already: a village teaches once */
        }
        draw_goods(r.note.sells, X_SELLS, y, r.v, false, greyed);
        draw_goods(r.note.wants, X_WANTS, y, r.v, true, greyed);
    }
    /* the tribe's mood toward the nation: the Indian Adviser's faces */
    int16_t mood = piss_factor(g_tribes[tribe].anger[s_nation]);
    icon((int16_t)(mood + 114), X_MOOD, y);
    /* the nearest colony */
    if (r.nearest >= 0) {
        snprintf(buf, sizeof buf, "%s", (const char *)g_colonies[r.nearest].name);
        fit(buf, right - 1 - X_NEAR);
        text_at(buf, X_NEAR, y, 0);
        trf_n(buf, sizeof buf, "advisor.squares", r.dist, r.dist);
        text_at(buf, X_NEAR, y + lh, 0);
    }
}

/* whether any row has a faded good: the bottom line then says what faded means */
bool any_greyed(const std::vector<Row> &rows)
{
    for (const Row &r : rows) {
        if (!r.noted)
            continue;
        for (int k = 0; k < 3; k++)
            if ((r.note.sells[k] >= 0 && village_refuses(village_num(r.v), goods_num(-1)))
                || (r.note.wants[k] >= 0 && village_refuses(village_num(r.v), goods_num(r.note.wants[k]))))
                return true;
    }
    return false;
}

/* the page without its rows: the picture, the title, the column labels (the sort's lit), the
 * bottom line and OK; kept for the rows to scroll over (scroll_list_keep) */
void draw_page(const std::vector<Row> &rows, ScrollList *list, int sort)
{
    PURE_DRAW("village_advisor"); /* the page changes nothing of the game (draw_check.h) */
    report_load_picture(1);
    char title[80];
    snprintf(title, sizeof title, "%s", tr("advisor.title"));
    draw_centered(title, 0, 320, 5, 144);
    const struct {
        const char *label;
        int x, sort;
    } heads[] = {{tr("advisor.village"), X_NAME, SORT_TRIBE},
                 {tr("advisor.teach"), X_TEACH, SORT_SCOUTED},
                 {tr("advisor.sells"), X_SELLS, SORT_SCOUTED},
                 {tr("advisor.wants"), X_WANTS, SORT_SCOUTED},
                 {tr("advisor.mood"), X_MOOD, -1},
                 {tr("advisor.nearest"), X_NEAR, SORT_NEAREST}};
    for (const auto &h : heads)
        text_at(h.label, h.x, 17, h.sort == sort ? 144 : 0);
    char buf[80];
    int scouted = 0;
    for (const Row &r : rows)
        scouted += r.noted;
    trf(buf, sizeof buf, "advisor.summary", (int)rows.size(), scouted);
    int right = 6 + width(buf);
    text_at(buf, 6, 186, 0);
    if (any_greyed(rows)) { /* the faded goods' meaning, where the line has the room before OK */
        char hint[80];
        snprintf(hint, sizeof hint, "%s", tr("advisor.grey_hint"));
        if (right + 8 + width(hint) < 284)
            text_at(hint, right + 8, 186, 0);
    }
    if (rows.empty())
        text_at(tr("advisor.none_known"), 6, TOP + 4, 0);
    report_ok_button(-2, -1);
    scroll_list_keep(list);
}

struct Shown {
    const std::vector<Row> *rows;
    const ScrollList *list;
};

void row_at_y(int i, int y, void *ctx)
{
    const Shown *sh = (const Shown *)ctx;
    bool greyed = false;
    draw_row((*sh->rows)[(size_t)i], y, i == sh->list->chosen, sh->list->x + scroll_list_text_w(sh->list),
             &greyed);
}

/* the rows that show, where the view is, over the kept page */
void draw_rows(const std::vector<Row> &rows, const ScrollList &list)
{
    PURE_DRAW("village_advisor_rows"); /* (TeepeeDraw's anger clamp given back) */
    Shown sh = {&rows, &list};
    scroll_list_draw(&list, row_at_y, &sh);
    screen_update(0, 0, 0, 0, 320, 200);
}

} // namespace

extern "C" int village_advisor_key(int16_t key)
{
    return settings_offered() && key == KEY_SHIFT_F9;
}

extern "C" VillageNum village_advisor(NationNum nation)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    s_nation = nation.v;
    int sort = SORT_SCOUTED;
    std::vector<Row> rows = rows_of(sort);
    ScrollList list;
    scroll_list_init(&list, (int)rows.size(), ROWS, 1, TOP, 318, ROW_H);
    int16_t result = -1;
    draw_page(rows, &list, sort);
    bool redraw = true;
    input_reset();
    backend_wheel_amount(); /* a turn of the wheel before the page opened is not the list's */
    for (;;) {
        if (redraw)
            draw_rows(rows, list);
        redraw = false;
        check_music();
        poll_input(0);
        int16_t key = key_ready() ? key_get() : 0;
        int n = (int)rows.size();
        if (key == KEY_ESC)
            break;
        if (key == KEY_RETURN) {
            if (n)
                result = rows[(size_t)list.chosen].v;
            break;
        }
        int did = scroll_list_input(&list, key);
        redraw |= (did & SCROLL_MOVED) != 0;
        int resort = -1;
        if (key == 't' || key == 'T' || key == 's' || key == 'S' || key == 'n' || key == 'N')
            resort = (key | 0x20) == 't' ? SORT_TRIBE : (key | 0x20) == 's' ? SORT_SCOUTED : SORT_NEAREST;
        if (g_mouse_clicked && !(did & SCROLL_MOUSE)) {
            int16_t mx = g_mouse_x, my = g_mouse_y;
            input_reset();
            if (mx >= 286 && my >= 184) /* OK */
                break;
            if (my >= 15 && my < TOP - 1) { /* a column's label: sort by it */
                resort = mx >= X_NEAR ? SORT_NEAREST
                    : mx >= X_MOOD    ? -1
                    : mx >= X_TEACH   ? SORT_SCOUTED
                                      : SORT_TRIBE;
                if (resort == sort)
                    resort = -1;
            } else {
                int i = scroll_list_row_at(&list, mx, my);
                if (i >= 0) {
                    result = rows[(size_t)i].v;
                    break;
                }
            }
        }
        if (resort >= 0) {
            sort = resort;
            rows = rows_of(sort);
            scroll_list_set_count(&list, (int)rows.size());
            draw_page(rows, &list, sort);
            redraw = true;
        }
        if (!scroll_list_moving(&list))
            sync_frame(0, 1);
    }
    flush_keys();
    return village_num(result);
}

/* turn_report.cpp -- the Turn Report (turn_report.h): the colonies' turn messages a line each on
 * one page, by colony, the worst first. Each line is the message's short form (opencol.pot's
 * turn.key), coloured by what it costs: red people (starving, a colony lost), orange production
 * (a shortage, waste, tools missing), yellow a note, green good news. Under the list the chosen
 * line's whole message, as the popup said it; the pointer over a line chooses it. A click on a
 * line (or Return on the chosen one) opens its colony, on the panel Zoom to Colony would have
 * opened; closing the colony comes back to the page, its lines marked seen (grey). The lines
 * scroll (scroll_list.h): the wheel, the bar, Up/Down, PgUp/PgDn, Home/End. Esc or OK closes the
 * page. opencol only.
 *
 * The messages are kept from possible_popup (colony.cpp): the popup is built as the original
 * builds it (its text, the colony's name and numbers filled in), read, and freed unshown. The
 * page calls no rule function and draws no random number; it is a pure draw (draw_check.h). It is
 * drawn as the original's reports are, on REPORT5's picture (the Economic Adviser's), 320 x 200. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include "port.h"
#include "canvas.h"
#include "debug_env.h"
#include "turn_report.h"
#include "scroll_list.h"
#include "i18n.h"
#include "colony/colony.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "view/view.h"
#include "game/goods.h"
#include "game/icons.h"

namespace {

enum { KEY_SHIFT_F10 = 0x15d, KEY_RETURN = 13, KEY_ESC = 27 };

/* what a message costs: its line's colour, and the order on the page */
enum { GOOD, NOTE, PRODUCTION, PEOPLE };
const uint8_t k_colour[] = {2, 14, 13, 12}; /* green, yellow, orange, red (VICEROY.PAL 0-15) */

/* the arguments a short form takes, in its order: the popup's %STRING1, %NUMBER0, %NUMBER1 */
enum { A_NONE, A_N0, A_S1, A_S1_N0_N1, A_N0_S1 };

/* every message possible_popup is given in a colony's turn: its key (GAME.TXT's, as the caller
 * built it: SPOIL3 is SPOIL1 with two warehouses), what it costs, its goods (-1 none, -2 the
 * popup's %STRING1 names them), the short form and its arguments */
const struct Kind {
    const char *key;
    const char *line; /* the short form's key (opencol.pot) */
    uint8_t cost;
    int8_t goods;
    uint8_t args;
} k_kinds[] = {
    {"VANISH", "turn.vanish", PEOPLE, GOODS_FOOD, A_NONE},
    {"STARVE1", "turn.starve1", PEOPLE, GOODS_FOOD, A_NONE},
    {"STARVE2", "turn.starve2", PEOPLE, GOODS_FOOD, A_NONE},
    {"FOOD1", "turn.food1", PEOPLE, GOODS_FOOD, A_NONE},
    {"FOOD2", "turn.food2", PEOPLE, GOODS_FOOD, A_NONE},
    {"FOODLOW", "turn.foodlow", PRODUCTION, GOODS_FOOD, A_N0},
    {"LUMBER", "turn.lumber", PRODUCTION, GOODS_LUMBER, A_NONE},
    {"COTTON", "turn.cotton", PRODUCTION, GOODS_COTTON, A_NONE},
    {"TOBACCO", "turn.tobacco", PRODUCTION, GOODS_TOBACCO, A_NONE},
    {"CANESUGAR", "turn.canesugar", PRODUCTION, GOODS_SUGAR, A_NONE},
    {"FURS", "turn.furs", PRODUCTION, GOODS_FURS, A_NONE},
    {"ORE", "turn.ore", PRODUCTION, GOODS_ORE, A_NONE},
    {"TOOLS", "turn.tools", PRODUCTION, GOODS_TOOLS, A_NONE},
    {"NEEDTOOLS", "turn.needtools", PRODUCTION, GOODS_TOOLS, A_S1_N0_N1},
    {"NEEDTOOLS0", "turn.needtools0", PRODUCTION, GOODS_TOOLS, A_S1_N0_N1},
    {"SPOIL1", "turn.spoil1", PRODUCTION, -2, A_N0_S1},
    {"SPOIL3", "turn.spoil3", PRODUCTION, -2, A_N0_S1},
    {"SPOIL2", "turn.spoil2", PRODUCTION, -1, A_NONE},
    {"SPOIL4", "turn.spoil4", PRODUCTION, -1, A_NONE},
    {"INEFFICIENT", "turn.inefficient", PRODUCTION, -1, A_N0},
    {"CARGOREADY1", "turn.cargoready1", NOTE, -2, A_S1_N0_N1},
    {"CARGOREADY2", "turn.cargoready2", NOTE, -2, A_S1_N0_N1},
    {"ALREADYHAVE", "turn.alreadyhave", NOTE, -1, A_S1},
    {"NOMOREWAREHOUSE", "turn.nomorewarehouse", NOTE, -1, A_NONE},
    {"NOMOREWAGONS", "turn.nomorewagons", NOTE, -1, A_N0},
    {"TRAINFAIL", "turn.trainfail", NOTE, -1, A_NONE},
    {"SONSDOWN", "turn.sonsdown", NOTE, -1, A_N0},
    {"TORYMINORITY", "turn.toryminority", NOTE, -1, A_N0},
    {"TORYMAJORITY", "turn.torymajority", NOTE, -1, A_N0},
    {"DEPLETION", "turn.depletion", NOTE, GOODS_ORE, A_NONE},
    {"CARGOREADY0", "turn.cargoready0", GOOD, -2, A_S1},
    {"BUILT", "turn.built", GOOD, -1, A_S1},
    {"NEWCOLONIST", "turn.newcolonist", GOOD, GOODS_FOOD, A_NONE},
    {"TRAINPROFESSION", "turn.trainprofession", GOOD, -1, A_S1},
    {"TRAINCRIMINAL", "turn.traincriminal", GOOD, -1, A_NONE},
    {"TRAININDENTURED", "turn.trainindentured", GOOD, -1, A_NONE},
    {"SONSUP", "turn.sonsup", GOOD, -1, A_N0},
    {"REBELMAJORITY", "turn.rebelmajority", GOOD, -1, A_N0},
    {"REBELUNANIMOUS", "turn.rebelunanimous", GOOD, -1, A_NONE},
    {"EFFICIENT", "turn.efficient", GOOD, -1, A_NONE},
};

struct Entry {
    std::string key;    /* GAME.TXT's */
    std::string colony; /* its name, as the popup said it */
    int16_t x, y;       /* the colony's square */
    int16_t remember;   /* the colony screen's panel Zoom to Colony opens, -1 none */
    uint8_t cost;
    int8_t goods;
    std::string line; /* the short form */
    std::string text; /* the popup's whole text */
    bool seen;        /* its colony opened from the page */
};

int s_shown = -1; /* opencol's switch; -1: the tests' (OPENCOL_TURN_REPORT) */
bool s_collecting;
int16_t s_nation = -1;        /* whose report */
int16_t s_year, s_season;     /* of which turn */
std::vector<Entry> s_entries; /* in the order the colonies said them */

/* the page's layout, at 320 x 200: the lines scroll in [LIST_TOP, BOTTOM - 2), a line's box from
 * 3 above its text (its goods icon's top) */
enum { TOP = 26, ROW_H = 10, ROWS = 12, BOTTOM = TOP + ROWS * ROW_H, TEXT_Y = BOTTOM + 3, TEXT_LINES = 4 };
enum { LIST_TOP = TOP - 3, TEXT_DY = TOP - LIST_TOP };
enum { X_MARK = 5, X_COLONY = 12, X_ICON = 78, X_LINE = 96, RIGHT = 314 };

const Kind *kind_of(const std::string &key)
{
    for (const Kind &k : k_kinds)
        if (key == k.key)
            return &k;
    return nullptr;
}

/* the game's text without its markup (the popup's highlight braces, the hotkey tilde) */
std::string plain(const char *s)
{
    std::string out;
    for (; *s; s++)
        if (*s != '{' && *s != '}' && *s != '~')
            out += *s;
    return out;
}

/* the game draws a string through an 80-byte buffer on its stack (draw_text's): a longer one
 * overwrites its callers' locals. So every string drawn here is cut to 79 */
enum { DRAWN_MAX = 79 };

void text_at(const std::string &s, int x, int y, int colour)
{
    char buf[DRAWN_MAX + 1];
    snprintf(buf, sizeof buf, "%s", s.c_str());
    draw_string(buf, (int16_t)x, (int16_t)y, (int16_t)colour);
}

int width(const std::string &s)
{
    char buf[160];
    snprintf(buf, sizeof buf, "%s", s.c_str());
    return text_width(0, g_font__far_void, buf);
}

/* s cut to fit w pixels, "..." where it was cut */
std::string fit(std::string s, int w)
{
    if (width(s) <= w)
        return s;
    while (!s.empty() && width(s + "...") > w)
        s.pop_back();
    return s + "...";
}

/* the goods named by the game's word s, -1 none */
int goods_named(const char *s)
{
    for (int g = 0; g < GOODS_COUNT; g++)
        if (!strcmp(s, (const char *)strings(g_goods_name_word[g])))
            return g;
    return -1;
}

/* the colony at (x, y) of the report's nation, -1 none (gone: starved out, abandoned, taken) */
int16_t colony_at(int16_t x, int16_t y)
{
    for (int16_t c = 0; c < g_game.colony_count; c++)
        if (g_colonies[c].x == x && g_colonies[c].y == y && g_colonies[c].nation == (uint8_t)s_nation)
            return c;
    return -1;
}

/* the page's lines: by colony, the colony with the worst message first; in a colony the worst
 * first; else in the order the colonies said them */
std::vector<int> order(void)
{
    std::vector<int> rows;
    for (int i = 0; i < (int)s_entries.size(); i++)
        rows.push_back(i);
    auto worst = [](const std::string &colony) {
        int w = 0;
        for (const Entry &e : s_entries)
            if (e.colony == colony)
                w = max(w, (int)e.cost);
        return w;
    };
    auto first = [](const std::string &colony) {
        for (int i = 0; i < (int)s_entries.size(); i++)
            if (s_entries[i].colony == colony)
                return i;
        return 0;
    };
    std::stable_sort(rows.begin(), rows.end(), [&](int a, int b) {
        const Entry &ea = s_entries[a], &eb = s_entries[b];
        if (ea.colony != eb.colony) {
            int wa = worst(ea.colony), wb = worst(eb.colony);
            return wa != wb ? wa > wb : first(ea.colony) < first(eb.colony);
        }
        return ea.cost > eb.cost;
    });
    return rows;
}

/* s's words in lines of w pixels, each at most DRAWN_MAX characters */
std::vector<std::string> wrap(const std::string &s, int w)
{
    std::vector<std::string> lines;
    std::string line, word;
    for (size_t i = 0; i <= s.size(); i++) {
        if (i < s.size() && s[i] != ' ') {
            word += s[i];
            continue;
        }
        if (word.empty())
            continue;
        std::string with = line.empty() ? word : line + " " + word;
        if (!line.empty() && (width(with) > w || with.size() > DRAWN_MAX)) {
            lines.push_back(line);
            line = word;
        } else
            line = with;
        word.clear();
    }
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

/* the page without its lines: the picture, the title and the turn, the rule above the message,
 * the bottom line and OK; kept for the lines to scroll over (scroll_list_keep) */
void draw_page(const std::vector<int> &rows, ScrollList *list)
{
    PURE_DRAW("turn_report"); /* the page changes nothing of the game (draw_check.h) */
    report_load_picture(5);

    char buf[DRAWN_MAX + 1]; /* (drawn: draw_text's limit) */
    snprintf(buf, sizeof buf, "%s", tr("turn.title"));

    draw_centered(buf, 0, 320, 5, 144);

    int colonies = 0;
    for (size_t i = 0; i < s_entries.size(); i++) {
        bool again = false;
        for (size_t j = 0; j < i; j++)
            again |= s_entries[j].colony == s_entries[i].colony;
        colonies += !again;
    }
    char season[40];
    snprintf(season, sizeof season, "%s", (const char *)strings(g_season_word[s_season & 1]));

    trf(buf, sizeof buf, "turn.subtitle", season, (int)s_year, (int)s_entries.size(), colonies);

    draw_centered(buf, 0, 320, g_font->height + 6, 145);

    if (rows.empty())
        text_at(tr("turn.none"), X_COLONY, TOP + 4, 0);
    else
        hline(2, RIGHT + 3, (int16_t)(TEXT_Y - 2), g_screen_port, 119);
    text_at(tr("turn.hint"), 6, 186, 0);
    report_ok_button(-2, -1);
    scroll_list_keep(list);
}

struct Shown {
    const std::vector<int> *rows;
    const ScrollList *list;
};

/* line i of the page, its box's top at box */
void line_at(int i, int box, void *ctx)
{
    const Shown *sh = (const Shown *)ctx;
    const std::vector<int> &rows = *sh->rows;
    const Entry &e = s_entries[(size_t)rows[(size_t)i]];
    int y = box + TEXT_DY, chosen = sh->list->chosen;
    int right = sh->list->x + scroll_list_text_w(sh->list) - 4; /* short of the bar */
    if (i == chosen)
        frame_rect(1, (int16_t)(y - 2), (int16_t)(right + 3), g_screen_port, (int16_t)(y + ROW_H - 3), 119);
    fill_rect(X_MARK, (int16_t)(y + 1), 4, g_screen_port, 5, (char)k_colour[e.cost]);
    /* the colony's name on its first line, a rule above it between two colonies */
    if (i == 0 || s_entries[(size_t)rows[(size_t)i - 1]].colony != e.colony) {
        if (i > 0 && i != chosen && i - 1 != chosen)
            hline(X_COLONY, (int16_t)right, (int16_t)(y - 2), g_screen_port, 119);
        text_at(fit(e.colony, X_ICON - X_COLONY - 3), X_COLONY, y, e.seen ? 8 : 0);
    }
    if (e.goods >= 0)
        draw_icon((int16_t)(ICON_GOODS + e.goods), (IconSheet__v2 *)(g_icons), &g_screen_port, X_ICON,
                  (int16_t)(y - 3));
    text_at(fit(e.line, right - X_LINE), X_LINE, y, e.seen ? 8 : 0);
}

/* the lines where the view is, over the kept page, and the chosen line's whole message below */
void draw_lines(const std::vector<int> &rows, const ScrollList &list)
{
    PURE_DRAW("turn_report_lines");
    Shown sh = {&rows, &list};
    scroll_list_draw(&list, line_at, &sh);
    if (!rows.empty()) { /* the chosen line's whole message, as the popup said it */
        int lh = g_font->height + 1;
        std::vector<std::string> lines =
            wrap(s_entries[(size_t)rows[(size_t)list.chosen]].text, RIGHT - X_COLONY);
        for (int k = 0; k < TEXT_LINES && k < (int)lines.size(); k++)
            text_at(k == TEXT_LINES - 1 && (int)lines.size() > TEXT_LINES
                        ? fit(lines[(size_t)k] + " ...", RIGHT - X_COLONY)
                        : lines[(size_t)k],
                    X_COLONY, TEXT_Y + k * lh, 0);
    }
    screen_update(0, 0, 0, 0, 320, 200);
}

/* the colony of entry e opened, on the panel its message would have opened; 0 when it is gone */
bool open_colony(const Entry &e)
{
    int16_t c = colony_at(e.x, e.y);
    if (c < 0)
        return false;
    if (e.remember >= 0)
        g_colony_mode = (uint8_t)e.remember;
    colony_show(c);
    for (Entry &o : s_entries)
        if (o.x == e.x && o.y == e.y)
            o.seen = true;
    return true;
}

} // namespace

extern "C" void turn_report_show(int on)
{
    s_shown = on != 0;
}

extern "C" int turn_report_shown(void)
{
    return s_shown >= 0 ? s_shown : debug_env_on(ENV_OPENCOL_TURN_REPORT);
}

extern "C" void turn_report_begin(NationNum num)
{
    int16_t nation = num.v;
    s_collecting = false;
    if (!turn_report_shown() || nation >= NATION_EUROPEAN_COUNT || !nation_is_human(nation))
        return;
    s_collecting = true;
    s_entries.clear();
    s_nation = nation;
    s_year = g_game.year;
    s_season = g_game.season;
}

extern "C" int turn_report_collecting(void)
{
    return s_collecting;
}

extern "C" void turn_report_add(const char *key, struct DosPopup *pop, int16_t remember, int16_t x, int16_t y)
{
    (void)x;
    (void)y;
    Entry e;
    e.key = key;
    e.colony = plain(g_cur_colony_rec->name);
    e.x = g_cur_colony_rec->x;
    e.y = g_cur_colony_rec->y;
    e.remember = remember;
    e.seen = false;
    /* the popup's text: its lines, each a piece of the paragraph the popup wrapped */
    for (DosLine *l = pop->lines; l; l = l->next) {
        std::string t = plain((const char *)l->text);
        if (t.empty())
            continue;
        if (!e.text.empty())
            e.text += ' ';
        e.text += t;
    }
    /* the short form, from the popup's arguments as the caller set them */
    const Kind *k = kind_of(e.key);
    std::string s1 = plain(g_name_slots[1]);
    int n0 = (int)g_text_args[0], n1 = (int)g_text_args[1];
    char line[160];
    if (!k) { /* a message this table lacks: its first sentence */
        e.cost = NOTE;
        e.goods = -1;
        size_t stop = e.text.find(". ");
        snprintf(line, sizeof line, "%s", e.text.substr(0, stop).c_str());
    } else {
        e.cost = k->cost;
        e.goods = k->goods == -2 ? (int8_t)goods_named(g_name_slots[1]) : k->goods;
        const char *id = k->line;
        switch (k->args) {
        case A_N0:
            trf(line, sizeof line, id, n0);
            break;
        case A_S1:
            trf(line, sizeof line, id, s1.c_str());
            break;
        case A_S1_N0_N1:
            trf(line, sizeof line, id, s1.c_str(), n0, n1);
            break;
        case A_N0_S1:
            trf(line, sizeof line, id, n0, s1.c_str());
            break;
        default:
            snprintf(line, sizeof line, "%s", tr(id));
        }
    }
    e.line = line;
    s_entries.push_back(e);
    /* what the popup's end would have left, had it been shown (as decisions.cpp's
     * popup_not_shown): no speaker and no help for the next popup, the text file it was built
     * from closed */
    g_popup_nation = g_popup_dude = g_popup_tribe = -1;
    g_popup_help = g_popup_over_europe = 0;
    g_dialog_help_used = 0;
    text_close();
}

extern "C" void turn_report_end(void)
{
    if (!s_collecting)
        return;
    s_collecting = false;
    if (s_entries.empty())
        return;
    turn_report_page(nation_num(s_nation));

    main_screen_redraw();
}

extern "C" int turn_report_key(int16_t key)
{
    return settings_offered() && key == KEY_SHIFT_F10;
}

extern "C" int16_t turn_report_page(NationNum num)
{
    int16_t nation = num.v;
    if (nation != s_nation) /* none kept for this nation (another's seat, or no turn yet) */
        s_entries.clear(), s_nation = nation, s_year = g_game.year, s_season = g_game.season;
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    std::vector<int> rows = order();
    ScrollList list;
    scroll_list_init(&list, (int)rows.size(), ROWS, 1, LIST_TOP, 318, ROW_H);
    draw_page(rows, &list);
    bool redraw = true;
    int16_t last_x = g_mouse_x, last_y = g_mouse_y; /* the pointer moved onto a line: it is chosen */
    input_reset();
    backend_wheel_amount(); /* a turn of the wheel before the page opened is not the list's */
    for (;;) {
        if (redraw)
            draw_lines(rows, list);
        redraw = false;
        check_music();
        poll_input(0);
        int16_t key = key_ready() ? key_get() : 0;
        int n = (int)rows.size();
        if (key == KEY_ESC)
            break;
        bool open = key == KEY_RETURN && n;
        int did = scroll_list_input(&list, key);
        redraw |= (did & SCROLL_MOVED) != 0;
        int16_t mx = g_mouse_x, my = g_mouse_y;
        int under = scroll_list_row_at(&list, mx, my);
        if ((mx != last_x || my != last_y) && under >= 0 && under != list.chosen && !(did & SCROLL_MOUSE))
            list.chosen = under, redraw = true;
        last_x = mx, last_y = my;
        if (g_mouse_clicked && !(did & SCROLL_MOUSE)) {
            input_reset();
            if (mx >= 286 && my >= 184) /* OK */
                break;
            if (under >= 0) /* a click on a line: its colony */
                list.chosen = under, open = true;
        }
        if (open) {
            open_colony(s_entries[(size_t)rows[(size_t)list.chosen]]);
            input_reset();
            draw_page(rows, &list); /* (the colony's screen was over it) */
            redraw = true;
        }
        if (!scroll_list_moving(&list))
            sync_frame(0, 1);
    }
    flush_keys();
    return 1;
}

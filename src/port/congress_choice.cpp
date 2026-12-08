/* congress_choice.cpp -- the Founding Father choice with what each candidate does (congress_choice.h,
 * docs/proposals/congress-choice.md).
 *
 * The card's face is cut from the father's Congress hall picture, CC-nn.SS in the player's copy,
 * read here and not by the game's loader (pool_load would load it into the game's memory): a
 * MADSPACK container of four entries, packed by FAB, whose sprite is a row RLE (the formats as the
 * dos-tools' coldos documents and checks them on every shipped file). The picture has the hall's
 * palette (CCBKGD's), not the map's: each colour is drawn as the nearest of the palette the game
 * shows now, leaving out the cycling water (120-127).
 *
 * The popup is drawn as the original's (the frame, the wood, FONTINTR's names, the selection bar
 * [5], the help line) but straight on the screen: what it covers is copied first and put back
 * after, in the port's own memory, so it needs no save-under in the game's memory and no redraw of
 * the map (which reaches the rules). */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "port.h"
#include "canvas.h"
#include "congress_choice.h"
#include "debug_env.h"
#include "dos_files.h"
#include "i18n.h"
#include "colony/colony.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "game/building.h"
#include "game/fathers.h"
#include "game/goods.h"
#include "game/jobs.h"
#include "game/settle.h"
#include "game/treaty.h"
#include "game/units.h"

namespace {

int s_shown = -1; /* Settings' switch once read; -1 before (the tests: OPENCOL_CONGRESS_DETAILS) */

std::string summary_of(int16_t f);
std::string now_of(int16_t nation, int16_t f);

/* ---- the pictures: MADSPACK, FAB, the sprite's RLE */

enum { MADSPACK_HEAD = 0xb0, SHEET_HEAD = 0x98, SPRITE_REC = 16, TRANSPARENT = 0xfd, FACE = 20 };

uint32_t le32(const uint8_t *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

/* a FAB stream's `size` bytes (fab.py): false when it is not one or does not decode to them */
bool fab_decode(const uint8_t *src, size_t n, size_t size, std::vector<uint8_t> &out)
{
    if (n < 6 || memcmp(src, "FAB", 3) != 0 || src[3] < 10 || src[3] > 13)
        return false;
    int ofs_shift = 16 - src[3];
    unsigned ofs_mask = (0xffu << (src[3] - 8)) & 0xff, len_mask = (1u << ofs_shift) - 1;
    size_t p = 6;
    int left = 16;
    unsigned buf = src[4] | src[5] << 8;
    out.clear();
    out.reserve(size);
    auto bit = [&]() -> int {
        if (--left == 0) {
            if (p + 2 > n)
                return -1;
            buf = ((unsigned)(src[p] | src[p + 1] << 8) << 1) | (buf & 1);
            p += 2;
            left = 16;
        }
        int b = buf & 1;
        buf >>= 1;
        return b;
    };
    for (;;) {
        int b = bit();
        if (b < 0)
            return false;
        if (b) {
            if (p >= n)
                return false;
            out.push_back(src[p++]);
            continue;
        }
        if ((b = bit()) < 0)
            return false;
        size_t len, dist;
        if (!b) {
            int a = bit(), c = bit();
            if (a < 0 || c < 0 || p >= n)
                return false;
            len = 2 + (size_t)(a << 1 | c);
            dist = 256 - src[p++];
        } else {
            if (p + 2 > n)
                return false;
            unsigned lo = src[p], hi = src[p + 1];
            p += 2;
            dist = 0x10000 - ((((hi >> ofs_shift) | ofs_mask) << 8) | lo);
            len = hi & len_mask;
            if (len == 0) {
                if (p >= n)
                    return false;
                len = src[p++];
                if (len == 0)
                    break;
                if (len == 1)
                    continue;
                len += 1;
            } else
                len += 2;
        }
        if (dist > out.size() || out.size() + len > size)
            return false;
        size_t from = out.size() - dist;
        for (size_t i = 0; i < len; i++) /* (overlapping: a run) */
            out.push_back(out[from + i]);
    }
    return out.size() == size;
}

/* a MADSPACK file's entries, unpacked (madspack.py) */
bool madspack(const std::vector<uint8_t> &f, std::vector<std::vector<uint8_t>> &entries)
{
    if (f.size() < MADSPACK_HEAD || memcmp(f.data(), "MADSPACK 2.0", 12) != 0)
        return false;
    int count = f[0x0e] | f[0x0f] << 8;
    if (count < 1 || count > 16)
        return false;
    size_t pos = MADSPACK_HEAD;
    entries.assign((size_t)count, {});
    for (int i = 0; i < count; i++) {
        const uint8_t *slot = &f[0x10 + 10 * (size_t)i];
        size_t size = le32(slot + 2), packed = le32(slot + 6);
        if (pos + packed > f.size())
            return false;
        if (slot[0] == 0) {
            if (packed != size)
                return false;
            entries[(size_t)i].assign(f.begin() + (long)pos, f.begin() + (long)(pos + packed));
        } else if (!fab_decode(&f[pos], packed, size, entries[(size_t)i]))
            return false;
        pos += packed;
    }
    return true;
}

/* a sheet's first sprite as w * h colour indices (TRANSPARENT where nothing is drawn), and the
 * sheet's palette (ss.py: the row RLE as draw_icon reads it) */
bool first_sprite(const std::vector<std::vector<uint8_t>> &e, int *w, int *h, std::vector<uint8_t> &px,
                  uint8_t pal[768])
{
    if (e.size() != 4 || e[0].size() != SHEET_HEAD || e[0][0] != 0 || e[1].size() < SPRITE_REC
        || e[2].size() < 768)
        return false;
    const uint8_t *rec = e[1].data();
    size_t off = le32(rec), size = le32(rec + 4);
    *w = rec[12] | rec[13] << 8;
    *h = rec[14] | rec[15] << 8;
    const std::vector<uint8_t> &rle = e[3];
    if (*w <= 0 || *h <= 0 || *w > 320 || *h > 200 || off + size > rle.size())
        return false;
    px.assign((size_t)(*w * *h), TRANSPARENT);
    size_t p = off, end = off + size;
    auto put = [&](int y, int &x, uint8_t c, int count) {
        for (int k = 0; k < count; k++, x++)
            if (x < *w)
                px[(size_t)(y * *w + x)] = c;
    };
    for (int y = 0; y < *h; y++) {
        if (p >= end)
            return false;
        uint8_t lead = rle[p++];
        int x = 0;
        if (lead == 0xff) /* an empty row */
            continue;
        for (;;) {
            if (p >= end)
                return false;
            uint8_t c = rle[p++];
            if (c == 0xff)
                break;
            if (lead == 0xfd) { /* runs only: n, colour */
                if (p >= end)
                    return false;
                put(y, x, rle[p++], c);
            } else if (c == 0xfe) { /* a run in a plain row */
                if (p + 2 > end)
                    return false;
                put(y, x, rle[p + 1], rle[p]);
                p += 2;
            } else
                put(y, x, c, 1);
        }
    }
    memcpy(pal, e[2].data(), 768);
    return true;
}

/* where each face is in its picture: the crop's top left (the face's skin colours near the top of
 * the figure, five placed by hand where a hat or a collar fools that), and the picture's size it
 * was measured on: another size (a modded picture) is cut at its top centre */
const struct {
    uint8_t x, y, w, h;
} k_face[FATHER_COUNT] = {
    {20, 0, 54, 125}, {14, 4, 72, 97},  {19, 5, 52, 126}, {16, 0, 57, 101}, {14, 2, 50, 107},
    {25, 0, 68, 109}, {7, 2, 39, 86},   {9, 0, 38, 87},   {8, 0, 41, 96},   {16, 3, 62, 132},
    {12, 0, 71, 115}, {31, 0, 73, 133}, {25, 6, 68, 124}, {25, 0, 80, 111}, {11, 9, 69, 133},
    {19, 0, 55, 135}, {20, 8, 55, 132}, {7, 0, 38, 119},  {7, 0, 36, 109},  {31, 0, 115, 114},
    {18, 2, 52, 87},  {15, 0, 56, 111}, {4, 0, 31, 86},   {8, 0, 42, 84},   {9, 0, 36, 84}};

struct Face {
    int state = 0; /* 0 not read, 1 read, -1 unreadable */
    uint8_t px[FACE * FACE];
    uint8_t pal[768];
};
Face s_faces[FATHER_COUNT];

const Face *face_of(int16_t f)
{
    if (f < 0 || f >= FATHER_COUNT)
        return nullptr;
    Face &fc = s_faces[f];
    if (fc.state == 0) {
        fc.state = -1;
        char name[16];
        snprintf(name, sizeof name, "CC-%02d.SS", f);
        std::vector<uint8_t> file, px;
        std::vector<std::vector<uint8_t>> e;
        int w, h;
        if (dos_read_whole(name, file) && madspack(file, e) && first_sprite(e, &w, &h, px, fc.pal)
            && w >= FACE && h >= FACE) {
            int x0 = k_face[f].x, y0 = k_face[f].y;
            if (w != k_face[f].w || h != k_face[f].h)
                x0 = (w - FACE) / 2, y0 = 0;
            for (int y = 0; y < FACE; y++)
                memcpy(fc.px + y * FACE, &px[(size_t)((y0 + y) * w + x0)], FACE);
            fc.state = 1;
        }
    }
    return fc.state > 0 ? &fc : nullptr;
}

/* ---- the screen */

uint8_t *screen_px(int x, int y)
{
    if (Canvas *c = canvas_of(g_screen_port))
        return c->px + (size_t)y * (size_t)c->w + (size_t)x;
    return (uint8_t *)g_screen_port.bits.get() + (size_t)y * (size_t)g_screen_port.w + (size_t)x;
}

/* the face, each colour the nearest of the palette shown (the game's own, at A000:FC00) */
void draw_face(const Face &fc, int x, int y)
{
    const uint8_t *shown = (const uint8_t *)mem_far(0xa000fc00);
    uint8_t map[256];
    bool mapped[256] = {};
    for (int i = 0; i < FACE * FACE; i++) {
        uint8_t c = fc.px[i];
        if (c == TRANSPARENT || mapped[c])
            continue;
        int best = 0, bd = 1 << 30;
        for (int k = 0; k < 256; k++) {
            if (k >= 120 && k <= 127) /* the water's colours cycle */
                continue;
            int dr = shown[3 * k] - fc.pal[3 * c], dg = shown[3 * k + 1] - fc.pal[3 * c + 1],
                db = shown[3 * k + 2] - fc.pal[3 * c + 2];
            int d = dr * dr + dg * dg + db * db;
            if (d < bd)
                bd = d, best = k;
        }
        map[c] = (uint8_t)best, mapped[c] = true;
    }
    for (int yy = 0; yy < FACE; yy++)
        for (int xx = 0; xx < FACE; xx++) {
            uint8_t c = fc.px[yy * FACE + xx];
            if (c != TRANSPARENT)
                *screen_px(x + xx, y + yy) = map[c];
        }
}

/* text: FONTINTR with its shadow, as a popup's; FONTTINY in one colour */
void big(const char *s, int x, int y, int colour)
{
    char buf[128];
    snprintf(buf, sizeof buf, "%s", s);
    text_colors(-1, (int16_t)colour, g_colour_table[3], g_colour_table[4]);
    draw_text(&g_screen_port, (int16_t)x, (int16_t)y, (uint8_t *)g_popup_font__far_void, buf, 0);
}

int big_width(const char *s)
{
    char buf[128];
    snprintf(buf, sizeof buf, "%s", s);
    return text_width(0, g_popup_font__far_void, buf);
}

void tiny(const char *s, int x, int y, int colour)
{
    char buf[128];
    snprintf(buf, sizeof buf, "%s", s);
    draw_string(buf, (int16_t)x, (int16_t)y, (int16_t)colour);
}

int tiny_width(const char *s)
{
    char buf[128];
    snprintf(buf, sizeof buf, "%s", s);
    return text_width(0, g_font__far_void, buf);
}

std::string game_word(int16_t id)
{
    return (const char *)strings(id);
}

/* GAME.TXT's WHICHFREEDOM, the original popup's question, in the player's language: its lines
 * joined (the directives and the markup left out) */
std::string question_text(void)
{
    std::vector<uint8_t> f;
    std::string text;
    if (!dos_read_whole("GAME.TXT", f))
        return text;
    std::string all(f.begin(), f.end());
    size_t at = all.find("@WHICHFREEDOM");
    if (at == std::string::npos)
        return text;
    at = all.find('\n', at);
    while (at != std::string::npos && at + 1 < all.size()) {
        size_t end = all.find('\n', at + 1);
        std::string line = all.substr(at + 1, end == std::string::npos ? std::string::npos : end - at - 1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (line.empty() || (line[0] == '@' && line.compare(0, 2, "@w") != 0 && line.compare(0, 2, "@W") != 0)
            || line[0] == ';')
            break;
        at = end;
        if (line[0] == '@') /* @width= */
            continue;
        for (char &c : line)
            if (c == '{' || c == '}' || c == '^')
                c = ' ';
        text += (text.empty() ? "" : " ") + line;
    }
    return text;
}

std::vector<std::string> wrap_big(const std::string &s, int width)
{
    std::vector<std::string> lines;
    std::string cur;
    size_t p = 0;
    while (p < s.size()) {
        size_t q = s.find(' ', p);
        std::string word = s.substr(p, q == std::string::npos ? std::string::npos : q - p);
        p = q == std::string::npos ? s.size() : q + 1;
        if (word.empty())
            continue;
        std::string t = cur.empty() ? word : cur + " " + word;
        if (cur.empty() || big_width(t.c_str()) <= width)
            cur = t;
        else
            lines.push_back(cur), cur = word;
    }
    if (!cur.empty())
        lines.push_back(cur);
    return lines;
}

/* the popup's layout, on the 320 x 200 the original's popups are laid out in, centred on the
 * screen (the wide view's too) */
enum { WIDTH = 300, LINE = 10, TINY_LINE = 7, CARD_MIN = 21, CARD_GAP = 3 };

struct Card {
    int16_t cat, father;
    std::string name, category, summary, now;
    int y, h; /* the card's top, its height with the gap */
};

struct Layout {
    int x0, y0, h;
    std::vector<std::string> question;
    std::vector<Card> cards;
};

Layout layout_of(int16_t nation, const int16_t *cand)
{
    Layout L;
    L.question = wrap_big(question_text(), WIDTH - 16);
    for (int16_t i = 0; i < FATHER_CAT_COUNT; i++) {
        if (avail_of_father(nation, i) == 0) /* the original's items: a category with a father left */
            continue;
        Card c;
        c.cat = i;
        c.father = cand[i];
        if (c.father >= 0 && c.father < FATHER_COUNT) {
            c.name = game_word(g_fathers[c.father].name);
            c.summary = summary_of(c.father);
            c.now = now_of(nation, c.father);
        }
        c.category = game_word(g_founding_word[i]);
        c.h = (c.now.empty() ? LINE + TINY_LINE : LINE + 2 * TINY_LINE);
        c.h = (c.h < CARD_MIN ? CARD_MIN : c.h) + CARD_GAP;
        L.cards.push_back(c);
    }
    int h = 6 + LINE * (int)L.question.size() + 4 + 12 + 5;
    for (const Card &c : L.cards)
        h += c.h;
    L.h = h;
    L.x0 = (screen_w() - WIDTH) / 2;
    L.y0 = (screen_h() - h) / 2;
    if (L.y0 < 0)
        L.y0 = 0;
    int y = L.y0 + 6 + LINE * (int)L.question.size() + 4;
    for (Card &c : L.cards)
        c.y = y, y += c.h;
    return L;
}

void draw(const Layout &L, int sel)
{
    int x0 = L.x0;
    popup_frame(nullptr, (int16_t)x0, (int16_t)L.y0, WIDTH, (int16_t)L.h); /* the frame and the wood */
    int y = L.y0 + 6;
    for (const std::string &s : L.question) {
        big(s.c_str(), x0 + 8, y, g_colour_table[0]);
        y += LINE;
    }
    for (int i = 0; i < (int)L.cards.size(); i++) {
        const Card &c = L.cards[(size_t)i];
        bool chosen = i == sel;
        if (chosen)
            fill_rect((int16_t)(x0 + 5), (int16_t)(c.y - 1), WIDTH - 10, g_screen_port, (int16_t)(c.h - 1),
                      (char)g_colour_table[5]);
        int fy = c.y + (c.h - 24) / 2;
        if (const Face *fc = face_of(c.father)) {
            fill_rect((int16_t)(x0 + 7), (int16_t)(fy - 1), 22, g_screen_port, 22, 0);
            draw_face(*fc, x0 + 8, fy);
        }
        int tx = x0 + 34;
        big(c.name.c_str(), tx, c.y, g_colour_table[chosen ? 1 : 0]);
        tiny(c.category.c_str(), x0 + WIDTH - 9 - tiny_width(c.category.c_str()), c.y + 2, g_colour_table[1]);
        tiny(c.summary.c_str(), tx + 4, c.y + LINE, chosen ? 15 : g_colour_table[1]);
        if (!c.now.empty())
            tiny(c.now.c_str(), tx + 4, c.y + LINE + TINY_LINE, 14);
    }
    std::string help = game_word(g_misc_words[MISC_F1_FOR_HELP]);
    big(help.c_str(), x0 + WIDTH - 8 - big_width(help.c_str()), L.y0 + L.h - 15, g_colour_table[1]);
    screen_update((int16_t)x0, (int16_t)L.y0, (int16_t)x0, (int16_t)L.y0, WIDTH, (int16_t)L.h);
}

int card_at(const Layout &L, int x, int y)
{
    if (x < L.x0 + 3 || x >= L.x0 + WIDTH - 3)
        return -1;
    for (int i = 0; i < (int)L.cards.size(); i++)
        if (y >= L.cards[(size_t)i].y - 1 && y < L.cards[(size_t)i].y - 1 + L.cards[(size_t)i].h)
            return i;
    return -1;
}

/* the father's words: opencol.pot's congress.* */
const char *const k_summary[FATHER_COUNT] = {"congress.adam_smith",
                                             "congress.jakob_fugger",
                                             "congress.peter_minuit",
                                             "congress.peter_stuyvesant",
                                             "congress.jan_de_witt",
                                             "congress.ferdinand_magellan",
                                             "congress.francisco_de_coronado",
                                             "congress.hernando_de_soto",
                                             "congress.henry_hudson",
                                             "congress.la_salle",
                                             "congress.hernan_cortes",
                                             "congress.george_washington",
                                             "congress.paul_revere",
                                             "congress.francis_drake",
                                             "congress.john_paul_jones",
                                             "congress.thomas_jefferson",
                                             "congress.pocahontas",
                                             "congress.thomas_paine",
                                             "congress.simon_bolivar",
                                             "congress.benjamin_franklin",
                                             "congress.william_brewster",
                                             "congress.william_penn",
                                             "congress.jean_de_brebeuf",
                                             "congress.juan_de_sepulveda",
                                             "congress.bartolome_de_las_casas"};

bool own_colony(int16_t c, int16_t nation)
{
    return (int16_t)(uint8_t)g_colonies[c].nation == nation;
}

/* ---- the words */

std::string summary_of(int16_t f)
{
    return f >= 0 && f < FATHER_COUNT ? tr(k_summary[f]) : "";
}

std::string now_of(int16_t nation, int16_t f)
{
    char buf[160];
    int n = 0;
    int16_t first = -1;
    switch (f) {
    case FATHER_JAKOB_FUGGER: { /* the boycotts in force (Europe shows them) */
        std::string goods;
        for (int16_t g = 0; g < 16; g++)
            if (g_nations[nation].boycott & (int16_t)(1 << g)) {
                n++;
                goods += (goods.empty() ? "" : ", ") + game_word(g_goods_name_word[g]);
            }
        if (!n)
            return "";
        trf_n(buf, sizeof buf, "congress.now.boycotts", n, n, goods.c_str());
        if (tiny_width(buf) > WIDTH - 50) /* too many to name */
            trf_n(buf, sizeof buf, "congress.now.boycotts_count", n, n);
        return buf;
    }
    case FATHER_LA_SALLE: /* colonies of 3 or more without a stockade: one each at once */
        for (int16_t c = 0; c < g_game.colony_count; c++)
            if (own_colony(c, nation) && g_colonies[c].pop >= 3 && !colony_has_building(c, BUILDING_STOCKADE))
                n++, first = first < 0 ? c : first;
        if (n == 1) {
            trf(buf, sizeof buf, "congress.now.stockade_one", (const char *)g_colonies[first].name);
            return buf;
        }
        if (!n)
            return "";
        trf_n(buf, sizeof buf, "congress.now.stockades", n, n);
        return buf;
    case FATHER_PAUL_REVERE: /* colonies holding 50 muskets or more */
        for (int16_t c = 0; c < g_game.colony_count; c++)
            if (own_colony(c, nation) && g_colonies[c].stock[GOODS_MUSKETS] >= 50)
                n++, first = first < 0 ? c : first;
        if (n == 1) {
            trf(buf, sizeof buf, "congress.now.muskets_one", (const char *)g_colonies[first].name);
            return buf;
        }
        if (!n)
            return "";
        trf_n(buf, sizeof buf, "congress.now.muskets", n, n);
        return buf;
    case FATHER_POCAHONTAS: /* tribes met and not destroyed, not content (the Indian Adviser's faces) */
        for (int16_t t = 0; t < 8; t++)
            if (((get_treaty(nation, (int16_t)(t + 4)) & TREATY_CONTACT) && !(g_tribes[t].flags & 0x80))
                && piss_factor(pissed(t, nation)) > 0)
                n++;
        if (!n)
            return "";
        trf_n(buf, sizeof buf, "congress.now.tribes", n, n);
        return buf;
    case FATHER_BARTOLOME_DE_LAS_CASAS: /* converts: units and colony workers */
        for (int16_t u = 0; u < g_game.unit_count; u++)
            if ((int16_t)(g_units[u].flags & UNIT_NATION_MASK) == nation && g_units[u].type == UNIT_COLONISTS
                && g_units[u].spec == JOB_CONVERT)
                n++;
        for (int16_t c = 0; c < g_game.colony_count; c++)
            if (own_colony(c, nation))
                for (int j = 0; j < g_colonies[c].pop; j++)
                    n += g_colonies[c].spec[j] == JOB_CONVERT;
        if (!n)
            return "";
        trf_n(buf, sizeof buf, "congress.now.converts", n, n);
        return buf;
    case FATHER_JEAN_DE_BREBEUF: /* the nation's missions not yet expert */
        for (int16_t v = 0; v < g_game.settlement_count; v++) {
            int8_t m = (int8_t)g_settlements[v].mission;
            if (m >= 0 && (m & MISSION_NATION_MASK) == nation && !(m & MISSION_EXPERT))
                n++;
        }
        if (!n)
            return "";
        trf_n(buf, sizeof buf, "congress.now.missions", n, n);
        return buf;
    case FATHER_WILLIAM_BREWSTER: /* criminals and servants among the recruits on the docks */
        for (int k = 0; k < 3; k++)
            n += g_nations[nation].recruit[k] == JOB_INDENTURED_SERVANT
                || g_nations[nation].recruit[k] == JOB_CRIMINAL;
        if (!n)
            return "";
        trf_n(buf, sizeof buf, "congress.now.recruits", n, n);
        return buf;
    case FATHER_THOMAS_PAINE: /* bells + the tax rate in percent */
        if (g_nations[nation].tax <= 0)
            return "";
        trf(buf, sizeof buf, "congress.now.tax", (int)g_nations[nation].tax);
        return buf;
    default:
        return "";
    }
}

} // namespace

extern "C" int congress_summary_text(int16_t f, char *out, int size)
{
    return snprintf(out, (size_t)size, "%s", summary_of(f).c_str());
}

extern "C" int congress_now_text(NationNum nation, FatherNum f, char *out, int size)
{
    return snprintf(out, (size_t)size, "%s", now_of(nation.v, f.v).c_str());
}

extern "C" int congress_face(int16_t f, uint8_t *px400, uint8_t *pal768)
{
    const Face *fc = face_of(f);
    if (!fc)
        return 0;
    memcpy(px400, fc->px, sizeof fc->px);
    memcpy(pal768, fc->pal, sizeof fc->pal);
    return 1;
}

/* ---- the switch and the loop */

extern "C" void congress_details_show(int on)
{
    s_shown = on != 0;
}

extern "C" int congress_details_shown(void)
{
    return s_shown >= 0 ? s_shown : debug_env_on(ENV_OPENCOL_CONGRESS_DETAILS);
}

extern "C" int16_t congress_choose(NationNum nation, const int16_t *cand)
{
    enum { KEY_ESC = 0x1b, KEY_RETURN = 0x0d, KEY_UP = 0x148, KEY_DOWN = 0x150, KEY_F1 = 0x13b };
    Layout L = layout_of(nation.v, cand);
    if (L.cards.empty())
        return -1;
    g_dialog_help_used = 0;
    /* what the popup covers, kept in the port's own memory */
    std::vector<uint8_t> under((size_t)(WIDTH * L.h));
    for (int y = 0; y < L.h; y++)
        memcpy(&under[(size_t)(y * WIDTH)], screen_px(L.x0, L.y0 + y), WIDTH);
    /* a popup to the world view's window (canvas.h): drawn where it is, not through the camera */
    canvas_saved_under(&g_screen_port, L.x0, L.y0, WIDTH, L.h);
    int sel = 0, result = 0;
    int32_t start = get_ticks();
    input_reset();
    draw(L, sel);
    while (!result) {
        check_music();
        poll_input(0);
        int at = card_at(L, g_mouse_x, g_mouse_y);
        int was = sel;
        if ((g_mouse_pressed || g_mouse_held) && at >= 0) /* the bar follows the held button */
            sel = at;
        if (g_mouse_clicked && at >= 0) { /* the release chooses; a right click asks for help */
            sel = at;
            result = L.cards[(size_t)sel].cat + 1;
            if (g_mouse_right)
                g_dialog_help_used = 1;
        }
        if (!result && key_ready()) {
            int key = key_get();
            int n = (int)L.cards.size();
            if (key == KEY_ESC)
                result = -1;
            else if (key == KEY_UP)
                sel = (sel + n - 1) % n;
            else if (key == KEY_DOWN)
                sel = (sel + 1) % n;
            else if (key == KEY_RETURN || key == ' ' || key == KEY_F1) {
                result = L.cards[(size_t)sel].cat + 1;
                if (key == KEY_F1)
                    g_dialog_help_used = 1;
            }
        }
        if (!result && g_autoplay && get_ticks() >= start + 120) /* the popup's own timeout */
            result = L.cards[(size_t)sel].cat + 1;
        if (sel != was && !result)
            draw(L, sel);
        sync_frame(0, 0);
    }
    {
        CanvasRestore tags(&g_screen_port, L.x0, L.y0, WIDTH, L.h); /* the tags under it back too */
        for (int y = 0; y < L.h; y++)
            memcpy(screen_px(L.x0, L.y0 + y), &under[(size_t)(y * WIDTH)], WIDTH);
    }
    screen_update((int16_t)L.x0, (int16_t)L.y0, (int16_t)L.x0, (int16_t)L.y0, WIDTH, (int16_t)L.h);
    return (int16_t)result;
}

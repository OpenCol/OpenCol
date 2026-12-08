/* save_browser.cpp -- Load Game and Save Game with a picture of the map and the facts of each
 * saved game (save_browser.h, docs/proposals/save-browser.md).
 *
 * The THMB chunk (version 1, neither REQUIRED nor KEEP: the picture goes stale once the game
 * moves on):
 *
 *     w, h       u16 each   the picture's size, at most THUMB_MAX a side (a square a pixel; a
 *                           bigger map one square of every k, k the same both ways)
 *     viewer     u8         the nation whose knowledge it shows (0-3)
 *     colours    u8         n, the colours it uses (1 to 255)
 *     rgb        n * 3      each colour as 0-255, from the map's palette when it was saved
 *     pixels     w * h      row by row, each an index into rgb
 *
 * Its own colours, and not the game's palette indexes, so that the page that shows it (the main
 * menu's palette is not the map's) and any other reader draw the same picture. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <string>
#include <vector>
#include "port.h"
#include "canvas.h"
#include "draw_check.h"
#include "dos_files.h"
#include "i18n.h"
#include "ocf.h"
#include "platform.h"
#include "save_browser.h"
#include "svx.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "politics/politics.h"
#include "sound/sound.h"
#include "start/start.h"
#include "ui/ui.h"
#include "view/view.h"
#include "game/control.h"
#include "game/nations.h"

namespace {

enum { THUMB_MAX = 128 };
bool s_on = true; /* Settings > Saves (save-browser=on) */

/* ---- the picture, at save time */

/* the nation whose map the picture shows: the human's, as the original's save dialog names it */
int16_t viewer_nation(void)
{
    for (int16_t n = 0; n < 4; n++)
        if (nation_is_human(n))
            return n;
    return NATION_ENGLAND;
}

} // namespace

extern "C" uint32_t save_browser_thumb(uint8_t **data)
{
    std::vector<uint8_t> out;
    *data = nullptr;
    int w = g_map_size.w, h = g_map_size.h;
    if (w <= 0 || h <= 0 || (long)w * h > (long)MAP_CELLS_ROOM)
        return 0;
    int16_t viewer = viewer_nation();
    std::vector<uint8_t> full((size_t)w * (size_t)h);
    bool drawn = false;
    {
        /* the minimap's own drawing, the whole map at a pixel a square, onto a canvas of ours: its
         * corner set so that square (0, 0) lands on pixel (0, 0) */
        PURE_DRAW("save_browser_thumb");
        DosPort screen = g_screen_port, work;
        int16_t mini_x = g_mini_x, mini_y = g_mini_y;
        memset(&work, 0, sizeof work);
        if (canvas_wrap(&work, full.data(), w, h)) {
            g_screen_port = work;
            g_mini_x = LAYOUT_R(252);
            g_mini_y = 9;
            BlastMiniRegion(0, 0, (int16_t)w, (int16_t)h, viewer, 0);
            canvas_unwrap(work);
            drawn = true;
        }
        g_screen_port = screen;
        g_mini_x = mini_x;
        g_mini_y = mini_y;
    }
    if (!drawn)
        return 0;
    int k = ((w > h ? w : h) + THUMB_MAX - 1) / THUMB_MAX;
    int tw = (w + k - 1) / k, th = (h + k - 1) / k;
    /* the colours used, each once, from the map's palette (viceroy.pal's, kept at A000:FC00) */
    const uint8_t *pal = (const uint8_t *)mem_far(0xa000fc00);
    int index[256];
    for (int &i : index)
        i = -1;
    std::vector<uint8_t> rgb, px;
    px.reserve((size_t)tw * (size_t)th);
    for (int y = 0; y < th; y++)
        for (int x = 0; x < tw; x++) {
            uint8_t c = full[(size_t)(y * k) * (size_t)w + (size_t)(x * k)];
            if (index[c] < 0) {
                index[c] = (int)(rgb.size() / 3);
                for (int j = 0; j < 3; j++) {
                    uint8_t v = pal[3 * c + j] & 63; /* the DAC's 6 bits, as 8 */
                    rgb.push_back((uint8_t)(v << 2 | v >> 4));
                }
            }
            px.push_back((uint8_t)index[c]);
        }
    out.push_back((uint8_t)tw), out.push_back((uint8_t)(tw >> 8));
    out.push_back((uint8_t)th), out.push_back((uint8_t)(th >> 8));
    out.push_back((uint8_t)viewer);
    out.push_back((uint8_t)(rgb.size() / 3));
    out.insert(out.end(), rgb.begin(), rgb.end());
    out.insert(out.end(), px.begin(), px.end());
    if (!(*data = (uint8_t *)malloc(out.size())))
        return 0;
    memcpy(*data, out.data(), out.size());
    return (uint32_t)out.size();
}

namespace {

/* ---- what a slot holds, read from its file */

struct Thumb {
    int w = 0, h = 0;
    std::vector<uint8_t> rgb, px;
};

struct Slot {
    bool game = false;  /* a saved game the facts were read from */
    bool old = false;   /* a 1994 .SAV (no .SVX) */
    std::string label;  /* the list's line */
    std::string leader; /* the facts */
    std::string nation;
    std::string level;
    std::string when;    /* "Spring 1620, turn 45" */
    std::string holding; /* "5 colonies, 1,234 gold" */
    std::string saved;   /* "Saved 2026-11-07 21:04": the file's time on this computer */
    Thumb thumb;
};

uint16_t u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

std::string word(int16_t id)
{
    return (const char *)strings(id);
}

/* a number with the game's thousands commas */
std::string grouped(long n)
{
    std::string digits = std::to_string(n < 0 ? -n : n), out;
    for (size_t i = 0; i < digits.size(); i++) {
        if (i && (digits.size() - i) % 3 == 0)
            out += ',';
        out += digits[i];
    }
    return n < 0 ? "-" + out : out;
}

/* the records save_game writes, in its order (svx.cpp's RECORDS): where each starts */
enum {
    HEADER = 16,
    GAME_SIZE = 142,
    NTXT_SIZE = 52,
    VIEW_SIZE = 6,
    COLO_SIZE = 202,
    UNIT_SIZE = 28,
    NATN_SIZE = 316
};
static_assert(sizeof(GameState) == GAME_SIZE, "the game record");
static_assert(sizeof(NationText) == NTXT_SIZE, "a nation's names");
static_assert(sizeof(Colony) == COLO_SIZE, "a colony");
static_assert(sizeof(Nation) == NATN_SIZE, "a nation");

/* the facts from a stream (a .SAV's bytes, or an .SVX joined back): false when it is too short */
bool facts_of(const std::vector<uint8_t> &s, Slot &slot)
{
    if (s.size() < HEADER + GAME_SIZE + 4 * NTXT_SIZE)
        return false;
    GameState g;
    memcpy(&g, &s[HEADER], sizeof g);
    NationText names[4];
    memcpy(names, &s[HEADER + GAME_SIZE], sizeof names);
    int nation = -1;
    for (int j = 0; nation < 0 && j < 4; j++)
        if (names[j].control == CONTROL_HUMAN)
            nation = j;
    if (nation < 0)
        nation = NATION_ENGLAND;
    char leader[sizeof names[0].leader + 1];
    memcpy(leader, names[nation].leader, sizeof names[0].leader);
    leader[sizeof names[0].leader] = 0;
    slot.leader = leader;
    slot.nation = word(g_nation_adjective[nation]);
    if (g.difficulty < 5)
        slot.level = word(g_difficulty_words[g.difficulty]);
    std::string season = g.season >= 0 && g.season < 2 ? word(g_season_word[g.season]) : "";
    slot.label = season + " " + std::to_string(g.year) + ", " + slot.nation;
    char buf[96];
    trf(buf, sizeof buf, "save_browser.when", season.c_str(), (int)g.year, (int)g.turn_counter);
    slot.when = buf;
    /* the colonies and the gold, when the tables before them are whole */
    size_t colo = HEADER + GAME_SIZE + 4 * NTXT_SIZE + 4 * VIEW_SIZE;
    size_t natn =
        colo + (size_t)(uint16_t)g.colony_count * COLO_SIZE + (size_t)(uint16_t)g.unit_count * UNIT_SIZE;
    if (g.colony_count >= 0 && g.unit_count >= 0 && natn + 4 * NATN_SIZE <= s.size()) {
        int colonies = 0;
        for (int c = 0; c < g.colony_count; c++)
            colonies += s[colo + (size_t)c * COLO_SIZE + offsetof(Colony, nation)] == nation;
        Nation n;
        memcpy(&n, &s[natn + (size_t)nation * NATN_SIZE], sizeof n);
        char cols[48];
        trf_n(cols, sizeof cols, "save_browser.colonies", colonies, colonies);
        trf(buf, sizeof buf, "save_browser.gold", cols, grouped((long)n.gold).c_str());
        slot.holding = buf;
    }
    slot.game = true;
    return true;
}

/* the THMB chunk of an .SVX, if it has one this build reads */
void thumb_of(const std::vector<uint8_t> &svx, Thumb &t)
{
    OcfReader rd;
    OcfChunk c;
    if (ocf_read(&rd, svx.data(), (uint32_t)svx.size(), "OCSV") != OCF_OK)
        return;
    while (ocf_next(&rd, &c) == 1) {
        if (!ocf_is(&c, "THMB") || c.version != 1 || c.len < 6)
            continue;
        int w = u16(c.data), h = u16(c.data + 2), n = c.data[5];
        if (w <= 0 || h <= 0 || w > THUMB_MAX || h > THUMB_MAX || n == 0
            || c.len != 6u + 3u * (uint32_t)n + (uint32_t)(w * h))
            return;
        t.w = w, t.h = h;
        t.rgb.assign(c.data + 6, c.data + 6 + 3 * n);
        t.px.assign(c.data + 6 + 3 * n, c.data + c.len);
        for (uint8_t &p : t.px)
            if (p >= n)
                p = 0;
        return;
    }
}

/* COLONYnn.SAV's .SVX */
std::string svx_file(const char *name)
{
    std::string s = name;
    size_t dot = s.find_last_of('.');
    return (dot == std::string::npos ? s : s.substr(0, dot)) + ".SVX";
}

Slot slot_of(int16_t i)
{
    Slot slot;
    char name[16];
    save_name(name, i);
    std::vector<uint8_t> svx, stream;
    if (dos_read_whole(svx_file(name).c_str(), svx)) {
        uint8_t *s;
        uint32_t n;
        if (svx_to_stream(svx.data(), (uint32_t)svx.size(), &s, &n) == OCF_OK) {
            stream.assign(s, s + n);
            free(s);
            thumb_of(svx, slot.thumb);
        } else { /* "(DAMAGED)", "(NEWER OPENCOL)": the game's menu's words */
            const char *label;
            svx_slot(name, &label, nullptr, 0);
            slot.label = label;
            return slot;
        }
    } else if (dos_read_whole(name, stream))
        slot.old = true;
    if (stream.empty() || !facts_of(stream, slot)) {
        slot = Slot();
        slot.label = tr("save_browser.empty");
    } else {
        if (slot.old)
            slot.label += " (1994)"; /* (as the original's list marks it: saved again, an .SVX) */
        int64_t when;                /* the file's own time: the game's records hold no date */
        if (dos_file_time(slot.old ? name : svx_file(name).c_str(), &when)) {
            time_t t = (time_t)when;
            char stamp[32], buf[64];
            if (struct tm *tm = localtime(&t)) {
                strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M", tm);
                trf(buf, sizeof buf, "save_browser.saved", stamp);
                slot.saved = buf;
            }
        }
    }
    return slot;
}

/* ---- the page */

enum { WIDTH = 312, ROW = 12, TOP = 22, LIST_W = 176, BOX_X = 186, BOX_W = 118, BOX_H = 100 };

struct Page {
    int x0, y0, h;
    std::string title;
    std::vector<Slot> slots;         /* the slots, then the extra items (game false) */
    std::vector<std::string> extras; /* the extra items' lines */
    std::vector<int16_t> keys;       /* each row's key, as the popup's */
};

uint8_t *screen_px(int x, int y)
{
    if (Canvas *c = canvas_of(g_screen_port))
        return c->px + (size_t)y * (size_t)c->w + (size_t)x;
    return (uint8_t *)g_screen_port.bits.get() + (size_t)y * (size_t)g_screen_port.w + (size_t)x;
}

/* text: FONTINTR with its shadow, as a popup's; FONTTINY in one colour; cut to fit `width` */
std::string fit(std::string s, int width, void *font)
{
    char buf[128];
    for (;;) {
        snprintf(buf, sizeof buf, "%s", s.c_str());
        if (s.empty() || text_width(0, font, buf) <= width)
            return s;
        s.pop_back();
    }
}

void big(const std::string &s, int x, int y, int colour, int width)
{
    char buf[128];
    snprintf(buf, sizeof buf, "%s", fit(s, width, g_popup_font__far_void).c_str());
    text_colors(-1, (int16_t)colour, g_colour_table[3], g_colour_table[4]);
    draw_text(&g_screen_port, (int16_t)x, (int16_t)y, (uint8_t *)g_popup_font__far_void, buf, 0);
}

int big_width(const std::string &s)
{
    char buf[128];
    snprintf(buf, sizeof buf, "%s", s.c_str());
    return text_width(0, g_popup_font__far_void, buf);
}

void tiny(const std::string &s, int x, int y, int colour, int width)
{
    char buf[128];
    snprintf(buf, sizeof buf, "%s", fit(s, width, g_font__far_void).c_str());
    draw_string(buf, (int16_t)x, (int16_t)y, (int16_t)colour);
}

int tiny_width(const std::string &s)
{
    char buf[128];
    snprintf(buf, sizeof buf, "%s", s.c_str());
    return text_width(0, g_font__far_void, buf);
}

/* the picture, scaled to fit the box by whole pixels or by nearest squares, each of its colours the
 * nearest of the palette shown now (the water's cycling colours left out) */
void draw_thumb(const Thumb &t, int bx, int by)
{
    const uint8_t *shown = platform_dac();
    int n = (int)t.rgb.size() / 3;
    std::vector<uint8_t> map((size_t)n);
    for (int c = 0; c < n; c++) {
        int best = 0, bd = 1 << 30;
        for (int k = 0; k < 256; k++) {
            if (k >= 120 && k <= 127)
                continue;
            int dr = (shown[3 * k] & 63) * 4 - t.rgb[3 * c],
                dg = (shown[3 * k + 1] & 63) * 4 - t.rgb[3 * c + 1],
                db = (shown[3 * k + 2] & 63) * 4 - t.rgb[3 * c + 2];
            int d = dr * dr + dg * dg + db * db;
            if (d < bd)
                bd = d, best = k;
        }
        map[(size_t)c] = (uint8_t)best;
    }
    /* the scale that fits, the picture's shape kept */
    int dw = BOX_W - 2, dh = (t.h * dw) / t.w;
    if (dh > BOX_H - 2)
        dh = BOX_H - 2, dw = (t.w * dh) / t.h;
    int ox = bx + (BOX_W - dw) / 2, oy = by + (BOX_H - dh) / 2;
    for (int y = 0; y < dh; y++) {
        const uint8_t *row = &t.px[(size_t)(y * t.h / dh) * (size_t)t.w];
        uint8_t *dst = screen_px(ox, oy + y);
        for (int x = 0; x < dw; x++)
            dst[x] = map[row[x * t.w / dw]];
    }
    frame_rect((int16_t)(ox - 1), (int16_t)(oy - 1), (int16_t)(ox + dw), g_screen_port, (int16_t)(oy + dh),
               (char)g_colour_table[1]);
}

int row_at(const Page &P, int x, int y)
{
    if (x < P.x0 + 4 || x >= P.x0 + 4 + LIST_W)
        return -1;
    int r = (y - (P.y0 + TOP)) / ROW;
    if (y < P.y0 + TOP || r >= (int)P.keys.size())
        return -1;
    return r;
}

void draw(const Page &P, int sel)
{
    int x0 = P.x0, y0 = P.y0;
    popup_frame(nullptr, (int16_t)x0, (int16_t)y0, WIDTH, (int16_t)P.h); /* the frame and the wood */
    big(P.title, x0 + (WIDTH - big_width(P.title)) / 2, y0 + 6, g_colour_table[0], WIDTH - 16);
    for (int r = 0; r < (int)P.keys.size(); r++) {
        int y = y0 + TOP + r * ROW;
        bool chosen = r == sel;
        if (chosen)
            fill_rect((int16_t)(x0 + 5), (int16_t)(y - 1), LIST_W - 2, g_screen_port, ROW,
                      (char)g_colour_table[5]);
        bool is_slot = r < (int)P.slots.size();
        const std::string &text = is_slot ? P.slots[(size_t)r].label : P.extras[(size_t)r - P.slots.size()];
        int colour = g_colour_table[chosen ? 1 : 0];
        if (is_slot && !P.slots[(size_t)r].game && !chosen)
            colour = g_colour_table[1];
        big(text, x0 + 8, y + 1, colour, LIST_W - 10);
    }
    /* the chosen slot: its picture on the wood (the map's unknown squares are black, so its edge
     * shows), or a black box in its place; and its facts */
    int bx = x0 + BOX_X, by = y0 + TOP;
    const Slot *chosen = sel >= 0 && sel < (int)P.slots.size() ? &P.slots[(size_t)sel] : nullptr;
    if (chosen && !chosen->thumb.px.empty()) {
        draw_thumb(chosen->thumb, bx, by);
    } else {
        fill_rect((int16_t)bx, (int16_t)by, BOX_W, g_screen_port, BOX_H, 0);
        frame_rect((int16_t)(bx - 1), (int16_t)(by - 1), (int16_t)(bx + BOX_W), g_screen_port,
                   (int16_t)(by + BOX_H), (char)g_colour_table[1]);
    }
    if (!chosen) {
        screen_update((int16_t)x0, (int16_t)y0, (int16_t)x0, (int16_t)y0, WIDTH, (int16_t)P.h);
        return;
    }
    const Slot &s = *chosen;
    if (s.thumb.px.empty()) {
        std::string why =
            !s.game ? "" : tr(s.old ? "save_browser.no_picture_1994" : "save_browser.no_picture");
        tiny(why, bx + (BOX_W - tiny_width(why)) / 2, by + BOX_H / 2 - 3, g_colour_table[1], BOX_W - 4);
    }
    if (s.game) {
        int y = by + BOX_H + 4, w = BOX_W;
        big(s.leader, bx, y, g_colour_table[0], w);
        y += 11;
        tiny(s.nation + (s.level.empty() ? "" : ", " + s.level), bx, y, g_colour_table[1], w);
        y += 8;
        tiny(s.when, bx, y, g_colour_table[1], w);
        y += 8;
        tiny(s.holding, bx, y, g_colour_table[1], w);
        y += 8;
        tiny(s.saved, bx, y, g_colour_table[1], w);
    }
    screen_update((int16_t)x0, (int16_t)y0, (int16_t)x0, (int16_t)y0, WIDTH, (int16_t)P.h);
}

} // namespace

extern "C" void save_browser_show(int on)
{
    s_on = on != 0;
}

extern "C" int save_browser_shown(void)
{
    return s_on && settings_offered();
}

extern "C" int16_t save_browser_choose(int saving, int16_t count, int extras)
{
    enum {
        KEY_ESC = 0x1b,
        KEY_RETURN = 0x0d,
        KEY_UP = 0x148,
        KEY_DOWN = 0x150,
        KEY_HOME = 0x147,
        KEY_END = 0x14f
    };
    Page P;
    P.title = tr(saving ? "save_browser.save_title" : "save_browser.load_title");
    for (int16_t i = 0; i < count; i++) {
        P.slots.push_back(slot_of(i));
        P.keys.push_back((int16_t)(i + 1));
    }
    if (extras & SAVE_BROWSER_IMPORT) /* (the popup's words for them, main_menu.cpp) */
        P.extras.push_back("Import 1994 save..."), P.keys.push_back(11);
    if (extras & SAVE_BROWSER_MORE)
        P.extras.push_back("Quick save and autosaves..."), P.keys.push_back(12);
    int list_h = TOP + ROW * (int)P.keys.size() + 6, side_h = TOP + BOX_H + 4 + 11 + 4 * 8 + 6;
    P.h = list_h > side_h ? list_h : side_h;
    P.x0 = (screen_w() - WIDTH) / 2;
    P.y0 = (screen_h() - P.h) / 2;
    if (P.y0 < 0)
        P.y0 = 0;
    /* what the page covers, kept in the port's own memory */
    std::vector<uint8_t> under((size_t)(WIDTH * P.h));
    for (int y = 0; y < P.h; y++)
        memcpy(&under[(size_t)(y * WIDTH)], screen_px(P.x0, P.y0 + y), WIDTH);
    /* a popup to the world view's window (canvas.h): drawn where it is, not through the camera */
    canvas_saved_under(&g_screen_port, P.x0, P.y0, WIDTH, P.h);
    int sel = 0, n = (int)P.keys.size(), result = -1;
    int mouse_x = g_mouse_x, mouse_y = g_mouse_y; /* where the pointer was: only a move chooses */
    input_reset();
    draw(P, sel);
    while (result < 0) {
        check_music();
        poll_input(0);
        int at = row_at(P, g_mouse_x, g_mouse_y);
        int was = sel;
        bool moved = g_mouse_x != mouse_x || g_mouse_y != mouse_y;
        mouse_x = g_mouse_x, mouse_y = g_mouse_y;
        /* the bar follows the pointer over the rows (and the held button), so the picture and the
         * facts of the row under it show; resting, it leaves the keys' choice alone */
        if ((moved || g_mouse_pressed || g_mouse_held) && at >= 0)
            sel = at;
        if (g_mouse_clicked) { /* the release on a row takes it; outside the page, none */
            if (at >= 0)
                result = P.keys[(size_t)(sel = at)];
            else if (g_mouse_x < P.x0 || g_mouse_x >= P.x0 + WIDTH || g_mouse_y < P.y0
                     || g_mouse_y >= P.y0 + P.h)
                result = 0;
        }
        if (result < 0 && key_ready()) {
            int key = key_get();
            if (key == KEY_ESC)
                result = 0;
            else if (key == KEY_UP)
                sel = (sel + n - 1) % n;
            else if (key == KEY_DOWN)
                sel = (sel + 1) % n;
            else if (key == KEY_HOME)
                sel = 0;
            else if (key == KEY_END)
                sel = n - 1;
            else if (key == KEY_RETURN || key == ' ')
                result = P.keys[(size_t)sel];
        }
        if (sel != was && result < 0)
            draw(P, sel);
        sync_frame(0, 0);
    }
    {
        CanvasRestore tags(&g_screen_port, P.x0, P.y0, WIDTH, P.h); /* the tags under it back too */
        for (int y = 0; y < P.h; y++)
            memcpy(screen_px(P.x0, P.y0 + y), &under[(size_t)(y * WIDTH)], WIDTH);
    }
    screen_update((int16_t)P.x0, (int16_t)P.y0, (int16_t)P.x0, (int16_t)P.y0, WIDTH, (int16_t)P.h);
    return (int16_t)result;
}

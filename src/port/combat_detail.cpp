/* combat_detail.cpp -- the full combat analysis (combat_detail.h): each side's unit, a line for
 * every step that changed its strength, by its share there, the side's combat strength, and the
 * attacker's chance to win. Drawn as the original's window is (combat_analysis.cpp): the same
 * frame, title, icons and columns, taller when it has more lines.
 *
 * The window does to the game what the original's does, so the switch changes nothing but the
 * picture: it makes the fight's colony and village the current ones, the colony of the square
 * current again for its unrest, and clears the defender's terrain bit when the attacker had the
 * ambush. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "port.h"
#include "combat_detail.h"
#include "i18n.h"
#include "canvas.h"
#include "combat/combat.h"
#include "colony/colony.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "map/map.h"
#include "natives/natives.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"

namespace {

struct Step {
    int note;
    int before, after;
};

struct Side {
    int base = 0;
    std::vector<Step> steps;
};

Side s_side[2];
bool s_shown = false;     /* opencol's switch (settings.cpp); the tests' program shows the original's */
bool s_difficulty = true; /* the difficulty level's steps listed (settings.cpp) */

/* the game draws a string through an 80-byte buffer on its stack (draw_text's): every string
 * drawn here is cut to 79 */
enum { DRAWN_MAX = 79 };

enum { ICON_MUSKETS = 38, ROW_MAX = 20, ROW_MIN = 10, SCREEN_ROWS = 168 };

void draw_left(const std::string &s, int x, int y)
{
    char buf[DRAWN_MAX + 1];
    snprintf(buf, sizeof buf, "%s", s.c_str());
    draw_string(buf, (int16_t)x, (int16_t)y, g_colour_table[0]);
}

void draw_right(const std::string &s, int x, int y)
{
    char buf[DRAWN_MAX + 1];
    snprintf(buf, sizeof buf, "%s", s.c_str());
    draw_string_right(buf, (int16_t)x, (int16_t)y, g_colour_table[1]);
}

std::string word(int16_t w)
{
    return (const char *)strings(w);
}

/* a strength in eighths as the game's units: 7.0, 3.5 */
std::string strength(int v)
{
    int tenths = (v * 10 + 4) / 8;
    char buf[16];
    snprintf(buf, sizeof buf, "%d.%d", tenths / 10, tenths % 10);
    return buf;
}

/* a step's share: +50%, -33%; from nothing, the strength it gave */
std::string share(const Step &s)
{
    char buf[16];
    if (s.before <= 0)
        return "+" + strength(s.after);
    int pct = (int)((s.after - s.before) * 100L + (s.after >= s.before ? s.before / 2 : -(s.before / 2)))
        / s.before;
    snprintf(buf, sizeof buf, "%+d%%", pct);
    return buf;
}

/* the attacker's chance to win, in whole percent: never 0 or 100 when the roll can go either way */
int win_chance(int attack, int defence, int held)
{
    if (held || attack <= 0)
        return 0;
    if (defence <= 0)
        return 100;
    int pct = (attack * 100 + (attack + defence) / 2) / (attack + defence);
    return pct < 1 ? 1 : pct > 99 ? 99 : pct;
}

/* what a line's icon draws: the side's unit, the square, the fight's colony and village */
struct Ctx {
    int16_t unit;
    int16_t x, y;
    int16_t colony, settlement;
};

/* a line of the window: its icon's room and drawing, its words, its value */
struct Line {
    std::string text, value;
    int icon_w = 0;
    void (*draw_icon)(int x, int y, const Ctx &) = nullptr;
};

void icon_unit(int x, int y, const Ctx &c)
{
    piece_draw(c.unit, 0, (int16_t)x, (int16_t)y, 0, 100);
}

void icon_muskets(int x, int y, const Ctx &)
{
    draw_icon(ICON_MUSKETS, (IconSheet__v2 *)(g_icons__far_void), &g_screen_port, (int16_t)x,
              (int16_t)(y + 2));
}

void icon_bombard(int x, int y, const Ctx &c)
{
    int16_t col = find_colony(c.x, c.y);
    int ship = !(col >= 0 && !(g_colonies[col].status & 0x40));
    draw_icon(g_unit_types[ship ? UNIT_MAN_O_WAR : UNIT_ARTILLERY].icon, (IconSheet__v2 *)(g_icons__far_void),
              &g_screen_port, (int16_t)x, (int16_t)y);
}

void icon_terrain(int x, int y, const Ctx &c)
{
    port_blit_xy((int16_t)((c.x - g_view_x0 + g_map_scr_x) * g_tile_w),
                 (int16_t)((c.y - g_view_y0 + g_map_scr_y) * g_tile_h), (int16_t)x, g_europe_port,
                 g_screen_port, (int16_t)y, g_tile_w, g_tile_h);
}

void icon_colony(int x, int y, const Ctx &c)
{
    FortDraw(c.colony, (int16_t)x, (int16_t)y, g_screen_port, 100, 0, 0);
}

void icon_settlement(int x, int y, const Ctx &c)
{
    TeepeeDraw(c.settlement, (int16_t)x, (int16_t)y, g_screen_port, 100);
}

/* a step's line: its words and icon by what it is */
Line step_line(int side, const Step &s, int16_t unit)
{
    Line l;
    int flags = g_combat_flags[side];
    switch (s.note) {
    case NOTE_MUSKETS:
        l.text = word(g_goods_name_word[GOODS_MUSKETS]);
        l.icon_w = 8, l.draw_icon = icon_muskets;
        break;
    case NOTE_DAMAGED:
        l.text = word(g_misc_words[MISC_DAMAGED]);
        break;
    case NOTE_VETERAN:
        l.text = word(g_misc_words[MISC_VETERAN]);
        break;
    case NOTE_DRAKE:
        l.text = word(g_misc_words[MISC_DRAKE]);
        break;
    case NOTE_CARGO:
        l.text = word(g_misc_words[MISC_CARGO]) + ": " + std::to_string(g_units[unit].cargo_count);
        break;
    case NOTE_SETTLEMENT:
        l.text = word(g_level[(flags & 0x20) ? LEVEL_CAPITAL_WORDS : g_cur_tribe_rec->level].settlement);
        l.icon_w = 20, l.draw_icon = icon_settlement;
        break;
    case NOTE_COLONY:
        l.text = has_building(BUILDING_STOCKADE) ? word(g_buildings[best_building(0)].name)
                                                 : word(g_misc_words[MISC_COLONY]);
        l.icon_w = 20, l.draw_icon = icon_colony;
        break;
    case NOTE_TERRAIN:
        l.text = word(g_misc_words[MISC_TERRAIN]);
        l.icon_w = 17, l.draw_icon = icon_terrain;
        break;
    case NOTE_FORTIFIED:
        l.text = word(g_misc_words[MISC_FORTIFIED]);
        break;
    case NOTE_AMBUSH:
        l.text = word(g_misc_words[MISC_AMBUSH]);
        l.icon_w = 17, l.draw_icon = icon_terrain;
        break;
    case NOTE_ATTACK_BONUS:
        l.text = word(g_misc_words[MISC_ATTACK_BONUS]);
        break;
    case NOTE_DIFFICULTY:
        l.text = tr("combat.difficulty");
        break;
    case NOTE_FATIGUE:
        l.text = word(g_misc_words[MISC_FATIGUE]);
        break;
    case NOTE_ARTILLERY_IN_OPEN:
        l.text = word(g_misc_words[MISC_ARTILLERY_IN_OPEN]);
        break;
    case NOTE_SPAIN:
        l.text = word(g_misc_words[MISC_SPAIN_BONUS]);
        break;
    case NOTE_UNARMED:
        l.text = tr("combat.unarmed");
        break;
    case NOTE_ARTILLERY_VS_RAID:
        l.text = word(g_misc_words[MISC_ARTILLERY_VS_RAID]);
        break;
    case NOTE_BOMBARD:
        l.text = word(g_misc_words[MISC_BOMBARD]);
        l.icon_w = 16, l.draw_icon = icon_bombard;
        break;
    case NOTE_TORY_UNREST:
        l.text = word(g_misc_words[MISC_TORY_UNREST]);
        break;
    case NOTE_REBEL_UNREST:
        l.text = word(g_misc_words[MISC_REBEL_UNREST]);
        break;
    case NOTE_REGULARS:
        l.text = tr("combat.regulars");
        break;
    case NOTE_EARLY_YEARS:
        l.text = tr("combat.early_years");
        break;
    case NOTE_LAST_COLONY:
        l.text = tr("combat.last_colony");
        break;
    case NOTE_MAIN_COLONY:
        l.text = tr("combat.main_colony");
        break;
    }
    l.value = share(s);
    return l;
}

/* side's lines: its unit and own strength, its steps, its combat strength (and the attacker's
 * chance) */
std::vector<Line> side_lines(int side, int16_t unit, int total, int chance)
{
    std::vector<Line> lines;
    Line head;
    head.text =
        (g_combat_flags[side] & 0x200) ? word(job_name(g_units[unit].spec)) : word(unit_type_of(unit).name);
    head.value = std::to_string(s_side[side].base / 8);
    head.icon_w = 17, head.draw_icon = icon_unit;
    lines.push_back(head);
    for (const Step &s : s_side[side].steps)
        if (s.note != NOTE_DIFFICULTY || s_difficulty)
            lines.push_back(step_line(side, s, unit));
    Line sum;
    sum.text = word(g_misc_words[MISC_COMBAT]);
    sum.value = strength(total);
    lines.push_back(sum);
    if (chance >= 0) {
        Line odds;
        odds.text = tr("combat.win_chance");
        odds.value = std::to_string(chance) + "%";
        lines.push_back(odds);
    }
    return lines;
}

} // namespace

extern "C" void combat_note_base(int side, int base)
{
    s_side[side].base = base;
    s_side[side].steps.clear();
}

extern "C" void combat_note(int side, int note, int before, int after)
{
    if (before != after)
        s_side[side].steps.push_back({note, before, after});
}

extern "C" void combat_note_defence(int str, int bonus)
{
    int fortified = (g_combat_flags[1] & 0x2000) ? 2 : 0;
    int place = bonus - fortified;
    int note = (g_combat_flags[1] & 8) ? NOTE_SETTLEMENT
        : (g_combat_flags[1] & 0x40)   ? NOTE_COLONY
                                       : NOTE_TERRAIN;
    int at_place = (int16_t)((place + 4) * str) >> 2;
    combat_note(1, note, str, at_place);
    combat_note(1, NOTE_FORTIFIED, at_place, (int16_t)((bonus + 4) * str) >> 2);
}

extern "C" int combat_note_total(int side)
{
    return s_side[side].steps.empty() ? s_side[side].base : s_side[side].steps.back().after;
}

extern "C" int combat_note_steps(int side, int *out, int max)
{
    int n = 0;
    for (const Step &st : s_side[side].steps)
        if (n < max) {
            out[3 * n] = st.note, out[3 * n + 1] = st.before, out[3 * n + 2] = st.after;
            n++;
        }
    return (int)s_side[side].steps.size();
}

extern "C" int combat_difficulty_shown(void)
{
    return s_difficulty;
}

extern "C" void combat_difficulty_show(int on)
{
    s_difficulty = on != 0;
}

extern "C" int combat_detail_shown(void)
{
    return s_shown;
}

extern "C" void combat_detail_show(int on)
{
    s_shown = on != 0;
}

extern "C" void combat_detail_window(int16_t u0, int16_t u1, int16_t x, int16_t y, int16_t colony,
                                     int16_t settlement, int16_t attack, int16_t defence, int16_t held)
{
    /* what the original's window does to the game (combat_analysis.cpp) */
    if (colony >= 0)
        set_colony(colony);
    if (settlement >= 0)
        set_village(settlement);
    if (g_combat_flags[0] & 0x80)
        g_combat_flags[1] &= 0xff7f;
    if (g_combat_flags2[0] & 2)
        set_colony(find_colony(x, y));

    std::vector<Line> lines[2] = {side_lines(0, u0, attack, win_chance(attack, defence, held)),
                                  side_lines(1, u1, defence, -1)};
    int n = (int)(lines[0].size() > lines[1].size() ? lines[0].size() : lines[1].size());
    int rh = SCREEN_ROWS / n;
    rh = rh > ROW_MAX ? ROW_MAX : rh < ROW_MIN ? ROW_MIN : rh;

    int16_t wh = (int16_t)(n * rh + 26), ww = 214;
    int16_t wy = (int16_t)(LAYOUT_CY(100) - (wh >> 1)), wx = (int16_t)LAYOUT_CX(53);
    popup_frame(0, wx, wy, ww, wh);
    int top = wy + 3, left = LAYOUT_CX(56);
    draw_centered(strings(g_misc_words[MISC_COMBAT_ANALYSIS]), (int16_t)left, 208, (int16_t)(top + 6),
                  g_colour_table[0]);

    Ctx ctx[2] = {{u0, x, y, colony, settlement}, {u1, x, y, colony, settlement}};
    for (int side = 0; side < 2; side++) {
        int col = (side == 0 ? 2 : 104) + left, row = top + 20;
        for (const Line &l : lines[side]) {
            int x1 = col;
            if (l.draw_icon) {
                l.draw_icon(x1, row, ctx[side]);
                x1 += l.icon_w;
            }
            int ty = row + rh / 2 - 4;
            draw_left(l.text, x1, ty);
            draw_right(l.value, col + 0x50, ty);
            row += rh;
        }
    }
    screen_update(0, 0, 0, 0, SCREEN_W, SCREEN_H);
    wait_for_key();
    main_screen_redraw();
}

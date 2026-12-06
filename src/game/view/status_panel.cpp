/* view/status_panel.cpp -- the status panel beside the map.
 *
 * From decomp/src/ovl09_42c50. */
#include <string> /* (before port.h) */
#include <vector>
#include "port.h"
#include "view/view.h"
#include "colony/colony.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "ui/ui.h"
#include "units/units.h"
#include "village_notes.h" /* opencol: the village notes */
#include "canvas.h"
#include "scroll_list.h" /* opencol: the units scroll */
#include "sidebar_units.h"

void status_clear(void)
{
    if (g_wood_tile == 0)
        fill_rect(LAYOUT_R(241), 50, 79, g_screen_port, LAYOUT_B(150), 34);
    else
        fill_rect_tiled(g_screen_port, *g_wood_tile, LAYOUT_R(241), 50, 79, LAYOUT_B(150), 0, 0);
    frame_rect(LAYOUT_R(240), 49, SCREEN_W, g_screen_port, SCREEN_H, 0);
}

void status_flush(void)
{
    screen_update(LAYOUT_R(241), 50, LAYOUT_R(241), 50, 79, LAYOUT_B(150));
}

void InfoTerrain(int16_t kind, int16_t *px, int16_t *py)
{
    DOS_LOCAL(char, buf, [0x50]);

    buf[0] = 0;
    open_string(buf);
    say_terrain(buf, kind);
    close_string(buf);
    draw_string_plain(buf, *px, *py);
    *py += g_font->height + 1;
}

void InfoTerrain2(int16_t kind, int16_t *px, int16_t *py)
{
    DOS_LOCAL(char, buf, [0x50]);

    buf[0] = 0;
    open_string(buf);
    say_string(buf, g_feature_words[kind]);
    close_string(buf);
    draw_string_plain(buf, *px, *py);
    *py += g_font->height + 1;
}

void status_title(int16_t update)
{

    draw_string(strings(g_misc_words[MISC_END_OF_TURN]), LAYOUT_R(242), g_end_turn_y,
                g_cursor_visible ? 15 : 0);
    if (update)
        screen_update(LAYOUT_R(241), g_end_turn_y, LAYOUT_R(241), g_end_turn_y, 79, g_font->height);
}

void InfoCargo(int16_t u, int16_t x, int16_t y)
{
    int16_t n;
    DOS_LOCAL(int16_t, key, [6]);
    int16_t good;
    int16_t icon;
    int16_t i;
    int16_t amt;
    int16_t which;
    int16_t val;
    DOS_LOCAL(uint8_t, sorted, [6]);

    n = g_units[u].cargo_count;
    for (i = 0; i < n; i++) {
        sorted[i] = (uint8_t)i;
        good = get_cargo(u, i);
        amt = get_cargo_amount(u, i);
        val = g_goods_value[unit_nation(u)][good] << 4;
        if (good == GOODS_MUSKETS)
            val = 0;
        if (good == GOODS_TOOLS)
            val = 0;
        if (good == GOODS_HORSES)
            val = 1;
        key[i] = val * amt;
    }
    sort_16x16(n, (char *)(sorted), (uint16_t *)(key));
    for (i = 0; i < n; i++) {
        which = sorted[i];
        good = get_cargo(u, which);
        amt = get_cargo_amount(u, which);
        icon = amt >= 100 ? 23 : 39;
        draw_icon(icon + good, (IconSheet__v2 *)(g_icons), &g_screen_port, x, y);
        x += (int16_t)(g_icons->icon[icon + good].w + 1);
    }
}

void say_where(char *buf, int16_t x, int16_t y, int16_t nation, int16_t flag)
{
    if (!on_map(x, y)) {
        if (nation >= 0 && (char)(nation - 20) == (char)x)
            say_string(buf, g_nation_name_word[nation]);
        else
            say_string(buf, g_misc_words[MISC_HIGH_SEAS]);
    } else if (terrain_at(x, y) == TERRAIN_SEA_LANE && flag != 0) {
        say_string(buf, g_nation_name_word[nation]);
    } else {
        g_cur_colony_idx = find_colony(x, y);
        if (g_cur_colony_idx >= 0)
            strcpy(buf, g_colonies[g_cur_colony_idx].name);
        else {
            open_string(buf);
            say_number(buf, x);
            comma_string(buf);
            say_number(buf, y);
            close_string(buf);
        }
    }
}

void say_special(char *buf, int16_t u, int16_t flag)
{
    DOS_LOCAL(int16_t, special, );
    int16_t type;
    int16_t id;

    special = g_units[u].spec;
    type = g_units[u].type;
    if (special == JOB_COLONIST_ALT)
        special = JOB_COLONIST;
    id = g_spec_recs[special].name;
    if (type != UNIT_COLONISTS && flag == 0 && any_spec(special) == 0)
        id = -1;
    if ((type == UNIT_SOLDIERS || type == UNIT_DRAGOONS) && special == JOB_SOLDIER)
        id = g_misc_words[MISC_VETERAN];
    if (type == UNIT_SCOUTS && special == JOB_SCOUT)
        id = g_misc_words[MISC_EXPERT];
    if (type == UNIT_MISSIONARIES && special == JOB_MISSIONARY)
        id = g_misc_words[MISC_EXPERT];
    if (id >= 0)
        say_string(buf, id);
}

/* The sidebar. The original's redraw sorts the stack under the cursor first (an update), and sets
 * the current colony (and, in debug, tribe) as it draws them: status_redraw, where the original
 * calls it. status_draw is the same picture drawn changing nothing (draw_check.h). */
/* a unit's line in the sidebar's list, at y0: its piece, and its tools, its job, its gold, its cargo
 * or its name, and its orders */
static void status_unit_row(int16_t uh, int16_t x0, int16_t y0, char *text)
{
    int16_t pflags;
    int16_t xt = x0;
    int16_t yt;
    int16_t to_x;
    int16_t to_y;

    pflags = 0;
    piece_draw(uh, pflags, xt, y0, 16, 100);
    xt += 18;
    if (g_units[uh].type == UNIT_PIONEERS) {
        text[0] = 0;
        if (g_units[uh].spec == JOB_PIONEER) {
            say_string(text, g_misc_words[MISC_EXPERT]);
            space_string(text);
        }
        say_number(text, g_units[uh].hold.w.tools);
        space_string(text);
        say_string(text, g_goods_name_word[GOODS_TOOLS]);
        draw_string(text, xt, y0 + 4, g_colour_table[6]);
    } else if (job_of_unit(uh) >= 0) {
        text[0] = 0;
        say_special(text, uh, 0);
        draw_string(text, xt, y0 + 4, g_colour_table[6]);
    } else if (g_units[uh].type == UNIT_TREASURE_TRAIN) {
        text[0] = 0;
        say_string(text, g_ctitle_word[CTITLE_GOLD]);
        space_string(text);
        say_number(text, (uint8_t)g_units[uh].spec * 100);
        draw_string(text, xt, y0 + 4, g_colour_table[6]);
    } else if (unit_type_of(uh).holds != 0 && g_units[uh].cargo_count != 0)
        InfoCargo(uh, xt, y0);
    else {
        text[0] = 0;
        say_string(text, unit_type_of(uh).name);
        draw_string(text, xt, y0 + 4, g_colour_table[6]);
    }
    yt = (y0 + 16) - g_font->height;
    to_x = g_units[uh].dest_x;
    to_y = g_units[uh].dest_y;
    text[0] = 0;
    if (g_game.reveal_all != 0 && (((uint8_t *)&g_game.game_flags)[1] & 0x20)) {
        say_number(text, uh);
        space_string(text);
    }
    if (g_units[uh].orders == ORDERS_GOTO || g_units[uh].orders == ORDERS_MISSION || g_units[uh].orders == 12
        || g_units[uh].orders == ORDERS_TRADE_ROUTE)
        say_where(text, to_x, to_y, unit_nation(uh), 1);
    else
        say_string(text, g_order_word[g_units[uh].orders]);
    if (g_units[uh].orders == ORDERS_TRADE_ROUTE) {
        space_string(text);
        open_string(text);
        say_number(text, get_unit_route(uh) + 1);
        close_string(text);
    }
    draw_string(text, xt, yt, g_colour_table[6]);
}

/* opencol: the sidebar's units as a list that scrolls (sidebar_units.h) */
struct StatusUnits {
    const std::vector<int16_t> *units;
    int16_t x0;
    char *text;
};

static void status_unit_row_at(int i, int y, void *ctx)
{
    const StatusUnits *r = (const StatusUnits *)ctx;
    status_unit_row((*r->units)[(size_t)i], r->x0, (int16_t)y, r->text);
}

void status_redraw(int16_t flush, int16_t own)
{
    DRAW_SURVEY("status_redraw");
    int16_t ysavef;
    int16_t missionary;
    int16_t amt;
    uint8_t map;
    int16_t mp;
    int16_t known;
    int16_t uh;
    int16_t pflags;
    int16_t village_levelb;
    int16_t nshown;
    DOS_LOCAL(int16_t, value, [16]);
    int16_t xt;
    int16_t goods;
    int16_t frac;
    int16_t owner;
    int16_t ter;
    int16_t k;
    int16_t tribe_v;
    int16_t res;
    DOS_LOCAL(int16_t, y0, );
    int16_t weight;
    DOS_LOCAL(int16_t, x0, );
    int16_t any;
    int16_t amount;
    int16_t u0;
    DOS_LOCAL(uint8_t, idx, [16]);
    DOS_LOCAL(char, text, [0x50]);
    int16_t lh;
    int16_t colony;
    int16_t sel;

    status_clear();
    u0 = top_unit_in_square(g_cursor_x, g_cursor_y);
    sort_stack_by_class(u0, 0); /* an update: the stack's order is the game's (draw_check.h) */
    u0 = top_unit(u0);
    known = (g_game.view_nation >= 4
             || (((int16_t)(0x10 << g_game.view_nation)) & site_get(g_cursor_x, g_cursor_y))
             || g_game.reveal_all != 0);
    y0 = 51;
    x0 = LAYOUT_R(242);
    lh = g_font->height + 1;
    text[0] = 0;
    say_string(text, g_season_word[g_game.season]);
    space_string(text);
    say_number(text, g_game.year);
    draw_string_plain(text, x0, y0);
    y0 += lh;
    text[0] = 0;
    say_string(text, g_ctitle_word[CTITLE_GOLD]);
    say_bucks(text, g_nations[own != 0 ? g_game.player_nation : g_game.view_nation].gold);
    space_string(text);
    space_string(text);
    say_string(text, g_ctitle_word[CTITLE_TAX]);
    space_string(text);
    say_number(text, g_nations[own != 0 ? g_game.player_nation : g_game.view_nation].tax);
    percent_string(text);
    draw_string_plain(text, x0, y0);
    y0 += lh;
    if (own == 0) { /* the square under the cursor */
        y0 += lh >> 1;
        sel = g_game.view_mode == VIEWMODE_UNIT;
        if (unit_nation(g_game.selected_unit) != (uint8_t)g_game.view_nation && g_game.reveal_all == 0)
            sel = 0;
        if (sel != 0) {
            uh = g_game.selected_unit;
            ysavef = y0;
            y0 += 2;
            piece_draw(uh, 0, x0, ysavef, 16, 100);
            xt = x0 + 18;
            text[0] = 0;
            say_string(text, g_info_label[INFO_LABEL_MOVES]);
            space_string(text);
            mp = move_rate(uh) - g_units[uh].moves_used;
            mp = max(mp, 0);
            frac = mp % 3;
            mp = mp / 3;
            if (mp != 0 || frac == 0) {
                say_number(text, mp);
                if (frac != 0)
                    space_string(text);
            }
            if (frac != 0) {
                say_number(text, frac);
                strcat(text, LIT("/3"));
            }
            draw_string_plain(text, xt, y0);
            y0 += lh;
            text[0] = 0;
            say_string(text, g_info_label[INFO_LABEL_LOCAT]);
            space_string(text);
            open_string(text);
            say_number(text, g_cursor_x);
            comma_string(text);
            say_number(text, g_cursor_y);
            close_string(text);
            if ((((uint8_t *)&g_game.game_flags)[1] & 0x20)
                && (g_game.reveal_all != 0 || g_game.view_override != 0)) {
                space_string(text);
                say_number(text, continent_at(g_cursor_x, g_cursor_y));
            }
            draw_string_plain(text, xt, y0);
            y0 = ysavef + 18;
            text[0] = 0;
            if (g_game.reveal_all != 0 && (((uint8_t *)&g_game.game_flags)[1] & 0x20)) {
                say_number(text, uh);
                space_string(text);
            }
            say_string(text, g_nation_abbrev[unit_nation(uh)]);
            space_string(text);
            say_string(text, unit_type_of(uh).name);
            draw_string_plain(text, x0, y0);
            y0 += lh;
            if (job_of_unit(uh) >= 0) {
                text[0] = 0;
                say_special(text, uh, 1);
                draw_string(text, x0, y0, g_colour_table[6]);
                y0 += lh;
            }
            if (g_units[uh].type == UNIT_PIONEERS) {
                text[0] = 0;
                open_string(text);
                say_number(text, g_units[uh].hold.w.tools);
                space_string(text);
                say_string(text, g_goods_name_word[GOODS_TOOLS]);
                close_string(text);
                draw_string(text, x0, y0, g_colour_table[6]);
                y0 += lh;
            }
            if (g_units[uh].type == UNIT_TREASURE_TRAIN) {
                text[0] = 0;
                open_string(text);
                say_string(text, g_ctitle_word[CTITLE_GOLD]);
                space_string(text);
                amt = (uint8_t)g_units[uh].spec;
                say_number(text, amt * 100);
                close_string(text);
                draw_string(text, x0, y0, g_colour_table[6]);
                y0 += lh;
            }
            text[0] = 0;
            say_string(text, g_order_word[g_units[uh].orders]);
            space_string(text);
            if (g_units[uh].orders == ORDERS_GOTO)
                say_where(text, g_units[uh].dest_x, g_units[uh].dest_y, unit_nation(uh), 1);
            else if (g_units[uh].orders == ORDERS_TRADE_ROUTE) {
                say_number(text, get_unit_route(uh) + 1);
                open_string(text);
                say_where(text, g_units[uh].dest_x, g_units[uh].dest_y, unit_nation(uh), 1);
                close_string(text);
            }
            draw_string(text, x0, y0, g_colour_table[6]);
            y0 += lh;
        } else {
            text[0] = 0;
            say_string(text, g_info_label[INFO_LABEL_LOCAT]);
            space_string(text);
            open_string(text);
            say_number(text, g_cursor_x);
            comma_string(text);
            say_number(text, g_cursor_y);
            close_string(text);
            if (g_game.reveal_all != 0 || g_game.view_override != 0) {
                space_string(text);
                say_number(text, continent_at(g_cursor_x, g_cursor_y));
            }
            draw_string_plain(text, x0, y0);
            y0 += lh;
            if (known != 0 && terrain_is_ocean(g_cursor_x, g_cursor_y) == 0) {
                text[0] = 0;
                owner = owner_of(g_cursor_x, g_cursor_y);
                if (owner < 0)
                    say_string(text, g_misc_words[MISC_WILDERNESS]);
                else if (owner < 4)
                    strcat(text, get_america_name(owner));
                else {
                    say_string(text, g_tribe[owner - 4].adjective);
                    space_string(text);
                    say_string(text, g_misc_words[MISC_LAND]);
                }
                draw_string_plain(text, x0, y0);
                y0 += lh;
            }
        }
        map = map_get(g_cursor_x, g_cursor_y);
        if (known == 0)
            InfoTerrain2(4, &x0, &y0);
        else {
            ter = terrain_at(g_cursor_x, g_cursor_y);
            if (ter == TERRAIN_OCEAN && continent_at(g_cursor_x, g_cursor_y) != 1)
                ter = -1;
            InfoTerrain(ter, &x0, &y0);
            if (map & 0x40) {
                if (map & 0x80)
                    InfoTerrain2(2, &x0, &y0);
                else
                    InfoTerrain2(3, &x0, &y0);
            }
            if (feature_get(g_cursor_x, g_cursor_y) & 0xa) {
                text[0] = 0;
                open_string(text);
                say_string(text, g_misc_words[MISC_ROAD]);
                close_string(text);
                draw_string_plain(text, x0, y0);
                y0 += lh;
            }
            if (feature_get(g_cursor_x, g_cursor_y) & 0x40) {
                text[0] = 0;
                open_string(text);
                say_string(text, g_misc_words[MISC_PLOWED]);
                close_string(text);
                draw_string_plain(text, x0, y0);
                y0 += lh;
            }
            res = resource_at(g_cursor_x, g_cursor_y);
            if (res != -1) {
                text[0] = 0;
                open_string(text);
                say_string(text, g_resource_name[res]);
                close_string(text);
                draw_string_plain(text, x0, y0);
                y0 += lh;
            }
            if (lost_city_at(g_cursor_x, g_cursor_y)) {
                text[0] = 0;
                open_string(text);
                say_string(text, g_misc_words[MISC_LOST_CITY_RUMOR]);
                close_string(text);
                draw_string_plain(text, x0, y0);
                y0 += lh;
            }
        }
        y0 += lh >> 1;
        if (sel != 0 && unit_type_of(g_game.selected_unit).holds != 0
            && g_units[g_game.selected_unit].cargo_count != 0) {
            text[0] = 0;
            say_string(text, g_info_label[INFO_LABEL_WITH]);
            xt = draw_string_plain(text, x0, y0 + 2) + 1;
            InfoCargo(g_game.selected_unit, xt, y0);
            y0 += (int16_t)(g_icons->icon[23].h + 1);
        }
        if (known != 0) {
            colony = find_colony(g_cursor_x, g_cursor_y);
            if (colony >= 0 && can_see(colony, g_game.view_nation)) {
                set_colony(colony);
                xt = x0 + 20;
                owner = g_cur_colony_rec->nation;
                FortDraw(colony, x0 + 2, y0, g_screen_port, 100, 0, 0);
                draw_string_plain(g_cur_colony_rec->name, xt, y0 + 10);
                y0 += g_font->height + 17;
                if (g_cur_colony_rec->nation == (uint8_t)g_game.view_nation || g_game.reveal_all != 0) {
                    text[0] = 0;
                    say_string(text, g_info_label[INFO_LABEL_WITH_2]);
                    for (k = nshown = 0; k < 16; k++) {
                        idx[k] = (uint8_t)k;
                        weight = g_goods_value[owner][k] << 4;
                        if (k == 15)
                            weight = 1;
                        if (k == 14)
                            weight = 1;
                        if (k == 8 && g_cur_colony_rec->stock[k] < 150)
                            weight = 0;
                        value[k] = min(g_cur_colony_rec->stock[k], 100) * weight;
                    }
                    sort_16x16(16, (char *)(idx), (uint16_t *)(value));
                    for (k = 15; k >= 0; k--) {
                        goods = idx[k];
                        amount = g_cur_colony_rec->stock[goods];
                        while (amount > 0) {
                            if (nshown < 5) {
                                if (nshown == 0)
                                    xt = draw_string_plain(text, x0, y0 + 2) + 1;
                                weight = 39;
                                if (amount >= 100)
                                    weight = 23;
                                draw_icon(weight + goods, (IconSheet__v2 *)(g_icons), &g_screen_port, xt, y0);
                                xt += (int16_t)(g_icons->icon[weight + goods].w + 1);
                                nshown++;
                            }
                            amount = 0;
                        }
                    }
                    if (nshown != 0)
                        y0 += (int16_t)(g_icons->icon[23].h + 1);
                    if (g_game.reveal_all != 0 || g_game.view_override >= 0) {
                        if (g_cur_colony_rec->wanted_goods >= 0) {
                            text[0] = 0;
                            say_string(text, g_misc_words[MISC_ASK]);
                            xt = draw_string_plain(text, x0, y0 + 2) + 1;
                            goods = g_cur_colony_rec->wanted_goods;
                            draw_icon(goods + 23, (IconSheet__v2 *)(g_icons), &g_screen_port, xt, y0);
                            xt += (int16_t)(g_icons->icon[goods + 23].w + 1);
                            y0 += (int16_t)(g_icons->icon[23].h + 1);
                        }
                    }
                }
            }
            tribe_v = find_village(g_cursor_x, g_cursor_y);
            if (tribe_v >= 0) {
                xt = x0 + 20;
                owner = g_settlements[tribe_v].owner - 4;
                TeepeeDraw(tribe_v, x0, y0, g_screen_port, 100);
                village_levelb = g_tribes[owner].level;
                missionary = g_settlements[tribe_v].mission & 0xf;
                if (g_settlements[tribe_v].flags & 4)
                    village_levelb = 4;
                draw_string_plain(strings(g_tribe[owner].adjective), xt, y0 + 4);
                draw_string_plain(strings(g_level[village_levelb].settlement), xt, y0 + 10);
                y0 += g_font->height + 17;
                if (g_settlements[tribe_v].mission >= 0) {
                    text[0] = 0;
                    if (g_game.view_nation != missionary)
                        say_string(text, get_name(missionary));
                    else if (g_settlements[tribe_v].mission & 0x10)
                        say_string(text, g_misc_words[MISC_EXPERT]);
                    else
                        say_string(text, get_name(missionary));
                    space_string(text);
                    say_string(text, g_misc_words[MISC_MISSION]);
                    draw_string_plain(text, x0, y0);
                    y0 += lh;
                }
                missionary = village_anger(tribe_v, 0);
                if (missionary >= 0) {
                    text[0] = 0;
                    say_string(text, g_misc_words[MISC_ALARMED_BY]);
                    space_string(text);
                    say_string(text, get_name(missionary));
                    draw_string_plain(text, x0, y0);
                    y0 += lh;
                }
                /* opencol: what your nation was told there */
                y0 = village_notes_draw(village_num(tribe_v), x0, y0);
            }
            xt = x0;
            if (u0 >= 0) {
                if (unit_nation(u0) == (uint8_t)g_game.view_nation || g_game.reveal_all != 0) {
                    any = 0;
                    if (settings_offered()) { /* opencol: every unit, in a list that scrolls */
                        std::vector<int16_t> units;
                        for (uh = u0; uh >= 0; uh = next_unit(uh))
                            if (g_game.view_mode == VIEWMODE_VIEW || g_game.selected_unit != uh)
                                units.push_back(uh);
                        ScrollList *list =
                            sidebar_units_list(g_cursor_x, g_cursor_y, u0, (int)units.size(), x0, y0,
                                               (int16_t)(LAYOUT_R(320) - x0), LAYOUT_B(200), 18);
                        scroll_list_keep(list);
                        StatusUnits rows = {&units, x0, text};
                        scroll_list_draw(list, status_unit_row_at, &rows);
                        y0 += (int16_t)min((int)units.size() * 18, list->clip_h);
                    } else
                        for (uh = u0; uh >= 0; uh = next_unit(uh)) {
                            if (g_game.view_mode == VIEWMODE_VIEW || g_game.selected_unit != uh) {
                                if (y0 >= LAYOUT_B(184)) {
                                    draw_string_plain(strings(g_misc_words[MISC_MORE]), x0, y0);
                                    break;
                                }
                                status_unit_row(uh, x0, y0, text);
                                xt = x0;
                                y0 += 18;
                            }
                        }
                    if (any != 0)
                        y0 += 18;
                } else if (((int16_t)(0x10 << g_game.view_nation)) & g_units[u0].flags) {
                    pflags = 0xa0;
                    piece_draw(u0, pflags, xt, y0, 16, 100);
                    xt += 18;
                    uh = u0;
                    owner = unit_nation(uh);
                    text[0] = 0;
                    if (g_units[uh].type != UNIT_PRIVATEER) {
                        say_string(text, get_adjective(owner));
                        draw_string_plain(text, xt, y0 + 4);
                    }
                    draw_string_plain(strings(unit_type_of(uh).name), xt, y0 + 10);
                    y0 += 18;
                }
            }
        }
        y0 += lh;
        if (g_debug_flags & 1) {
            for (k = 0; k < 8; k++) {
                set_tribe(k);
                if (!(g_tribes[k].flags & 0x80)) {
                    text[0] = 0;
                    say_string(text, get_name(g_cur_tribe_nation));
                    space_string(text);
                    say_number(text, pissed(k, g_game.view_nation));
                    draw_string_plain(text, x0, y0);
                    y0 += lh;
                }
            }
        }
    }
    if (g_game.end_of_turn_pending != 0) {
        g_end_turn_y = y0 = min((int16_t)(LAYOUT_B(198) - g_font->height), y0);
        status_title(0);
    }
    if (flush)
        status_flush();
}

void status_draw(int16_t flush, int16_t own)
{
    PURE_DRAW("status_draw");
    status_redraw(flush, own);
}

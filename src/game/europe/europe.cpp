/* europe/europe.cpp -- Europe: the docks, the market, recruiting, buying and training.
 *
 * From decomp/src/ovl04_30550. */
#include "port.h"
#include "europe/europe.h"
#include "colony/colony.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "map/map.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "start/start.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"

void set_europe(int16_t n)
{
    g_cur_nation = n;
    g_cur_nation_rec = &g_nations[g_cur_nation];
}

int16_t europe_ask_price(int16_t goods)
{
    int16_t p;

    p = g_goods[goods].spread + g_cur_nation_rec->price[goods];
    return max(p, 0);
}

int16_t europe_bid_price(int16_t goods)
{
    int16_t p;

    p = g_cur_nation_rec->price[goods] - 1;
    return max(p, 0);
}

void europe_adjust_prices(int16_t reset, int16_t only)
{
    int32_t cur;
    int32_t totaln;
    int8_t lim;
    DOS_LOCAL(int32_t, sold2, [16]);
    int32_t target;
    int16_t moved;
    int16_t n9;
    int16_t sign;
    int32_t vol;
    int8_t cap;
    DOS_LOCAL(int16_t, good, );
    int16_t drift5;
    int16_t step;

    for (good = 0; good < GOODS_COUNT; good++) {
        sold2[good] = g_game.base_sales[good];
        for (n9 = 0; n9 < NATION_EUROPEAN_COUNT; n9++)
            sold2[good] += max(g_nations[n9].sold[good], 0L);
        if (reset == 0 && g_cur_nation == NATION_ENGLAND)
            g_game.base_sales[good] -= (int16_t)(sold2[good] >> 7);
    }
    totaln = sold2[9] + sold2[10] + sold2[11] + sold2[12];
    totaln = max(totaln, 1L);
    for (good = 9; good <= 12; good++) {
        if (only >= 0 && good != only)
            continue;
        sold2[good] = max(sold2[good], 1L);
        target = totaln * 3 / sold2[good];
        cur = (int32_t)g_cur_nation_rec->price[good];
        sign = (int16_t)cur - (int16_t)target;
        sign = sign > 0 ? 1 : sign < 0 ? -1 : 0;
        step = (g_goods[good].down + g_goods[good].up) / 2;
        if (reset != 0) {
            target = max((int32_t)g_goods[good].price_min, target);
            target = min((int32_t)g_goods[good].price_max, target);
            g_cur_nation_rec->price[good] = (int8_t)target;
        } else
            g_cur_nation_rec->drift[good] += (int16_t)((sign * step) * 100);
    }
    if (reset != 0)
        return;
    totaln = (sold2[4] >> 1) + sold2[1] + sold2[2] + sold2[3];
    totaln = max(totaln, 1L);
    for (good = 1; good <= 4; good++) {
        if (only >= 0 && good != only)
            continue;
        vol = sold2[good];
        if (good == GOODS_FURS)
            vol = vol >> 1;
        vol = max(vol, 1L);
        target = totaln * 3 / vol;
        if (good == GOODS_FURS) {
            if (g_game.year < 1700)
                target++;
            if (g_game.year < 1600)
                target++;
        }
        cur = (int32_t)g_cur_nation_rec->price[good];
        sign = (int16_t)cur - (int16_t)target;
        sign = sign > 0 ? 1 : sign < 0 ? -1 : 0;
        step = (g_goods[good].down + g_goods[good].up) / 2;
        g_cur_nation_rec->drift[good] += (int16_t)(sign * step);
    }
    for (good = 0; good < GOODS_COUNT; good++) {
        if (only >= 0 && good != only)
            continue;
        cap = g_goods[good].price_max;
        if (good >= 14 && !HUMAN(g_cur_nation)) {
            cap += (g_game.difficulty - 4) * 2 + ((int16_t)(g_game.turn_counter - 600)) / 100;
            if (only < 0 && g_cur_nation_rec->price[good] > cap)
                g_cur_nation_rec->drift[good] += g_goods[good].down * 100;
        }
        moved = 0;
        drift5 = g_goods[good].drift;
        if (g_cur_nation == NATION_NETHERLANDS && (g_game.turn_counter & 1))
            drift5 = drift5 * 2;
        step = g_goods[good].up * -100;
        g_cur_nation_rec->drift[good] += drift5;
        if (g_cur_nation_rec->drift[good] <= step) {
            g_cur_nation_rec->drift[good] -= step;
            if (g_cur_nation_rec->price[good] < cap) {
                g_cur_nation_rec->price[good]++;
                if (HUMAN(g_cur_nation)) {
                    popup_say(0, g_goods_name_word[good]);
                    popup_say(1, g_nation_name_word[g_cur_nation]);
                    set_text_arg_l(0, (int32_t)europe_bid_price(good));
                    popm(LIT("PRICEUP"), DUDE_TRADE);
                }
            }
        }
        if (moved == 0) {
            step = g_goods[good].down * 100;
            if (g_cur_nation_rec->drift[good] >= step) {
                g_cur_nation_rec->drift[good] -= step;
                if (g_cur_nation_rec->price[good] > g_goods[good].price_min) {
                    g_cur_nation_rec->price[good]--;
                    if (HUMAN(g_cur_nation)) {
                        popup_say(0, g_goods_name_word[good]);
                        popup_say(1, g_nation_name_word[g_cur_nation]);
                        set_text_arg_l(0, (int32_t)europe_bid_price(good));
                        popm(LIT("PRICEDOWN"), DUDE_TRADE);
                    }
                }
            }
        }
        if (only >= 0)
            g_cur_nation_rec->drift[good] -= drift5;
        if (!HUMAN(g_cur_nation)) {
            lim = 25;
            if (good == GOODS_MUSKETS || good == GOODS_TOOLS || good == GOODS_HORSES) {
                lim = (((4 - g_game.difficulty) * 3) >> 1) + 3;
                g_cur_nation_rec->price[good] = min(lim, g_cur_nation_rec->price[good]);
            }
        }
        g_goods_value[g_cur_nation][good] = max(g_cur_nation_rec->price[good] - 1, 0);
    }
}

int16_t boycott(int16_t goods)
{
    return g_cur_nation_rec->boycott & (1 << goods);
}

int16_t num_cargo_vessels(int16_t *damaged)
{
    int16_t num;
    int16_t u;

    num = 0;
    *damaged = 0;
    u = top_unit_in_square(g_cur_nation - 20, g_cur_nation - 20);
    while (u >= 0) {
        if (unit_type_of(u).holds != 0) {
            if ((g_units[u].flags2 & 0x80) && g_units[u].type != UNIT_ARTILLERY)
                (*damaged)++;
            num++;
        }
        u = next_unit(u);
    }
    return num;
}

int16_t nth_europe_vessel(int16_t n)
{
    int16_t pick;
    int16_t i;
    int16_t cur;

    i = -1;
    pick = -1;
    cur = top_unit_in_square(g_cur_nation - 20, g_cur_nation - 20);
    while (cur >= 0) {
        if (unit_type_of(cur).holds != 0) {
            if (++i == n)
                pick = cur;
        }
        cur = next_unit(cur);
    }
    return pick;
}

int16_t nth_land_unit(int16_t n)
{
    int16_t pick;
    int16_t cur;
    int16_t k;

    k = -1;
    pick = -1;
    cur = top_unit_in_square(g_cur_nation - 20, g_cur_nation - 20);
    while (cur >= 0) {
        if (!unit_is_ship(cur)) {
            if (++k == n)
                pick = cur;
        }
        cur = next_unit(cur);
    }
    return pick;
}

int16_t unit_from_docks(int16_t code)
{
    int16_t type;
    int16_t diff;
    int16_t made_u;

    type = UNIT_COLONISTS;
    if (code == 20)
        type = UNIT_PIONEERS;
    if (code == 24)
        type = UNIT_MISSIONARIES;
    if (code == 22)
        type = UNIT_SCOUTS;
    if (code == 21) {
        type = UNIT_SOLDIERS;
        diff = HUMAN(g_cur_nation) ? g_game.difficulty : 1;
        if (rand_range(0, diff + 4) == 0)
            type = UNIT_DRAGOONS;
    }
    made_u = create_unit(type, g_cur_nation, g_cur_nation - 20, g_cur_nation - 20);
    if (made_u >= 0) {
        g_units[made_u].orders = ORDERS_SENTRY;
        g_units[made_u].spec = (uint8_t)code;
        if (type == UNIT_PIONEERS)
            g_units[made_u].hold.amount[5] = 100;
    }
    return made_u;
}

void reset_europe_units(void)
{
    int16_t u;

    g_land_unit_count = 0;
    for (u = top_unit_in_square(g_cur_nation - 20, g_cur_nation - 20); u >= 0; u = next_unit(u)) {
        if (!unit_is_ship(u))
            g_land_unit_count++;
    }
    if (g_land_unit_count != 0 && g_land_unit_index >= g_land_unit_count)
        g_land_unit_index = 0;
}

void compute_europe_parameters(void)
{
    g_ships_in_port = num_cargo_vessels(&g_damaged_in_port);
    g_europe_selected_ship = g_europe_ship_highlight = 0;
    reset_europe_units();
}

void europe_restore(int16_t x, int16_t y, int16_t w, int16_t h)
{
    port_blit(x, y, w, g_europe_port, g_screen_port, h);
}

void europe_load_backdrop(void)
{
    if (load_picture(LIT("EUROPE"), g_europe_port, 0))
        fatal_error(-83, 2, 43, 0L, 0L);
}

void europe_label_cargo(int16_t goods)
{
    DOS_LOCAL(char, label, [0x50]);
    int16_t left;
    int16_t ypos9;
    int16_t centre5;
    int16_t w1;
    int16_t height;
    int16_t ext;

    label[0] = 0;
    say_string(label, g_goods_name_word[goods]);
    space_string(label);
    open_string(label);
    if (boycott(goods) != 0)
        say_string(label, g_misc_words[MISC_BOYCOTT]);
    else {
        say_string(label, g_misc_words[MISC_BIDDING]);
        space_string(label);
        say_number(label, europe_bid_price(goods));
        comma_string(label);
        say_string(label, g_misc_words[MISC_ASKING]);
        space_string(label);
        say_number(label, europe_ask_price(goods));
    }
    close_string(label);
    centre5 = (goods * 19) + 10;
    ext = text_width(0, g_font, label) - 1;
    w1 = ext + 2;
    left = centre5 - (w1 >> 1);
    left = minimax(left, 0, 305 - w1);
    ypos9 = 193;
    height = 7;
    fill_rect(left, ypos9, w1, g_screen_port, height, 0);
    text_colors(-1, 15, 15, 15);
    draw_text(&g_screen_port, left + 1, 194, (uint8_t *)(g_font), label, 0);
}

void europe_draw_title(int16_t refresh)
{
    DOS_LOCAL(char, label, [0x50]);
    DOS_LOCAL(char, digits, [0x14]);

    _fstrcpy(label, strings(g_nation_name_word[g_cur_nation]));
    comma_string(label);
    _fstrcat(label, strings(g_nation_name[g_cur_nation]));
    period_string(label);
    _fstrcat(label, strings(g_season_word[g_game.season]));
    comma_string(label);
    itoa(g_game.year, digits, 10);
    strcat(label, digits);
    period_string(label);
    say_string(label, g_ctitle_word[CTITLE_TAX]);
    say_number(label, g_cur_nation_rec->tax);
    percent_string(label);
    space_string(label);
    space_string(label);
    say_string(label, g_ctitle_word[CTITLE_GOLD]);
    space_string(label);
    say_my_bucks(g_cur_nation, label);
    DrawAnyMessage(refresh, label);
}

void europe_draw_market(int16_t refresh)
{
    int16_t width;
    DOS_LOCAL(char, label, [0x50]);
    DOS_LOCAL(char, num, [0x14]);
    int16_t left;
    int16_t top;
    uint8_t colour;
    int16_t sx;
    int16_t sy;
    int16_t g1;
    int16_t ix;

    europe_restore(0, 179, 320, 21);
    left = 1;
    top = 181;
    for (g1 = 0; g1 < GOODS_COUNT; g1++) {
        ix = left - (g_icons->icon[ICON_GOODS + g1].w >> 1) + 9;
        draw_icon(ICON_GOODS + g1, (IconSheet__v2 *)(g_icons), &g_screen_port, ix, top);
        label[0] = 0;
        itoa(europe_bid_price(g1), num, 10);
        strcat(label, num);
        strcat(label, LIT("/"));
        itoa(europe_ask_price(g1), num, 10);
        strcat(label, num);
        width = text_width(0, g_font, label) + 1;
        sx = (left - (width >> 1)) + 8;
        sy = 194;
        draw_string(label, sx + 1, sy, 47);
        if (boycott(g1) != 0)
            draw_icon(ICON_BOYCOTT, (IconSheet__v2 *)(g_icons), &g_screen_port, left + 5, top + 3);
        if (g_market_goods == g1) {
            colour = 10;
            if (g_dragging != 0 && g_drag_mode == EAREA_MARKET)
                colour = 14;
            if (g_selection_kind == ESEL_MARKET && g_selection_active != 0 && g_market_locked == 0)
                colour = 14;
            frame_rect(left - 1, top - 2, left + 18, g_screen_port, top + 18, colour);
        }
        left += 19;
    }
    draw_string(strings(g_misc_words[MISC_EXIT_2]), 306, 179, 15);
    if (refresh != 0)
        screen_update(0, 179, 0, 179, 320, 21);
}

void get_transit_loc(int16_t idx, int16_t base_x, int16_t count3, int16_t extra, int16_t *tier, int16_t *x,
                     int16_t *y, int16_t *w, int16_t *size)
{
    int16_t n2;
    int16_t adv6;
    int16_t step;
    int16_t pos;

    pos = 0;
    n2 = idx;
    *tier = 0;
    if (n2 < 4)
        pos = n2;
    else {
        (*tier)++;
        n2 -= 4;
        if (n2 < 8)
            pos = n2;
        else {
            (*tier)++;
            n2 -= 8;
            if (n2 < count3)
                pos = n2;
            else
                (*tier)++;
        }
    }
    step = 0x10 >> *tier;
    adv6 = step;
    if (*tier == 0)
        adv6 += extra;
    if (*tier == 2)
        adv6++;
    *w = *size = step;
    *x = (pos * adv6) + base_x;
    switch (*tier) {
    case 0:
        *y = 146;
        break;
    case 1:
        *x += 2;
        *w -= 2;
        *y = 137;
        break;
    case 2:
        (*x)++;
        (*w)--;
        *y = 132;
        break;
    }
}

void europe_draw_transit_unit(int16_t u, int16_t base_x, int16_t count3, int16_t extra, int16_t *n,
                              int16_t colour)
{
    DOS_LOCAL(int16_t, tier, );
    DOS_LOCAL(int16_t, wd9, );
    DOS_LOCAL(int16_t, ht9, );
    DOS_LOCAL(int16_t, cx, );
    DOS_LOCAL(int16_t, cy, );

    get_transit_loc(*n, base_x, count3, extra, &tier, &cx, &cy, &wd9, &ht9);
    if (tier < 2) {
        piece_draw(u, 0, cx - (tier == 1 ? 4 : 0), cy, 16, 100 >> tier);
        if (unit_is_ship(u) && tier == 0 && extra < 2 && g_units[u].cargo_count != 0)
            draw_icon(ICON_GOODS + get_cargo(u, 0), (IconSheet__v2 *)(g_icons), &g_screen_port, cx, cy);
    } else if (tier < 3) {
        draw_icon_scaled(unit_type_of(u).icon, (IconSheet__v2 *)(g_icons), &g_screen_port,
                         (cx + (wd9 >> 1)) - 1, (cy + ht9) - 1, 100 >> tier);
    }
    if (colour >= 0 && tier < 3)
        frame_rect(cx - 1, cy - 1, cx + wd9, g_screen_port, cy + ht9, colour);
    (*n)++;
}

void compute_europe_cargo_box(int16_t i, int16_t *x, int16_t *y, int16_t *w, int16_t *h)
{
    *x = (i * 12) + 147;
    *y = 165;
    *w = 10;
    *h = 12;
}

void europe_draw_ships(int16_t redraw)
{
    DOS_LOCAL(int16_t, n2, );
    DOS_LOCAL(char, label, [0x50]);
    int16_t amt;
    DOS_LOCAL(int16_t, bx9, );
    DOS_LOCAL(int16_t, by9, );
    int16_t iw5;
    DOS_LOCAL(int16_t, kk, );
    int16_t first_0;
    DOS_LOCAL(int16_t, m1z, );
    DOS_LOCAL(int16_t, m2z, );
    int16_t goods;
    int16_t u6;
    int16_t colour;

    europe_restore(143, 118, 81, 60);
    if (g_ships_in_port == 0) {
        draw_centered(strings(g_misc_words[MISC_NO_SHIPS_IN_PORT]), 143, 81, 120, 69);
        for (kk = 0; kk < 6; kk++) {
            compute_europe_cargo_box(kk, &bx9, &by9, &m1z, &m2z);
            draw_icon(ICON_EMPTY_HOLD, (IconSheet__v2 *)(g_icons), &g_screen_port, bx9, by9);
        }
    } else {
        u6 = nth_europe_vessel(g_europe_selected_ship);
        label[0] = 0;
        say_string(label, g_misc_words[MISC_LOADING]);
        colon_string(label);
        if (g_units[u6].type != UNIT_MERCHANTMAN) {
            space_string(label);
            say_string(label, unit_type_of(u6).name);
        }
        draw_centered(label, 143, 81, 120, 69);
        if (g_units[u6].type == UNIT_MERCHANTMAN) {
            label[0] = 0;
            say_string(label, unit_type_of(u6).name);
            draw_centered(label, 143, 81, g_font->height + 121, 69);
        }
        bx9 = 146;
        n2 = 0;
        for (kk = 0; kk < g_ships_in_port; kk++) {
            u6 = nth_europe_vessel(kk);
            colour = -1;
            if (kk == g_europe_selected_ship || kk == g_europe_ship_highlight) {
                if (kk == g_europe_selected_ship)
                    colour = 10;
                if (g_dragging != 0 && g_drag_mode == EAREA_SHIPS && g_drag_target == 0)
                    colour = 15;
                if (g_selection_kind == ESEL_SHIP && g_selection_active != 0 && kk == g_europe_ship_highlight)
                    colour = 15;
            }
            europe_draw_transit_unit(u6, bx9, 5, 2, &n2, colour);
        }
        u6 = nth_europe_vessel(g_europe_selected_ship);
        for (kk = 0; kk < 6; kk++) {
            compute_europe_cargo_box(kk, &bx9, &by9, &m1z, &m2z);
            if (unit_type_of(u6).holds > kk) {
                goods = get_cargo(u6, kk);
                amt = get_cargo_amount(u6, kk);
                if (goods >= 0) {
                    first_0 = amt >= 100 ? 23 : 39;
                    iw5 = g_icons->icon[first_0 + goods].w;
                    draw_icon(first_0 + goods, (IconSheet__v2 *)(g_icons), &g_screen_port,
                              (((((int16_t)(m1z - 1)) >> 1) - (iw5 >> 1)) + bx9) + 1, by9);
                }
            } else
                draw_icon(ICON_EMPTY_HOLD, (IconSheet__v2 *)(g_icons), &g_screen_port, bx9, by9);
        }
    }
    if (redraw != 0)
        screen_update(143, 118, 143, 118, 81, 60);
}

void europe_draw_inbound(int16_t refresh)
{
    DOS_LOCAL(int16_t, n2, );
    DOS_LOCAL(char, label, [0x50]);
    int16_t bx8;
    int16_t unit;

    europe_restore(72, 118, 70, 51);
    label[0] = 0;
    say_string(label, g_misc_words[MISC_BOUND_FOR]);
    draw_centered(label, 72, 70, 120, 69);
    label[0] = 0;
    strcat(label, g_nation_text[g_cur_nation].country);
    draw_centered(label, 72, 70, g_font->height + 121, 69);
    bx8 = 73;
    n2 = 0;
    for (unit = top_unit_in_square(g_cur_nation - 28, g_cur_nation - 28); unit >= 0; unit = next_unit(unit))
        europe_draw_transit_unit(unit, bx8, 13, 1, &n2, -1);
    for (unit = top_unit_in_square(g_cur_nation - 24, g_cur_nation - 24); unit >= 0; unit = next_unit(unit))
        europe_draw_transit_unit(unit, bx8, 13, 1, &n2, -1);
    if (refresh != 0)
        screen_update(72, 118, 72, 118, 70, 51);
}

void europe_draw_outbound(int16_t refresh)
{
    DOS_LOCAL(int16_t, n2, );
    DOS_LOCAL(char, label, [0x50]);
    int16_t bx8;
    int16_t unit;

    europe_restore(1, 118, 70, 51);
    _fstrcpy(label, strings(g_misc_words[MISC_EXPECTED_SOON]));
    draw_centered(label, 1, 70, 120, 69);
    bx8 = 2;
    n2 = 0;
    for (unit = top_unit_in_square(g_cur_nation - 16, g_cur_nation - 16); unit >= 0; unit = next_unit(unit))
        europe_draw_transit_unit(unit, bx8, 13, 1, &n2, -1);
    for (unit = top_unit_in_square(g_cur_nation - 12, g_cur_nation - 12); unit >= 0; unit = next_unit(unit))
        europe_draw_transit_unit(unit, bx8, 13, 1, &n2, -1);
    if (refresh != 0)
        screen_update(1, 118, 1, 118, 70, 51);
}

void europe_draw_transit(int16_t refresh)
{
    europe_draw_inbound(refresh);
    europe_draw_outbound(refresh);
}

void get_unit_loc(int16_t index, int16_t x, int16_t *band, int16_t *pos, int16_t *row_y, int16_t *w,
                  int16_t *h)
{
    int16_t n2;
    int16_t wd6;
    int16_t cell;
    int16_t pos1;

    pos1 = 0;
    n2 = index;
    *band = 0;
    if (n2 < 3)
        pos1 = n2;
    else {
        (*band)++;
        n2 -= 3;
        if (n2 < 5)
            pos1 = n2;
        else
            (*band)++;
    }
    wd6 = 16;
    cell = wd6 + 1;
    *w = *h = wd6;
    *pos = (pos1 * cell) + x;
    switch (*band) {
    case 0:
        *row_y = 138;
        break;
    case 1:
        *row_y = 161;
        break;
    }
}

void europe_draw_land_unit(int16_t u, int16_t x, int16_t *n, int16_t colour)
{
    DOS_LOCAL(int16_t, tier, );
    DOS_LOCAL(int16_t, cx, );
    DOS_LOCAL(int16_t, d, );
    DOS_LOCAL(int16_t, e, );
    DOS_LOCAL(int16_t, cy, );

    get_unit_loc(*n, x, &tier, &cx, &cy, &d, &e);
    if (tier < 2) {
        piece_draw(u, 0, cx, cy, 16, 100);
        if (unit_is_ship(u) && tier == 0 && g_units[u].cargo_count != 0)
            draw_icon(ICON_GOODS + get_cargo(u, 0), (IconSheet__v2 *)(g_icons), &g_screen_port, cx, cy);
    }
    if (colour >= 0 && tier < 2)
        frame_rect(cx - 1, cy - 1, cx + d, g_screen_port, cy + e, colour);
    (*n)++;
}

void europe_draw_units(int16_t refresh)
{
    DOS_LOCAL(int16_t, n2, );
    int16_t bx7;
    int16_t unit;
    int16_t hk;

    europe_restore(224, 120, 96, 59);
    bx7 = 233;
    n2 = 0;
    for (unit = top_unit_in_square(g_cur_nation - 20, g_cur_nation - 20); unit >= 0; unit = next_unit(unit)) {
        if (!unit_is_ship(unit)) {
            hk = -1;
            if (n2 == g_land_unit_index) {
                hk = 10;
                if (g_dragging != 0 && g_drag_mode == EAREA_DOCKS)
                    hk = 15;
                if (g_selection_kind == ESEL_DOCK_UNIT && g_selection_active != 0)
                    hk = 15;
            }
            europe_draw_land_unit(unit, bx7, &n2, hk);
        }
    }
    if (refresh != 0)
        screen_update(224, 120, 224, 120, 96, 59);
}

void europe_button_size(int16_t word, int16_t *w, int16_t *y, int16_t *h)
{
    int16_t th;

    *w = text_width_far(strings(word));
    th = g_font->height - 1;
    *y = 37;
    *h = th + 4;
}

int16_t europe_draw_button(int16_t word, int16_t x, int16_t y, int16_t flags)
{
    char dark;
    int16_t rx7;
    DOS_LOCAL(int16_t, tw7, );
    DOS_LOCAL(char, label, [0x50]);
    DOS_LOCAL(char, rest, [0x50]);
    uint8_t ink21;
    int16_t face;
    DOS_LOCAL(int16_t, bwn, );
    DOS_LOCAL(int16_t, bhn, );
    uint8_t ink;
    char light;
    int16_t sx;
    int16_t sy;

    switch (flags & 1) {
    case 0:
        ink21 = 15;
        face = -1;
        light = 57;
        dark = 48;
        ink = 14;
        break;
    default:
        ink21 = 0;
        face = 15;
        light = 48;
        dark = 57;
        ink = 7;
        break;
    }
    europe_button_size(word, &tw7, &bwn, &bhn);
    sx = (((int16_t)(bwn - tw7)) >> 1) + x;
    sy = y + 2;
    if (!(flags & 2)) {
        hline(x, (bwn + x) - 1, (bhn + y) - 1, g_screen_port, dark);
        vline((bwn + x) - 1, y, (bhn + y) - 1, g_screen_port, dark);
        hline(x, (bwn + x) - 1, y, g_screen_port, light);
        vline(x, y, (bhn + y) - 1, g_screen_port, light);
        if (face >= 0)
            fill_rect(x + 1, y + 1, bwn - 2, g_screen_port, bhn - 2, face);
    }
    _fstrcpy(label, strings(word));
    if (strlen(label))
        strcpy(rest, label + 1);
    else
        rest[0] = 0;
    label[1] = 0;
    rx7 = draw_string(rest, rx7 = draw_string(label, sx, sy, ink), sy, ink21);
    return bhn;
}

void europe_draw_buttons(int16_t refresh)
{
    int16_t bx6;
    int16_t by6;
    int16_t k7;
    int16_t down;

    europe_restore(281, 89, 37, 32);
    bx6 = 281;
    by6 = 89;
    for (k7 = 0; k7 < 3; k7++) {
        down = 0;
        if (k7 == g_europe_pressed && g_dragging != 0 && g_drag_mode == EAREA_BUTTONS)
            down = 1;
        by6 += (int16_t)(europe_draw_button(g_eurolabel_word[k7], bx6, by6, down) + 2);
    }
    if (refresh != 0)
        screen_update(281, 89, 281, 89, 37, 32);
}

/* the Europe screen as draw_europe_screen draws it, changing nothing (draw_check.h) */
void europe_screen_draw(void)
{
    PURE_DRAW("europe_screen_draw");
    draw_europe_screen();
}

void draw_europe_screen(void)
{
    DRAW_SURVEY("draw_europe_screen");
    europe_restore(0, 8, 320, 192);
    compute_europe_parameters(); /* an update, the docks' selection and counts (draw_check.h) */
    europe_draw_market(0);
    europe_draw_title(0);
    europe_draw_ships(0);
    europe_draw_transit(0);
    europe_draw_units(0);
    europe_draw_buttons(0);
    screen_update(0, 0, 0, 0, 320, 200);
}

void europe_reload_screen(void)
{
    /* opencol: the wide view: a page (canvas.h). It is also called from the map: a recruit chosen
     * at the turn's start (William Brewster) or at the Fountain of Youth, after the Colonopedia
     * shown from the choice; on the map, g_europe_port is a canvas outside DOS memory, and the
     * backdrop loaded into it broke the memory chain */
    PageScope page;
    europe_load_backdrop();
    draw_europe_screen();
}

void europe_blink(void)
{
    g_selection_active = !g_selection_active;
    switch (g_selection_kind) {
    case ESEL_MARKET:
        if (g_market_locked == 0)
            europe_draw_market(1);
        break;
    case ESEL_SHIP:
        europe_draw_ships(1);
        break;
    case ESEL_DOCK_UNIT:
        europe_draw_units(1);
        break;
    }
}

void europe_change_mode(void)
{
    g_selection_active = 1;
    europe_draw_ships(g_selection_active);
    europe_draw_market(1);
    europe_draw_title(1);
    europe_draw_units(1);
    g_blink_time = get_ticks() + 20;
}

void europe_activate_message(int16_t kind, int32_t ms)
{
    ActivateMessage(kind, ms);
    DrawAnyMessage(1, 0);
}

void europe_message(int16_t i)
{
    AddToMessage(g_colony_message_words[i]);
}

void europe_error(int16_t word, int32_t ms)
{
    CancelMessage(1);
    europe_message(word);
    europe_activate_message(3, ms);
}

void europe_market_message(int16_t goods, int16_t price, int16_t buy, int16_t qty)
{
    CancelMessage(1);
    if (buy != 0)
        europe_message(13);
    else
        europe_message(14);
    AddToMessage(g_goods_name_word[goods]);
    europe_message(12);
    AddNumberToMessage(qty * price);
    AddToMessage(g_ctitle_word[CTITLE_GOLD]);
    AddStringToMessage(LIT("("));
    AddMyBucksToMessage(g_cur_nation);
    BackspaceMessage();
    AddStringToMessage(LIT(")"));
    europe_activate_message(1, 0L);
}

int16_t europe_mouse_area(void)
{
    int16_t r;

    r = 15;
    if (mouse_in_rect(305, 179, 15, 21)) {
        r = 11;
        return r;
    }
    if (mouse_in_rect(281, 89, 37, 32)) {
        r = 5;
        return r;
    }
    if (mouse_in_rect(0, 179, 305, 21)) {
        r = 0;
        return r;
    }
    if (mouse_in_rect(143, 118, 81, 60)) {
        r = 1;
        return r;
    }
    if (mouse_in_rect(72, 118, 70, 51)) {
        r = 2;
        return r;
    }
    if (mouse_in_rect(1, 118, 70, 51)) {
        r = 3;
        return r;
    }
    if (mouse_in_rect(224, 120, 96, 59))
        r = 4;
    return r;
}

void europe_pick_goods(int16_t goods, int16_t amount)
{

    drag_start((amount >= 100 ? 23 : 39) + goods, 0, (IconSheet__v1 *)(g_icons));
    g_drag_goods = 1;
    g_drag_mode = EDRAG_GOODS;
}

void europe_unit_message(int16_t u, int16_t what)
{
    CancelMessage(1);
    AddToMessage(get_adjective(g_cur_nation));
    AddToMessage(unit_type_of(u).name);
    AddToMessage(g_misc_words[what]);
    switch (what) {
    case MISC_BOUND_FOR:
        AddStringToMessage(g_nation_text[g_cur_nation].country);
        break;
    case 26:
        AddToMessage(g_nation_name_word[g_cur_nation]);
        break;
    }
    europe_activate_message(1, 0L);
}

void europe_drag_port_ship(int16_t u, int16_t what)
{

    drag_start(unit_type_of(u).icon, 1, (IconSheet__v1 *)(g_icons));
    g_drag_goods = 1;
    g_drag_mode = EDRAG_PORT_SHIP;
    europe_unit_message(u, what);
}

void europe_drag_transit_ship(int16_t u, int16_t what)
{

    drag_start(unit_type_of(u).icon, 1, (IconSheet__v1 *)(g_icons));
    g_drag_goods = 1;
    g_drag_mode = EDRAG_TRANSIT_SHIP;
    europe_unit_message(u, what);
}

void europe_drop(void)
{
    if (g_drag_goods != 0) {
        drag_stop(1, g_cursor_sprite);
        g_drag_goods = 0;
    }
}

void market_price_rise(int16_t goods)
{
    int16_t p;

    p = g_cur_nation_rec->price[goods];
    p++;
    g_cur_nation_rec->price[goods] = (int8_t)p;
}

void market_price_fall(int16_t goods)
{
    int16_t p;

    p = g_cur_nation_rec->price[goods];
    p--;
    p = max(p, 0);
    g_cur_nation_rec->price[goods] = (int8_t)p;
}

int16_t cargo_diff_adjust(int16_t amount)
{
    int16_t r;

    r = HUMAN(g_cur_nation) ? g_game.difficulty - 2 : -2;
    r = r << 4;
    return (int16_t)(r * amount) / 100;
}

void traffic_from_europe(int16_t good, int16_t amount)
{
    int16_t p;
    int16_t n3;
    int16_t totaln;

    for (n3 = 0; n3 < NATION_EUROPEAN_COUNT; n3++)
        g_nations[n3].drift[good] -= (int16_t)(cargo_diff_adjust(amount) + (amount << g_goods[good].shift));
    g_cur_nation_rec->trade_tons[good] -= amount;
    g_cur_nation_rec->sold[good] -= amount;
    p = europe_ask_price(good);
    totaln = amount * p;
    g_cur_nation_rec->trade_gold[good] -= totaln;
}

void traffic_to_europe(int16_t good, int16_t amount)
{
    int32_t net;
    int16_t p1;
    int16_t n4;
    int16_t gross;
    int16_t base;
    int16_t add;

    base = cargo_diff_adjust(amount) + (amount << g_goods[good].shift);
    for (n4 = 0; n4 < NATION_EUROPEAN_COUNT; n4++) {
        add = (n4 == NATION_NETHERLANDS) ? (int16_t)(base * 2) / 3 : base;
        g_nations[n4].drift[good] += add;
    }
    g_cur_nation_rec->trade_tons[good] += amount;
    g_cur_nation_rec->sold[good] += amount;
    p1 = europe_bid_price(good);
    gross = p1 * amount;
    net = (int32_t)gross * (100L - g_cur_nation_rec->tax) / 100;
    g_cur_nation_rec->trade_gold[good] += net;
}

int16_t cargo_from_europe(int16_t unit, int16_t good, int16_t want)
{
    int16_t cost;
    int16_t amt_0;

    amt_0 = min(want, 100);
    cost = amt_0 * europe_ask_price(good);
    subtract_gold(g_cur_nation, (int32_t)cost);
    traffic_from_europe(good, amt_0);
    stow_cargo(unit, good, amt_0);
    return cost;
}

int16_t cargo_to_europe(int16_t unit, int16_t slot, int16_t sell_max)
{
    /* returned unset when the slot is empty: the original reads its stack slot, zeroed in the tests */
    int16_t m3 = 0;
    int16_t amt_0;
    int16_t good;

    good = unload_cargo(unit, slot);
    if (good < 0)
        return m3;
    amt_0 = g_cargo_amount;
    if (amt_0 > sell_max) {
        stow_cargo(unit, good, amt_0 - sell_max);
        g_cargo_amount = sell_max;
    }
    m3 = europe_bid_price(good) * g_cargo_amount;
    traffic_to_europe(good, g_cargo_amount);
    return m3;
}

void europe_clear_big(void)
{
    europe_restore(0, 8, 320, 80);
    g_big_y = 12;
}

void europe_big_newline(void)
{
    g_big_y += g_popup_font->height + 2;
}

void europe_show_big(void)
{
    screen_update(0, 8, 0, 8, 320, 80);
}

int16_t attempt_cargo_from_europe(int16_t u, int16_t goods, int16_t allowed, int16_t ask)
{
    DOS_LOCAL(char, label, [0x50]);
    DOS_LOCAL(int16_t, n3, );
    int16_t cost;
    int16_t r1;
    int16_t requested;

    r1 = 1;
    if (g_europe_screen_open != 0 && g_ships_in_port == 0) {
        CancelMessage(1);
        europe_message(5);
        AddToMessage(g_goods_name_word[goods]);
        BackspaceMessage();
        AddStringToMessage(LIT_AT("!", 0x0fcc));
        europe_activate_message(3, g_dragging ? 0 : 120);
        g_drag_mode = EAREA_NOWHERE;
        return r1;
    }
    if (allowed == 0) {
        r1 = 0;
        return r1;
    }
    if (!cargo_holds_free(u, goods, &n3)) {
        CancelMessage(1);
        europe_message(4);
        AddToMessage(g_goods_name_word[goods]);
        BackspaceMessage();
        AddStringToMessage(LIT_AT("!", 0x0fcc));
        europe_activate_message(3, 120L);
        return r1;
    }
    n3 = min(n3, 100);
    if (ask != 0) {
        popup_say(0, g_goods_name_word[goods]);
        popup_say(1, unit_type_of(u).name);
        set_text_arg_l(0, (int32_t)n3);
        set_text_arg_l(1, (int32_t)europe_ask_price(goods));
        if (popup_ask_number(g_popup_game_txt, LIT("HOWMUCH4"), n3))
            return r1;
        requested = minimax((int16_t)g_popup_number__i32, 0, n3);
        n3 = min(requested, n3);
        if (n3 <= 0)
            return r1;
    }
    cost = europe_ask_price(goods) * n3;
    if ((int32_t)cost > check_gold(g_cur_nation)) {
        CancelMessage(1);
        AddToMessage(g_goods_name_word[goods]);
        AddStringToMessage(LIT_AT("(", 0x0fd7));
        BackspaceMessage();
        AddNumberToMessage(cost);
        BackspaceMessage();
        AddStringToMessage(LIT_AT(")", 0x0fd9));
        europe_message(8);
        europe_activate_message(3, g_dragging ? 0 : 120);
        g_drag_mode = EAREA_NOWHERE;
        if (ask == 0) {
            popup_say(0, g_goods_name_word[goods]);
            set_text_arg_l(0, (int32_t)europe_ask_price(goods));
            set_text_arg_l(1, g_cur_nation_rec->gold);
            show_text_dialog(LIT("TUTORIAL18"));
        }
        return r1;
    }
    cost = cargo_from_europe(u, goods, n3);
    CancelMessage(1);
    AddNumberToMessage(min(n3, 100));
    AddToMessage(g_goods_name_word[goods]);
    europe_message(0);
    AddNumberToMessage(cost);
    europe_activate_message(1, 120L);
    europe_clear_big();
    label[0] = 0;
    say_string(label, g_misc_words[MISC_BOUGHT]);
    space_string(label);
    say_number(label, min(n3, 100));
    space_string(label);
    say_string(label, g_goods_name_word[goods]);
    space_string(label);
    say_string(label, g_misc_words[MISC_AT]);
    space_string(label);
    say_number(label, europe_ask_price(goods));
    say_string(label, g_misc_words[MISC_TON]);
    big_text(label, 0, 320, g_big_y, 48, 54);
    europe_big_newline();
    label[0] = 0;
    say_string(label, g_misc_words[MISC_PRICE]);
    colon_string(label);
    say_bucks(label, (int32_t)cost);
    big_text(label, 0, 320, g_big_y, 48, 54);
    europe_big_newline();
    europe_show_big();
    if (g_europe_screen_open != 0)
        europe_change_mode();
    europe_adjust_prices(0, goods);
    r1 = 0;
    return r1;
}

int16_t attempt_cargo_to_europe(int16_t unit, int16_t goods, int16_t ask)
{
    DOS_LOCAL(char, label, [0x50]);
    int16_t gross;
    int16_t r;
    int16_t amt;
    int16_t s1;
    int16_t requested;
    int16_t n8;
    int16_t t3;

    r = 1;
    amt = 100;
    s1 = find_cargo(unit, goods);
    if (s1 < 0) {
        if (g_europe_screen_open != 0) {
            CancelMessage(1);
            europe_message(9);
            AddToMessage(g_goods_name_word[goods]);
            europe_message(10);
            europe_activate_message(3, 120L);
        }
        return r;
    }
    if (ask != 0) {
        popup_say(0, g_goods_name_word[goods]);
        popup_say(1, unit_type_of(unit).name);
        popup_say(2, g_nation_name_word[g_cur_nation]);
        set_text_arg_l(0, (int32_t)g_cargo_amount);
        set_text_arg_l(1, (int32_t)europe_bid_price(goods));
        if (popup_ask_number(g_popup_game_txt, LIT("HOWMUCH5"), amt))
            return r;
        requested = minimax((int16_t)g_popup_number__i32, 0, amt);
        amt = min(requested, amt);
        if (amt <= 0)
            return r;
    }
    gross = cargo_to_europe(unit, s1, amt);
    t3 = (int32_t)gross * (int32_t)g_cur_nation_rec->tax / 100;
    n8 = gross - t3;
    add_gold(g_cur_nation, (int32_t)n8);
    g_cur_nation_rec->royal_gold += (int32_t)t3;
    g_cur_nation_rec->net_take += (int32_t)n8;
    CancelMessage(1);
    AddNumberToMessage(g_cargo_amount);
    AddToMessage(g_goods_name_word[goods]);
    europe_message(1);
    AddNumberToMessage(gross);
    BackspaceMessage();
    AddStringToMessage(LIT_AT(".", 0x0fef));
    AddNumberToMessage((int16_t)g_cur_nation_rec->tax);
    BackspaceMessage();
    europe_message(17);
    AddNumberToMessage(t3);
    BackspaceMessage();
    europe_message(18);
    AddNumberToMessage(n8);
    europe_activate_message(1, 120L);
    europe_clear_big();
    label[0] = 0;
    say_string(label, g_misc_words[MISC_SOLD]);
    space_string(label);
    say_number(label, g_cargo_amount);
    space_string(label);
    say_string(label, g_goods_name_word[goods]);
    space_string(label);
    say_string(label, g_misc_words[MISC_AT]);
    space_string(label);
    say_number(label, europe_bid_price(goods));
    say_string(label, g_misc_words[MISC_TON]);
    big_text(label, 0, 320, g_big_y, 48, 54);
    europe_big_newline();
    label[0] = 0;
    say_string(label, g_misc_words[MISC_PRICE]);
    colon_string(label);
    big_text_at(label, 150, g_big_y, 48, 54);
    label[0] = 0;
    say_bucks(label, (int32_t)gross);
    big_text_at(label, 200, g_big_y, 48, 54);
    europe_big_newline();
    label[0] = 0;
    say_number(label, (int16_t)g_cur_nation_rec->tax);
    say_string(label, g_misc_words[MISC_TAX]);
    colon_string(label);
    big_text_at(label, 150, g_big_y, 48, 54);
    label[0] = 0;
    say_bucks(label, (int32_t)(int16_t)(-t3));
    big_text_at(label, 200, g_big_y, 48, 54);
    europe_big_newline();
    hline(100, 200, g_big_y, g_screen_port, 0);
    g_big_y += 3;
    label[0] = 0;
    say_string(label, g_misc_words[MISC_NET]);
    colon_string(label);
    big_text_at(label, 150, g_big_y, 48, 54);
    label[0] = 0;
    say_bucks(label, (int32_t)n8);
    big_text_at(label, 200, g_big_y, 48, 54);
    europe_big_newline();
    europe_show_big();
    if (g_europe_screen_open != 0)
        europe_change_mode();
    europe_adjust_prices(0, goods);
    r = 0;
    return r;
}

int16_t attempt_europe_ship2ship(int16_t from, int16_t to, int16_t slot, int16_t ask)
{
    DOS_LOCAL(int16_t, n2, );
    int16_t ok7;
    int16_t chosen;
    int16_t c;
    int16_t goods;

    ok7 = 1;
    goods = get_cargo(from, slot);
    if (cargo_holds_free(to, goods, &n2) == 0) {
        goods = get_cargo(to, slot);
        CancelMessage(1);
        europe_message(4);
        AddToMessage(g_goods_name_word[goods]);
        BackspaceMessage();
        AddStringToMessage(LIT("!"));
        europe_activate_message(3, 120L);
        return ok7;
    }
    n2 = min(n2, 100);
    n2 = min(get_cargo_amount(from, slot), n2);
    if (ask != 0) {
        c = get_cargo(from, slot);
        popup_say(0, g_goods_name_word[c]);
        popup_say(1, unit_type_of(from).name);
        popup_say(2, unit_type_of(to).name);
        set_text_arg_l(0, (int32_t)n2);
        if (popup_ask_number(g_popup_game_txt, LIT("HOWMUCH3"), n2) != 0)
            return ok7;
        chosen = minimax((int16_t)g_popup_number__i32, 0, n2);
        n2 = min(chosen, n2);
        if (n2 <= 0)
            return ok7;
    }
    c = unload_cargo(from, slot);
    if (c < 0) {
        europe_error(11, 120L);
        return ok7;
    }
    if (g_cargo_amount > n2) {
        stow_cargo(from, c, g_cargo_amount - n2);
        g_cargo_amount = n2;
    }
    stow_cargo(to, c, g_cargo_amount);
    CancelMessage(1);
    AddNumberToMessage(g_cargo_amount);
    AddToMessage(g_goods_name_word[c]);
    europe_message(2);
    AddToMessage(unit_type_of(to).name);
    europe_activate_message(1, 120L);
    europe_change_mode();
    ok7 = 0;
    return ok7;
}

void attempt_to_set_sail(int16_t ship)
{
    int16_t ok6;
    DosPopup__v1 *p1;
    int16_t k7;
    int16_t unit;
    uint8_t saved;

    unit = nth_europe_vessel(ship);
    saved = g_units[unit].orders;
    g_units[unit].orders = ORDERS_NONE;
    stack_ship(unit);
    g_popup_dude = DUDE_NAVAL;
    p1 = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("SAILAWAY"), 0));
    if (p1 != 0) {
        sort_stack_by_class(unit, 0);
        for (k7 = top_unit(unit); k7 >= 0; k7 = next_unit(k7))
            Popup_sprite((DosPopup *)(p1), g_icons, unit_icon(k7), 0, 0);
        for (k7 = 0; g_units[unit].cargo_count > k7; k7++)
            Popup_sprite((DosPopup *)(p1), g_icons, ICON_GOODS + get_cargo(unit, k7), 0, 0);
        relocate_stacked_units(unit, g_cur_nation - 20, g_cur_nation - 20);
        ok6 = Popup_exec((DosPopup *)(p1));
        if (ok6 == 1) {
            set_course_for_new_world(unit);
            if (g_selection_kind == ESEL_SHIP) {
                if (g_ships_in_port <= 1)
                    g_selection_kind = ESEL_MARKET;
            } else if (g_selection_kind == ESEL_DOCK_UNIT) {
                reset_europe_units();
                if (g_land_unit_count == 0)
                    g_selection_kind = ESEL_MARKET;
            }
            if ((int16_t)(g_ships_in_port - g_damaged_in_port) <= 1)
                g_modal_active = 0;
            saved = 0;
        }
    }
    g_popup_dude = -1;
    g_units[unit].orders = saved;
    if (p1 != 0)
        Popup_dtor(p1);
    draw_europe_screen();
}

void europe_click_ship(int16_t unit, int16_t in_port)
{
    DOS_LOCAL(char, label, [0x50]);
    int16_t type_0;
    int16_t p2;
    DosPopup__v1 *d_0;
    char *l8;
    int16_t s2;
    int16_t kk;
    int16_t f1 = 0;

    popup_say(0, unit_type_of(unit).name);
    label[0] = 0;
    set_name_slot(1, label);
    d_0 = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("EUROPESHIPCLICK"), 0));
    if (d_0 == 0) {
        europe_change_mode();
        return;
    }
    d_0->flags |= 3;
    if (text_open(g_popup_game_txt, LIT("EUROPESHIPOPTIONS")) != 0) {
        europe_change_mode();
        Popup_dtor(d_0);
        return;
    }
    Popup_sprite((DosPopup *)(d_0), g_icons, unit, 0, 0);
    for (kk = 1; kk <= 4; kk++) {
        l8 = text_get();
        expand_text_template(l8, label);
        switch (kk) {
        case 1:
            s2 = 1;
            break;
        case 2:
            s2 = (in_port == 0 && !(g_units[unit].flags2 & 0x80));
            break;
        case 3:
            s2 = (g_units[unit].cargo_count != 0 && in_port == 0);
            break;
        case 4:
            s2 = 1;
            break;
        }
        if (s2 != 0)
            Popup_item((DosPopup *)(d_0), label, kk);
    }
    p2 = Popup_exec((DosPopup *)(d_0));
    Popup_dtor(d_0);
    d_0 = 0;
    switch (p2) { /* 1 to 3; anything else does nothing */
    case 1:
        move_to_top(unit);
        g_europe_selected_ship = g_europe_ship_highlight = 0;
        break;
    case 2:
        attempt_to_set_sail(g_europe_selected_ship);
        break;
    case 3:
        for (kk = g_units[unit].cargo_count - 1; kk >= 0; kk--) {
            f1 = 0;
            type_0 = get_cargo(unit, kk);
            if (boycott(type_0) == 0) {
                if (attempt_cargo_to_europe(unit, type_0, 0) != 0)
                    break;
            } else
                f1 = 1;
        }
        if (f1 != 0)
            popm(LIT("SOMEBOYCOTT"), DUDE_TRADE);
        break;
    }
    europe_change_mode();
}

int16_t free_boycott(int16_t good)
{
    int16_t rn;
    int16_t cost;
    int16_t result;

    result = 0;
    if (!HUMAN(g_cur_nation)) {
        g_cur_nation_rec->boycott = 0;
        result = 1;
        return result;
    }
    popup_say(0, g_goods_name_word[good]);
    popup_say(1, g_nation_name_word[g_cur_nation]);
    cost = europe_ask_price(good) * 500;
    set_text_arg_l(0, (int32_t)cost);
    rn = DECIDE(Ask(Q_BOYCOTT_BACK_TAXES).nation(g_cur_nation).goods(good).amount(cost),
                popm(LIT("KISSUP"), DUDE_TRADE));
    if (rn != 2)
        return result;
    if ((int32_t)cost > g_cur_nation_rec->gold) {
        set_text_arg_l(0, g_cur_nation_rec->gold);
        popm(LIT("KISSSORRY"), DUDE_TRADE);
    } else {
        g_cur_nation_rec->gold -= cost;
        g_cur_nation_rec->royal_gold += cost;
        g_cur_nation_rec->boycott &= ~((int16_t)(1 << good));
    }
    return result;
}

void europe_mouse_ships(void)
{
    int16_t sn;
    int16_t tn;
    DOS_LOCAL(int16_t, cx, );
    DOS_LOCAL(int16_t, tier, );
    DOS_LOCAL(int16_t, cy, );
    int16_t kk;
    DOS_LOCAL(int16_t, w, );
    DOS_LOCAL(int16_t, h, );
    int16_t hit;

    for (hit = -1, kk = 0; hit < 0 && g_ships_in_port > kk; kk++) {
        get_transit_loc(kk, 146, 5, 2, &tier, &cx, &cy, &w, &h);
        if (mouse_in_rect(cx, cy, w, h) != 0)
            hit = kk;
    }
    if (hit < 0)
        return;
    if (g_drag_mode == EDRAG_GOODS) {
        if (g_mouse_clicked == 0)
            return;
        if (g_goods_drag_from_market != 0) {
            sn = nth_europe_vessel(hit);
            if (boycott(g_selected_goods) != 0 && free_boycott(g_selected_goods) == 0)
                return;
            attempt_cargo_from_europe(sn, g_selected_goods, 1, shift_key());
        } else {
            sn = nth_europe_vessel(g_europe_selected_ship);
            tn = nth_europe_vessel(hit);
            attempt_europe_ship2ship(sn, tn, g_goods_drag_slot, shift_key());
        }
        return;
    } else {
        if (g_mouse_clicked != 0) {
            if (g_mouse_right == 0) {
                europe_click_ship(nth_europe_vessel(hit), 0);
                return;
            } else if (g_ships_in_port != 0) {
                hit = nth_europe_vessel(hit);
                pedia_unit(g_units[hit].type);
                europe_reload_screen();
                return;
            }
        }
        if (g_drag_mode == EDRAG_PORT_SHIP)
            return;
        if (g_mouse_held == 0)
            return;
        if (g_mouse_pressed != 0)
            g_drag_from_ship = g_europe_selected_ship;
        g_selection_kind = ESEL_SHIP;
        if (g_europe_selected_ship != hit || g_europe_ship_highlight != hit) {
            g_europe_selected_ship = g_europe_ship_highlight = hit;
            europe_change_mode();
        }
        if ((g_units[nth_europe_vessel(hit)].flags2 & 0x80) != 0
            && g_units[nth_europe_vessel(hit)].type != UNIT_ARTILLERY)
            return;
        europe_drag_port_ship(nth_europe_vessel(g_europe_selected_ship), 26);
    }
}

void europe_mouse_cargo(void)
{
    int16_t rn;
    int16_t sn;
    int16_t goods;
    int16_t un;

    if (g_ships_in_port == 0)
        return;
    rn = minimax(g_mouse_x - 147, 0, 71);
    sn = rn / 12;
    un = nth_europe_vessel(g_europe_selected_ship);
    goods = get_cargo(un, sn);
    if (g_drag_mode == EDRAG_GOODS) {
        if (g_mouse_clicked == 0)
            return;
        if (g_goods_drag_from_market != 1)
            return;
        if (boycott(g_selected_goods) != 0 && free_boycott(g_selected_goods) == 0)
            return;
        attempt_cargo_from_europe(un, g_selected_goods, 1, shift_key());
        return;
    }
    if (g_mouse_right != 0) {
        if (g_mouse_clicked == 0)
            return;
        if (goods < 0)
            return;
        pedia_goods(goods);
        europe_reload_screen();
        return;
    }
    if (g_mouse_pressed == 0)
        return;
    if (goods < 0)
        return;
    g_goods_drag_from_market = 0;
    g_selected_goods = (uint8_t)goods;
    g_goods_drag_slot = (uint8_t)sn;
    g_goods_drag_amount = (uint8_t)get_cargo_amount(un, sn);
    europe_market_message(goods, europe_bid_price(goods), 0, g_goods_drag_amount);
    europe_pick_goods(goods, g_goods_drag_amount);
}

void europe_mouse_dock(void)
{
    uint8_t in;

    if (mouse_in_rect(147, 165, 72, 12))
        in = 1;
    else
        in = 0;
    if (g_mouse_pressed != 0 || g_drag_mode == EDRAG_GOODS)
        g_drag_target = in;
    switch (g_drag_target) {
    case 0:
        europe_mouse_ships();
        break;
    case 1:
        if (in == g_drag_target)
            europe_mouse_cargo();
        break;
    }
}

/* opencol: a ship at sea turned around (europe_mouse_transit) by the rule option
 * passengers-stay-aboard: its own passengers turn with it, wherever they are in the crossing's
 * stack, as its holds allow; the space left, which the original's walk then fills from the units
 * of no ship after it */
static int16_t turn_own_passengers(int16_t ship, int16_t space)
{
    int16_t u;
    int16_t next;

    for (u = top_unit(ship); u >= 0; u = next) {
        next = next_unit(u);
        if (u != ship && passenger_ship(u) == ship && unit_type_of(u).size <= space) {
            space -= unit_type_of(u).size;
            relocate_unit(u, -2, -2);
        }
    }
    return space;
}

void europe_mouse_transit(int16_t region)
{
    int16_t word;
    int16_t base;
    int16_t count;
    int16_t n6;
    DOS_LOCAL(int16_t, rxk, );
    DOS_LOCAL(int16_t, band, );
    DOS_LOCAL(int16_t, ryak, );
    int16_t i_0;
    DOS_LOCAL(int16_t, hit, );
    DOS_LOCAL(int16_t, rw1, );
    DOS_LOCAL(int16_t, rh1, );
    int16_t space;
    int16_t u8;
    DOS_LOCAL(int16_t, offs, [2]);
    int16_t next;

    count = 0;
    if (g_drag_mode == EDRAG_PORT_SHIP) {
        if (g_mouse_clicked == 0)
            return;
        attempt_to_set_sail(g_europe_selected_ship);
        return;
    } else if (g_drag_mode == EDRAG_TRANSIT_SHIP && g_mouse_clicked != 0) {
        u8 = g_drag_unit;
        g_units[u8].orders = ORDERS_NONE;
        if (g_drag_from != region) {
            space = unit_type_of(u8).holds - g_units[u8].cargo_count;
            if (rule(RULE_PASSENGERS_STAY_ABOARD)) /* opencol: its own passengers turn with it */
                space = turn_own_passengers(u8, space);
            while (u8 >= 0) {
                next = g_units[u8].link2;
                if (g_drag_unit == u8)
                    relocate_unit(u8, -2, -2);
                else {
                    if (unit_is_ship(u8))
                        break;
                    if (rule(RULE_PASSENGERS_STAY_ABOARD)
                        && !passenger_of_pass(u8, g_drag_unit, g_units[u8].x, g_units[u8].y, 1))
                        ; /* opencol: another ship's, left to it */
                    else if (unit_type_of(u8).size <= (uint8_t)space) {
                        relocate_unit(u8, -2, -2);
                        space -= unit_type_of(u8).size;
                    }
                }
                u8 = next;
            }
            if (region == EAREA_BOUND_FOR)
                relocate_stacked_units(g_drag_unit, g_cur_nation - 24, g_cur_nation - 24);
            else
                relocate_stacked_units(g_drag_unit, g_cur_nation - 12, g_cur_nation - 12);
        }
        draw_europe_screen();
        return;
    } else {
        if (g_drag_mode == EAREA_BOUND_FOR) {
            offs[0] = -28;
            offs[1] = -24;
            base = 73;
            word = 10;
        } else if (g_drag_mode == EAREA_EXPECTED_SOON) {
            offs[0] = -16;
            offs[1] = -12;
            base = 2;
            word = 9;
        } else
            return;
        for (i_0 = 0; i_0 < 2; i_0++)
            for (u8 = top_unit_in_square(offs[i_0] + g_cur_nation, offs[i_0] + g_cur_nation); u8 >= 0;
                 u8 = next_unit(u8))
                count++;
        count = min(count, 25);
        if (count == 0) {
            g_drag_mode = EAREA_NOWHERE;
            return;
        }
        hit = -1;
        n6 = 0;
        for (i_0 = 0; i_0 < 2; i_0++)
            for (u8 = top_unit_in_square(offs[i_0] + g_cur_nation, offs[i_0] + g_cur_nation);
                 u8 >= 0 && hit < 0; u8 = next_unit(u8)) {
                get_transit_loc(n6, base, 13, 1, &band, &rxk, &ryak, &rw1, &rh1);
                if (mouse_in_rect(rxk, ryak, rw1, rh1))
                    hit = u8;
                n6++;
            }
        u8 = hit;
        if (g_mouse_right != 0) {
            if (g_mouse_clicked == 0)
                return;
            if (u8 < 0)
                return;
            pedia_unit(g_units[u8].type);
            europe_reload_screen();
            return;
        }
        if (!unit_is_ship(u8) || ((g_units[u8].flags2 & 0x80) && g_units[u8].type != UNIT_ARTILLERY)) {
            g_drag_mode = EAREA_NOWHERE;
            return;
        }
        if (g_mouse_held == 0)
            return;
        g_drag_unit = u8;
        g_drag_from = g_drag_mode;
        europe_drag_transit_ship(u8, word);
    }
}

void europe_mouse_market(void)
{
    int16_t ship;
    int16_t c;

    if (g_drag_mode == EDRAG_GOODS) {
        if (g_mouse_clicked == 0)
            return;
        if (g_goods_drag_from_market == 0) {
            if (boycott(g_selected_goods) != 0 && free_boycott(g_selected_goods) == 0)
                return;
            ship = nth_europe_vessel(g_europe_selected_ship);
            attempt_cargo_to_europe(ship, g_selected_goods, shift_key());
            return;
        }
        return;
    }
    c = minimax(g_mouse_x, 0, 305) / 0x13;
    if (c >= 0x10)
        return;
    if (g_mouse_held == 0) {
        g_market_locked = 1;
        if (g_market_label == (uint8_t)c)
            return;
        g_market_label = c;
        europe_draw_market(0);
        europe_label_cargo(c);
        screen_update(0, 179, 0, 179, 305, 21);
        return;
    }
    if (g_selection_kind != ESEL_MARKET || g_market_goods != (uint8_t)c) {
        g_selection_kind = ESEL_MARKET;
        g_market_goods = c;
        europe_change_mode();
    }
    if (g_mouse_right != 0) {
        if (g_mouse_clicked == 0)
            return;
        pedia_goods(c);
        europe_reload_screen();
        return;
    }
    if (g_mouse_clicked != 0 && boycott(c) != 0) {
        free_boycott(c);
        return;
    }
    if (boycott(c) == 0) {
        if (attempt_cargo_from_europe(nth_europe_vessel(g_europe_selected_ship), c, 0, 0) == 0) {
            g_goods_drag_from_market = 1;
            g_selected_goods = (uint8_t)c;
            g_goods_drag_amount = 100;
            europe_market_message(c, europe_ask_price(c), 1, g_goods_drag_amount);
            europe_pick_goods(c, g_goods_drag_amount);
        }
    }
}

void europe_select_unit(void)
{
    int16_t u;

    u = nth_land_unit(g_land_unit_index);
    CancelMessage(1);
    AddToMessage(g_nation_adjective[g_cur_nation]);
    AddToMessage(unit_type_of(u).name);
    if (job_of_unit(u) >= 0 && g_units[u].spec != JOB_COLONIST_ALT) {
        AddStringToMessage(LIT("("));
        AddToMessage(g_spec_recs[g_units[u].spec].name);
        AddStringToMessage(LIT(")"));
    }
    europe_activate_message(1, g_dragging ? 0 : 120);
}

void europe_click_unit(void)
{
    DOS_LOCAL(char, label, [0x50]);
    int16_t ev6;
    DosPopup__v1 *p2;
    char *l7;
    int16_t sell_horses1;
    int16_t sell_tools5;
    int16_t sm6;
    int16_t buy_horses4;
    int16_t bt2;
    int16_t buy_musketsn;
    int16_t ok;
    int16_t k;
    int16_t cost;
    int16_t u8;

    p2 = 0;
    u8 = nth_land_unit(g_land_unit_index);
    if (u8 < 0)
        return;
    buy_musketsn = europe_ask_price(GOODS_MUSKETS) * 50;
    bt2 = europe_ask_price(GOODS_TOOLS) * 100;
    buy_horses4 = europe_ask_price(GOODS_HORSES) * 50;
    sm6 = europe_bid_price(GOODS_MUSKETS) * 50;
    sell_tools5 = europe_bid_price(GOODS_TOOLS) * 100;
    sell_horses1 = europe_bid_price(GOODS_HORSES) * 50;
    p2 = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("EUROPEARM"), 0));
    if (p2 == 0)
        return;
    if (g_units[u8].type == UNIT_SOLDIERS || g_units[u8].type == UNIT_DRAGOONS)
        set_text_arg_l(0, (int32_t)sm6);
    else
        set_text_arg_l(0, (int32_t)buy_musketsn);
    if (g_units[u8].type == UNIT_PIONEERS)
        set_text_arg_l(1, (int32_t)sell_tools5);
    else
        set_text_arg_l(1, (int32_t)bt2);
    if (g_units[u8].type == UNIT_SCOUTS || g_units[u8].type == UNIT_DRAGOONS)
        set_text_arg_l(2, (int32_t)sell_horses1);
    else
        set_text_arg_l(2, (int32_t)buy_horses4);
    p2->flags |= 3;
    if (text_open(g_popup_game_txt, LIT("ARMOPTIONS")) != 0) {
        Popup_dtor(p2);
        return;
    }
    Popup_sprite((DosPopup *)(p2), g_icons, u8, 0, 0);
    for (k = 1; k <= 12; k++) {
        l7 = text_get();
        expand_text_template(l7, label);
        cost = 0;
        switch (k) {
        case 1:
            ok = g_units[u8].orders == ORDERS_SENTRY;
            break;
        case 2:
            ok = g_units[u8].orders != ORDERS_SENTRY;
            break;
        case 3:
            ok = g_land_unit_index > 0;
            break;
        case 4:
            if (g_units[u8].type == UNIT_COLONISTS || g_units[u8].type == UNIT_SCOUTS)
                ok = 1;
            else
                ok = 0;
            if (g_units[u8].spec == JOB_CONVERT)
                ok = 0;
            cost = buy_musketsn;
            if (boycott(GOODS_MUSKETS))
                ok = 0;
            break;
        case 5:
            if (g_units[u8].type == UNIT_SOLDIERS || g_units[u8].type == UNIT_DRAGOONS)
                ok = 1;
            else
                ok = 0;
            if (boycott(GOODS_MUSKETS))
                ok = 0;
            break;
        case 6:
            ok = g_units[u8].type == UNIT_COLONISTS;
            if (g_units[u8].spec == JOB_CONVERT)
                ok = 0;
            if (boycott(GOODS_TOOLS))
                ok = 0;
            cost = bt2;
            break;
        case 7:
            ok = g_units[u8].type == UNIT_PIONEERS;
            if (boycott(GOODS_TOOLS))
                ok = 0;
            break;
        case 8:
            if (g_units[u8].type == UNIT_COLONISTS || g_units[u8].type == UNIT_SOLDIERS)
                ok = 1;
            else
                ok = 0;
            cost = buy_horses4;
            if (g_units[u8].spec == JOB_CONVERT)
                ok = 0;
            if (boycott(GOODS_HORSES))
                ok = 0;
            break;
        case 9:
            if (g_units[u8].type == UNIT_SCOUTS || g_units[u8].type == UNIT_DRAGOONS)
                ok = 1;
            else
                ok = 0;
            if (boycott(GOODS_HORSES))
                ok = 0;
            break;
        case 10:
            ok = g_units[u8].type == UNIT_COLONISTS;
            if (g_units[u8].spec == JOB_CONVERT)
                ok = 0;
            break;
        case 11:
            if (g_units[u8].type == UNIT_MISSIONARIES && g_units[u8].spec != JOB_MISSIONARY)
                ok = 1;
            else
                ok = 0;
            break;
        case 12:
            ok = 1;
            break;
        }
        if (ok) {
            Popup_item((DosPopup *)(p2), label, k);
            if (cost != 0 && (int32_t)cost > g_cur_nation_rec->gold)
                Popup_grey((DosPopup *)(p2), k, 1);
        }
    }
    ev6 = Popup_exec((DosPopup *)(p2));
    Popup_dtor(p2);
    p2 = 0;
    switch (ev6) { /* 1 to 11; anything else does nothing */
    case 1:
        g_units[u8].orders = ORDERS_NONE;
        if (rule(RULE_PASSENGERS_STAY_ABOARD)) /* opencol: off its ship, if it had one */
            passenger_set(u8, -1);
        break;
    case 2:
        g_units[u8].orders = ORDERS_SENTRY;
        if (rule(RULE_PASSENGERS_STAY_ABOARD)) /* opencol: it boards the first ship to sail */
            passenger_set(u8, -1);
        break;
    case 3:
        move_to_top(u8);
        g_land_unit_index = 0;
        break;
    case 4:
        sound_play(SOUND_COCKGUN);
        if (g_units[u8].type == UNIT_SCOUTS)
            g_units[u8].type = UNIT_DRAGOONS;
        else
            g_units[u8].type = UNIT_SOLDIERS;
        g_cur_nation_rec->gold -= buy_musketsn;
        traffic_from_europe(GOODS_MUSKETS, 50);
        break;
    case 5:
        if (g_units[u8].type == UNIT_DRAGOONS)
            g_units[u8].type = UNIT_SCOUTS;
        else
            g_units[u8].type = UNIT_COLONISTS;
        g_cur_nation_rec->gold += sm6;
        traffic_to_europe(GOODS_MUSKETS, 50);
        break;
    case 6:
        g_units[u8].type = UNIT_PIONEERS;
        g_units[u8].hold.w.tools = 100;
        g_cur_nation_rec->gold -= bt2;
        traffic_from_europe(GOODS_TOOLS, 100);
        break;
    case 7:
        g_units[u8].type = UNIT_COLONISTS;
        g_cur_nation_rec->gold += sell_tools5;
        traffic_to_europe(GOODS_TOOLS, 100);
        break;
    case 8:
        if (g_units[u8].type == UNIT_SOLDIERS)
            g_units[u8].type = UNIT_DRAGOONS;
        else
            g_units[u8].type = UNIT_SCOUTS;
        sound_play(SOUND_HORSES);
        traffic_from_europe(GOODS_HORSES, 50);
        g_cur_nation_rec->gold -= buy_horses4;
        break;
    case 9:
        if (g_units[u8].type == UNIT_DRAGOONS)
            g_units[u8].type = UNIT_SOLDIERS;
        else
            g_units[u8].type = UNIT_COLONISTS;
        g_cur_nation_rec->gold += sell_horses1;
        traffic_to_europe(GOODS_HORSES, 50);
        break;
    case 10:
        g_units[u8].type = UNIT_MISSIONARIES;
        sound_play(SOUND_AMEN);
        break;
    case 11:
        g_units[u8].type = UNIT_COLONISTS;
        break;
    }
}

void europe_mouse_units(void)
{
    DOS_LOCAL(int16_t, px, );
    DOS_LOCAL(int16_t, banda, );
    DOS_LOCAL(int16_t, py, );
    int16_t k8;
    DOS_LOCAL(int16_t, cwz, );
    DOS_LOCAL(int16_t, chz, );
    int16_t u1;

    if (g_drag_mode == EDRAG_GOODS) {
        if (g_mouse_clicked == 0)
            return;
        if (g_goods_drag_from_market == 0) {
            if (boycott(g_selected_goods) != 0 && free_boycott(g_selected_goods) == 0)
                return;
            u1 = nth_europe_vessel(g_europe_selected_ship);
            attempt_cargo_to_europe(u1, g_selected_goods, shift_key());
            return;
        }
        return;
    }
    u1 = -1;
    for (k8 = 0; u1 < 0 && g_land_unit_count > k8; k8++) {
        get_unit_loc(k8, 233, &banda, &px, &py, &cwz, &chz);
        if (mouse_in_rect(px, py, cwz, chz) != 0)
            u1 = k8;
    }
    if (u1 < 0)
        return;
    if (g_mouse_held == 0)
        return;
    g_selection_kind = ESEL_DOCK_UNIT;
    g_land_unit_index = u1;
    if (g_mouse_pressed != 0)
        europe_select_unit();
    if (g_mouse_clicked != 0 && mouse_in_rect(224, 120, 96, 59) != 0) {
        if (g_mouse_right == 0)
            europe_click_unit();
        else if (g_land_unit_count != 0) {
            u1 = nth_land_unit(g_land_unit_index);
            pedia_unit(g_units[u1].type);
            europe_reload_screen();
        }
    }
    europe_change_mode();
}

void raise_taxes(char *key, int16_t delta)
{
    int16_t goods;
    DOS_LOCAL(char, label, [0x50]);
    int16_t ans;
    DosPopup__v1 *p3;
    DOS_LOCAL(int16_t, val, [16]);
    int16_t amount;
    int32_t sum;
    DOS_LOCAL(int16_t, colony_of, [16]);
    int16_t boy_0;
    int16_t c7;
    int16_t excess;
    int16_t k1;
    DOS_LOCAL(int16_t, stock9, [16]);
    int16_t colonyz;

    if (delta < 0 && g_cur_nation_rec->tax < (char)(delta > 0 ? delta : (int16_t)(~delta + 1)))
        delta = 0 - g_cur_nation_rec->tax;
    g_cur_nation_rec->tax += (char)delta;
    if (g_cur_nation_rec->tax > 75) {
        excess = g_cur_nation_rec->tax - 75;
        g_cur_nation_rec->tax = g_cur_nation_rec->tax - excess;
        delta -= excess;
    }
    if (delta == 0)
        return;
    if (!HUMAN(g_cur_nation))
        return;
    sum = 0;
    for (k1 = 0; k1 < 16; k1++) {
        colony_of[k1] = -1;
        stock9[k1] = 0;
        val[k1] = (int16_t)(labs(g_cur_nation_rec->trade_tons[k1]) / 100);
    }
    val[GOODS_MUSKETS] >>= 2;
    val[GOODS_HORSES] >>= 2;
    val[GOODS_TOOLS] >>= 1;
    val[GOODS_FOOD] >>= 1;
    boy_0 = g_cur_nation_rec->boycott;
    for (colonyz = 0; colonyz < g_game.colony_count; colonyz++) {
        if ((char)g_colonies[colonyz].nation != (char)g_cur_nation)
            continue;
        if (!(g_colonies[colonyz].status & 0x40))
            continue;
        for (k1 = 0; k1 < 16; k1++) {
            if (boy_0 & ((int16_t)(1 << k1)))
                continue;
            if (g_colonies[colonyz].stock[k1] > stock9[k1]) {
                stock9[k1] = g_colonies[colonyz].stock[k1];
                colony_of[k1] = colonyz;
            }
        }
    }
    for (k1 = 0; k1 < 16; k1++) {
        if (boy_0 & ((int16_t)(1 << k1)))
            continue;
        if (stock9[k1] != 0)
            sum += val[k1];
    }
    rand_range(1, (int16_t)sum);
    goods = -1;
    for (k1 = 0; k1 < 16; k1++) {
        if (stock9[k1] == 0)
            continue;
        sum -= val[k1];
        if (sum <= 0) {
            goods = k1;
            break;
        }
    }
    set_text_arg_l(0, (int32_t)(delta > 0 ? delta : (int16_t)(~delta + 1)));
    set_text_arg_l(1, (int32_t)g_cur_nation_rec->tax);
    if (goods < 0 || delta < 0 || (boy_0 & ((int16_t)(1 << goods)))) {
        if (delta < 0)
            new_mood(2);
        else
            sound_play(SOUND_MEETKING);
        g_popup_tribe = 8;
        show_text_dialog(key);
        return;
    }
    c7 = colony_of[goods];
    strcpy(label, g_colonies[c7].name);
    space_string(label);
    say_string(label, g_goods_name_word[goods]);
    set_name_slot(3, label);
    g_popup_tribe = 8;
    p3 = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, key, 0));
    if (p3 == 0)
        return;
    text_open(g_popup_game_txt, LIT("TAXOPTIONS"));
    text_get();
    Popup_item((DosPopup *)(p3), g_text_buf, 1);
    text_get();
    expand_text_template(g_text_buf, label);
    Popup_item((DosPopup *)(p3), label, 2);
    sound_play(SOUND_MEETKING);
    ans = DECIDE(Ask(Q_TAX_RAISE).nation(g_cur_nation).colony(c7).goods(goods).amount(delta),
                 Popup_exec((DosPopup *)(p3)));
    Popup_dtor(p3);
    main_screen_redraw();
    if (ans != 2)
        return;
    g_cur_nation_rec->tax -= (char)delta;
    amount = g_colonies[c7].stock[goods];
    amount = min(amount, 100);
    g_colonies[c7].stock[goods] -= amount;
    g_colonies[c7].bells += amount;
    set_text_arg_l(0, (int32_t)amount);
    popup_say(0, g_goods_name_word[goods]);
    set_name_slot(1, g_colonies[c7].name);
    popup_say(2, g_nation_name_word[g_cur_nation]);
    sound_play(SOUND_MUSPARTY);
    popm(LIT("TEAPARTY"), DUDE_MILITARY);
    g_cur_nation_rec->boycott |= (int16_t)(1 << goods);
}

void europe_recruit_any(void)
{
    int16_t typen;
    int16_t idx;
    int16_t per_page;
    int16_t page;
    DOS_LOCAL(char, label, [0x50]);
    DOS_LOCAL(int16_t, ev7, );
    DOS_LOCAL(char, num, [0x14]);
    int16_t pages;
    DosPopup__v1 *p5;
    DOS_LOCAL(int16_t, prices1, [28]);
    int16_t s5;
    DOS_LOCAL(uint8_t, kinds, [28]);
    int16_t shown;
    int16_t price8;
    int16_t k1;
    int16_t cnt;
    int16_t u9;

    pages = 1;
    per_page = 20;
    p5 = 0;
    page = 0;
    cnt = 0;
    for (k1 = 0; k1 < 28; k1++) {
        if (g_spec_recs[k1].price > 0) {
            prices1[cnt] = g_spec_recs[k1].price;
            kinds[cnt] = (uint8_t)k1;
            cnt++;
        }
    }
    sort_16x16(cnt, (char *)(kinds), (uint16_t *)(prices1));
    for (;;) {
        p5 = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("KINGRECRUIT"), 0));
        if (p5 == 0)
            return;
        p5->flags |= 1;
        p5->list_rows = 8;
        shown = 0;
        if (page == 0)
            Popup_item((DosPopup *)(p5), strings(g_misc_words[MISC_NONE]), 1);
        else
            Popup_item((DosPopup *)(p5), strings(g_ctitle_word[CTITLE_MORE]), 98);
        for (k1 = 0; k1 < cnt; k1++) {
            s5 = kinds[k1];
            if ((int16_t)(page * per_page) <= shown && (int16_t)((page + 1) * per_page) > shown) {
                label[0] = 0;
                say_string(label, g_spec_recs[s5].expert);
                space_string(label);
                strcat(label, LIT_AT("|   ", 0x107f));
                say_string(label, g_misc_words[MISC_COST]);
                space_string(label);
                price8 = g_spec_recs[s5].price;
                itoa(price8, num, 10);
                strcat(label, num);
                say_string(label, g_misc_words[MISC_CLOSE_PAREN]);
                Popup_item((DosPopup *)(p5), label, s5 + 2);
                if ((int32_t)price8 > g_cur_nation_rec->gold)
                    Popup_grey((DosPopup *)(p5), s5 + 2, 1);
            }
            shown++;
        }
        if ((int16_t)(pages - 1) > page)
            Popup_item((DosPopup *)(p5), strings(g_ctitle_word[CTITLE_MORE]), 99);
        g_popup_help = 1;
        ev7 = Popup_exec((DosPopup *)(p5));
        Popup_dtor(p5);
        p5 = 0;
        if (ev7 < 2)
            return;
        if (ev7 == 98)
            page--;
        if (ev7 == 99)
            page++;
        if (g_dialog_help_used != 0 && ev7 != 98 && ev7 != 99) {
            pedia_show(ev7 - 2);
            europe_reload_screen();
            continue;
        }
        if (ev7 < 98)
            break;
    }
    idx = ev7 - 2;
    price8 = g_spec_recs[idx].price;
    typen = idx;
    u9 = unit_from_docks(typen);
    if (u9 < 0)
        return;
    g_cur_nation_rec->gold -= price8;
    reset_europe_units();
    europe_change_mode();
}

void king_grant_funds(void)
{
    int16_t human;
    int16_t delta;
    int16_t grant;
    int16_t penalty;

    human = HUMAN(g_cur_nation);
    if (g_cur_nation_rec->tax >= 60) {
        if (human)
            ask_text_resource(g_popup_game_txt, LIT("KINGNO"), 0);
        return;
    }
    penalty = HUMAN(g_cur_nation) ? g_game.difficulty : 0;
    grant = max_gt(1, (int16_t)(6 - ((g_cur_nation_rec->grants_taken + 1) >> 1) - penalty)) * 100;
    g_text_args[0] = grant;
    if (human
        && DECIDE(Ask(Q_KING_FUNDS).nation(g_cur_nation).amount(grant),
                  ask_text_resource(g_popup_game_txt, LIT("KINGFUND"), 0))
            != 1)
        return;
    g_cur_nation_rec->gold += grant;
    delta = g_cur_nation_rec->grants_taken + (g_game.difficulty >> 1) + 5;
    raise_taxes(LIT_AT("KINGTAX", 0x1094), delta);
    g_cur_nation_rec->grants_taken++;
    if (human)
        europe_change_mode();
}

void king_adjust_tax(void)
{
    int16_t q;
    int16_t r;
    int16_t step;
    int16_t limit;

    q = g_game.turn_counter / 400;
    step = ((g_game.difficulty >> 1) + 1) << 2;
    limit = (q + 1) * step;
    /* a tax above the turn's limit (and 5 more) may be lowered; any other is raised */
    if (g_cur_nation_rec->tax > 1 && g_cur_nation_rec->tax > (int8_t)(limit + 5)) {
        if (g_cur_nation_rec->tax <= (int8_t)limit || rand_range(1, g_game.difficulty + 1) != 1) {
            ask_text_resource(g_popup_game_txt, LIT("KINGNOTHING"), 0);
            return;
        }
        r = 0 - rand_range(1, 5 - g_game.difficulty);
        raise_taxes(LIT("KINGLOWER"), r);
        return;
    }
    r = rand_range(1, g_game.difficulty) * 2;
    raise_taxes(LIT("KINGRAISE"), r);
}

void king_welcome(void)
{
    popup_say(0, g_difficulty_words[g_game.difficulty]);
    set_name_slot(1, g_nation_text[g_cur_nation].leader);
    ask_text_resource(g_popup_game_txt, LIT("KINGWELCOME0"), 0);
}

void king_meeting(void)
{
    int16_t r;

    if (g_cur_nation_rec->flags & 0x20) {
        ask_text_resource(g_popup_game_txt, LIT("KINGGOAWAY"), 0);
        return;
    }
    g_cur_nation_rec->flags |= 0x20;
    king_welcome();
    r = DECIDE(Ask(Q_KING_AUDIENCE).nation(g_cur_nation),
               ask_text_resource(g_popup_game_txt, LIT("AUDIENCE"), 0));
    if (r == 0)
        return;
    switch (r) {
    case 1:
        ask_text_resource(g_popup_game_txt, LIT("KINGBLESS"), 0);
        break;
    case 2:
        europe_recruit_any();
        break;
    case 3:
        king_grant_funds();
        break;
    case 4:
        king_adjust_tax();
        break;
    case 5:
        ask_text_resource(g_popup_game_txt, LIT("KINGLAUGH"), 0);
        break;
    }
}

uint8_t fill_docks(int16_t from_pool)
{
    int16_t tries;
    int16_t found;
    int16_t k7;
    int16_t diffz;
    DOS_LOCAL(int16_t, r2, );

    tries = 0;
    if (from_pool == 0) {
        diffz = HUMAN(g_cur_nation) ? g_game.difficulty : 1;
        diffz++;
        if (rand_range(1, 15) <= ((int16_t)(diffz + 2)) >> 1) {
            r2 = has_father(g_cur_nation, FATHER_WILLIAM_BREWSTER) ? JOB_COLONIST_ALT : JOB_CRIMINAL;
            return r2;
        }
        if (rand_range(1, 10) <= ((int16_t)(diffz + 2)) >> 1) {
            r2 =
                has_father(g_cur_nation, FATHER_WILLIAM_BREWSTER) ? JOB_COLONIST_ALT : JOB_INDENTURED_SERVANT;
            return r2;
        }
        if (rand_range(1, 8) <= ((int16_t)(diffz + 2)) >> 1) {
            r2 = JOB_COLONIST_ALT;
            return r2;
        }
    }
    for (;;) { /* the pool: a specialist the docks do not offer yet */
        found = 0;
        for (k7 = 0; k7 < 3; k7++)
            if (any_spec(g_cur_nation_rec->recruit[k7]) == 0)
                found = 1;
        if (found == 0) {
            r2 = JOB_COLONIST_ALT;
            return r2;
        }
        do {
            r2 = g_cur_nation_rec->seed;
            g_cur_nation_rec->seed = crc((uint16_t *)(&r2), 20);
            r2 = (g_cur_nation_rec->seed + g_cur_nation_rec->seed_add) & 0x1f;
        } while (r2 < 0 || r2 >= JOB_INDENTURED_SERVANT);
        if (r2 == JOB_TEACHER)
            r2 = JOB_CARPENTER;
        if (r2 == JOB_COLONIST)
            r2 = JOB_SCOUT;
        if (r2 == JOB_SUGAR_PLANTER)
            r2 = JOB_FISHERMAN;
        if (r2 == JOB_TOBACCO_PLANTER)
            r2 = JOB_LUMBERJACK;
        if (r2 == JOB_COTTON_PLANTER)
            r2 = JOB_FARMER;
        if (r2 == JOB_FUR_TRAPPER)
            r2 = JOB_ORE_MINER;
        if (r2 == JOB_DRAGOON)
            r2 = JOB_CARPENTER;
        tries++;
        if (tries > 100)
            return r2;
        for (k7 = 0; k7 < 3; k7++)
            if (g_cur_nation_rec->recruit[k7] == r2)
                break;
        if (k7 == 3)
            return r2;
    }
}

void europe_recruit(int16_t youth, int16_t choose)
{
    int16_t slot;
    int16_t floor;
    DOS_LOCAL(char, text, [0x50]);
    DosPopup__v1 *dlg;
    int16_t pick;
    int16_t i;
    int16_t cost;
    int16_t colonist;
    int16_t job;

    dlg = 0;
    cost = (g_cur_nation_rec->recruit_count + g_game.difficulty + 7) * 20;
    floor = max(cost / 5, 100);
    cost -= (int16_t)((int32_t)((int16_t)(cost - floor)) * g_cur_nation_rec->crosses
                      / (g_cur_nation_rec->need + 1L));
    cost = max(cost, 10);
    if (youth != 0 || choose != 0)
        cost = 0;
    g_text_args[0] = cost;
    for (;;) { /* again after the Colonopedia */
        if (youth != 0) {
            g_popup_dude = DUDE_SCOUT;
            dlg = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("LOSTCITY0"), 0));
        } else if (choose != 0) {
            g_popup_dude = DUDE_RELIGION;
            popup_say(0, g_nation_name_word[g_cur_nation]);
            dlg = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("RECRUITCHOOSE"), 0));
        } else {
            g_popup_dude = DUDE_TRADE;
            dlg = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("RECRUIT"), 0));
        }
        if (dlg == 0) {
            g_popup_dude = -1;
            return;
        }
        if (youth == 0 && choose == 0)
            dlg->flags |= 1;
        dlg->list_rows = 8;
        if (youth == 0 && choose == 0) {
            text[0] = 0;
            open_string(text);
            say_string(text, g_misc_words[MISC_NONE]);
            close_string(text);
            Popup_item((DosPopup *)(dlg), text, 0);
        }
        for (i = 0; i < 3; i++) {
            job = g_cur_nation_rec->recruit[i];
            if (job == JOB_COLONIST_ALT)
                job = JOB_COLONIST;
            text[0] = 0;
            say_string(text, g_spec_recs[job].expert);
            Popup_item((DosPopup *)(dlg), text, i + 1);
            if ((int32_t)cost > g_cur_nation_rec->gold)
                Popup_grey((DosPopup *)(dlg), i + 1, 1);
        }
        g_dialog_help_used = 0;
        if (g_cur_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_cur_nation)) {
            g_popup_help = 1;
            pick = DECIDE(Ask(youth != 0        ? Q_YOUTH_RECRUIT
                                  : choose != 0 ? Q_IMMIGRANT_CHOICE
                                                : Q_EUROPE_RECRUIT)
                              .nation(g_cur_nation)
                              .amount(cost),
                          Popup_exec((DosPopup *)(dlg)))
                - 1;
        } else {
            pick = 1;
        }
        if (pick < 0) {
            g_popup_dude = -1;
            Popup_dtor(dlg);
            return;
        }
        slot = pick;
        job = g_cur_nation_rec->recruit[slot];
        if (g_dialog_help_used != 0) {
            if (job == JOB_COLONIST_ALT)
                job = JOB_COLONIST;
            pedia_show(job);
            europe_reload_screen();
            continue; /* the dialog is opened again without this one freed, as in the original */
        }
        break;
    }
    if (youth == 0)
        g_cur_nation_rec->crosses = 0;
    colonist = unit_from_docks(job);
    if (colonist < 0) {
        g_popup_dude = -1;
        Popup_dtor(dlg);
        return;
    }
    g_cur_nation_rec->gold -= cost;
    g_cur_nation_rec->recruit[slot] = fill_docks(0);
    if (youth == 0 && choose == 0) {
        g_cur_nation_rec->recruit_count = min(g_cur_nation_rec->recruit_count + 1, 180);
        reset_europe_units();
        europe_change_mode();
    }
    g_popup_dude = -1;
    Popup_dtor(dlg);
}

void europe_purchase(void)
{
    int16_t idx;
    DOS_LOCAL(char, label, [0x50]);
    int16_t ev7;
    DOS_LOCAL(char, num, [0x14]);
    DosPopup__v1 *p4;
    int16_t u;
    int16_t price3;
    int16_t in;
    int16_t t4;

    p4 = 0;
    for (;;) { /* again after the Colonopedia */
        g_popup_dude = DUDE_TRADE;
        p4 = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("PURCHASE"), 0));
        if (p4 == 0) {
            g_popup_dude = -1;
            return;
        }
        p4->flags |= 1;
        p4->list_rows = 8;
        Popup_item((DosPopup *)(p4), strings(g_misc_words[MISC_NONE]), 1);
        for (in = 0; in < 6; in++) {
            t4 = g_recruit[in].type;
            price3 = g_recruit[in].price;
            if (t4 == UNIT_ARTILLERY)
                price3 += (int16_t)(g_cur_nation_rec->artillery * 100);
            _fstrcpy(label, strings(g_unit_types[t4].name));
            space_string(label);
            strcat(label, LIT_AT("|   ", 0x111a));
            say_string(label, g_misc_words[MISC_COST]);
            space_string(label);
            itoa(price3, num, 10);
            strcat(label, num);
            say_string(label, g_misc_words[MISC_CLOSE_PAREN]);
            Popup_item((DosPopup *)(p4), label, in + 2);
            if ((int32_t)price3 > g_cur_nation_rec->gold)
                Popup_grey((DosPopup *)(p4), in + 2, 1);
        }
        g_popup_help = 1;
        ev7 = Popup_exec((DosPopup *)(p4));
        Popup_dtor(p4);
        p4 = 0;
        if (ev7 < 2) {
            g_popup_dude = -1;
            return;
        }
        idx = ev7 - 2;
        price3 = g_recruit[idx].price;
        t4 = g_recruit[idx].type;
        if (g_dialog_help_used == 0)
            break;
        pedia_unit(t4);
        europe_reload_screen();
    }
    if (t4 == UNIT_ARTILLERY) {
        price3 += (int16_t)(g_cur_nation_rec->artillery * 100);
        g_cur_nation_rec->artillery++;
    }
    popup_say(0, g_unit_types[t4].name);
    set_text_arg_l(0, (int32_t)price3);
    if (popm(LIT("REALLYBUY"), DUDE_TRADE) != 1) {
        g_popup_dude = -1;
        return;
    }
    g_cur_nation_rec->gold -= price3;
    u = create_unit(t4, g_cur_nation, g_cur_nation - 20, g_cur_nation - 20);
    if (u < 0) {
        g_popup_dude = -1;
        return;
    }
    if (unit_is_ship(u))
        g_units[u].orders = ORDERS_NONE;
    else
        g_units[u].orders = ORDERS_SENTRY;
    g_units[u].dest_x = g_cur_nation_rec->start_x;
    g_units[u].dest_y = g_cur_nation_rec->start_y;
    draw_europe_screen();
    g_popup_dude = -1;
}

void europe_mouse_buttons(void)
{
    int16_t b, c;

    b = minimax(g_mouse_y - 89, 0, 32) / 11;
    if (g_mouse_held == 0)
        return;
    if (g_mouse_pressed != 0 || g_mouse_clicked != 0 || g_europe_pressed != (c = b)) {
        g_europe_pressed = b;
        europe_draw_buttons(1);
    }
    if (g_mouse_clicked != 0 && mouse_in_rect(281, 89, 37, 32) != 0) {
        switch (g_europe_pressed) {
        case 0:
            europe_recruit(0, 0);
            break;
        case 1:
            europe_purchase();
            break;
        case 2:
            europe_recruit_any();
            break;
        }
    }
}

void europe_mouse_exit(void)
{
    if (g_drag_mode == EAREA_EXIT && g_mouse_clicked != 0)
        g_modal_active = 0;
}

void europe_mouse(void)
{
    int16_t area;

    if (g_mouse_pressed != 0 || g_mouse_held == 0)
        g_hover_area = g_drag_mode = europe_mouse_area();
    area = g_drag_mode;
    if (area == EDRAG_GOODS || area == EDRAG_PORT_SHIP || area == EDRAG_TRANSIT_SHIP) {
        area = europe_mouse_area();
        switch (area) {
        case EAREA_SHIPS:
            if (g_drag_mode != EDRAG_GOODS && g_drag_mode != EDRAG_PORT_SHIP)
                area = EAREA_NOWHERE;
            break;
        default:
            area = EAREA_NOWHERE;
            break;
        case EAREA_MARKET:
            if (g_drag_mode != EDRAG_GOODS)
                area = EAREA_NOWHERE;
            break;
        case EAREA_BOUND_FOR:
        case EAREA_EXPECTED_SOON:
            if (g_drag_mode != EDRAG_PORT_SHIP && g_drag_mode != EDRAG_TRANSIT_SHIP)
                area = EAREA_NOWHERE;
            break;
        }
    }
    if (g_mouse_held == 0 && (area != EAREA_MARKET || (g_game.colony_options & COLOPT_NO_TERRAIN_LABELS)))
        return;
    switch (area) {
    case EAREA_EXIT:
        europe_mouse_exit();
        break;
    case EAREA_MARKET:
        europe_mouse_market();
        break;
    case EAREA_SHIPS:
        europe_mouse_dock();
        break;
    case EAREA_BOUND_FOR:
    case EAREA_EXPECTED_SOON:
        europe_mouse_transit(area);
        break;
    case EAREA_DOCKS:
        europe_mouse_units();
        break;
    case EAREA_BUTTONS:
        europe_mouse_buttons();
        break;
    }
}

void europe_key(int16_t key)
{
    int16_t ok6;
    int16_t flag;
    int16_t handled;
    int16_t ask;

    handled = 1;
    switch (key) {
    case 0x1b:
    case 'E':
    case 'e':
        handled = g_modal_active = 0;
        break;
    case 0x13b:
        switch (g_selection_kind) {
        case ESEL_MARKET:
            pedia_goods(g_market_goods);
            break;
        case ESEL_SHIP:
            if (g_ships_in_port != 0)
                pedia_unit(g_units[nth_europe_vessel(g_europe_selected_ship)].type);
            break;
        case ESEL_DOCK_UNIT:
            if (g_land_unit_count != 0)
                pedia_unit(g_units[nth_land_unit(g_land_unit_index)].type);
            break;
        }
        europe_reload_screen();
        break;
    case 0x13c:
    case 0x13d:
    case 0x13e:
    case 0x13f:
    case 0x140:
    case 0x141:
    case 0x142:
    case 0x143:
    case 0x144:
        switch (key) {
        case 0x13c:
            reports_religious(g_cur_nation);
            break;
        case 0x13d:
            reports_continental(g_cur_nation);
            break;
        case 0x13e:
            reports_labor(g_cur_nation);
            break;
        case 0x13f:
            reports_econ(g_cur_nation);
            break;
        case 0x140:
            colony_military_report(g_cur_nation);
            break;
        case 0x141:
            reports_ship(g_cur_nation);
            break;
        case 0x142:
            reports_foreign(g_cur_nation);
            break;
        case 0x143:
            reports_indian(g_cur_nation);
            break;
        case 0x144:
            if (g_game.game_flags & GAMEFLAG_CHEAT_MENU)
                FinalScore();
            else
                score_report(1);
            break;
        }
        draw_europe_screen();
        break;
    case '\t':
        do {
            if (++g_selection_kind >= 3)
                g_selection_kind = ESEL_MARKET;
            ok6 = 1;
            switch (g_selection_kind) {
            case ESEL_DOCK_UNIT:
                if (g_land_unit_count == 0)
                    ok6 = 0;
                break;
            case ESEL_SHIP:
                if (g_ships_in_port == 0)
                    ok6 = 0;
                break;
            }
        } while (ok6 == 0);
        europe_change_mode();
        break;
    case 'U':
    case 'u':
        if (g_ships_in_port != 0) {
            perform_orders_unload(nth_europe_vessel(g_europe_selected_ship), 1);
            europe_change_mode();
        }
        break;
    case '-':
    case '_':
        if (g_ships_in_port == 0)
            europe_error(5, 120L);
        else {
            if (boycott(g_market_goods) != 0 && free_boycott(g_market_goods) == 0)
                return;
            attempt_cargo_to_europe(nth_europe_vessel(g_europe_selected_ship), g_market_goods, key == '_');
        }
        break;
    case '+':
    case '=':
    case 'L':
    case 'l':
        if (g_ships_in_port == 0)
            europe_error(5, 120L);
        else {
            if (boycott(g_market_goods) != 0 && free_boycott(g_market_goods) == 0)
                return;
            ask = (key == '+' || key == 'L') ? 1 : 0;
            attempt_cargo_from_europe(nth_europe_vessel(g_europe_selected_ship), g_market_goods, 1, ask);
        }
        break;
    case '1':
    case 'R':
    case 'r':
        europe_recruit(0, 0);
        break;
    case '2':
    case 'P':
    case 'p':
        europe_purchase();
        break;
    case '3':
    case 'T':
    case 't':
        europe_recruit_any();
        break;
    default:
        handled = 0;
        break;
    }
    if (handled != 0)
        europe_change_mode();
    if (g_game.game_flags & GAMEFLAG_CHEAT_MENU) {
        switch (key) {
        case '$':
            g_cur_nation_rec->gold += 1000;
            europe_change_mode();
            break;
        case '[':
            g_cur_nation_rec->tax--;
            europe_change_mode();
            break;
        case ']':
            g_cur_nation_rec->tax++;
            europe_change_mode();
            break;
        }
    }
    if (g_selection_kind == ESEL_MARKET) {
        switch (key) {
        case 0x148:
        case 0x14b:
            g_market_goods = wrap_index(g_market_goods - 1, 16);
            break;
        case 0x14d:
        case 0x150:
            g_market_goods = wrap_index(g_market_goods + 1, 16);
            break;
        case '\r':
        case ' ':
            if (boycott(g_market_goods) != 0) {
                free_boycott(g_market_goods);
                return;
            }
            return;
        default:
            return;
        }
    } else if (g_selection_kind == ESEL_SHIP) {
        switch (key) {
        case 0x148:
            if (g_europe_ship_highlight < 4)
                g_europe_ship_highlight += 4;
            else if (g_europe_ship_highlight < 12)
                g_europe_ship_highlight += 8;
            else if (g_europe_ship_highlight < 25)
                g_europe_ship_highlight -= 12;
            else
                g_europe_ship_highlight = 0;
            g_europe_selected_ship = g_europe_ship_highlight =
                wrap_index(g_europe_ship_highlight, g_ships_in_port);
            break;
        case 0x150:
            if (g_europe_ship_highlight >= 12)
                g_europe_ship_highlight -= 8;
            else if (g_europe_ship_highlight >= 8)
                g_europe_ship_highlight = 3;
            else if (g_europe_ship_highlight >= 4)
                g_europe_ship_highlight -= 4;
            else
                g_europe_ship_highlight += 12;
            g_europe_selected_ship = g_europe_ship_highlight =
                wrap_index(g_europe_ship_highlight, g_ships_in_port);
            break;
        case 0x14b:
            g_europe_selected_ship = g_europe_ship_highlight =
                wrap_index(g_europe_ship_highlight - 1, g_ships_in_port);
            break;
        case 0x14d:
            g_europe_selected_ship = g_europe_ship_highlight =
                wrap_index(g_europe_ship_highlight + 1, g_ships_in_port);
            break;
        case 's':
        case 'S':
        case '\r':
        case ' ':
            flag = (g_europe_ship_highlight == g_europe_selected_ship || key != '\r') ? 1 : 0;
            if (g_europe_ship_highlight != g_europe_selected_ship) {
                g_europe_selected_ship = g_europe_ship_highlight;
                europe_change_mode();
            }
            if (flag == 0)
                return;
            if ((g_units[nth_europe_vessel(g_europe_selected_ship)].flags2 & 0x80) != 0
                && g_units[nth_europe_vessel(g_europe_selected_ship)].type != UNIT_ARTILLERY)
                return;
            europe_click_ship(nth_europe_vessel(g_europe_selected_ship), 0);
            return;
        default:
            return;
        }
    } else if (g_selection_kind == ESEL_DOCK_UNIT) {
        switch (key) {
        case 0x148:
            if (g_land_unit_index >= 6)
                g_land_unit_index = 2;
            else if (g_land_unit_index >= 3)
                g_land_unit_index -= 3;
            else
                g_land_unit_index += 3;
            g_land_unit_index = wrap_index(g_land_unit_index, g_land_unit_count);
            break;
        case 0x150:
            if (g_land_unit_index < 3)
                g_land_unit_index += 3;
            else if (g_land_unit_index < 6)
                g_land_unit_index -= 3;
            else
                g_land_unit_index = 0;
            g_land_unit_index = wrap_index(g_land_unit_index, g_land_unit_count);
            break;
        case 0x14b:
            g_land_unit_index = wrap_index(g_land_unit_index - 1, g_land_unit_count);
            break;
        case 0x14d:
            g_land_unit_index = wrap_index(g_land_unit_index + 1, g_land_unit_count);
            break;
        case 's':
        case 'S':
        case '\r':
        case ' ':
            europe_click_unit();
            break;
        }
    } else
        return;
    europe_change_mode();
}

void europe_poll_mouse(void)
{
    DOS_LOCAL(uint8_t, was, );

    was = g_market_locked;
    g_market_locked = 0;
    europe_mouse();
    if (g_market_locked == 0 && was != 0)
        europe_draw_market(1);
    if (g_market_locked == 0)
        g_market_label = 254;
}

void europe_show(int16_t nation, int16_t unit)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int32_t start;
    int32_t nowal;
    int16_t k7;

    save_map_view();
    set_europe(nation);
    CancelMessage(0);
    set_message_area(0, 0, 320, 7);
    g_europe_screen_open = 1;
    europe_load_backdrop();
    draw_europe_screen();
    g_blink_time = get_ticks() + 20;
    input_reset();
    g_modal_active = 1;
    if (unit >= 0) {
        nation = unit;
        CancelMessage(0);
        AddToMessage(g_nation_adjective[unit_nation(nation)]);
        AddToMessage(unit_type_of(nation).name);
        AddToMessage(g_misc_words[MISC_NOW_ARRIVING_IN]);
        AddToMessage(g_nation_name_word[g_cur_nation]);
        europe_activate_message(1, 120L);
    }
    if ((g_game.game_flags & GAMEFLAG_TUTORIAL) && (g_game.tutorial_flags & 0x20) == 0) {
        popup_say(0, g_nation_name_word[g_cur_nation]);
        popup_country(1, 0, g_cur_nation);
        set_name_slot(2, g_nation_text[g_cur_nation].country);
        show_text_dialog(LIT("TUTORIAL17"));
        g_game.tutorial_flags |= 0x20;
    }
    if (g_debug_mode != 0) {
        start = get_ticks();
        do {
            check_music();
            poll_input(0);
            if (g_mouse_clicked != 0 || key_ready() != 0) {
                flush_keys();
                demo_stop(5);
                g_game.game_in_progress = g_modal_active = 0;
            }
            sync_frame(0, g_modal_active);
            nowal = get_ticks();
            if (nowal - start >= 600)
                g_modal_active = 0;
        } while (g_modal_active != 0);
    } else {
        do {
            check_music();
            poll_input(0);
            nowal = get_ticks();
            if (g_mouse_pressed != 0)
                g_click_time = nowal + 8;
            if (nowal >= g_blink_time) {
                europe_blink();
                g_blink_time = nowal + 20;
            }
            if (key_ready() != 0) {
                k7 = key_get();
                if (g_selection_active != 0)
                    europe_blink();
                europe_key(k7);
            }
            if (g_drag_goods != 0 && g_dragging == 0)
                europe_drop();
            if (g_mouse_pressed != 0) {
                CancelMessage(0);
                europe_draw_title(1);
            }
            if (message_shown() != 0)
                europe_draw_title(1);
            europe_poll_mouse();
            sync_frame(0, g_modal_active);
        } while (g_modal_active != 0);
    }
    CancelMessage(0);
    restore_map_view();
    g_europe_screen_open = 0;
    main_screen_redraw();
}

int16_t europe_religious_threshold(int16_t nation, int16_t *rate)
{
    int16_t sum;
    int16_t k6;

    *rate = 2;
    sum = 0;
    for (k6 = 0; g_game.colony_count > k6; k6++) {
        if (g_colonies[k6].nation == (uint8_t)nation)
            sum += g_colonies[k6].pop;
    }
    for (k6 = 0; g_game.unit_count > k6; k6++) {
        if (unit_nation(k6) == (uint8_t)nation) {
            sum++;
            if ((uint8_t)(g_units[k6].x - nation) == 236 && job_of_unit(k6) >= 0
                && (g_nations[nation].flags & 0x40)) {
                if (*rate > 0)
                    *rate = -2;
                else
                    *rate -= 2;
            }
        }
    }
    if (sum < 4000)
        sum = sum * 2;
    sum += 8;
    sum = min(sum, 4000);
    if (!HUMAN(g_cur_nation))
        sum = (int16_t)((8 - g_game.difficulty) * sum) >> 3;
    if (g_cur_nation == NATION_ENGLAND)
        sum = (int16_t)(sum * 2) / 3;
    return sum;
}

void europe_new_wars(void)
{
    int16_t k6;
    int16_t r;
    int16_t tn1;
    int16_t units1;
    int16_t jk;
    int16_t plain;
    int16_t tp3;
    int16_t nat;
    int16_t chance;
    int16_t u5;
    int16_t money;
    int16_t cur;
    int16_t pcz;

    pcz = 0;
    plain = 0;
    tn1 = 0;
    tp3 = 0;
    cur = g_cur_nation;
    if (cur >= 4 || !nation_is_human(cur))
        return;
    if (has_father(cur, FATHER_BENJAMIN_FRANKLIN) != 0)
        return;
    if ((int16_t)((g_game.difficulty + 2) * g_game.turn_counter) < 800)
        return;
    for (nat = 0; nat < NATION_EUROPEAN_COUNT; nat++) {
        if (nat == cur)
            continue;
        if (g_game.mother_country_idx == nat)
            continue;
        if (g_nations[nat].flags & 4)
            continue;
        if (get_treaty(cur, nat) & TREATY_PEACE)
            pcz++;
        if (TREATY_AT_WAR(get_treaty(cur, nat))) {
            plain++;
            /* the 1994 bug: the original tests the two nations' rows of g_region_colony_count
             * (their addresses, never 0), not a region's count, so every pass adds */
            for (k6 = 1; k6 < 15; k6++) {
                tn1 = g_military_power[nat] + tn1;
                tp3 = g_military_power[cur] + tp3;
            }
        }
    }
    if (pcz == 0 || plain != 0)
        return;
    if (tn1 > tp3)
        return;
    random_activate(g_random_seed);
    chance = (80 - (pcz * 20)) + (plain * 40);
    r = rand_range(0, chance);
    if (g_game.difficulty < r)
        return;
    do {
        nat = rand_range(0, 3);
    } while (nat == cur || (get_treaty(cur, nat) & TREATY_PEACE) == 0 || (g_nations[nat].flags & 4));
    units1 = 1;
    money = g_game.difficulty * 100 + 100;
    if (g_nation_strength[nat] > g_nation_strength[cur]) {
        units1 += (g_nation_strength[nat] - g_nation_strength[cur]) >> 3;
        money += (g_nation_strength[nat] - g_nation_strength[cur]) * 25;
    }
    units1 = min(6 - g_game.difficulty, units1);
    money = min((int16_t)((5 - g_game.difficulty) * 500), money);
    popup_say(0, g_difficulty_words[g_game.difficulty]);
    set_name_slot(1, g_nation_text[cur].leader);
    popup_say(2, get_adjective(nat));
    set_text_arg_l(0, (int32_t)money);
    set_text_arg_l(1, (int32_t)units1);
    popk(LIT("KINGNEWWAR"));
    g_cur_nation_rec->gold += money;
    for (jk = 0; jk < units1; jk++) {
        u5 = create_unit(UNIT_SOLDIERS, cur, cur - 20, cur - 20);
        if (u5 < 0)
            break;
        g_units[u5].spec = JOB_SOLDIER;
    }
    treaty_off(cur, nat, TREATY_PEACE);
    treaty_on(cur, nat, TREATY_KING_WAR);
    g_game.war_started[nat] = g_game.turn_counter;
}

int16_t europe_new_taxes(void)
{
    DOS_LOCAL(char, name, [0x50]);
    int16_t sum;
    int16_t war;
    int16_t ok;
    int16_t delta;
    int16_t every;
    int16_t step;

    ok = 0;
    if (g_nation_colony_count[g_cur_nation] == 0)
        return ok;
    if (g_game.turn_counter < 30)
        return ok;
    every = 18;
    if (g_game.year > 1600)
        every -= 3;
    if (g_game.year > 1700)
        every -= 3;
    if (g_game.year > 1750)
        every -= 3;
    step = every - (g_cur_nation < 4 && nation_is_human(g_cur_nation) ? g_game.difficulty - 2 : 0) * 2;
    if (g_game.turn_counter % step != 0)
        return ok;
    if (g_cur_nation_rec->tax > 85)
        return ok;
    sum = rand_range(1, 1000);
    sum += (int16_t)((((((g_game.rebel_sentiment * 2) - g_cur_nation_rec->tax) * 5)
                       + g_nation_population[g_cur_nation])
                      + (int16_t)(g_cur_nation_rec->gold / 100))
                     + g_game.turn_counter / 30);
    popup_say(0, g_difficulty_words[g_game.difficulty]);
    set_name_slot(1, g_nation_text[g_cur_nation].leader);
    if (sum < 100) {
        delta = rand_range(2, 5);
        delta = min_lt(delta, g_cur_nation_rec->tax);
        if (delta <= 0)
            return ok;
        delta = -delta;
        strcpy(name, LIT("KINGVICTORY"));
        text_search(g_popup_game_txt, LIT_AT("COUNTRIES", 0x116e), g_game.year_lo - 1);
        set_name_slot(2, g_text_buf);
    } else if (sum < 650 && g_game.year_hi < 30) {
        delta = 1;
        strcpy(name, LIT("KINGWIFE"));
        g_game.year_hi = max_lt(g_game.year_hi + 1, 1);
        text_search(g_popup_game_txt, LIT("ORDINAL"), g_game.year_hi - 1);
        set_name_slot(2, g_text_buf);
    } else if (sum < 950) {
        delta = 2;
        strcpy(name, LIT("KINGWAR"));
        do {
            war = rand_range(1, 8);
        } while (g_game.year_lo == war);
        g_game.year_lo = war;
        text_search(g_popup_game_txt, LIT_AT("COUNTRIES", 0x116e), war - 1);
        set_name_slot(2, g_text_buf);
    } else if (sum < 1100) {
        delta = rand_range(3, 4);
        strcpy(name, LIT("KINGNAVACT"));
    } else {
        delta = rand_range(5, 8);
        set_name_slot(2, g_nation_text[g_cur_nation].country);
        strcpy(name, LIT("KINGSTAMPACT"));
    }
    g_cur_nation_rec->last_tax_delta = delta;
    raise_taxes(name, delta);
    ok = 1;
    return ok;
}

void europe_new_turn(int16_t nation)
{
    int16_t slot;
    int16_t need5;
    int16_t type;
    int16_t unit;
    DOS_LOCAL(int16_t, gainedak, );

    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
        return;
    set_europe(nation);
    random_activate(g_random_seed);
    g_cur_nation_rec->flags &= ~0x20;
    europe_adjust_prices(0, -1);
    need5 = europe_religious_threshold(g_cur_nation, &gainedak);
    g_cur_nation_rec->need = need5;
    g_cur_nation_rec->crosses += gainedak;
    g_cur_nation_rec->crosses = max(g_cur_nation_rec->crosses, 0);
    if (g_cur_nation_rec->crosses > g_cur_nation_rec->need) {
        if (HUMAN(nation)) {
            set_mood(2);
            if (g_sound_music == 0)
                force_mood(2);
        }
        if (has_father(nation, FATHER_WILLIAM_BREWSTER)) {
            europe_recruit(0, 1);
        } else {
            g_cur_nation_rec->crosses = 0;
            slot = rand_range(0, 2);
            type = g_cur_nation_rec->recruit[slot];
            g_cur_nation_rec->recruit[slot] = fill_docks(!(g_game.turn_counter & 3));
            unit = unit_from_docks(type);
            if (unit >= 0) {
                move_to_bottom(unit);
                if (HUMAN(nation)) {
                    if (type == JOB_COLONIST_ALT)
                        type = JOB_COLONIST;
                    popup_say(0, g_nation_name_word[nation]);
                    popup_say(1, g_spec_recs[type].expert);
                    popm(LIT("UNREST"), DUDE_RELIGION);
                    if ((g_game.game_flags & GAMEFLAG_TUTORIAL) && (g_game.hint_flags & TUT_SHOWN_5) == 0) {
                        popm(LIT("TUTORIAL5"), DUDE_NAVAL);
                        g_game.hint_flags |= TUT_SHOWN_5;
                    }
                }
                g_cur_nation_rec->flags |= 0x40;
            }
        }
        if (HUMAN(g_cur_nation)) {
            unit = top_unit_in_square(g_cur_nation - 20, g_cur_nation - 20);
            if (stack_check(unit, 14))
                g_show_europe = 1;
        }
    }
    if (europe_new_taxes() == 0)
        europe_new_wars();
}

void europe_init(void)
{
    int16_t roll;
    int16_t p1;
    int16_t n4;
    int16_t k8;
    int16_t goods;
    int16_t range;

    random_activate(g_random_seed);
    for (n4 = 0; n4 < NATION_EUROPEAN_COUNT; n4++) {
        set_europe(n4);
        g_cur_nation_rec->flags = 0;
        g_cur_nation_rec->gold = 0L;
        if (HUMAN(g_cur_nation)) {
            if (g_game.difficulty == DIFFICULTY_DISCOVERER)
                g_cur_nation_rec->gold = 1000L;
            else if (g_game.difficulty == DIFFICULTY_EXPLORER)
                g_cur_nation_rec->gold = 300L;
        }
        g_cur_nation_rec->bells = 0;
        g_cur_nation_rec->fathers = 0;
        g_cur_nation_rec->next_father = -1;
        g_cur_nation_rec->bells_total = 0;
        g_cur_nation_rec->last_tax_delta = 0;
        memset(g_cur_nation_rec->father_bits, 0, 4);
        g_cur_nation_rec->crosses = 0;
        g_cur_nation_rec->muskets = 0;
        g_cur_nation_rec->horses = 0;
        g_cur_nation_rec->artillery_credit = 0;
        g_cur_nation_rec->seed = rand_range(1, 32);
        g_cur_nation_rec->seed_add = rand_range(0, 31);
        g_cur_nation_rec->founded = 0;
        villages_burned(g_cur_nation_rec) = 0;
        memset(g_cur_nation_rec->f1b, 0, 2);
        g_cur_nation_rec->boycott = 0;
        g_cur_nation_rec->support = 0;
        g_cur_nation_rec->shown = 0;
        *(uint16_t *)&g_cur_nation_rec->artillery = 0;
        g_cur_nation_rec->tax = 0;
        g_cur_nation_rec->recruit[0] =
            g_game.difficulty < DIFFICULTY_VICEROY ? JOB_INDENTURED_SERVANT : JOB_CRIMINAL;
        g_cur_nation_rec->recruit[1] = fill_docks(g_game.difficulty < DIFFICULTY_GOVERNOR);
        g_cur_nation_rec->recruit[2] = fill_docks(1);
        if (HUMAN(g_cur_nation)) {
            if (g_game.difficulty == DIFFICULTY_DISCOVERER) {
                g_cur_nation_rec->recruit[0] = JOB_CARPENTER;
                g_cur_nation_rec->recruit[1] = JOB_FARMER;
                g_cur_nation_rec->recruit[2] = JOB_SCOUT;
            } else if (g_game.difficulty == DIFFICULTY_EXPLORER) {
                g_cur_nation_rec->recruit[1] = JOB_FARMER;
                g_cur_nation_rec->recruit[2] = JOB_SCOUT;
            }
        }
        if (g_cur_nation == NATION_SPAIN)
            g_cur_nation_rec->recruit[0] = JOB_MISSIONARY;
        g_cur_nation_rec->royal_gold = 0L;
        g_cur_nation_rec->net_take = 0L;
        g_cur_nation_rec->grants_taken = 0;
        g_cur_nation_rec->recruit_count = 0;
        g_cur_nation_rec->f16 = 0;
        for (goods = 0; goods < GOODS_COUNT; goods++) {
            g_cur_nation_rec->drift[goods] = 0;
            g_cur_nation_rec->trade_gold[goods] = 0L;
            g_cur_nation_rec->trade_tons[goods] = 0L;
            g_cur_nation_rec->sold[goods] = 0L;
        }
        for (k8 = 0; k8 < 4; k8++)
            g_cur_nation_rec->timer[k8] = 0;
    }
    for (goods = 0; goods < GOODS_COUNT; goods++) {
        range = g_goods[goods].start_hi - g_goods[goods].start_lo + 1;
        roll = rand_range(0, range - 1);
        p1 = g_goods[goods].start_lo + roll;
        for (n4 = 0; n4 < NATION_EUROPEAN_COUNT; n4++)
            g_nations[n4].price[goods] = p1;
    }
    for (n4 = 0; n4 < NATION_EUROPEAN_COUNT; n4++) {
        set_europe(n4);
        europe_adjust_prices(1, -1);
    }
}

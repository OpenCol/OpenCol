/* units/trade_routes.cpp -- trade routes.
 *
 * From decomp/src/ovl18_5fe60. */
#include <string> /* (before port.h) */
#include <vector>
#include "port.h"
#include "units/units.h"
#include "colony/colony.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "map/map.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "view/view.h"
#include "canvas.h"
#include "scroll_list.h" /* opencol: the ports in a popup they scroll in */

void set_dest(int16_t n)
{
    g_cur_route = n;
    g_cur_route_rec = &g_routes[g_cur_route];
}

void set_route(int16_t i)
{
    g_route_stop = i;
    g_cur_route_stop = &g_cur_route_rec->stops[g_route_stop];
}

char *dest_name(int16_t n)
{
    char *name;

    if (g_cur_route_rec->stops[n].colony == 999)
        name = strings(g_nation_name_word[g_game.turn_nation]);
    else
        name = g_colonies[g_cur_route_rec->stops[n].colony].name;
    return name;
}

int16_t valid_port(int16_t colony, int16_t unit)
{
    int16_t region;
    int16_t r;

    r = 0;
    if (colony != 999) {
        set_colony(colony);
        if (g_cur_colony_rec->nation != (uint8_t)g_game.turn_nation)
            return r;
    }
    if (unit >= 0) {
        if (unit_is_ship(unit)) {
            if (on_map(g_units[unit].x, g_units[unit].y) == 0)
                region = continent_at(g_map_size.w - 2, 1);
            else if (water_access(g_units[unit].x, g_units[unit].y) == 0)
                region = continent_at(g_units[unit].x, g_units[unit].y);
            else
                region = continent_at(g_ocean_x, g_ocean_y);
            if (colony != 999) {
                if (water_access(g_cur_colony_rec->x, g_cur_colony_rec->y) == 0)
                    return r;
                if (continent_at(g_ocean_x, g_ocean_y) != (uint8_t)region)
                    return r;
            } else {
                if (continent_at(g_map_size.w - 2, 1) != (uint8_t)region)
                    return r;
            }
        } else {
            region = continent_at(g_units[unit].x, g_units[unit].y);
            if (continent_at(g_cur_colony_rec->x, g_cur_colony_rec->y) != (uint8_t)region)
                return r;
        }
    }
    r = 1;
    return r;
}

/* opencol: ask_port's ports in one popup they scroll in (popup_scroll_items), not pages of 10
 * with "More" items: the same items, keys and greyed port, "Delete destination" last */
static int16_t ask_port_scroll(int16_t unit, int16_t cur, int16_t mark_here, int16_t offer_extra)
{
    DOS_LOCAL(char, line, [0x50]);
    DosPopup__v1 *list;
    if (unit >= 0) {
        if (unit_is_ship(unit))
            list = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("SAILPORT"), 0));
        else
            list = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("TRAVELPLACE"), 0));
    } else {
        list = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("TRADESTART"), 0));
    }
    if (list == 0)
        return -1;
    list->list_rows = 10;
    list->flags |= 1;
    std::vector<PopupScrollItem> items;
    int16_t open = cur + 1; /* the current stop's item: a colony's, or Europe's (999: key 1000) */
    if (unit >= 0 && unit_is_ship(unit) && valid_port(999, unit) != 0) {
        line[0] = 0;
        say_string(line, g_nation_name_word[g_game.turn_nation]);
        space_string(line);
        open_string(line);
        say_string(line, g_nation_name[g_game.turn_nation]);
        close_string(line);
        items.push_back({line, 1000, false, false});
    }
    for (int16_t col = 0; col < g_game.colony_count; col++) {
        if (valid_port(col, unit) == 0)
            continue;
        int16_t inport = 0;
        if (g_units[unit].x == g_cur_colony_rec->x && g_units[unit].y == g_cur_colony_rec->y)
            inport = 1;
        if (mark_here == 0)
            inport = 0;
        if (inport == 0 || unit_is_ship(unit)) {
            items.push_back({(char *)g_cur_colony_rec->name, (int16_t)(col + 1), inport != 0, false});
        }
    }
    if (offer_extra != 0)
        items.push_back({(char *)strings(g_route_label[ROUTE_LABEL_DELETE_DESTINATION]), 1001, false, false});
    int16_t ev = 0;
    if (!items.empty())
        ev = (int16_t)popup_scroll_items((DosPopup *)(list), items, 11, open);
    Popup_dtor(list);
    return ev - 1;
}

int16_t ask_port(int16_t unit, int16_t cur, int16_t mark_here, int16_t offer_extra)
{
    if (settings_offered()) /* opencol: the ports scroll */
        return ask_port_scroll(unit, cur, mark_here, offer_extra);
    DOS_LOCAL(int16_t, hi, );
    int16_t total;
    int16_t pg;
    DOS_LOCAL(char, line, [0x50]);
    int16_t ev;
    int16_t inport;
    int16_t step;
    DosPopup__v1 *list;
    int16_t sheets;
    int16_t start;
    int16_t col;
    int16_t shown;

    list = 0;
    ev = 0;
    total = 0;
    for (col = 0; col < g_game.colony_count; col++) {
        if (valid_port(col, unit) != 0)
            total++;
    }
    sheets = 1;
    pg = 0;
    if (total > 10) {
        sheets = ((int16_t)(total + 9)) / 10;
        step = 10;
    } else {
        step = total + 1;
    }
    do {
        if (unit >= 0) {
            if (unit_is_ship(unit))
                list = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("SAILPORT"), 0));
            else
                list = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("TRAVELPLACE"), 0));
        } else {
            list = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("TRADESTART"), 0));
        }
        if (list == 0)
            break;
        start = pg * step;
        hi = (start + step) - 1;
        shown = 0;
        list->list_rows = 10;
        list->flags |= 1;
        if (pg > 0)
            Popup_item((DosPopup *)(list), strings(g_ctitle_word[CTITLE_MORE]), 997);
        if (unit >= 0 && unit_is_ship(unit) && valid_port(999, unit) != 0) {
            if (pg == 0) {
                line[0] = 0;
                say_string(line, g_nation_name_word[g_game.turn_nation]);
                space_string(line);
                open_string(line);
                say_string(line, g_nation_name[g_game.turn_nation]);
                close_string(line);
                Popup_item((DosPopup *)(list), line, 1000);
                if (cur == 999)
                    Popup_set_active((DosPopup *)(list), 1000);
            }
            shown++;
        }
        for (col = 0; col < g_game.colony_count; col++) {
            if (valid_port(col, unit) != 0) {
                if (start <= shown && hi >= shown) {
                    inport = 0;
                    if (g_units[unit].x == g_cur_colony_rec->x && g_units[unit].y == g_cur_colony_rec->y)
                        inport = 1;
                    if (mark_here == 0)
                        inport = 0;
                    if (inport == 0 || unit_is_ship(unit)) {
                        Popup_item((DosPopup *)(list), g_cur_colony_rec->name, col + 1);
                        if (inport != 0)
                            Popup_grey((DosPopup *)(list), col + 1, 1);
                        else if (cur == col)
                            Popup_set_active((DosPopup *)(list), col + 1);
                    }
                }
                shown++;
            }
        }
        if ((int16_t)(sheets - 1) > pg)
            Popup_item((DosPopup *)(list), strings(g_ctitle_word[CTITLE_MORE]), 998);
        else if (offer_extra != 0)
            Popup_item((DosPopup *)(list), strings(g_route_label[ROUTE_LABEL_DELETE_DESTINATION]), 1001);
        if (list->n_items < 1)
            break;
        ev = Popup_exec((DosPopup *)(list));
        Popup_dtor(list);
        list = 0;
        if (ev == 997)
            pg--;
        if (ev == 998)
            pg++;
    } while (ev == 997 || ev == 998);
    if (list != 0)
        Popup_dtor(list);
    return ev - 1;
}

char *orders_pointer(int16_t i)
{
    char *p;

    if (i >= 6) {
        i -= 6;
        p = (char *)g_cur_route_stop + (i >> 1) + 3;
    } else {
        p = (char *)g_cur_route_stop + (i >> 1) + 6;
    }
    return p;
}

int16_t get_num_orders(int16_t high)
{
    int16_t r;

    if (high)
        r = g_cur_route_stop->rest[0] >> 4;
    else
        r = g_cur_route_stop->rest[0] & 0xf;
    return r;
}

void set_num_orders(int16_t high, int16_t count)
{
    if (high != 0) {
        g_cur_route_stop->rest[0] &= 0xf;
        g_cur_route_stop->rest[0] |= (int16_t)(count << 4);
    } else {
        g_cur_route_stop->rest[0] &= 0xf0;
        g_cur_route_stop->rest[0] |= count & 0xf;
    }
}

int16_t get_order(int16_t slot)
{
    uint8_t v;

    v = *orders_pointer(slot);
    if (slot & 1)
        v = v >> 4;
    else
        v = v & 0xf;
    return v;
}

void set_order(int16_t i, int16_t goods)
{
    uint8_t b;
    char *p;

    p = orders_pointer(i);
    b = *p;
    if (i & 1) {
        b = b & 0xf;
        b |= (int16_t)(goods << 4);
    } else {
        b = b & 0xf0;
        b |= goods & 0xf;
    }
    *p = b;
}

void new_dest(int16_t colony)
{
    g_cur_route_stop->colony = colony;
    set_num_orders(1, 0);
    set_num_orders(0, 0);
}

void kill_dest(int16_t idx)
{
    int16_t s;
    int16_t u;
    int16_t stop;
    int16_t route;

    for (u = 0; u < g_game.unit_count; u++) {
        if (unit_nation(u) == (uint8_t)g_game.turn_nation) {
            if (unit_type_of(u).holds > 0) {
                route = get_unit_route(u);
                if (route == g_cur_route) {
                    stop = get_unit_dest(u);
                    if (stop >= idx) {
                        stop = max((int16_t)(stop - 1), 0);
                        set_unit_dest(u, stop);
                    }
                }
            }
        }
    }
    for (s = idx; g_cur_route_rec->count - 1 > s; s++)
        g_cur_route_rec->stops[s] = g_cur_route_rec->stops[s + 1];
    g_cur_route_rec->count--;
}

void route_remove(int16_t idx)
{
    int16_t r;
    int16_t i;
    int16_t n;

    for (n = 0; n < g_game.unit_count; n++) {
        if (unit_nation(n) == (uint8_t)g_game.turn_nation) {
            if (unit_type_of(n).holds > 0) {
                r = get_unit_route(n);
                if (idx == r) {
                    set_unit_route(n, 0);
                    set_unit_dest(n, 0);
                    if (g_units[n].orders == ORDERS_TRADE_ROUTE)
                        g_units[n].orders = ORDERS_NONE;
                } else if (r > idx) {
                    set_unit_dest(n, r - 1);
                }
            }
        }
    }
    for (i = idx; (int16_t)(g_game.trade_route_count - 1) > i; i++)
        g_routes[i] = g_routes[i + 1];
    g_game.trade_route_count--;
}

/* route_get's: the current route is of the kind listed (0 all, 1 land, 2 sea) */
static bool route_listed(int16_t kind)
{
    return kind == 0 || g_cur_route_rec->sea == (uint8_t)(kind == 2);
}

/* route_get's: no route of the kind: its word for the message that tells the player */
static void route_none(int16_t kind)
{
    popup_say(0, g_route_label[(kind == 2) == g_cur_route_rec->sea ? ROUTE_LABEL_SEA : ROUTE_LABEL_LAND]);
}

int16_t route_get(int16_t kind, int16_t cur, char *title)
{
    int16_t route;
    int16_t found;
    DosPopup__v1 *list;
    int16_t ev;
    DOS_LOCAL(char, line, [0x50]);
    int16_t sel;
    /* Past the original's 12 routes the list outgrows the screen (a popup taller than it is the
     * game's fatal error): pages of 10, with the game's "More" items, as the colonies' list
     * (ask_port). With the original's routes, one page: the original's list. */
    int16_t paged = g_game.trade_route_count > g_limits_original.routes;
    int16_t pg = 0;
    int16_t shown;
    int16_t first, end; /* the page's routes, by their place in the list */

    sel = -1;
    found = 0;
    list = 0;
    if (g_game.trade_route_count < 1) {
        ask_text_resource(g_popup_game_txt, LIT_AT("TRADENONE", 0x1d0e), 0);
        return sel;
    }
    if (paged && settings_offered()) { /* opencol: every route in one popup they scroll in, 12 at a time */
        list = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, title, 0));
        if (list == 0)
            return sel;
        list->flags |= 1;
        list->list_rows = 10;
        std::vector<PopupScrollItem> items;
        for (route = 0; g_game.trade_route_count > route; route++) {
            set_dest(route);
            if (route_listed(kind)) {
                line[0] = 0;
                say_number(line, route + 1);
                period_string(line);
                _fstrcat(line, g_cur_route_rec->name);
                items.push_back({line, (int16_t)(route + 1), false, false});
            }
        }
        if (items.empty()) {
            route_none(kind);
            ask_text_resource(g_popup_game_txt, LIT("TRADENONE2"), 0);
            Popup_dtor(list);
            return sel;
        }
        ev = (int16_t)popup_scroll_items((DosPopup *)(list), items, g_limits_original.routes,
                                         (int16_t)(cur + 1));
        Popup_dtor(list);
        return ev > 0 ? (int16_t)(ev - 1) : sel;
    }
    if (paged) { /* the page of the current route: the routes listed before it */
        classic_check("the route list's pages");
        for (route = 0, shown = 0; route < cur && route < g_game.trade_route_count; route++)
            if (kind == 0 || g_routes[route].sea == (uint8_t)(kind == 2))
                shown++;
        pg = shown / 10;
    }
    do {
        list = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, title, 0));
        if (list == 0)
            return sel;
        list->flags |= 1;
        list->list_rows = 10;
        first = pg * 10;
        end = first + 10;
        if (paged && pg > 0)
            Popup_item((DosPopup *)(list), strings(g_ctitle_word[CTITLE_MORE]), 997);
        shown = 0;
        for (route = 0; g_game.trade_route_count > route; route++) {
            set_dest(route);
            if (route_listed(kind)) {
                if (!paged || (shown >= first && shown < end)) {
                    line[0] = 0;
                    say_number(line, route + 1);
                    period_string(line);
                    _fstrcat(line, g_cur_route_rec->name);
                    Popup_item((DosPopup *)(list), line, route + 1);
                    if (cur == route)
                        Popup_set_active((DosPopup *)(list), route + 1);
                }
                found++;
                shown++;
            }
        }
        if (paged && shown > end)
            Popup_item((DosPopup *)(list), strings(g_ctitle_word[CTITLE_MORE]), 998);
        if (found == 0) {
            route_none(kind);
            ask_text_resource(g_popup_game_txt, LIT("TRADENONE2"), 0);
            Popup_dtor(list);
            return sel;
        }
        ev = Popup_exec((DosPopup *)(list));
        Popup_dtor(list);
        if (paged && ev == 997)
            pg--;
        if (paged && ev == 998)
            pg++;
    } while (paged && (ev == 997 || ev == 998));
    if (ev > 0)
        sel = ev - 1;
    return sel;
}

int16_t dest_get(int16_t cur)
{
    int16_t i;
    DosPopup__v1 *popup;
    int16_t event;
    int16_t r;

    r = -1;
    popup = 0;
    if (g_cur_route_rec->sea != 0)
        popup = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("SAILPORT"), 0));
    else
        popup = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("TRAVELPLACE"), 0));
    if (popup != 0) {
        popup->flags |= 1;
        popup->list_rows = 10;
        for (i = 0; g_cur_route_rec->count > i; i++) {
            Popup_item((DosPopup *)(popup), dest_name(i), i + 1);
            if (cur == i)
                Popup_set_active((DosPopup *)(popup), i + 1);
        }
        event = Popup_exec((DosPopup *)(popup));
        if (event > 0)
            r = event - 1;
    }
    if (popup != 0)
        Popup_dtor(popup);
    return r;
}

void route_draw(void)
{
    int16_t n;
    int16_t ty;
    int16_t x1;
    int16_t good;
    int16_t i;
    int16_t y;
    int16_t x;
    int16_t g;
    DOS_LOCAL(char, text, [0x50]);

    port_fill(34, g_screen_port);
    _fstrcpy(text, strings(g_route_label[ROUTE_LABEL_EDIT_TRADE_ROUTE]));
    space_string(text);
    say_number(text, (int16_t)(g_routes.index_of(g_cur_route_rec) + 1));
    draw_centered(text, 0, 320, 5, 15);
    text[0] = 0;
    say_string(text, g_route_label[ROUTE_LABEL_ROUTE_NAME]);
    space_string(text);
    x = 10;
    x1 = draw_string(text, x, 25, 15);
    draw_string(g_cur_route_rec->name, x1, 25, 15);
    y = g_font->height + 27;
    text[0] = 0;
    say_string(text, g_route_label[ROUTE_LABEL_ROUTE_TYPE]);
    space_string(text);
    draw_string(text, 10, y, 15);
    text[0] = 0;
    say_string(text, g_route_label[g_cur_route_rec->sea ? ROUTE_LABEL_SEA : ROUTE_LABEL_LAND]);
    draw_string(text, x1, y, 15);
    y = 55 - g_font->height;
    x1 = text_width_far(LIT("0.  ")) + 10;
    draw_string(strings(g_route_label[ROUTE_LABEL_DESTINATION]), x1, y, 15);
    draw_string(strings(g_route_label[ROUTE_LABEL_UNLOAD_CARGO]), 125, y, 15);
    draw_string(strings(g_route_label[ROUTE_LABEL_LOAD_CARGO]), 208, y, 15);
    y = 61;
    for (i = 0; i <= 4; i++) {
        ty = (i * 20) + y;
        hline(0, 319, ty, g_screen_port, 0);
    }
    vline(115, y, 80 + y, g_screen_port, 0);
    vline(198, y, 80 + y, g_screen_port, 0);
    for (i = 0; g_cur_route_rec->count > i; i++) {
        set_route(i);
        text[0] = 0;
        say_number(text, i + 1);
        period_string(text);
        _fstrcat(text, dest_name(i));
        ty = y + 5;
        draw_string(text, 10, ty + 3, 15);
        x1 = 125;
        n = get_num_orders(0);
        for (g = 0; n > g; g++) {
            good = get_order(g);
            if (good >= 0) {
                draw_icon(ICON_GOODS + good, (IconSheet__v2 *)(g_icons), &g_screen_port, x1, ty);
                x1 += (int16_t)(g_icons->icon[ICON_GOODS + good].w + 2);
            }
        }
        x1 = 208;
        n = get_num_orders(1);
        for (g = 0; n > g; g++) {
            good = get_order(g + 6);
            if (good >= 0) {
                draw_icon(ICON_GOODS + good, (IconSheet__v2 *)(g_icons), &g_screen_port, x1, ty);
                x1 += (int16_t)(g_icons->icon[ICON_GOODS + good].w + 2);
            }
        }
        y += 20;
    }
    frame_rect(280, 170, 309, g_screen_port, 189, 0);
    ty = 180 - g_font->height / 2;
    x1 = 280;
    draw_centered(strings(g_misc_words[MISC_OK]), x1, 30, ty, 15);
    screen_update(0, 0, 0, 0, 320, 200);
}

void route_name(void)
{
    int16_t colony;

    if (g_cur_route_rec->count <= g_route_stop) {
        g_route_stop = g_cur_route_rec->count;
        set_route(g_route_stop);
        colony = ask_port(g_route_unit, g_cur_route_rec->stops[0].colony, 0, 1);
        if (colony >= 0 && colony != 1000) {
            g_cur_route_rec->count++;
            new_dest(colony);
        }
    } else {
        set_route(g_route_stop);
        colony = ask_port(g_route_unit, g_cur_route_stop->colony, 0, g_cur_route_rec->count > 1 ? 1 : 0);
        if (colony >= 0) {
            if (colony != 1000)
                g_cur_route_stop->colony = colony;
            else
                kill_dest(g_route_stop);
        }
    }
    route_draw();
}

int16_t choose_cargo(char *title)
{
    int16_t i;
    DosPopup__v1 *popup;
    int16_t r;

    popup_font(g_font, 2048);
    r = 0;
    popup = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, title, 0));
    if (popup != 0) {
        popup->flags |= 1;
        popup->list_rows = 10;
        for (i = 0; i < GOODS_COUNT; i++)
            Popup_item((DosPopup *)(popup), strings(g_goods_name_word[i]), i + 1);
        r = Popup_exec((DosPopup *)(popup));
    }
    if (popup != 0)
        Popup_dtor(popup);
    popup_font(g_popup_font, 2048);
    return r - 1;
}

void route_order(int16_t side)
{
    int16_t goods;
    DOS_LOCAL(int16_t, found, );
    int16_t cx;
    int16_t k;
    int16_t base;
    int16_t i;
    int16_t x0;
    DOS_LOCAL(int16_t, num, );

    found = -1;
    if (g_cur_route_rec->count <= g_route_stop) {
        route_draw();
        return;
    }
    base = side ? 6 : 0;
    x0 = side ? 208 : 125;
    num = get_num_orders(side);
    cx = x0;
    for (i = 0; num > i && found < 0; i++) {
        goods = get_order(base + i);
        cx += (int16_t)(g_icons->icon[ICON_GOODS + goods].w + 2);
        if (g_mouse_x < cx)
            found = i;
    }
    if (found >= 0) {
        for (k = found; (int16_t)(num - 1) > k; k++)
            set_order(k + base, get_order((k + base) + 1));
        set_num_orders(side, num - 1);
    } else if (num < 6) { /* six goods are the most a stop takes */
        set_name_slot(0, dest_name(g_route_stop));
        if (side != 0)
            goods = choose_cargo(LIT("CARGOLOAD"));
        else
            goods = choose_cargo(LIT("CARGOUNLOAD"));
        if (goods >= 0) {
            set_order(base + num, goods);
            set_num_orders(side, num + 1);
        }
    }
    route_draw();
}

void route_box_parse(void)
{
    int16_t col;
    int16_t r;

    r = ((int16_t)(g_mouse_y - 61)) / 20;
    r = min(r, 3);
    set_route(r);
    col = 0;
    if (g_mouse_x >= 115)
        col = 1;
    if (g_mouse_x >= 198)
        col = 2;
    switch (col) {
    case 0:
        route_name();
        break;
    case 1:
    case 2:
        route_order(col == 2);
        break;
    }
}

void route_click(void)
{
    DOS_LOCAL(char, name, [0x50]);

    if (g_mouse_y >= 61 && g_mouse_y < 141) {
        route_box_parse();
    } else if (g_mouse_y >= 25 && g_font->height * 2 + 29 > g_mouse_y) {
        _fstrcpy(name, g_cur_route_rec->name);
        if (popup_ask(g_popup_game_txt, LIT("TRADENAME"), name, 31) == 0) {
            _fstrcpy(g_cur_route_rec->name, g_popup_input);
            route_draw();
        }
    } else if (g_mouse_y >= 170) {
        g_route_editing = 0;
    }
}

void route_edit(int16_t r)
{
    int16_t key;
    int16_t y;
    int16_t x;

    if (r < 0) {
        r = route_get(0, g_last_route, LIT("TRADESELECT"));
        if (r < 0)
            return;
    }
    g_last_route = r;
    PageScope page; /* the wide view: this screen is a page (canvas.h), its clicks in its 320 x 200 */
    set_dest(r);
    set_route(0);
    if (g_cur_route_stop->colony == 999) {
        x = g_game.turn_nation - 20;
        y = g_game.turn_nation - 20;
    } else {
        x = g_colonies[g_cur_route_stop->colony].x;
        y = g_colonies[g_cur_route_stop->colony].y;
    }
    g_route_unit = make_fake_unit_2(g_cur_route_rec->sea, x, y, g_game.turn_nation);
    route_draw();
    g_route_editing = 1;
    input_reset();
    do {
        check_music();
        poll_input(0);
        if (key_ready() != 0) {
            key = key_get();
            switch (key) {
            case 13:
            case 27:
                g_route_editing = 0;
                break;
            }
        }
        if (g_mouse_clicked != 0)
            route_click();
        sync_frame(0, g_route_editing);
    } while (g_route_editing != 0);
    delete_unit(g_game.unit_count - 1);
    main_screen_redraw();
}

void route_create(void)
{
    int16_t num;
    DOS_LOCAL(char, name, [0x50]);
    int16_t ix;
    int16_t colony;
    int16_t pick;
    int16_t sea;
    int16_t i;
    int16_t dup;
    int16_t reply;
    int16_t found;

    if (g_game.trade_route_count >= g_limits.routes) {
        g_text_args[0] = g_limits.routes;
        ask_text_resource(g_popup_game_txt, LIT("TRADEMANY"), 0);
        return;
    }
    set_text_arg_l(0, 1L);
    colony = ask_port(-1, -1, 0, 0);
    if (colony < 0)
        return;
    if (water_access(g_colonies[colony].x, g_colonies[colony].y) == 0)
        sea = 0;
    else {
        reply = ask_text_resource(g_popup_game_txt, LIT("TRADETYPE"), 0);
        if (reply < 0)
            return;
        sea = reply == 1;
    }
    _fstrcpy(name, g_colonies[colony].name);
    if (text_open(g_popup_game_txt, LIT("TRADENAMES")) == 0) {
        space_string(name);
        num = atoi(text_get());
        random_activate(g_random_seed);
        pick = rand_range(1, num);
        for (i = 0; i < pick; i++)
            text_get();
        _fstrcat(name, g_text_buf);
        dup = 0;
        do {
            found = 0;
            for (i = 0; found == 0 && g_game.trade_route_count > i; i++) {
                if (_fstrcmp(name, g_routes[i].name) == 0) {
                    found = 1;
                    if (dup == 0) {
                        strcat(name, LIT(" A"));
                        dup = 1;
                    } else
                        name[strlen(name) - 1]++;
                }
            }
        } while (found != 0);
    }
    if (popup_ask(g_popup_game_txt, LIT_AT("TRADENAME", 0x1d8c), name, 31) != 0)
        return;
    ix = g_game.trade_route_count;
    set_dest(ix);
    _fstrcpy(g_cur_route_rec->name, g_popup_input);
    g_cur_route_rec->sea = sea;
    g_cur_route_rec->count = 2;
    set_route(0);
    new_dest(colony);
    set_text_arg_l(0, 2L);
    colony = ask_port(-1, -1, 0, 0);
    if (colony < 0)
        return;
    set_route(1);
    new_dest(colony);
    g_game.trade_route_count++;
    route_edit(ix);
}

void route_delete(void)
{
    int16_t r;
    int16_t i;
    int16_t n;

    r = route_get(0, 0, LIT("TRADEDELETE"));
    if (r < 0)
        return;
    set_dest(r);
    set_name_slot(0, g_cur_route_rec->name);
    if (show_text_dialog(LIT("SUREDELETE")) != 1)
        return;
    for (n = 0; n < g_game.unit_count; n++) {
        if (unit_type_of(n).holds == 0)
            continue;
        i = get_unit_route(n);
        if (i == r) {
            set_unit_route(n, 0);
            set_unit_dest(n, 0);
            if (g_units[n].orders == ORDERS_TRADE_ROUTE)
                g_units[n].orders = ORDERS_NONE;
        } else if (i > r) {
            i--;
            set_unit_route(n, i);
        }
    }
    for (i = r; i < (int16_t)(g_game.trade_route_count - 1); i++)
        g_routes[i] = g_routes[i + 1];
    g_game.trade_route_count--;
}

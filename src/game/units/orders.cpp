/* units/orders.cpp -- carrying out orders: build, fortify, road, load and the rest.
 *
 * From decomp/src/ovl08_404b0. */
#include "port.h"
#include "units/units.h"
#include "colony/colony.h"
#include "data/data.h"
#include "europe/europe.h"
#include "gfx/gfx.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "view/view.h"
#include "colony_names.h" /* opencol: the founding name box's die */
#include "route_notice.h" /* opencol: why a unit leaves its trade route */

void get_colony_name(int16_t nation, char *out)
{
    DOS_LOCAL(char, name, [80]);
    DOS_LOCAL(char, section, [20]);
    int16_t i;

    strcpy(out, LIT("?"));
    switch (nation) {
    case NATION_ENGLAND:
        strcpy(section, LIT("ENGLISH"));
        break;
    case NATION_FRANCE:
        strcpy(section, LIT("FRENCH"));
        break;
    case NATION_SPAIN:
        strcpy(section, LIT("SPANISH"));
        break;
    case NATION_NETHERLANDS:
        strcpy(section, LIT("DUTCH"));
        break;
    }
    if (text_open(LIT_AT("COLONY", 0x1453), section)) {
        text_close();
        return;
    }
    for (i = 0; g_nation_text[nation].colony_names_used >= i; i++) {
        text_get();
        strcpy(name, text_item_get());
        if (name[0] == '@') {
            text_close();
            return;
        }
        if (i == 0 || g_nation_text[nation].colony_names_used == i)
            strcpy(out, name);
    }
    out[23] = 0;
    g_nation_text[nation].colony_names_used++;
    text_close();
}

int16_t buy_this(int16_t kind, int16_t nation, int16_t x, int16_t y)
{
    int16_t r;
    int16_t price;

    r = 0;
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation))
        return r;
    price = village_bribe(kind, nation, x, y);
    if (check_gold(nation) - price >= (int32_t)(price >> 1)) {
        subtract_gold(nation, (int32_t)price);
        g_cur_tribe_rec->count++;
        feature_set(x, y, MAP1_CLAIM_SETTLED, 1);
        r = 1;
    }
    return r;
}

void use_tools(int16_t u)
{
    g_units[u].hold.w.tools -= 20;
    if (g_units[u].hold.w.tools < 20) {
        g_units[u].hold.w.tools = 0;
        g_units[u].type = UNIT_COLONISTS;
        if (g_units[u].spec == JOB_MISSIONARY)
            g_units[u].type = UNIT_MISSIONARIES;
        if (unit_nation(u) < NATION_EUROPEAN_COUNT && nation_is_human(unit_nation(u)))
            popm(LIT("USEDUPTOOLS"), DUDE_SCOUT);
    }
}

void perform_orders_clear(int16_t u)
{
    uint8_t *p1;
    int16_t camp;
    int16_t r;
    int16_t nearest;
    int16_t logs;
    DOS_LOCAL(int16_t, terrain, );
    DOS_LOCAL(int16_t, mode, );
    int16_t lumber;
    int16_t x;
    int16_t level;
    int16_t expert;
    int16_t y;
    int16_t delta;
    DOS_LOCAL(int16_t, owner, );
    int16_t base;
    int16_t room;
    uint8_t *mp;
    int16_t time;

    /* opencol: the rule option pioneers-plant-forest: a pioneer told to plant forest works under
     * these orders too (units/planting.cpp). The original only clears or plows */
    if (rule(RULE_PIONEERS_PLANT_FOREST) && unit_planting(u)) {
        perform_orders_plant(u);
        return;
    }
    x = g_units[u].x;
    y = g_units[u].y;
    r = land_region_at(x, y);
    mp = map_loc(x, y);
    p1 = feature_loc(x, y);
    terrain = terrain_at(x, y);
    owner = unit_nation(u);
    if ((terrain >= TERRAIN_BOREAL_FOREST && terrain < TERRAIN_BOREAL_FOREST_2)
        || (terrain >= TERRAIN_BOREAL_FOREST_2 && terrain < TERRAIN_ARCTIC)) {
        mode = 0;
    } else {
        if ((feature_get(x, y) & MAP1_PLOWED) || terrain == TERRAIN_OCEAN || terrain == TERRAIN_SEA_LANE) {
            g_units[u].orders = ORDERS_NONE;
            return;
        }
        mode = 1;
    }
    end_unit_turn(u);
    g_units[u].counter++;
    time = g_terrain_rows[terrain].work_turns + 2;
    expert = g_units[u].spec == JOB_PIONEER ? 1 : 0;
    if (expert)
        time = time >> 1;
    if (g_units[u].counter >= (uint8_t)time) {
        g_units[u].counter = 0;
        g_units[u].orders = ORDERS_NONE;
        if (g_game.colony_count != 0 && mode == 0) {
            nearest = find_close_colony(x, y, unit_nation(u), -1);
            if (nearest >= 0 && g_nearest_dist <= 3) {
                lumber = g_terrain_rows[terrain].yield[GOODS_LUMBER];
                if (road_at(g_cur_colony_rec->x, g_cur_colony_rec->y))
                    lumber++;
                if (has_building(BUILDING_LUMBER_MILL) == 0)
                    lumber = 1;
                room = get_warehouse() - g_cur_colony_rec->stock[GOODS_LUMBER];
                logs = (lumber * 20) << expert;
                logs = min(room, logs);
                logs = max(logs, 0);
                if (logs != 0 && owner < NATION_EUROPEAN_COUNT && nation_is_human(owner)) {
                    set_text_arg_l(0, logs);
                    set_name_slot(0, g_cur_colony_rec->name);
                    popm(LIT("CLEARCUT"), DUDE_COLONY);
                }
                g_cur_colony_rec->stock[GOODS_LUMBER] += logs;
            }
        }
        if (g_game.turn_nation == g_game.view_nation
            || (g_game.reveal_all != 0
                && (g_game.game_flags & (g_game.turn_nation >= NATION_EUROPEAN_COUNT ? 32768 : 16384))))
            possibly_center(x, y, x, y, 1);
        if (mode == 0)
            *mp = *mp - 8;
        else
            *p1 |= MAP1_PLOWED;
        use_tools(u);
        if (g_game.turn_nation == g_game.view_nation
            || (g_game.reveal_all != 0
                && (g_game.game_flags & (g_game.turn_nation >= NATION_EUROPEAN_COUNT ? 32768 : 16384))))
            DrawMapRegion(x - 1, y - 1, 3, 3, 1);
        if (mode == 0) {
            camp = find_close_village(x, y, -1, r);
            if (camp >= 0) {
                if (!(feature_get(x, y) & MAP1_CLAIM_SETTLED)) {
                    if (is_colony(x, y) < 0) {
                        level = tribe_radius(g_cur_tribe);
                        if (g_nearest_dist <= level) {
                            if (has_father(owner, FATHER_PETER_MINUIT) == 0) {
                                if (buy_this(camp, owner, x, y) == 0) {
                                    base = (g_game.turn_nation < NATION_EUROPEAN_COUNT
                                                    && nation_is_human(g_game.turn_nation)
                                                ? g_game.difficulty
                                                : 0)
                                        + 5;
                                    delta = base;
                                    if (g_nearest_dist <= 2)
                                        delta += base;
                                    if (g_nearest_dist <= 1)
                                        delta += base;
                                    piss_off(g_cur_tribe, owner, delta, 2);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

void perform_orders_road(int16_t u)
{
    int16_t camp;
    int16_t region;
    int16_t terrain;
    int16_t x;
    int16_t level;
    int16_t y;
    int16_t delta;
    uint8_t *tptr;
    int16_t owner;
    int16_t base;
    int16_t need;

    x = g_units[u].x;
    y = g_units[u].y;
    region = land_region_at(x, y);
    tptr = feature_loc(x, y);
    terrain = terrain_at(x, y);
    owner = unit_nation(u);
    if (!(*tptr & (MAP1_SETTLEMENT | MAP1_ROAD))) {
        end_unit_turn(u);
        g_units[u].counter++;
        need = g_terrain_rows[terrain].work_turns;
        if (g_units[u].spec == JOB_PIONEER)
            need = need >> 1;
        if (g_units[u].counter >= (uint8_t)need) {
            g_units[u].counter = 0;
            g_units[u].orders = ORDERS_NONE;
            if (g_game.colony_count != 0) {
                find_close_colony(x, y, -1, -1);
                if (unit_nation(u) == g_cur_colony_rec->nation)
                    g_cur_colony_rec->bonus_hammers += 10;
            }
            if (g_game.turn_nation == g_game.view_nation
                || (g_game.reveal_all != 0
                    && (g_game.game_flags & (g_game.turn_nation >= NATION_EUROPEAN_COUNT ? 32768 : 16384))
                        != 0))
                possibly_center(x, y, x, y, 1);
            *tptr |= MAP1_ROAD;
            use_tools(u);
            if (g_game.turn_nation == g_game.view_nation
                || (g_game.reveal_all != 0
                    && (g_game.game_flags & (g_game.turn_nation >= NATION_EUROPEAN_COUNT ? 32768 : 16384))
                        != 0))
                DrawMapRegion(x - 1, y - 1, 3, 3, 1);
            camp = find_close_village(x, y, -1, region);
            if (camp >= 0 && !((uint8_t)feature_get(x, y) & MAP1_CLAIM_SETTLED) && is_colony(x, y) < 0) {
                level = tribe_radius(g_cur_tribe);
                if (g_nearest_dist <= level && buy_this(camp, owner, x, y) == 0
                    && has_father(owner, FATHER_PETER_MINUIT) == 0) {
                    base = (g_game.turn_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_game.turn_nation)
                                ? g_game.difficulty
                                : 0)
                        + 3;
                    delta = base;
                    if (g_nearest_dist <= 2)
                        delta += base;
                    if (g_nearest_dist <= 1)
                        delta += base;
                    piss_off(g_cur_tribe, owner, delta, 1);
                }
            }
        }
    } else {
        g_units[u].orders = ORDERS_NONE;
    }
}

void perform_orders_build(int16_t u)
{
    DOS_LOCAL(char, name, [0x50]);
    int16_t cid;
    int16_t x;
    int16_t y;

    x = g_units[u].x;
    y = g_units[u].y;
    map_loc(x, y);
    terrain_at(x, y);
    g_units[u].counter = 0;
    g_units[u].orders = ORDERS_NONE;
    if (g_game.turn_nation == g_game.view_nation
        || (g_game.reveal_all != 0
            && (g_game.game_flags & (g_game.turn_nation >= NATION_EUROPEAN_COUNT ? 32768 : 16384)) != 0))
        possibly_center(x, y, x, y, 1);
    if (colony_name_die_shown()) /* opencol: random names, the human's counted when taken (colony_names.h) */
        colony_name_pick(g_game.turn_nation,
                         g_game.turn_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_game.turn_nation),
                         name);
    else
        get_colony_name(g_game.turn_nation, name);
    if (g_game.turn_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_game.turn_nation)) {
        g_popup_dude = DUDE_COLONY;
        colony_name_die_begin(g_game.turn_nation); /* opencol: the box's die */
        if (DECIDE(Ask(Q_COLONY_NAME).nation(g_game.turn_nation).unit(u),
                   popup_ask(g_popup_game_txt, LIT("COLONY"), name, 23))
            != 0) {
            colony_name_die_end();
            return;
        }
        colony_name_die_end();
        g_popup_dude = -1;
    }
    end_unit_turn(u);
    g_nations[g_game.turn_nation].founded = g_game.turn_counter;
    cid = create_colony(g_game.turn_nation, x, y, u);
    if (cid < 0)
        return;
    if (g_game.turn_nation >= NATION_EUROPEAN_COUNT || !nation_is_human(g_game.turn_nation))
        strcpy(g_cur_colony_rec->name, name);
    set_building(BUILDING_FUR_TRADERS_HOUSE, 1);
    set_building(BUILDING_TOBACCONISTS_HOUSE, 1);
    set_building(BUILDING_WEAVERS_HOUSE, 1);
    set_building(BUILDING_RUM_DISTILLERS_HOUSE, 1);
    set_building(BUILDING_BLACKSMITHS_HOUSE, 1);
    if (g_game.turn_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_game.turn_nation)) {
        strcpy(g_cur_colony_rec->name, g_popup_input);
        if (colony_name_die_shown()) /* opencol: the suggestion counted when taken */
            colony_name_founded(g_game.turn_nation, g_popup_input);
    }
    if (g_game.turn_nation == g_game.view_nation
        || (g_game.reveal_all != 0
            && (g_game.game_flags & (g_game.turn_nation >= NATION_EUROPEAN_COUNT ? 32768 : 16384)) != 0))
        DrawMap(1);
    if (g_game.turn_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_game.turn_nation)) {
        sound_play(SOUND_HAMMERS);
        woodcut(WOODCUT_BUILDING_A_COLONY);
        g_colony_mode = CMODE_GOODS;
        g_colony_c24 = 0;
        colony_show(cid);
    }
}

void perform_orders_move_to(int16_t u)
{
    DOS_LOCAL(int16_t, dir, );
    int16_t unit_count;
    /* opencol: a human's unit that leaves its route says why (route_notice.h) */
    bool on_route = g_units[u].orders == ORDERS_TRADE_ROUTE;
    int16_t units_before = g_game.unit_count;

    route_notice_begin();
    if (g_units[u].orders == 12)
        g_moving_nation = -1;
    else
        g_moving_nation = unit_nation(u);
    dir = move_to(u);
    if (dir >= 0 && dir < 8) {
        unit_count = g_game.unit_count;
        if (unit_nation(u) < NATION_EUROPEAN_COUNT && nation_is_human(unit_nation(u))) {
            if (execute_move_unit(g_dir_dx[dir], g_dir_dy[dir]) != 0) {
                route_notice_reason(ROUTE_STOP_BLOCKED); /* opencol: the step refused */
                g_units[u].orders = ORDERS_NONE;
            }
        } else {
            move_unit(u, g_units[u].x + g_dir_dx[dir], g_units[u].y + g_dir_dy[dir]);
        }
        if (unit_count == g_game.unit_count /* the unit is not gone */
            && g_units[u].x == g_units[u].dest_x && g_units[u].y == g_units[u].dest_y) {
            if (terrain_at(g_units[u].x, g_units[u].y) == TERRAIN_SEA_LANE && g_units[u].orders != 12
                && ((g_game.turn_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_game.turn_nation))
                    || g_units[u].mission == AIM_TO_EUROPE)
                && (!independence_bars_europe(unit_nation(u)) /* opencol: the flag alone in the original */
                    || (g_game.turn_nation == g_game.mother_country_idx
                        && g_units[u].type == UNIT_MAN_O_WAR))) {
                g_game.selected_unit = u;
                send_unit_to_europe();
                if (unit_nation(u) == ((uint8_t)g_game.view_nation))
                    tell_unit_to_europe(g_game.selected_unit);
            }
            if (g_units[u].type == UNIT_PIONEERS) {
                g_units[u].hold.w.work_turns = 0;
                g_units[u].hold.w.work_dir = 0xff;
            }
            if (g_units[u].orders == ORDERS_MISSION)
                end_unit_turn(u);
            if (g_units[u].orders != ORDERS_TRADE_ROUTE && g_units[u].orders != 12)
                g_units[u].orders = ORDERS_NONE;
        }
    } else {
        if (dir != 8 || g_units[u].orders != ORDERS_TRADE_ROUTE)
            g_units[u].orders = ORDERS_NONE;
    }
    g_moving_nation = -1;
    if (on_route && g_game.unit_count == units_before && g_units[u].orders == ORDERS_NONE)
        route_notice_left(u); /* opencol */
}

int16_t ocean_tile_yield(int16_t x, int16_t y)
{
    int16_t tile;
    int16_t n;

    n = 0;
    tile = terrain_at(x, y);
    if (tile != TERRAIN_OCEAN) {
        if (tile != TERRAIN_SEA_LANE)
            return n;
    }
    n++;
    if (tile == TERRAIN_SEA_LANE)
        return n;
    n++;
    if (resource_at(x, y) == -1)
        return n;
    n += 3;
    return n;
}

void perform_orders_fortify(int16_t u)
{
    DOS_LOCAL(int16_t, dummy, [9]);
    (void)dummy; /* unused: its slot on the DOS stack places the ones after it */

    g_units[u].orders = ORDERS_FORTIFIED;
    end_unit_turn(u);
}

int16_t in_port(int16_t u, int16_t colony)
{
    int16_t r;

    r = 0;
    if (colony == 999) {
        if ((uint8_t)(unit_nation(u) - g_units[u].x) == 20)
            r = 1;
    } else if (g_units[u].x == g_colonies[colony].x && g_units[u].y == g_colonies[colony].y)
        r = 1;
    return r;
}

void perform_orders_route(int16_t u, int16_t at_stop)
{
    int16_t dest;
    int16_t differ;
    int16_t site;
    int16_t at;
    DOS_LOCAL(uint8_t, idx, [16]);
    int16_t orders;
    int16_t good;
    int16_t i;
    DOS_LOCAL(int16_t, loaded, );
    DOS_LOCAL(int16_t, score, [16]);

    if (g_units[u].orders != ORDERS_TRADE_ROUTE) {
        g_units[u].orders = ORDERS_NONE;
        return;
    }
    set_dest(get_unit_route(u));
    dest = get_unit_dest(u);
    set_route(dest);
    site = g_cur_route_stop->colony;
    if (in_port(u, site) == 0) {
        at = at_stop;
        if (on_map(g_units[u].x, g_units[u].y))
            at |= is_city(g_units[u].x, g_units[u].y) >= 0 ? 1 : 0;
        else
            at |= in_port(u, 999);
        if (at) {
            if (site == 999)
                set_course_for_europe(u);
            else {
                set_colony(site);
                g_units[u].dest_x = g_cur_colony_rec->x;
                g_units[u].dest_y = g_cur_colony_rec->y;
            }
        }
        if (in_port(u, 999))
            set_course_for_new_world(u);
        else
            perform_orders_move_to(u);
        return;
    }
    if (site == 999) {
        set_europe(unit_nation(u));
        end_unit_turn(u);
    } else
        set_colony(site);
    orders = get_num_orders(0);
    for (i = 0; i < orders; i++) {
        good = get_order(i);
        /* opencol: the boycott holds only in Europe; at a colony stop the goods unload, as by hand
         * (U). The original skipped a boycotted good at every stop, so a route carried it forever:
         * a 1994 bug, fixed always, not a rule option. Not the patch 0x4121A 75 DA -> 90 90, which
         * drops the test at Europe stops too and sells the boycotted good there */
        if (site == 999) {
            if (boycott(good) == 0)
                while (find_cargo(u, good) >= 0)
                    attempt_cargo_to_europe(u, good, 0);
        } else if (rule(RULE_TRADEROUTE_UNLOAD_CAP)) {
            /* opencol: an unload that keeps goods aboard (the warehouse full) ends this good; the
             * original's loop never ends once a hold stays */
            while (find_cargo(u, good) >= 0)
                if (attempt_cargo_to_colony(u, good, 0) != 0)
                    break;
        } else
            while (find_cargo(u, good) >= 0)
                attempt_cargo_to_colony(u, good, 0);
    }
    if (site == 999) {
        orders = get_num_orders(1);
        for (i = 0; i < orders; i++) {
            good = get_order(i + 6);
            attempt_cargo_from_europe(u, good, 1, 0);
        }
    } else {
        loaded = 1;
        while (unit_type_of(u).holds - g_units[u].cargo_count && loaded) {
            memset(score, 0, 32);
            for (i = 0; i < 16; i++)
                idx[i] = (uint8_t)i;
            orders = get_num_orders(1);
            for (i = 0; i < orders; i++) {
                good = get_order(i + 6);
                score[good] = g_goods_value[unit_nation(u)][good] * g_cur_colony_rec->stock[good];
            }
            sort_16x16(16, (char *)(idx), (uint16_t *)(score));
            loaded = 0;
            if (score[15] != 0) {
                good = idx[15];
                loaded = !attempt_cargo_to_ship(u, good, 1, 0);
            }
        }
    }
    dest = ((int16_t)(dest + 1)) % g_cur_route_rec->count;
    set_unit_dest(u, dest);
    differ = 0;
    for (i = 1; g_cur_route_rec->count > i; i++)
        if (g_cur_route_rec->stops[i].colony != g_cur_route_rec->stops[0].colony)
            differ = 1;
    if (!differ) {
        set_name_slot(0, g_cur_route_rec->name);
        popm(LIT("ROUTELOOP"), DUDE_NAVAL);
        end_unit_turn(u);
    }
}

int16_t perform_orders_unload(int16_t u, int16_t in_europe)
{
    DOS_LOCAL(uint8_t, ix, [6]);
    int16_t r;
    int16_t lim;
    int16_t amount;
    int16_t w;
    int16_t least;
    int16_t i;
    int16_t cnt;
    DOS_LOCAL(int16_t, score, [6]);
    DOS_LOCAL(int16_t, goods, );

    r = 1;
    least = -1;
    cnt = g_units[u].cargo_count;
    if (cnt < 1) {
        viceroy_do_message(22, 3);
        return r;
    }
    for (i = 0; i < cnt; i++) {
        ix[i] = (uint8_t)i;
        goods = get_cargo(u, i);
        amount = get_cargo_amount(u, i);
        w = g_goods_value[unit_nation(u)][goods] << 4;
        if (goods == GOODS_MUSKETS)
            w = 0;
        if (goods == GOODS_TOOLS)
            w = 0;
        if (goods == GOODS_HORSES)
            w = 1;
        score[i] = w * amount;
    }
    sort_16x16(cnt, (char *)(ix), (uint16_t *)(score));
    least = ix[0];
    if (least < 0) {
        viceroy_do_message(20, 3);
        return r;
    }
    goods = get_cargo(u, least);
    amount = get_cargo_amount(u, least);
    if (in_europe == 0) {
        lim = get_warehouse();
        if ((int16_t)(g_cur_colony_rec->stock[goods] + amount) > lim && goods != GOODS_FOOD) {
            set_name_slot(0, g_cur_colony_rec->name);
            popup_say(1, g_goods_name_word[goods]);
            set_text_arg_l(0, g_cur_colony_rec->stock[goods]);
            set_text_arg_l(1, lim);
            set_text_arg_l(2, amount);
            if (DECIDE(Ask(Q_UNLOAD_PAST_WAREHOUSE)
                           .nation(unit_nation(u))
                           .unit(u)
                           .colony(g_cur_colony_idx)
                           .goods(goods)
                           .amount(amount),
                       popm(LIT("WAREHOUSEFULL"), DUDE_COLONY))
                != 2)
                return r;
        }
    }
    if (in_europe != 0) {
        if (boycott(goods) != 0) {
            if (free_boycott(goods) == 0)
                return r;
        }
        attempt_cargo_to_europe(u, goods, 0);
    } else {
        goods = unload_cargo(u, least);
        g_cur_colony_rec->stock[goods] += g_cargo_amount;
        CancelMessage(1);
        viceroy_message(MISC_UNLOADING);
        AddNumberToMessage(g_cargo_amount);
        AddToMessage(g_goods_name_word[goods]);
        viceroy_message(MISC_IN);
        AddStringToMessage(g_cur_colony_rec->name);
        viceroy_activate_message(1, 120L);
    }
    r = 0;
    return r;
}

int16_t perform_orders_load(int16_t u)
{
    DOS_LOCAL(uint8_t, ix, [16]);
    int16_t r;
    int16_t amount;
    int16_t w;
    DOS_LOCAL(int16_t, i, );
    int16_t want;
    int16_t space;
    DOS_LOCAL(int16_t, score, [16]);
    int16_t goods;

    r = 1;
    want = -1;
    space = unit_type_of(u).holds - g_units[u].cargo_count;
    if (space < 1) {
        viceroy_do_message(21, 3);
        return r;
    }
    for (i = 0; i < 16; i++) {
        ix[i] = (uint8_t)i;
        w = g_goods_value[unit_nation(u)][i] << 4;
        if (i == GOODS_MUSKETS)
            w = 1;
        if (i == GOODS_TOOLS)
            w = 1;
        if (i == GOODS_HORSES && g_cur_colony_rec->stock[i] < 102)
            w = 0;
        score[i] = min(g_cur_colony_rec->stock[i], 100) * w;
    }
    sort_16x16(16, (char *)(ix), (uint16_t *)(score));
    for (i = 15; want < 0 && i >= 0; i--) {
        goods = ix[i];
        if (g_cur_colony_rec->stock[goods] > 0)
            want = goods;
    }
    if (want < 0) {
        viceroy_do_message(20, 3);
        return r;
    }
    goods = want;
    amount = min(g_cur_colony_rec->stock[goods], 100);
    g_cur_colony_rec->stock[goods] -= amount;
    stow_cargo(u, goods, amount);
    CancelMessage(1);
    viceroy_message(MISC_LOADING);
    AddNumberToMessage(amount);
    AddToMessage(g_goods_name_word[goods]);
    viceroy_message(MISC_ONTO);
    AddToMessage(unit_type_of(u).name);
    viceroy_activate_message(1, 120L);
    r = 0;
    return r;
}

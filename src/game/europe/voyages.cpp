/* europe/voyages.cpp -- sailing between the New World and Europe.
 *
 * From decomp/src/ovl08_41832. */
#include "port.h"
#include "europe/europe.h"
#include "lib/lib.h"
#include "map/map.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"
#include "map_layers.h" /* opencol: a map's start squares */

int16_t get_voyage_delay(int16_t u, int16_t tile_x, int16_t unused1)
{
    int16_t nation;
    int16_t r7;
    int16_t roll;
    int16_t score;

    random_activate(g_random_seed);
    roll = rand_range(1, 100);
    nation = unit_nation(u);
    if (roll < 90 || g_nation_ship_count[nation] < 3 || has_father(nation, FATHER_FERDINAND_MAGELLAN) != 0)
        r7 = 1;
    else
        r7 = 2;
    score = 0;
    if (tile_x <= 2) {
        score = rand_range(0, 1) + 3;
        if (has_father(nation, FATHER_FERDINAND_MAGELLAN) != 0)
            score--;
        if (g_units[u].type == UNIT_PRIVATEER)
            score -= 2;
        if (g_units[u].type == UNIT_GALLEON)
            score--;
        if (g_units[u].type == UNIT_CARAVEL)
            score++;
        if (nation >= NATION_EUROPEAN_COUNT || !nation_is_human(nation))
            score -= 2;
        score = score > 0 ? score : 0;
    }
    return r7;
}

void send_unit_to_europe(void)
{
    int16_t r6;
    int16_t x;
    int16_t u4;
    int16_t y;

    x = g_units[g_game.selected_unit].x;
    y = g_units[g_game.selected_unit].y;
    g_nations[unit_nation(g_game.selected_unit)].start_x = (uint8_t)x;
    g_nations[unit_nation(g_game.selected_unit)].start_y = (uint8_t)y;
    stack_units(g_game.selected_unit);
    r6 = get_voyage_delay(g_game.selected_unit, x, y);
    for (u4 = top_unit(g_game.selected_unit); u4 >= 0; u4 = next_unit(u4)) {
        if (g_game.selected_unit == u4) {
            if (g_units[u4].orders != ORDERS_TRADE_ROUTE)
                g_units[u4].orders = ORDERS_NONE;
        } else
            g_units[u4].orders = ORDERS_SENTRY;
        g_units[u4].dest_x = (uint8_t)x;
        g_units[u4].dest_y = (uint8_t)y;
        g_units[u4].counter = (char)r6;
    }
    unspot_stack(g_game.selected_unit);
    relocate_stacked_units(g_game.selected_unit, g_game.turn_nation - 12, g_game.turn_nation - 12);
    possibly_spot_stack(g_game.selected_unit);
    DrawMapRegion(x, y, 1, 1, 1);
}

void set_course_for_europe(int16_t u)
{
    DOS_LOCAL(int16_t, x0, );
    DOS_LOCAL(int16_t, y0, );
    int16_t r;
    int16_t fx;
    int16_t nation;
    int16_t found;
    int16_t y6;
    int16_t x7;
    DOS_LOCAL(int16_t, n1, );
    int16_t fy;

    found = 0;
    x0 = g_units[u].x;
    y0 = g_units[u].y;
    nation = unit_nation(u);
    for (r = 1; found == 0 && g_map_size.w > r; r++) {
        for (x7 = x0 - r; found == 0 && (int16_t)(x0 + r) > x7; x7++) {
            for (y6 = y0 - r; found == 0 && (int16_t)(y0 + r) >= y6; y6 += (int16_t)(r * 2)) {
                if (terrain_at(x7, y6) == TERRAIN_SEA_LANE) {
                    n1 = is_unit(x7, y6);
                    if (n1 >= 0 && n1 != nation)
                        ;
                    else {
                        found = 1;
                        fx = x7;
                        fy = y6;
                    }
                }
            }
        }
        x7 = x0 + r;
        for (y6 = y0 - r; found == 0 && (int16_t)(y0 + r) >= y6; y6++) {
            if (terrain_at(x7, y6) == TERRAIN_SEA_LANE) {
                n1 = is_unit(x7, y6);
                if (n1 >= 0 && n1 != nation)
                    ;
                else {
                    found = 1;
                    fx = x7;
                    fy = y6;
                }
            }
        }
        x7 = x0 - r;
        for (y6 = y0 - r; found == 0 && (int16_t)(y0 + r) >= y6; y6++) {
            if (terrain_at(x7, y6) == TERRAIN_SEA_LANE) {
                n1 = is_unit(x7, y6);
                if (n1 >= 0 && n1 != nation)
                    ;
                else {
                    found = 1;
                    fx = x7;
                    fy = y6;
                }
            }
        }
    }
    if (found != 0) {
        g_nation_ships_in_transit[unit_nation(u)]++;
        if (g_units[u].orders != ORDERS_TRADE_ROUTE)
            g_units[u].orders = unit_nation(u) < 4 && nation_is_human(unit_nation(u)) ? 3 : 11;
        g_units[u].dest_x = fx;
        g_units[u].dest_y = fy;
        g_units[u].mission = AIM_TO_EUROPE;
    }
}

void set_course_for_new_world(int16_t unit)
{
    int16_t u;
    int16_t turns;

    stack_ship(unit);
    turns = get_voyage_delay(unit, g_units[unit].dest_x, g_units[unit].dest_y);
    for (u = top_unit(unit); u >= 0; u = next_unit(u)) {
        if (!unit_is_ship(u))
            g_europe_land_units[unit_nation(u)]--;
        g_units[u].counter = turns;
    }
    relocate_stacked_units(unit, unit_nation(unit) - 0x18, unit_nation(unit) - 0x18);
}

void transit_class(int16_t from, int16_t to)
{
    int16_t u;
    int16_t next;

    u = top_unit_in_square(from + g_game.turn_nation, from + g_game.turn_nation);
    while (u >= 0) {
        next = next_unit(u);
        if (g_units[u].counter > 0)
            g_units[u].counter--;
        if (g_units[u].counter == 0) {
            relocate_unit(u, g_game.turn_nation + to, g_game.turn_nation + to);
            move_to_bottom(u);
        }
        u = next;
    }
}

int16_t square_ok(int16_t u, int16_t x, int16_t y)
{
    int16_t n;
    int16_t ok5;

    ok5 = 0;
    if (on_map(x, y) == 0)
        return ok5;
    if (terrain_at(x, y) != TERRAIN_SEA_LANE)
        return ok5;
    n = is_unit(x, y);
    if (n >= 0 && unit_nation(u) != n)
        return ok5;
    ok5 = 1;
    return ok5;
}

/* opencol: a ship bound for its nation's start square on a map that places one (map_layers.h)
 * lands there, on whatever water it is, unless another nation's unit stands on it; the
 * original's ships land on the high seas nearest their destination (square_ok) */
/* A square a map's own start can be (the map editor places them by it too: map_api.h): on the
 * map, at sea. */
int16_t exact_start_square(int16_t x, int16_t y)
{
    return on_map(x, y) && terrain_is_ocean(x, y);
}

static int16_t exact_start(int16_t u, int16_t x, int16_t y)
{
    int16_t sx, sy, there;

    if (!map_layer_start((int16_t)unit_nation(u), &sx, &sy) || sx != x || sy != y)
        return 0;
    if (!exact_start_square(x, y))
        return 0;
    there = is_unit(x, y);
    return there < 0 || there == (int16_t)unit_nation(u);
}

void stack_to_board(int16_t u)
{
    int16_t x;
    int16_t i;
    int16_t r7;
    DOS_LOCAL(int16_t, y0, );
    DOS_LOCAL(int16_t, x01, );
    int16_t jo;
    int16_t y;
    int16_t found;
    int16_t fx;
    int16_t fy;

    r7 = found = 0;
    fx = x01 = g_units[u].dest_x;
    fy = y0 = g_units[u].dest_y;
    if (exact_start(u, fx, fy)) /* opencol: the map's start square, as it is (map_layers.h) */
        found = 1;
    if (!found)
        do {
            for (x = x01 - r7; found == 0 && (int16_t)(x01 + r7) >= x; x++) {
                for (i = -1; i <= 1; i += 2) {
                    y = (i != 0 ? (i >= 0 ? r7 : (int16_t)(~r7 + 1)) : 0) + y0;
                    if (square_ok(u, x, y) != 0) {
                        found = 1;
                        fx = x;
                        fy = y;
                    }
                }
            }
            for (y = y0 - r7; found == 0 && (int16_t)(y0 + r7) >= y; y++) {
                for (jo = -1; jo <= 1; jo += 2) {
                    x = (jo != 0 ? (jo >= 0 ? r7 : (int16_t)(~r7 + 1)) : 0) + x01;
                    if (square_ok(u, x, y) != 0) {
                        found = 1;
                        fx = x;
                        fy = y;
                    }
                }
            }
            r7++;
        } while (found == 0 && max(g_map_size.h, g_map_size.w) > r7);
    if (found == 0)
        kill_stack(top_unit_in_square(fx, fy));
    unspot_stack(u);
    relocate_stacked_units(u, fx, fy);
    possibly_spot_stack(u);
    explore_square(u);
    if (unit_nation(u) == ((uint8_t)g_game.view_nation)) {
        if (possibly_center(fx, fy, fx, fy, 0) == 0)
            DrawMapRegion(fx - 3, fy - 3, 7, 7, 1);
        tell_unit_from_europe(u);
    }
}

void arrivals_to_mapboard(void)
{
    int16_t again;
    int16_t u;

    again = 1;
    do {
        if (again)
            u = top_unit_in_square(g_game.turn_nation - 32, g_game.turn_nation - 32);
        if (u >= 0) {
            if (unit_is_ship(u)) {
                stack_ship(u);
                stack_to_board(u);
                again = 1;
            } else {
                u = next_unit(u);
                again = 0;
            }
        }
    } while (u >= 0);
}

void process_off_board_ships(void)
{
    uint16_t amt;
    int16_t u7;
    int16_t flag;
    int32_t cut;
    DOS_LOCAL(int16_t, found, );
    int16_t next;

    found = -1;
    flag = 0;
    transit_class(-28, -32);
    transit_class(-24, -28);
    for (u7 = top_unit_in_square(g_game.turn_nation - 16, g_game.turn_nation - 16); u7 >= 0;
         u7 = next_unit(u7)) {
        if (unit_is_ship(u7) && found < 0 && g_game.turn_nation == g_game.view_nation) {
            tell_unit_in_europe(u7);
            if (g_units[u7].orders != ORDERS_TRADE_ROUTE) {
                found = u7;
                if (g_units[u7].cargo_count != 0)
                    flag = 1;
            }
        }
    }
    transit_class(-16, -20);
    transit_class(-12, -16);
    for (u7 = top_unit_in_square(g_game.turn_nation - 20, g_game.turn_nation - 20); u7 >= 0; u7 = next) {
        next = next_unit(u7);
        if (g_units[u7].type == UNIT_TREASURE_TRAIN) {
            amt = (uint8_t)g_units[u7].spec * 100;
            set_text_arg_l(0, (int32_t)amt);
            cut = (int32_t)amt
                * (int32_t)(g_nations[g_game.turn_nation].tax > 50 ? 50 : g_nations[g_game.turn_nation].tax)
                / 100;
            set_text_arg_l(
                1,
                (int32_t)(g_nations[g_game.turn_nation].tax > 50 ? 50 : g_nations[g_game.turn_nation].tax));
            amt -= (uint16_t)cut;
            set_text_arg_l(2, (int32_t)amt);
            popup_say(0, get_adjective(unit_nation(u7)));
            popup_say(1, g_nation_name_word[unit_nation(u7)]);
            g_nations[g_game.turn_nation].gold += (int32_t)amt;
            g_nations[g_game.turn_nation].net_take += (int32_t)amt;
            g_nations[g_game.turn_nation].royal_gold += cut;
            force_music(SOUND_MUSIC_FIDDLERS_DANCE);
            popm(LIT("LOOTCASH"), DUDE_TRADE);
            delete_unit(u7);
            if (next > u7)
                next--;
            if (found > u7)
                found--;
        }
    }
    if (found >= 0 && g_game.turn_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_game.turn_nation)) {
        if (flag != 0)
            woodcut(WOODCUT_CARGO_FROM_THE_NEW_WORLD);
        g_show_europe = 1;
        g_europe_arrival_unit = found;
    }
    arrivals_to_mapboard();
}

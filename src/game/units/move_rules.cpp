/* units/move_rules.cpp -- whether a move is legal, and carrying it out.
 *
 * From decomp/src/ovl07_3f946. */
#include "port.h"
#include "units/units.h"
#include "europe/europe.h"
#include "map/map.h"
#include "politics/politics.h"
#include "ui/ui.h"
#include "view/view.h"

int16_t cargo_check(int16_t u, int16_t need, int16_t last_ship)
{
    DOS_LOCAL(int16_t, k, );
    int16_t left;
    DOS_LOCAL(uint8_t, room, [0x40]);
    /* a ship's room per ship on the square: the original's 64 places, then the port's for more
     * ships than the original's units could put on one square */
    static uint8_t room_more[UnitTable::MAX];
    auto room_at = [&](int16_t i) -> uint8_t & {
        if (i < 0x40)
            return room[i];
        classic_check("more than 64 ships on a square");
        return room_more[i - 0x40];
    };
    int16_t who;
    int16_t n;
    int16_t bulk;
    int16_t best;
    int16_t empty;

    best = 0;
    n = 0;
    if (last_ship != 0)
        move_to_bottom(u);
    for (who = top_unit(u); who >= 0; who = next_unit(who)) {
        if (unit_is_ship(who)) {
            empty = unit_type_of(who).holds - g_units[who].cargo_count;
            room_at(n) = empty;
            n++;
        }
    }
    for (who = top_unit(u); who >= 0; who = next_unit(who)) {
        if (!unit_is_ship(who)) {
            bulk = unit_type_of(who).size;
            if (bulk < 99) {
                left = 1;
                for (k = 0; left != 0 && k < n; k++) {
                    if (room_at(k) >= (uint8_t)bulk) {
                        room_at(k) -= (uint8_t)bulk;
                        left = 0;
                    }
                }
                if (left != 0)
                    return best;
            }
        }
    }
    if (n == 0)
        return best;
    if (last_ship != 0) {
        if (room_at(n - 1) >= (uint8_t)need)
            best = room_at(n - 1);
    } else {
        for (k = 0; best == 0 && k < n; k++)
            if (room_at(k) >= (uint8_t)need)
                best = room_at(k);
    }
    return best;
}

/* move_is_legal's rules, with the unit's stack gathered on its square (fx, uy): returns 1 when
 * the unit may move to x, y; else 0, some refusals with their g_move_reason. */
static int16_t move_is_legal_rules(int16_t u, int16_t x, int16_t y, int16_t sq, int16_t &dst_t,
                                   int16_t &terr_src, int16_t &occ, int16_t &nat_dst, int16_t &fx, int16_t uy)
{
    int16_t top;
    int16_t target;
    int16_t self;
    int16_t holder;

    if (dst_t == TERRAIN_OCEAN || dst_t == TERRAIN_SEA_LANE) {
        if (!unit_is_ship(u)) {
            top = top_unit_in_square(x, y);
            if (top < 0)
                return 0;
            if (unit_nation(top) != unit_nation(u))
                return 0;
            if (!cargo_check(top, unit_type_of(u).size, 0))
                return 0;
        }
    }
    if (dst_t != TERRAIN_OCEAN && dst_t != TERRAIN_SEA_LANE) {
        if (unit_is_ship(u)) {
            /* a ship goes ashore only into a city */
            if (!(unit_nation(u) == nat_dst || nat_dst >= NATION_EUROPEAN_COUNT
                  || (nat_dst >= 0 && nat_dst < NATION_EUROPEAN_COUNT))) {
                if (occ >= 0 && unit_nation(u) != occ)
                    return 0;
                if (terr_src == TERRAIN_OCEAN || terr_src == TERRAIN_SEA_LANE || is_colony(fx, uy) >= 0) {
                    target = -1;
                    self = u;
                    for (u = top_unit(u); target < 0 && u >= 0; u = next_unit(u)) {
                        if (unit_type_of(u).size < 99 && move_rate(u) > g_units[u].moves_used)
                            target = u;
                    }
                    u = self;
                    if (target >= 0) {
                        g_move_reason_unit = target;
                        if (sq & MAP0_RIVER)
                            g_move_reason = MOVE_REASON_LANDFALL_RIVER;
                        else
                            g_move_reason = MOVE_REASON_LANDFALL;
                    }
                }
                return 0;
            }
        } else {
            if ((terr_src == TERRAIN_OCEAN || terr_src == TERRAIN_SEA_LANE) && occ >= 0
                && unit_nation(u) != occ) {
                g_move_reason = 9;
                return 0;
            }
        }
    }
    if (unit_is_ship(u)) {
        if (dst_t == TERRAIN_OCEAN || dst_t == TERRAIN_SEA_LANE) {
            if (continent_at(x, y) != 1) {
                g_move_reason = MOVE_REASON_SHIP_LAKE;
                return 0;
            }
            holder = is_unit(x, y);
            if (holder >= 0 && unit_nation(u) != holder
                && (g_units[u].type < UNIT_PRIVATEER || g_units[u].type > UNIT_MAN_O_WAR)) {
                g_move_reason = MOVE_REASON_SHIP_COMBAT;
                return 0;
            }
        }
        if (dst_t == TERRAIN_SEA_LANE && terr_src == TERRAIN_SEA_LANE && fx < x
            && g_units[u].orders != ORDERS_GOTO && g_units[u].orders != ORDERS_TRADE_ROUTE) {
            g_move_reason = MOVE_REASON_HIGH_SEAS;
            return 0;
        }
    }
    return 1;
}

int16_t move_is_legal(int16_t u, int16_t x, int16_t y)
{
    DOS_LOCAL(int16_t, terr_src, );
    int16_t sq;
    DOS_LOCAL(int16_t, occ, );
    int16_t map_src;
    int16_t legal;
    DOS_LOCAL(int16_t, nat_dst, );
    int16_t uy;
    DOS_LOCAL(int16_t, dst_t, );
    DOS_LOCAL(int16_t, fx, );

    legal = 0;
    g_move_reason = 0;
    if (y < 1)
        return legal;
    if ((int16_t)(g_map_size.h - 1) <= y)
        return legal;
    if ((int16_t)(g_map_size.w - 1) <= x || x < 1) {
        if (unit_is_ship(u))
            g_move_reason = MOVE_REASON_MAP_EDGE;
        return legal;
    }
    fx = g_units[u].x;
    uy = g_units[u].y;
    nat_dst = is_city(x, y);
    occ = is_anything(x, y);
    stack_units(u);
    sq = map_get(x, y);
    map_src = map_get(fx, uy);
    dst_t = (uint8_t)(sq & MAP0_TERRAIN_MASK);
    terr_src = (uint8_t)(map_src & MAP0_TERRAIN_MASK);
    legal = move_is_legal_rules(u, x, y, sq, dst_t, terr_src, occ, nat_dst, fx, uy);
    relocate_stacked_units(u, fx, uy);
    return legal;
}

int16_t execute_move_unit(int16_t dx, int16_t dy)
{
    int16_t r;
    int16_t u;
    int16_t x;
    int16_t y;
    int16_t reply;
    DOS_LOCAL(int16_t, tx, );
    DOS_LOCAL(int16_t, ty, );
    int16_t land;

    r = 1;
    tx = g_units[g_game.selected_unit].x + dx;
    ty = g_units[g_game.selected_unit].y + dy;
    if (move_is_legal(g_game.selected_unit, tx, ty) == 0) {
        switch (g_move_reason) {
        case MOVE_REASON_NO_DOCKS:
            ask_text_resource(g_popup_game_txt, LIT_AT("NODOCKS", 0x13e2), 0);
            return r;
        case MOVE_REASON_LANDFALL:
        case MOVE_REASON_LANDFALL_RIVER:
            if (g_move_reason == MOVE_REASON_LANDFALL)
                reply = DECIDE(Ask(Q_LANDFALL).nation(g_game.turn_nation).unit(g_game.selected_unit),
                               popm(LIT("LANDFALL"), DUDE_SCOUT));
            else
                reply = DECIDE(Ask(Q_LANDFALL).nation(g_game.turn_nation).unit(g_game.selected_unit),
                               popm(LIT("LANDFALL2"), DUDE_SCOUT));
            if (reply != 2)
                return r;
            unit_activate(g_move_reason_unit);
            for (u = top_unit(g_game.selected_unit); u >= 0; u = next_unit(u)) {
                if (unit_type_of(u).size < 99)
                    g_units[u].orders = ORDERS_NONE;
            }
            break;
        case MOVE_REASON_MAP_EDGE:
        case MOVE_REASON_HIGH_SEAS:
            /* opencol: the flag alone in the original (europe-after-independence) */
            if (independence_bars_europe(unit_nation(g_game.selected_unit))) {
                show_text_dialog(LIT_AT("EUROPENOTLEAVE", 0x13fd));
                reply = 2;
            } else {
                reply = DECIDE(Ask(Q_SAIL_TO_EUROPE).nation(g_game.turn_nation).unit(g_game.selected_unit),
                               popm(LIT("SAILHOME"), DUDE_NAVAL));
            }
            if (reply == 1) {
                send_unit_to_europe();
                tell_unit_to_europe(g_game.selected_unit);
                return r;
            }
            if (g_move_reason != MOVE_REASON_MAP_EDGE)
                break;
            return r;
        case 6:
            DrawMapRegion(tx - 2, ty - 2, 5, 5, 1);
            return r;
        case MOVE_REASON_SHIP_COMBAT:
            popm(LIT("SHIPCOMBAT"), DUDE_NAVAL);
            return r;
        case MOVE_REASON_SHIP_LAKE:
            popm(LIT("SHIPLAKE"), DUDE_NAVAL);
            return r;
        case 9:
            popm(LIT("LANDFIRST"), DUDE_NAVAL);
            return r;
        default:
            return r;
        }
    }
    move_unit(g_game.selected_unit, tx, ty);
    r = 0;
    set_cursor_pos(tx, ty);
    if (!(g_nation_text[g_game.turn_nation].once_flags & 0x80)) {
        land = 0;
        for (y = ty - 1; land == 0 && (int16_t)(ty + 1) >= y; y++)
            for (x = tx - 1; land == 0 && (int16_t)(tx + 1) >= x; x++)
                if (terrain_is_ocean(x, y) == 0) {
                    g_nation_text[g_game.turn_nation].once_flags |= 0x80;
                    land = 1;
                    land_ho();
                }
    }
    return r;
}

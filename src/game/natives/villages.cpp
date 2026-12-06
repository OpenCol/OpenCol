/* natives/villages.cpp -- villages: missions, anger, bribes.
 *
 * From decomp/src/ovl11_45d00. */
#include "port.h"
#include "natives/natives.h"
#include "lib/lib.h"
#include "map/map.h"
#include "politics/politics.h"
#include "ui/ui.h"
#include "units/units.h"

void tribe_burn_missions(int16_t tribe, int16_t nation)
{
    int16_t burned = 0;
    int16_t i;

    for (i = 0; g_game.settlement_count > i; i++) {
        if (g_settlements[i].owner == (uint8_t)(tribe + 4)
            && (g_settlements[i].mission & MISSION_NATION_MASK) == nation) {
            burned = 1;
            g_settlements[i].mission = 0xff;
        }
    }
    if (burned) {
        popup_say(0, get_name(tribe + 4));
        popup_say(1, get_adjective(nation));
        if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation))
            popm(LIT("INDIANBURN"), DUDE_MILITARY);
    }
}

void mission_burned(char *key, int16_t tribe, int16_t nation)
{
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation) && key != 0) {
        popup_say(0, get_name(tribe + 4));
        ask_text_resource(g_popup_game_txt, key, 0);
    }
    treaty_off(tribe + 4, nation, TREATY_PEACE);
    tribe_burn_missions(tribe, nation);
}

void piss_off(int16_t tribe, int16_t nation, int16_t delta, int16_t unused)
{
    int16_t q_before;
    int16_t nat;
    int16_t q_now;
    DOS_LOCAL(char, text, [84]);
    (void)text; /* unused: its slot on the DOS stack places the ones after it */
    int16_t was;
    int16_t anger;
    int16_t m;

    was = minimax(pissed(tribe, nation), 0, 100);
    q_before = piss_factor(was);
    if (nation == NATION_FRANCE && delta > 0)
        delta = delta >> 1;
    if (has_father(nation, FATHER_POCAHONTAS) && delta > 0)
        delta = delta >> 1;
    anger = minimax(g_tribes[tribe].anger[nation] + delta, 0, 100);
    g_tribes[tribe].anger[nation] = anger;
    q_now = piss_factor(anger);
    q_before = q_before >> 1;
    q_now = q_now >> 1;
    if (delta < 0) {
        treaty_off(tribe + NATION_EUROPEAN_COUNT, nation, 4);
        if (anger < 75)
            treaty_off(tribe + NATION_EUROPEAN_COUNT, nation, 2);
    }
    if (anger >= 100 && (get_treaty(tribe + NATION_EUROPEAN_COUNT, nation) & TREATY_PEACE)) {
        if (rand_range(0, 10)
            <= ((nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) ? g_game.difficulty : 1) + 1) {
            tribe_burn_missions(tribe, nation);
            return;
        }
    } else {
        if (was / 5 - min(anger, 99) / 5 != 0) {
            popup_say(0, get_adjective(nation));
            popup_say(1, get_adjective(tribe + NATION_EUROPEAN_COUNT));
            if (delta < 0) {
            } else {
            }
            if (delta < 0) {
                nat = tribe + NATION_EUROPEAN_COUNT;
                for (m = 0; g_game.settlement_count > m; m++) {
                    if (g_settlements[m].owner != (uint8_t)nat)
                        continue;
                    if ((int16_t)(q_before - q_now) > 1)
                        g_settlements[m].anger[nation] = 0;
                    else if (q_now == 0)
                        g_settlements[m].anger[nation] = min(g_settlements[m].anger[nation], 32);
                    else
                        g_settlements[m].anger[nation] = min(g_settlements[m].anger[nation], 96);
                }
            }
        }
    }
}

int16_t find_village(int16_t x, int16_t y)
{
    int16_t found = -1;
    int16_t i;

    if (is_village(x, y) < 0)
        return found;
    for (i = 0; found < 0 && i < g_game.settlement_count; i++) {
        if (g_settlements[i].x == (uint8_t)x && g_settlements[i].y == (uint8_t)y)
            found = i;
    }
    return found;
}

int16_t find_close_village(int16_t x, int16_t y, int16_t nation, int16_t land)
{
    int16_t village;
    int16_t dist;
    int16_t best = -1;
    int16_t bestd = 9999;
    int16_t nib;

    for (village = 0; village < g_game.settlement_count; village++) {
        if (nation >= 0 && (uint8_t)nation != g_settlements[village].owner)
            continue;
        if (land >= 0) {
            nib = land_region_at(g_settlements[village].x, g_settlements[village].y);
            if (nib != land)
                continue;
        }
        dist = xy_dist(x - g_settlements[village].x, y - g_settlements[village].y);
        if (dist <= bestd) {
            best = village;
            bestd = dist;
        }
    }
    g_nearest_dist = bestd;
    if (best >= 0)
        set_village(best);
    return best;
}

int16_t village_anger(int16_t s, int16_t *strength)
{
    int16_t lowpop;
    int16_t mission;
    int16_t times;
    int16_t over;
    int16_t curx;
    int16_t unit_nat;
    int16_t cury;
    DOS_LOCAL(int16_t, near_force, [4]);
    int16_t worth;
    int16_t dist;
    int16_t total;
    int16_t region;
    int16_t side;
    int16_t bonus;
    int16_t troops;
    int16_t cregion;
    int16_t x;
    int16_t level;
    int16_t i;
    int16_t y;
    int16_t best_col;
    int16_t ux;
    DOS_LOCAL(int16_t, flags, );
    int16_t mask;
    int16_t n;
    int16_t colonists;
    int16_t best;
    int16_t col;
    int16_t divby;
    int16_t cowner;
    int16_t who;

    who = -1;
    best_col = -1;
    x = g_settlements[s].x;
    y = g_settlements[s].y;
    region = land_region_at(x, y);
    worth = 0;
    best = 0;
    for (i = 0; i < 4; i++)
        near_force[i] = 0;
    level = g_tribes[g_settlements[s].owner - 4].level;
    mission = g_settlements[s].mission;
    for (side = 0; side < 20; side++) {
        curx = g_ring_dx[side] + x;
        cury = g_ring_dy[side] + y;
        if (!on_map(curx, cury))
            continue;
        if (terrain_is_ocean(curx, cury))
            continue;
        ux = top_unit_in_square(curx, cury);
        if (ux < 0)
            continue;
        unit_nat = unit_nation(ux);
        if (unit_nat >= 4)
            continue;
        for (troops = 0; ux >= 0; ux = next_unit(ux)) {
            if (unit_is_ship(ux))
                continue;
            if (unit_type_of(ux).attack > 1)
                troops += unit_type_of(ux).attack;
        }
        if (is_city(curx, cury) >= 0)
            troops >>= 1;
        if (((int16_t)g_ring_dx[side] > 0 ? (int16_t)g_ring_dx[side]
                                          : (int16_t)(~(int16_t)g_ring_dx[side] + 1))
                > 1
            || ((int16_t)g_ring_dy[side] > 0 ? (int16_t)g_ring_dy[side]
                                             : (int16_t)(~(int16_t)g_ring_dy[side] + 1))
                > 1)
            troops >>= 1;
        near_force[unit_nat] += troops;
    }
    for (col = 0; g_game.colony_count > col; col++) {
        dist = map_dist(x, y, g_colonies[col].x, g_colonies[col].y);
        if (dist > 6)
            continue;
        cowner = g_colonies[col].nation;
        cregion = land_region_at(g_colonies[col].x, g_colonies[col].y);
        bonus = 0;
        times = 1;
        divby = 1;
        if (cowner < NATION_EUROPEAN_COUNT && nation_is_human(cowner)) {
            bonus = g_game.difficulty;
            switch (g_game.difficulty) {
            case DIFFICULTY_DISCOVERER:
                times = 1;
                divby = 2;
                break;
            case DIFFICULTY_EXPLORER:
                times = 3;
                divby = 4;
                break;
            case DIFFICULTY_CONQUISTADOR:
                times = 1;
                divby = 1;
                break;
            case DIFFICULTY_GOVERNOR:
                times = 3;
                divby = 2;
                break;
            case DIFFICULTY_VICEROY:
                times = 2;
                divby = 1;
                break;
            }
        }
        total = 0;
        for (i = 0; i < 6; i++) {
            flags = g_colonies[col].flags[i];
            for (mask = 1, n = 0; n < 8; n++) {
                if (mask & flags)
                    total += times;
                mask = mask * 2;
            }
        }
        total = total / divby;
        bonus += ((int16_t)(total - 8)) >> 2;
        colonists = g_colonies[col].pop;
        lowpop = min(colonists, 6);
        over = colonists - lowpop;
        worth =
            (((int16_t)(over * 2) + min(colonists >> 1, level) + lowpop + bonus) * 2 - ((int16_t)(dist + 1)))
            / ((int16_t)(dist + 4));
        if (region != cregion)
            worth = worth >> 1;
        worth += near_force[cowner];
        if (cowner == NATION_FRANCE)
            worth >>= 1;
        if (has_father(cowner, FATHER_POCAHONTAS))
            worth >>= 1;
        if (worth > best) {
            best = worth;
            best_col = col;
        }
    }
    if (best > 0) {
        who = g_colonies[best_col].nation;
        if (mission >= 0) {
            if ((mission & 0xf) != who) {
                if (mission & 0x10)
                    best = best * 2;
                else
                    best += best >> 1;
            } else {
                if (mission & 0x10)
                    best = best >> 1;
                else
                    best -= best >> 2;
            }
        }
    }
    if (strength)
        *strength = best;
    return who;
}

int16_t village_bribe(int16_t settlement, int16_t nation, int16_t x, int16_t y)
{
    int16_t price;
    int16_t dist;
    int16_t factor;

    set_village(settlement);
    dist = map_dist(x, y, g_cur_settlement_rec->x, g_cur_settlement_rec->y);
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        price = (g_game.difficulty + 3) * 2 + g_cur_tribe_rec->level + g_cur_tribe_rec->count - dist;
        factor = 65;
    } else {
        price = g_cur_tribe_rec->level + g_cur_tribe_rec->count - g_game.difficulty - dist + 12;
        factor = 50;
    }
    price -= max((10 - g_nation_population[nation]) >> 1, 0);
    if (resource_at(x, y) != -1)
        price = price * 2;
    price = max(price, 1);
    price = price * factor;
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation))
        price = (piss_factor(pissed(g_cur_tribe, g_game.turn_nation)) + 1) * price;
    if (g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL)
        price += price >> 1;
    if (has_father(nation, FATHER_PETER_MINUIT))
        price = 0;
    price = price >> 1;
    return price;
}

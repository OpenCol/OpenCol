/* ai/stats.cpp -- the nations' statistics.
 *
 * From decomp/src/ovl08_42120. */
#include "port.h"
#include "ai/ai.h"
#include "colony/colony.h"
#include "combat/combat.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "units/units.h"

void plus(uint8_t *p, int16_t delta)
{
    *p = min((int16_t)(*p + delta), 255);
}

/* a count widened past its byte (Count, dgroup.h): the byte's 255 is no longer its top */
static void plus_wide(Count<uint8_t> w, int16_t delta)
{
    w += delta;
}

void collect_stats(int16_t nation)
{
    int16_t power;
    int16_t walk;
    int16_t step;
    int16_t kind;
    DOS_LOCAL(int16_t, region, );
    int16_t str;
    int16_t cx;
    int16_t cy;
    int16_t deltax;
    int16_t deltay;
    DOS_LOCAL(int16_t, moves, );

    g_military_power[nation] = 0;
    g_nation_unit_count[nation] = 0;
    g_nation_colony_count[nation] = 0;
    g_nation_free_colonists[nation] = 0;
    g_pop_by_nation[nation] = 0;
    g_nation_population[nation] = 0;
    g_nation_land_strength[nation] = 0;
    g_nation_cargo_capacity[nation] = 0;
    g_nation_ship_count[nation] = 0;
    g_nation_armed_ships[nation] = 0;
    g_nation_strength[nation] = 0;
    for (step = 0; step < 19; step++)
        g_unit_tally[nation][step] = 0;
    g_nation_ships_in_transit[nation] = 0;
    g_europe_land_units[nation] = 0;
    g_avg_colony_size[nation] = 0;
    for (step = 0; step < 16; step++) {
        g_region_flags[step] = 0;
        g_region_unit_count[nation][step] = 0;
        g_region_colony_count[nation][step] = 0;
        g_region_population[nation][step] = 0;
        g_nation_region__u8[(int16_t)(nation * 16) + step] = 0;
        g_region_attack[nation][step] = 0;
        g_nation_region_strength[nation][step] = 0;
    }
    for (walk = 0; g_game.unit_count > walk; walk++) {
        power = unit_nation(walk);
        region = get_unit_region(walk);
        if (power == nation) {
            if (g_units[walk].type < UNIT_BRAVES)
                plus_wide(g_unit_tally[nation][g_units[walk].type], 1);
            if (unit_is_ship(walk)) {
                if (g_units[walk].x == (uint8_t)(nation - 12))
                    g_nation_ships_in_transit[nation]++;
                if (g_units[walk].x == (uint8_t)(nation - 16))
                    g_nation_ships_in_transit[nation]++;
                plus(&g_nation_cargo_capacity[nation], unit_type_of(walk).holds);
                plus_wide(g_nation_ship_count[nation], 1);
                if (unit_type_of(walk).attack != 0)
                    g_nation_armed_ships[nation]++;
            } else {
                if (g_units[walk].x == (uint8_t)(nation - 20))
                    g_europe_land_units[nation]++;
                if (unit_type_of(walk).defence > 1
                    && (g_units[walk].orders == ORDERS_FORTIFY || g_units[walk].orders == ORDERS_FORTIFIED)
                    && is_colony(g_units[walk].x, g_units[walk].y) < 0 && region >= 0)
                    g_region_flags[region] |= REGION_GARRISONED;
            }
            if ((int16_t)unit_home(walk) < 0)
                unit_home(walk) = find_colony(g_units[walk].x, g_units[walk].y);
            g_nation_unit_count[nation]++;
            if (region >= 0)
                g_region_unit_count[nation][region]++;
            if (g_units[walk].type == UNIT_COLONISTS)
                g_nation_free_colonists[nation]++;
            kind = job_of_unit(walk);
            if (kind >= 0) {
                plus(&g_nation_population[nation], 1);
                if (region >= 0)
                    plus(&g_region_population[nation][region], 1);
            }
            if (!unit_is_ship(walk)) {
                str = get_combat(walk, 0);
                plus(&g_nation_land_strength[nation], str);
                if (region >= 0)
                    plus(&g_nation_region__u8[(int16_t)(nation * 16) + region], str);
                str = get_combat(walk, 1);
                g_military_power[nation] += str;
                if (region >= 0)
                    plus(&g_region_attack[nation][region], str);
                if (is_city(g_units[walk].x, g_units[walk].y) < 0
                    || ((nation >= 4 || !nation_is_human(nation))
                        && (int16_t)g_units[walk].mission != AIM_CLAIMED_DEFENDER
                        && (int16_t)g_units[walk].mission != AIM_DEFENDER)) {
                    plus(&g_nation_strength[nation], str);
                    if (region >= 0)
                        plus(&g_nation_region_strength[nation][region], str);
                }
            }
        } else {
            if (region >= 0 && unit_nation(walk) < 4)
                g_region_flags[region] |= REGION_RIVAL_UNITS;
        }
    }
    g_colonies_besieged = 0;
    g_colonies_blockaded = 0;
    g_pop_besieged = 0;
    g_pop_blockaded = 0;
    for (step = 0; g_game.colony_count > step; step++) {
        set_colony(step);
        power = g_cur_colony_rec->nation;
        region = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
        if (power == nation) {
            g_nation_colony_count[nation]++;
            g_avg_colony_size[nation] += g_cur_colony_rec->pop;
            plus(&g_nation_population[nation], g_cur_colony_rec->pop);
            plus(&g_pop_by_nation[nation], g_cur_colony_rec->pop);
            if (region >= 0) {
                g_region_colony_count[nation][region]++;
                plus(&g_region_population[nation][region], g_cur_colony_rec->pop);
            }
            g_cur_colony_rec->ai_flags &= ~(COLONY_AI_BESIEGED | COLONY_AI_BLOCKADED);
            for (deltay = -5; deltay <= 5; deltay++) {
                for (deltax = -5; deltax <= 5; deltax++) {
                    cx = g_cur_colony_rec->x + deltax;
                    cy = g_cur_colony_rec->y + deltay;
                    if (!on_map(cx, cy))
                        continue;
                    walk = top_unit_in_square(cx, cy);
                    if (walk < 0)
                        continue;
                    if (unit_nation(walk) == (uint8_t)nation)
                        continue;
                    for (; walk >= 0; walk = next_unit(walk)) {
                        if (!unit_is_ship(walk))
                            continue;
                        if (unit_type_of(walk).attack == 0)
                            continue;
                        moves = move_dist(cx, cy, g_cur_colony_rec->x, g_cur_colony_rec->y, 1, 8);
                        if (moves >= 0 && moves <= 5)
                            g_cur_colony_rec->ai_flags |=
                                g_units[walk].type == UNIT_FRIGATE ? COLONY_AI_BLOCKADED : COLONY_AI_BESIEGED;
                    }
                }
            }
            if (g_cur_colony_rec->ai_flags & COLONY_AI_BLOCKADED) {
                g_colonies_blockaded++;
                g_pop_blockaded += g_cur_colony_rec->pop;
            }
            if (g_cur_colony_rec->ai_flags & COLONY_AI_BESIEGED) {
                g_colonies_besieged++;
                g_pop_besieged += g_cur_colony_rec->pop;
            }
        } else {
            if (region >= 0)
                g_region_flags[region] |= REGION_RIVAL_COLONY;
        }
    }
    for (step = 0; g_game.settlement_count > step; step++) {
        set_village(step);
        region = land_region_at(g_cur_settlement_rec->x, g_cur_settlement_rec->y);
        if (region >= 0)
            g_region_flags[region] |= REGION_NATIVE_SETTLEMENT;
    }
    for (step = 0; step < 16; step++) {
        if (g_region_farmland[step] >= 8 && g_region_colony_count[nation][step] == 0)
            g_unclaimed_regions++;
    }
    if (g_nation_colony_count[nation] != 0)
        g_avg_colony_size[nation] = g_avg_colony_size[nation] / g_nation_colony_count[nation];
}

void collect_stats_1(int16_t nation)
{
    int16_t person;
    int16_t i;
    int16_t spec;
    int16_t ux;
    int16_t col;

    for (i = 0; i < 29; i++)
        g_specialty_tally[i] = 0;
    for (ux = 0; g_game.unit_count > ux; ux++) {
        if (unit_nation(ux) != (uint8_t)nation)
            continue;
        if (job_of_unit(ux) >= 0)
            g_specialty_tally[g_units[ux].spec]++;
    }
    for (col = 0; g_game.colony_count > col; col++) {
        set_colony(col);
        if (g_cur_colony_rec->nation != (uint8_t)nation)
            continue;
        for (person = 0; g_cur_colony_rec->pop > person; person++) {
            spec = get_specialty(person);
            g_specialty_tally[spec]++;
        }
    }
}

void collect_indian_stats(int16_t tribe)
{
    int16_t owner;
    int16_t cell;
    int16_t i;
    int16_t str;

    owner = tribe + 4;
    g_tribe_strength[tribe] = 0;
    g_tribe_pop[tribe] = 0;
    g_tribe_settlement_count[tribe] = 0;
    for (i = 0; i < 16; i++) {
        g_tribe_region[tribe][i] = 0;
        g_region_settlements[i] = 0;
    }
    for (i = 0; g_game.settlement_count > i; i++) {
        set_village(i);
        if (g_cur_settlement_rec->owner == (uint8_t)owner) {
            g_tribe_settlement_count[tribe]++;
            g_tribe_pop[tribe] += g_cur_settlement_rec->size;
            cell = land_region_at(g_cur_settlement_rec->x, g_cur_settlement_rec->y);
            g_region_settlements[cell]++;
        }
    }
    for (i = 0; g_game.unit_count > i; i++) {
        if (unit_nation(i) == (uint8_t)owner) {
            str = get_combat(i, 1);
            plus(&g_tribe_strength[tribe], str);
            cell = get_unit_region(i);
            if (cell >= 0)
                plus(&g_tribe_region[tribe][cell], str);
        }
    }
}

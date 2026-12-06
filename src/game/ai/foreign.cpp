/* ai/foreign.cpp -- the computer's European nations: their plans and turns.
 *
 * From decomp/src/ovl13_4c1f0. */
#include "port.h"
#include "ai/ai.h"
#include "colony/colony.h"
#include "combat/combat.h"
#include "europe/europe.h"
#include "lib/lib.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "sound/sound.h"
#include "start/start.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"

void kill_plan(int16_t nation, int16_t col)
{
    g_plans[nation][col].kind = 0xff;
    g_plans[nation][col].priority = 0;
}

void kill_strategy(int16_t nation, int16_t kind, int16_t x, int16_t y, int16_t radius)
{
    int16_t dist;
    int16_t i;

    for (i = 0; i < 16; i++) {
        if (g_strategies[nation][i].kind == (int8_t)kind) {
            dist = map_dist(x, y, map_coord(g_strategies[nation][i].x), map_coord(g_strategies[nation][i].y));
            if (dist <= radius) {
                g_strategies[nation][i].kind = 0xff;
                g_strategies[nation][i].priority = 0;
            }
        }
    }
}

void push_plan(int16_t nation, int16_t n)
{
    int16_t i;

    for (i = 62; i >= n; i--)
        g_plans[nation][i + 1] = g_plans[nation][i];
}

void push_strategy(int16_t nation, int16_t n)
{
    int16_t i;

    for (i = 14; i >= n; i--)
        g_strategies[nation][i + 1] = g_strategies[nation][i];
}

void push_pickup(int16_t n)
{
    int16_t i;

    for (i = 14; i >= n; i--)
        g_cargo_pickups[i + 1] = g_cargo_pickups[i];
}

int16_t at_plan(int16_t nation, int16_t x, int16_t y, int16_t kind)
{
    int16_t r;
    int16_t j;

    j = r = 0;
    for (; j < 64; j++) {
        if (g_plans[nation][j].x == (int8_t)x && g_plans[nation][j].y == (int8_t)y
            && g_plans[nation][j].kind == (int8_t)kind && (int8_t)r <= g_plans[nation][j].priority)
            r = g_plans[nation][j].priority;
    }
    return r;
}

void add_plan(int16_t nation, int16_t x, int16_t y, int16_t kind, int16_t priority)
{
    int16_t i;

    for (i = 0; i < 64; i++) {
        if (g_plans[nation][i].x == (int8_t)x && g_plans[nation][i].y == (int8_t)y
            && g_plans[nation][i].kind == (int8_t)kind && g_plans[nation][i].priority >= (int8_t)priority)
            return;
    }
    for (i = 0; i < 64; i++) {
        if (g_plans[nation][i].priority < (int8_t)priority || g_plans[nation][i].kind == -1) {
            push_plan(nation, i);
            g_plans[nation][i].x = x;
            g_plans[nation][i].y = y;
            g_plans[nation][i].kind = kind;
            g_plans[nation][i].priority = priority;
            return;
        }
    }
}

void add_strategy(int16_t nation, int16_t x, int16_t y, int16_t kind, int16_t priority)
{
    int16_t i;

    for (i = 0; i < 16; i++) {
        if (g_strategies[nation][i].x == (int8_t)x && g_strategies[nation][i].y == (int8_t)y
            && g_strategies[nation][i].kind == (int8_t)kind
            && g_strategies[nation][i].priority >= (int8_t)priority)
            return;
    }
    for (i = 0; i < 16; i++) {
        if (g_strategies[nation][i].priority < (int8_t)priority || g_strategies[nation][i].kind == -1) {
            push_strategy(nation, i);
            g_strategies[nation][i].x = x;
            g_strategies[nation][i].y = y;
            g_strategies[nation][i].kind = kind;
            g_strategies[nation][i].priority = priority;
            return;
        }
    }
}

void add_pickup(int16_t colony, int16_t value, int16_t loads, int16_t troops)
{
    int16_t i;

    port_trace("add_pickup", colony, value, loads, troops, 0, 0);
    for (i = 0; i < 16; i++) {
        if (g_cargo_pickups[i].value < value || g_cargo_pickups[i].colony < 0) {
            push_pickup(i);
            g_cargo_pickups[i].colony = colony;
            g_cargo_pickups[i].value = value;
            g_cargo_pickups[i].loads = loads;
            g_cargo_pickups[i].troops = troops;
            break;
        }
    }
}

void clear_pickup(void)
{
    int16_t i;

    for (i = 0; i < 16; i++)
        g_cargo_pickups[i].colony = -1;
}

void clear_plan(int16_t nation)
{
    int16_t i;

    for (i = 0; i < 64; i++)
        kill_plan(nation, i);
    for (i = 0; i < 16; i++) {
        if (g_strategies[nation][i].kind >= 0)
            add_plan(nation, g_strategies[nation][i].x, g_strategies[nation][i].y,
                     g_strategies[nation][i].kind, g_strategies[nation][i].priority);
    }
}

void clear_strategy_row(int16_t nation)
{
    int16_t i;

    for (i = 0; i < 16; i++) {
        g_strategies[nation][i].kind = 0xff;
        g_strategies[nation][i].priority = 0;
    }
}

int16_t build_another_colony(int16_t n)
{
    int16_t divisor;
    int16_t half;
    int16_t need;
    int16_t colonies;
    int16_t have;
    int16_t under;
    int16_t pop;
    int16_t result;

    pop = g_nation_population[n];
    have = g_nation_colony_count[n];
    if (g_game.colony_count >= g_limits.colonies)
        return 0;
    if (have < 1)
        return 8;
    if (g_colonies_with_room[n] == 0)
        return 8;
    divisor = 4 - g_leader_traits[n][1];
    colonies = have;
    result = ((int16_t)(pop - colonies)) / divisor;
    half = g_nation_cargo_capacity[n] >> 1;
    if (result > half)
        result -= ((int16_t)((result - half) + 1)) >> 1;
    else if (result < half)
        result += ((int16_t)((half - result) + 1)) >> 1;
    need = ((-g_leader_traits[n][1]) * 3) + 7;
    if (g_avg_colony_size[n] < need) {
        under = need - g_avg_colony_size[n];
        result -= (int16_t)(g_nation_colony_count[n] * (under + 1));
    }
    result = max(result, 0);
    return result;
}

int16_t region_build_factor(int16_t nation, int16_t region)
{
    int16_t result;
    int16_t quota;
    int16_t sign;
    int16_t tally;
    int16_t idx;

    result = 0;
    if (region < 0)
        return result;
    quota = g_region_size[region] / 12;
    tally = g_region_settlements[region];
    for (idx = 0; idx < 4; idx++)
        tally += g_region_colony_count[idx][region];
    sign = ((int16_t)(quota - tally) > 0) ? 1 : (((int16_t)(quota - tally) < 0) ? -1 : 0);
    result += sign;
    if ((int16_t)(tally - g_region_settlements[region]) == 0)
        result += 2;
    if (g_region_colony_count[nation][region] < 1)
        result += 4;
    return result;
}

int16_t unit_build_factor(int16_t nation, int16_t u, int16_t land)
{
    int16_t score;

    score = 0;
    if (g_nation_colony_count[nation] != 0) {
        if (find_close_colony(g_units[u].x, g_units[u].y, nation, land) >= 0)
            score += g_nearest_dist / 5 - 1;
        else
            score = 2;
    }
    if (g_units[u].type == UNIT_PIONEERS)
        score += 2;
    if (g_units[u].type == UNIT_SOLDIERS)
        score -= 2;
    if (g_units[u].type == UNIT_DRAGOONS)
        score -= 3;
    if (g_units[u].type == UNIT_COLONISTS) {
        score -= 2;
        if (any_spec(g_units[u].spec) != 0)
            score -= 2;
        if (g_units[u].spec == JOB_CONVERT)
            score -= 20;
    }
    if (build_another_colony(nation) != 0)
        score += ((int16_t)(g_game.turn_counter - g_nations[nation].founded)) >> 4;
    score = min(score, 0);
    return score;
}

int16_t unit_build_another(int16_t nation, int16_t u)
{
    int16_t r;
    int16_t region;

    region = land_region_at(g_units[u].x, g_units[u].y);
    r = (build_another_colony(nation) + region_build_factor(nation, region))
        + unit_build_factor(nation, u, region);
    r = max(r, 0);
    return r;
}

int16_t passenger(int16_t u)
{
    int16_t best;

    best = -1;
    for (; u >= 0; u = next_unit(u)) {
        if ((unit_type_of(u).bits & 0x40) != 0) {
            if (best < 0 || g_units[u].type > g_units[best].type)
                best = u;
        }
    }
    return best;
}

int16_t find_beach(int16_t nation, int16_t x, int16_t y, int16_t use_status, int16_t artillery)
{
    int16_t best;
    int16_t ok;
    int16_t step;
    int16_t score;
    int16_t sy;
    int16_t tx;
    int16_t defender;
    int16_t ex;
    DOS_LOCAL(int16_t, occupant, );
    int16_t choice;
    int16_t k2;
    int16_t ey;

    best = -1;
    choice = 8;
    for (step = 0; step < 9; step++) {
        tx = g_dir_dx[step] + x;
        sy = g_dir_dy[step] + y;
        ok = 0;
        occupant = is_anything(tx, sy);
        if (occupant < 0) {
            ok = 1;
        } else if (is_city(tx, sy) < 0 && occupant == nation) {
            defender = top_unit_in_square(tx, sy);
            if (stack_check(defender, 2) == 1 && (g_units[defender].type == UNIT_ARTILLERY) != artillery)
                ok = 1;
        }
        if (on_map(tx, sy) != 0 && terrain_is_ocean(tx, sy) == 0 && (step == 8 || ok != 0)) {
            score = 0;
            score += g_terrain_rows[terrain_at(tx, sy)].defence;
            for (k2 = 0; k2 < 8; k2++) {
                ex = g_dir_dx[k2] + tx;
                ey = g_dir_dy[k2] + sy;
                if (on_map(ex, ey) != 0 && terrain_is_ocean(ex, ey) == 0) {
                    occupant = is_unit(ex, ey);
                    if (occupant < 0) {
                        occupant = owner_of(ex, ey);
                        if ((occupant < 0 || occupant >= NATION_EUROPEAN_COUNT || !nation_is_human(occupant)
                             || (get_treaty(nation, occupant) & TREATY_PEACE) == 0)
                            && use_status != 0)
                            score += (int16_t)((site_get(ex, ey) & 0xf)
                                               + (region_build_factor(nation, land_region_at(tx, sy)) << 4));
                    }
                }
            }
            if (score > best) {
                best = score;
                choice = step;
            }
        }
    }
    return choice;
}

int16_t menace(int16_t nation, int16_t owner, int16_t flag, int16_t unit)
{
    int16_t mood;
    int16_t angry;
    int16_t r;
    int16_t home;

    r = -1;
    if (owner >= 4) {
        if (flag == 0)
            return r;
        angry = 0;
        mood = pissed(owner - 4, nation);
        if (mood >= 75)
            angry = 1;
        if (unit >= 0) {
            home = unit_home(unit);
            if (g_settlements[home].anger[nation] >= SETTLEMENT_ANGER_HOSTILE)
                angry = 1;
        }
        if (angry == 0)
            return r;
    }
    r = owner;
    return r;
}

int16_t menaced(int16_t x, int16_t y, int16_t nation, int16_t flag)
{
    int16_t nx;
    int16_t ny;
    DOS_LOCAL(int16_t, sea, );
    int16_t armed;
    DOS_LOCAL(int16_t, i, );
    DOS_LOCAL(int16_t, owner, );
    int16_t cur;
    int16_t result;

    sea = terrain_is_ocean(x, y);
    g_adjacent_colony_nation = result = -1;
    for (i = 0; result < 0 && i < 8; i++) {
        nx = g_dir_dx[i] + x;
        ny = g_dir_dy[i] + y;
        if (terrain_is_ocean(nx, ny) != sea)
            continue;
        owner = is_unit(nx, ny);
        if (owner >= 0 && owner != nation) {
            if (owner >= 4)
                cur = top_unit_in_square(nx, ny);
            else
                cur = -1;
            result = menace(nation, owner, flag, cur);
            if (result >= 0 && sea != 0) {
                armed = 0;
                for (cur = top_unit_in_square(nx, ny); cur >= 0; cur = next_unit(cur))
                    if (unit_is_ship(cur) && unit_type_of(cur).attack != 0)
                        armed = 1;
                if (armed == 0)
                    result = -1;
            }
        }
        owner = is_city(nx, ny);
        if (owner >= 0 && owner != nation) {
            result = menace(nation, owner, flag, -1);
            if (result < 4 && g_adjacent_colony_nation < 0)
                g_adjacent_colony_nation = result;
        }
    }
    return result;
}

/* At the start of its nation's turn, a unit's marks: an army's or a pioneer's ship (flags2 0xc,
 * 4) where it is full, one ship to sail for Europe (0x20), its orders cleared for planning, a
 * menaced unit's held (10), a land unit at sea sentried; and the squares its nation knows. */
static void prepare_unit(int16_t nation, int16_t &ux, int16_t &found_e)
{
    int16_t has_pioneerss;
    int16_t has_army;
    int16_t saveu_e;
    int16_t y_;
    int16_t okv;
    int16_t x;

    x = g_units[ux].x;
    y_ = g_units[ux].y;
    if (g_units[ux].mission == AIM_CLAIMED_DEFENDER)
        g_units[ux].mission = AIM_DEFENDER;
    g_units[ux].flags2 &= 0xd1;
    if (g_units[ux].orders == ORDERS_FORTIFY || g_units[ux].orders == ORDERS_FORTIFIED)
        g_units[ux].flags2 |= 2;
    has_army = (stack_check(ux, 4) > 1 || stack_check(ux, 6) != 0);
    has_pioneerss = stack_check(ux, 3);
    if (has_army != 0 || has_pioneerss != 0) {
        okv = 1;
        if (unit_is_ship(ux)) {
            if (unit_type_of(ux).holds != g_units[ux].cargo_count)
                okv = 0;
            if (okv != 0) {
                saveu_e = ux;
                for (ux = top_unit(ux); okv != 0 && ux >= 0; ux = next_unit(ux)) {
                    if (!unit_is_ship(ux))
                        continue;
                    if (unit_type_of(ux).holds == g_units[ux].cargo_count)
                        continue;
                    if (ux < saveu_e)
                        okv = 0;
                }
                ux = saveu_e;
            }
        }
        if (okv != 0) {
            if (has_army != 0)
                g_units[ux].flags2 |= 0xc;
            if (has_pioneerss != 0)
                g_units[ux].flags2 |= 4;
        }
    }
    if (found_e == 0 && unit_is_ship(ux) && !(g_units[ux].flags2 & 0xc)) {
        if ((int16_t)(g_unit_tally[nation][UNIT_MERCHANTMAN] + g_unit_tally[nation][UNIT_GALLEON]) < 2
            || g_unit_tally[nation][UNIT_MERCHANTMAN] == 0) {
            if (g_units[ux].type == UNIT_CARAVEL && g_unit_tally[nation][UNIT_CARAVEL] > 1) {
                g_units[ux].flags2 |= 0x20;
                found_e = 1;
            }
        } else {
            if (g_units[ux].type == UNIT_MERCHANTMAN) {
                g_units[ux].flags2 |= 0x20;
                found_e = 1;
            }
        }
    }
    if (on_map(x, y_) == 0) {
        g_units[ux].orders = ORDERS_SENTRY;
        return;
    }
    g_sketch[x >> 2][y_ >> 2] |= is_colonist(ux) ? 5 : 1;
    if (g_units[ux].orders == ORDERS_GOTO || g_units[ux].orders == ORDERS_TRADE_ROUTE
        || g_units[ux].orders == ORDERS_SENTRY
        || (g_units[ux].orders >= 10 && g_units[ux].mission != AIM_TO_PLAN))
        g_units[ux].orders = ORDERS_NONE;
    if (menaced(x, y_, nation, 1) >= 0)
        g_units[ux].orders = 10;
    if (terrain_is_ocean(x, y_) != 0 && !unit_is_ship(ux))
        g_units[ux].orders = ORDERS_SENTRY;
}

/* A colony of a nation not at war with this one, with goods and ships: a plan of kind 0 at the
 * ocean square two away that touches most of the colony's waters, to watch it from. */
static void blockade_plan(int16_t nation, int16_t &ux, int16_t &dys)
{
    int16_t cnt;
    int16_t nx;
    int16_t besty = 0;
    int16_t dirv;
    int16_t bestx_ = 0;
    int16_t ny2;
    int16_t dx_e;
    int16_t y_;
    int16_t best;
    int16_t x;

    ux = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
    if ((g_cur_colony_rec->status & 0x40)
        && (((int16_t)(g_game.turn_counter + ux)) % 4 != 0 || stack_check(ux, 13) != 0)) {
        best = 0;
        has_building(BUILDING_FORT);
        for (dys = -2; dys <= 2; dys++) {
            for (dx_e = -2; dx_e <= 2; dx_e++) {
                if (dx_e == 0 && dys == 0)
                    continue;
                if (ABS(dx_e) != 2 && ABS(dys) != 2)
                    continue;
                x = g_cur_colony_rec->x + dx_e;
                y_ = g_cur_colony_rec->y + dys;
                if (on_map(x, y_) == 0)
                    continue;
                if (terrain_is_ocean(x, y_) == 0)
                    continue;
                if (continent_at(x, y_) != 1)
                    continue;
                cnt = 0;
                for (dirv = 0; dirv < 8; dirv++) {
                    nx = g_dir_dx[dirv] + x;
                    ny2 = g_dir_dy[dirv] + y_;
                    if (on_map(nx, ny2) == 0)
                        continue;
                    if (terrain_is_ocean(nx, ny2) == 0)
                        continue;
                    if (continent_at(nx, ny2) != 1)
                        continue;
                    if (ABS((int16_t)(nx - g_cur_colony_rec->x)) > 1)
                        continue;
                    if (ABS((int16_t)(ny2 - g_cur_colony_rec->y)) > 1)
                        continue;
                    cnt++;
                }
                if (cnt > best) {
                    best = cnt;
                    bestx_ = x;
                    besty = y_;
                }
            }
        }
        if (best > 0)
            add_plan(nation, bestx_, besty, PLAN_NAVAL, min((g_cur_colony_rec->pop + 4) >> 3, 2) + 2);
    }
}

/* A rival's colony in a region where it has more colonies, or this nation none: a plan to land
 * soldiers (kind 7) or colonists (kind 1) at the best ocean square near it, the region claimed
 * for it (g_land_claim, g_sea_claim); not while the colony is weakly held. */
static void landing_plan(int16_t nation, int16_t region_, int16_t &ux, int16_t &dys)
{
    int16_t cnt;
    int16_t nx;
    int16_t f54v;
    int16_t besty = 0;
    int16_t bestx_ = 0;
    int16_t ny2;
    int16_t dx_e;
    int16_t def;
    int16_t d2;
    int16_t y_;
    int16_t okv;
    int16_t best;
    int16_t f56n;
    int16_t x;

    if ((int16_t)(g_game.difficulty * g_game.turn_counter) > 200 || nation >= 4
        || (site_get(g_cur_colony_rec->x, g_cur_colony_rec->y) & ((int16_t)(0x10 << nation))) != 0) {
        f54v = 0;
        f56n = 0;
        if (g_region_colony_count[nation][region_] < g_region_colony_count[g_cur_colony_rec->nation][region_]
            && g_region_population[g_cur_colony_rec->nation][region_] >= 8)
            f54v = 1;
        if (g_region_colony_count[nation][region_] == 0
            && g_region_population[g_cur_colony_rec->nation][region_] < 8)
            f56n = 1;
        if (f54v != 0 || f56n != 0) {
            best = -99;
            bestx_ = g_cur_colony_rec->x;
            besty = g_cur_colony_rec->y;
            for (dx_e = -3; dx_e <= 3; dx_e++) {
                for (dys = -3; dys <= 3; dys++) {
                    x = g_cur_colony_rec->x + dx_e;
                    y_ = g_cur_colony_rec->y + dys;
                    if (terrain_is_ocean(x, y_) == 0 || continent_at(x, y_) != 1)
                        continue;
                    okv = 0;
                    for (d2 = 0; d2 < 8; d2++) {
                        nx = g_dir_dx[d2] + x;
                        ny2 = g_dir_dy[d2] + y_;
                        if (terrain_is_ocean(nx, ny2) != 0)
                            continue;
                        if (land_region_at(nx, ny2) != region_)
                            continue;
                        okv++;
                    }
                    if (okv == 0)
                        continue;
                    cnt = (ABS(dx_e) + ABS(dys) + okv) * 2;
                    if (cnt >= best) {
                        best = cnt;
                        bestx_ = x;
                        besty = y_;
                    }
                }
            }
            if (best > 0 && is_unit(bestx_, besty) < 0) {
                if (f54v != 0)
                    g_land_claim |= (int16_t)(1 << region_);
                else
                    g_sea_claim |= (int16_t)(1 << region_);
                cnt = 2;
                if (f54v != 0)
                    cnt++;
                if (g_cur_colony_rec->nation < NATION_EUROPEAN_COUNT
                    && nation_is_human(g_cur_colony_rec->nation)) {
                    cnt++;
                    if ((int16_t)((int16_t)((int16_t)(g_region_colony_count[0][region_]
                                                      + g_region_colony_count[1][region_])
                                            + g_region_colony_count[2][region_])
                                  + g_region_colony_count[3][region_])
                        == g_region_colony_count[g_cur_colony_rec->nation][region_]) {
                        if (g_region_size[region_] >= 16)
                            cnt++;
                        if (g_region_size[region_] >= 64)
                            cnt++;
                    }
                }
                if ((int16_t)(((int16_t)((int16_t)((int16_t)(g_region_colony_count[0][region_]
                                                             + g_region_colony_count[1][region_])
                                                   + g_region_colony_count[2][region_])
                                         + g_region_colony_count[3][region_]))
                              << 4)
                    > g_region_size[region_])
                    cnt--;
                if (TREATY_AT_WAR(get_treaty(nation, g_cur_colony_rec->nation)))
                    cnt++;
                if (g_game.turn_counter < 150)
                    cnt = cnt * 2;
                ux = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
                def = stack_check(ux, 2) + g_cur_colony_rec->pop;
                if (6 - g_game.turn_counter / 50 >= def) {
                    f54v = 0;
                    f56n = 0;
                }
                if (f54v != 0 || f56n != 0)
                    add_plan(nation, bestx_, besty, f54v ? 7 : 1, cnt);
            }
        }
    }
}

/* Another nation's colony: an attack (kind 4) where this nation is in its region, then, unless
 * at war, the squares to watch it from and to land near it. Late enough in the game, or when
 * the colony has been seen, whoever holds it. */
static void plan_against_colony(int16_t nation, int16_t i_, int16_t &ux, int16_t &dys)
{
    int16_t hostiles;
    int16_t region_;
    int16_t def;

    region_ = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
    if ((int16_t)(g_game.difficulty * g_game.turn_counter) > 180 || nation >= 4
        || (site_get(g_cur_colony_rec->x, g_cur_colony_rec->y) & ((int16_t)(0x10 << nation))) != 0
        || g_cur_colony_rec->nation >= NATION_EUROPEAN_COUNT || !nation_is_human(g_cur_colony_rec->nation)) {
        hostiles = ((get_treaty(nation, g_cur_colony_rec->nation) & 0x48) == 0x40);
        if ((int16_t)(g_region_colony_count[nation][region_] + g_region_unit_count[nation][region_]) != 0
            && (((int16_t)(g_game.turn_counter + i_)) & 3) != 0) {
            ux = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
            def = stack_check(ux, 2) + g_cur_colony_rec->pop;
            if (6 - g_game.turn_counter / 50 < def)
                add_plan(nation, g_cur_colony_rec->x, g_cur_colony_rec->y, PLAN_ATTACK, hostiles ? 3 : 5);
        }
        if (hostiles != 0)
            return;
        blockade_plan(nation, ux, dys);
    }
    landing_plan(nation, region_, ux, dys);
}

/* What the colony has for a ship to carry (add_pickup): its pioneers, its soldiers free to go
 * while its region is full, its goods by their price in Europe, how long since a ship came. */
static void colony_pickup(int16_t nation, int16_t i_, int16_t &ux, int16_t &head)
{
    int32_t valuev;
    int16_t amts;
    int16_t region_;
    int16_t flag_f;
    int16_t has_troopsv;
    int16_t loads_f;
    int16_t good_loadsk;
    int16_t cap_f;
    int16_t goods_;

    valuev = 0L;
    loads_f = 0;
    has_troopsv = 0;
    flag_f = 0;
    cap_f = get_warehouse();
    region_ = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
    head = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
    for (ux = head; ux >= 0; ux = next_unit(ux)) {
        if (g_units[ux].type == UNIT_PIONEERS && !(g_cur_colony_rec->ai_flags & COLONY_AI_LAND_UNIMPROVED)) {
            loads_f++;
            flag_f = 1;
            valuev += 800;
        }
        if (g_region_state[nation][region_] == 0 && !unit_is_ship(ux) && unit_type_of(ux).attack > 1
            && g_units[ux].mission != AIM_DEFENDER && g_units[ux].mission != AIM_CLAIMED_DEFENDER) {
            has_troopsv = 1;
            flag_f = 1;
            valuev += 1500;
            loads_f++;
        }
    }
    for (goods_ = 0; goods_ < 16; goods_++) {
        amts = g_cur_colony_rec->stock[goods_];
        if (amts >= cap_f)
            amts = amts * 2;
        else if (goods_ == GOODS_HORSES) {
            amts = 25 - (cap_f - amts);
            amts = max(amts, 0);
        }
        good_loadsk = ((int16_t)(min(amts, cap_f) + 25)) / 100;
        if (goods_ == GOODS_FOOD)
            continue;
        if (goods_ == GOODS_LUMBER)
            continue;
        if (goods_ == GOODS_TRADE_GOODS)
            continue;
        if (goods_ == GOODS_TOOLS || goods_ == GOODS_MUSKETS) {
            if (!(g_cur_colony_rec->changed & ((int16_t)(1 << goods_))))
                continue;
            amts -= 100;
        }
        if (amts >= 75)
            flag_f = 1;
        if (amts >= 0) {
            valuev += (int32_t)amts * g_goods_value[nation][goods_];
            loads_f += good_loadsk;
        }
    }
    if (flag_f != 0) {
        g_colony_tally[nation]++;
        valuev += g_cur_colony_rec->turns_since_ship * 8;
        valuev = min(valuev, 32767L);
        add_pickup(i_, (int16_t)valuev, loads_f, has_troopsv);
    }
}

/* A colony that wants defenders: a plan for more (kind 3), and the units in it stay as its
 * defenders (mission 65), artillery first, then soldiers, then dragoons. */
static void claim_defenders(int16_t nation, int16_t &ux, int16_t head)
{
    int16_t tally_;

    if (g_cur_colony_rec->want_defenders > 0) {
        tally_ = stack_check(head, 10);
        if (g_cur_colony_rec->want_defenders > tally_)
            add_plan(nation, g_cur_colony_rec->x, g_cur_colony_rec->y, PLAN_DEFEND,
                     (char)g_cur_colony_rec->nation == (char)nation
                         ? (int16_t)((g_cur_colony_rec->want_defenders - tally_) + 2)
                         : 2);
        for (ux = head; ux >= 0 && g_cur_colony_rec->want_defenders > 0; ux = next_unit(ux)) {
            if (g_units[ux].type == UNIT_ARTILLERY) {
                g_cur_colony_rec->want_defenders--;
                if (g_cur_colony_rec->want_defenders_threat != 0)
                    g_cur_colony_rec->want_defenders_threat--;
                g_units[ux].mission = AIM_CLAIMED_DEFENDER;
            }
        }
        for (ux = head; ux >= 0 && g_cur_colony_rec->want_defenders > 0; ux = next_unit(ux)) {
            if (g_units[ux].type == UNIT_SOLDIERS && g_units[ux].spec != JOB_SOLDIER) {
                g_cur_colony_rec->want_defenders--;
                if (g_cur_colony_rec->want_defenders_threat != 0)
                    g_cur_colony_rec->want_defenders_threat--;
                g_units[ux].mission = AIM_CLAIMED_DEFENDER;
            }
        }
        for (ux = head; ux >= 0 && g_cur_colony_rec->want_defenders > 0; ux = next_unit(ux)) {
            if (g_units[ux].type == UNIT_SOLDIERS && g_units[ux].spec == JOB_SOLDIER) {
                g_cur_colony_rec->want_defenders--;
                if (g_cur_colony_rec->want_defenders_threat != 0)
                    g_cur_colony_rec->want_defenders_threat--;
                g_units[ux].mission = AIM_CLAIMED_DEFENDER;
            }
        }
        for (ux = head; ux >= 0 && g_cur_colony_rec->want_defenders > 0; ux = next_unit(ux)) {
            if (g_units[ux].type == UNIT_DRAGOONS && g_units[ux].spec != JOB_SOLDIER) {
                g_cur_colony_rec->want_defenders--;
                if (g_cur_colony_rec->want_defenders_threat != 0)
                    g_cur_colony_rec->want_defenders_threat--;
                g_units[ux].mission = AIM_CLAIMED_DEFENDER;
            }
        }
        for (ux = head; ux >= 0 && g_cur_colony_rec->want_defenders > 0; ux = next_unit(ux)) {
            if (g_units[ux].type == UNIT_DRAGOONS && g_units[ux].spec == JOB_SOLDIER) {
                g_cur_colony_rec->want_defenders--;
                if (g_cur_colony_rec->want_defenders_threat != 0)
                    g_cur_colony_rec->want_defenders_threat--;
                g_units[ux].mission = AIM_CLAIMED_DEFENDER;
            }
        }
    }
}

/* A colony of this nation: its square known, a plan to relieve it when besieged or
 * blockaded, its cargo for the ships and its defenders. */
static void own_colony_plans(int16_t nation, int16_t i_, int16_t &ux)
{
    int16_t head;

    g_sketch[g_cur_colony_rec->x >> 2][g_cur_colony_rec->y >> 2] |= 2;
    if (!(g_colonies[i_].status & 0x40))
        return;
    if (g_cur_colony_rec->ai_flags & (COLONY_AI_BESIEGED | COLONY_AI_BLOCKADED))
        add_plan(nation, g_cur_colony_rec->x, g_cur_colony_rec->y, PLAN_NAVAL,
                 (g_cur_colony_rec->ai_flags & COLONY_AI_BLOCKADED) ? 8 : 5);
    colony_pickup(nation, i_, ux, head);
    claim_defenders(nation, ux, head);
}

/* A village: its size counted for its tribe in its region, an attack (kind 4) when the tribe
 * hates the nation, and where the nation has no colony in its region and none claimed, a
 * landing for colonists (kind 1) at the ocean square beside it with most land of its region. */
static void plan_village(int16_t nation, int16_t i_, int16_t (&tribe_sizek)[8][16])
{
    int16_t cnt;
    int16_t nx;
    int16_t besty = 0;
    int16_t region_;
    int16_t dirv;
    int16_t bestx_ = 0;
    int16_t ny2;
    int16_t d2;
    int16_t y_;
    int16_t tvalx;
    int16_t best;
    int16_t x;

    set_village(i_);
    region_ = land_region_at(g_cur_settlement_rec->x, g_cur_settlement_rec->y);
    tvalx = pissed(g_cur_tribe, nation);
    tribe_sizek[g_cur_tribe][region_] += g_cur_settlement_rec->size;
    if ((int16_t)(g_region_colony_count[nation][region_] + g_region_unit_count[nation][region_]) != 0) {
        if (tvalx >= 75 || (get_treaty(nation, g_cur_tribe_nation) & 2))
            add_plan(nation, g_cur_settlement_rec->x, g_cur_settlement_rec->y, PLAN_ATTACK,
                     g_cur_settlement_rec->mission >= 0 ? 4 : 2);
    }
    if (g_land_claim & ((int16_t)(1 << region_)))
        return;
    if (g_sea_claim & ((int16_t)(1 << region_)))
        return;
    if (g_region_colony_count[nation][region_] != 0)
        return;
    bestx_ = -1;
    besty = -1;
    best = -1;
    for (dirv = 0; dirv < 8; dirv++) {
        x = g_cur_settlement_rec->x + g_dir_dx[dirv];
        y_ = g_cur_settlement_rec->y + g_dir_dy[dirv];
        if (terrain_is_ocean(x, y_) != 0 && continent_at(x, y_) == 1) {
            cnt = 0;
            for (d2 = 0; d2 < 8; d2++) {
                nx = g_dir_dx[d2] + x;
                ny2 = g_dir_dy[d2] + y_;
                if (terrain_is_ocean(nx, ny2) == 0 && land_region_at(nx, ny2) == region_)
                    cnt++;
            }
            if (cnt > best) {
                best = cnt;
                bestx_ = x;
                besty = y_;
            }
        }
    }
    if (bestx_ > 0) {
        add_plan(nation, bestx_, besty, PLAN_SETTLE_LANDING, 2);
        g_sea_claim |= (int16_t)(1 << region_);
    }
}

/* A region's state for the nation (g_region_state): 0 when colonies fill it, 6 when there is
 * room, 4 where it is the weaker of the rivals there, 3 where it is the stronger; and the
 * strength the others have there (g_region_pop). */
static void rate_region(int16_t nation, int16_t i_, int16_t (&tribe_sizek)[8][16])
{
    int16_t head;
    int16_t sum2x;
    int16_t nk;
    int16_t cnt_a;
    int16_t cnt_b2;
    int16_t acc;

    cnt_a = cnt_b2 = 0;
    sum2x = 0;
    for (nk = 0; nk < 4; nk++) {
        sum2x += g_region_colony_count[nk][i_];
        if (nation != nk) {
            if (g_region_colony_count[nk][i_] != 0 || g_region_unit_count[nk][i_] != 0) {
                if (TREATY_AT_WAR(get_treaty(nation, nk)) || (get_treaty(nation, nk) & 0x48) != 0x40) {
                    if (g_nation_region[nation][i_] > g_nation_region[nk][i_]
                        || g_region_colony_count[nation][i_] == 0)
                        cnt_a++;
                    else
                        cnt_b2++;
                }
            }
        }
    }
    for (nk = 4; nk < 12; nk++) {
        set_tribe(nk - 4);
        if (g_tribe_region[g_cur_tribe][i_] != 0 || tribe_sizek[g_cur_tribe][i_] != 0) {
            if (pissed(g_cur_tribe, nation) >= TRIBE_ATTITUDE_WAR || (get_treaty(nation, nk) & 2)) {
                if (g_nation_region[nation][i_] > g_tribe_region[g_cur_tribe][i_]
                    || g_region_colony_count[nation][i_] == 0)
                    cnt_a++;
                else
                    cnt_b2++;
            }
        }
    }
    g_region_state[nation][i_] =
        ((int16_t)((g_region_colony_count[nation][i_] + sum2x) * 20) > g_region_size[i_]) ? 0 : 6;
    if (cnt_a != 0)
        g_region_state[nation][i_] = 4;
    if (cnt_b2 != 0)
        g_region_state[nation][i_] = 3;
    if (g_region_unit_count[nation][i_] == 0 && g_region_colony_count[nation][i_] == 0)
        g_region_state[nation][i_] = 4;
    for (head = 0; g_game.colony_count > head; head++) {
        set_colony(head);
        if ((char)g_cur_colony_rec->nation == (char)nation)
            continue;
        if (land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y) != i_)
            continue;
        g_region_pop[i_] = max(g_region_pop[i_], g_cur_colony_rec->pop);
    }
    acc = 0;
    for (nk = 0; nk < 4; nk++) {
        if (nk == nation)
            continue;
        acc += g_region_unit_count[nk][i_];
    }
    acc = min(acc, 4);
    g_region_pop[i_] = max(g_region_pop[i_], acc);
}

/* A unit of the nation free for a plan takes the one nearest for its priority that its type
 * can serve (mission 49, or 116 and 105 to found a colony and to land soldiers); each plan
 * taken weighs more for the next (weight). */
static void assign_plan(int16_t nation, int16_t &ux, int16_t scale, int16_t (&weight)[64])
{
    int16_t region_;
    int16_t best_slotk;
    int16_t i_;
    int16_t score;
    int16_t y_;
    int16_t acc;
    int16_t best;
    int16_t x;

    if (g_units[ux].mission == AIM_CLAIMED_DEFENDER)
        return;
    if (g_units[ux].orders < 10)
        g_units[ux].mission = AIM_UNASSIGNED;
    if (g_units[ux].orders != ORDERS_NONE && g_units[ux].orders != ORDERS_FORTIFY
        && g_units[ux].orders != ORDERS_FORTIFIED)
        return;
    if (g_units[ux].mission == AIM_SETTLE_LANDING || g_units[ux].mission == AIM_ARMY_LANDING)
        g_units[ux].mission = AIM_UNASSIGNED;
    best = 9999;
    best_slotk = -1;
    x = g_units[ux].x;
    y_ = g_units[ux].y;
    region_ = land_region_at(x, y_);
    if (g_units[ux].type == UNIT_SOLDIERS || g_units[ux].type == UNIT_DRAGOONS) {
        acc = g_region_unit_count[nation][region_];
        if (acc < 3) {
            if (acc < 2)
                return;
            if (g_region_colony_count[nation][region_] == 0)
                return;
        }
    }
    for (i_ = 0; i_ < 64; i_++) {
        if (g_plans[nation][i_].kind != -1) {
            if ((unit_type_of(ux).bits & ((int16_t)(1 << g_plans[nation][i_].kind))) != 0) {
                if (land_region_at(map_coord(g_plans[nation][i_].x), map_coord(g_plans[nation][i_].y))
                        == region_
                    || unit_is_ship(ux)) {
                    if (g_plans[nation][i_].kind == PLAN_SETTLE_LANDING && !(g_units[ux].flags2 & 4))
                        continue;
                    if (g_plans[nation][i_].kind == PLAN_ARMY_LANDING && !(g_units[ux].flags2 & 8))
                        continue;
                    score = (int16_t)(map_dist(x, y_, map_coord(g_plans[nation][i_].x),
                                               map_coord(g_plans[nation][i_].y))
                                      * weight[i_])
                        / (g_plans[nation][i_].priority + 1);
                    if (g_units[ux].orders == ORDERS_FORTIFY || g_units[ux].orders == ORDERS_FORTIFIED) {
                        if (!unit_is_ship(ux)) {
                            if (is_colony(x, y_) >= 0)
                                continue;
                            if (g_plans[nation][i_].priority <= 2
                                || ((int16_t)(g_plans[nation][i_].priority * scale) < score
                                    && weight[i_] != scale))
                                continue;
                        }
                    }
                    if (score < best && g_plans[nation][i_].priority * 3 >> 1 >= score / scale) {
                        best = score;
                        best_slotk = i_;
                    }
                }
            }
        }
    }
    if (best_slotk >= 0) {
        g_units[ux].mission = AIM_TO_PLAN;
        if (g_plans[nation][best_slotk].kind == PLAN_SETTLE_LANDING)
            g_units[ux].mission = AIM_SETTLE_LANDING;
        else if (g_plans[nation][best_slotk].kind == PLAN_ARMY_LANDING)
            g_units[ux].mission = AIM_ARMY_LANDING;
        g_units[ux].orders = ORDERS_MISSION;
        g_units[ux].dest_x = g_plans[nation][best_slotk].x;
        g_units[ux].dest_y = g_plans[nation][best_slotk].y;
        if (g_plans[nation][best_slotk].kind != PLAN_ATTACK)
            weight[best_slotk]++;
    }
}

/* A European nation's plans for its turn: its units marked, the plans (g_plans) its colonies,
 * the others' colonies, the villages and the regions call for, and its units given them. */
void plan_strategy(int16_t nation)
{
    DOS_LOCAL(int16_t, dys, );
    DOS_LOCAL(int16_t, ux, );
    int16_t found_e;
    int16_t i_;
    int16_t scale;
    DOS_LOCAL(int16_t, tribe_sizek, [8][16]);
    DOS_LOCAL(int16_t, weight, [64]);

    set_europe(nation);
    memset(g_sketch.bytes(), 0, g_sketch.size());
    memset(g_region_unit_tally, 0, 16);
    memset(g_region_pop, 0, 16);
    memset(tribe_sizek, 0, 256);
    scale = minimax(g_nation_unit_count[nation] >> 3, 3, 99);
    for (i_ = 0; i_ < 64; i_++)
        weight[i_] = scale;
    found_e = 0;
    for (ux = 0; g_game.unit_count > ux; ux++) {
        if ((char)unit_nation(ux) == (char)nation) {
            prepare_unit(nation, ux, found_e);
        } else if (unit_is_ship(ux)) {
            if (g_units[ux].type != UNIT_FRIGATE || (g_game.game_flags & GAMEFLAG_INDEPENDENCE)) {
                if ((g_units[ux].flags & UNIT_SEEN_BY(nation)) != 0) {
                    if (TREATY_AT_WAR(get_treaty(nation, unit_nation(ux)))
                        || g_units[ux].type == UNIT_PRIVATEER)
                        add_plan(nation, g_units[ux].x, g_units[ux].y, PLAN_NAVAL, 3);
                }
            }
        }
    }
    clear_pickup();
    g_land_claim = 0;
    g_sea_claim = 0;
    for (i_ = 0; g_game.colony_count > i_; i_++) {
        set_colony(i_);
        if ((char)g_cur_colony_rec->nation != (char)nation) {
            plan_against_colony(nation, i_, ux, dys);
        } else {
            own_colony_plans(nation, i_, ux);
        }
    }
    for (i_ = 0; g_game.settlement_count > i_; i_++) {
        plan_village(nation, i_, tribe_sizek);
    }
    for (i_ = 0; i_ < 16; i_++) {
        rate_region(nation, i_, tribe_sizek);
    }
    for (ux = 0; g_game.unit_count > ux; ux++) {
        if ((char)unit_nation(ux) == (char)nation) {
            assign_plan(nation, ux, scale, weight);
        }
    }
}

void order_to(int16_t u, int16_t mission, int16_t dest_x, int16_t dest_y)
{
    g_units[u].mission = mission;
    g_units[u].orders = ORDERS_MISSION;
    g_units[u].dest_x = dest_x;
    g_units[u].dest_y = dest_y;
}

/* What plan_move (below) knows of its unit and has decided so far, shared by its steps. The
 * references are plan_move's own locals: they live on the DOS stack (DOS_LOCAL) and stay in its
 * frame, in the original's order. The rest start at zero, as the original's zeroed frame did.
 * The ones most steps read:
 *   wantworkk    the unit looks for work: a colony site, a colony to join, land to explore
 *   ismissions   it is on its way to one of its nation's plans (mission 116 or 105)
 *   regstatex    its region's state for its nation (0: its colonies fill the region; 4: rivals)
 *   aggrl        it carries goods; aggr2z: it carries passengers
 *   nland        a ship's passengers; n3v, n4u: the pioneers and the soldiers among them
 *   dirz         the direction it moves in, 8 to stay */
struct MovePlan {
    int16_t &ismissions, &bonusz, &routetotalq, &hnn, &tyx, &anymoveds, &plane3d, &n3v, &n4u, &maxtype_,
        &tblmax_, &vill_angerd, &terrain, &regions, &amounts, &isshipw, &mycoldist_, &mycolregion_,
        &regstatex, &wantworkk, &occupant, &attqn, &ctype, &dirz, &anycoldist_, &ddq, &cell, &villdistq,
        &flags_, &tm1k, &v7a_, &ys, &iswaterm, &aggr2z, &dd2n, &aggrl;
    char (&cargo)[16];
    int16_t &good, &nland;
    int16_t u = 0;          /* the unit */
    int16_t nationd = 0;    /* its nation */
    int16_t xs = 0;         /* its square (and ys) */
    int16_t anycolw = 0;    /* the closest colony, anyone's */
    int16_t mycol = 0;      /* the closest colony of its nation */
    int16_t vill = 0;       /* the closest village */
    int16_t rivers = 0;     /* its square has a river */
    int16_t improvedb = 0;  /* its square has a road */
    int16_t retflagv = 0;   /* a defender its colony can spare: it stays only if it finds no fight */
    int16_t idle = 0;       /* how long it has looked for a colony site, and its region's crowding */
    int16_t attackdirv = 0; /* the direction chosen is an attack */
    int16_t v_das = 0;      /* the original's debug trace (bad_defense), never on */
};

/* What plan_move does after one of its steps. */
enum MoveNext {
    NEXT_STEP,   /* nothing decided: the next step */
    NEXT_RETRY,  /* look for a colony site again */
    NEXT_ROAM,   /* on to choosing a square to move to */
    NEXT_MOVE,   /* dirz is chosen: take it */
    NEXT_ORDERS, /* the unit has its orders: the last checks */
    NEXT_GONE,   /* the unit is gone, or joined a colony: plan_move returns 1 */
};

/* Where the unit stands: the colonies and the village closest to it, the tribe's mood, its
 * square and region. NEXT_ORDERS when it has orders to carry out, or is off the map. */
static MoveNext survey_square(MovePlan &p)
{
    int16_t &ismissions = p.ismissions, &routetotalq = p.routetotalq, &vill_angerd = p.vill_angerd,
            &regions = p.regions, &isshipw = p.isshipw, &mycoldist_ = p.mycoldist_,
            &mycolregion_ = p.mycolregion_, &regstatex = p.regstatex, &attqn = p.attqn, &dirz = p.dirz,
            &anycoldist_ = p.anycoldist_, &villdistq = p.villdistq, &ys = p.ys, &iswaterm = p.iswaterm,
            &u = p.u, &nationd = p.nationd, &xs = p.xs, &anycolw = p.anycolw, &mycol = p.mycol,
            &vill = p.vill, &rivers = p.rivers, &improvedb = p.improvedb;
    int16_t terrainx;

    nationd = unit_nation(u);
    if (g_units[u].orders != ORDERS_NONE && g_units[u].orders != ORDERS_FORTIFY
        && g_units[u].orders != ORDERS_FORTIFIED && g_units[u].orders < 10)
        return NEXT_ORDERS;
    xs = g_units[u].x;
    ys = g_units[u].y;
    dirz = 8;
    if (on_map(xs, ys) == 0) {
        g_units[u].mission = AIM_OFF_MAP;
        return NEXT_ORDERS;
    }
    ismissions = ((int16_t)g_units[u].mission == AIM_SETTLE_LANDING
                  || (int16_t)g_units[u].mission == AIM_ARMY_LANDING);
    zoc(xs, ys, nationd);
    anycolw = find_close_colony(xs, ys, -1, -1);
    anycoldist_ = g_nearest_dist;
    land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
    mycol = find_close_colony(xs, ys, nationd, -1);
    mycoldist_ = g_nearest_dist;
    if (mycol >= 0)
        mycolregion_ = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
    else
        mycolregion_ = -2;
    vill = find_close_village(xs, ys, -1, -1);
    villdistq = g_nearest_dist;
    land_region_at(g_cur_settlement_rec->x, g_cur_settlement_rec->y);
    attqn = piss_factor(pissed(g_cur_tribe, nationd));
    vill_angerd = g_cur_settlement_rec->anger[nationd];
    find_close_colony(xs, ys, nationd, -2);
    isshipw = unit_is_ship(u);
    terrainx = terrain_at(xs, ys);
    iswaterm = (terrainx == TERRAIN_OCEAN || terrainx == TERRAIN_SEA_LANE);
    rivers = map_get(xs, ys) & MAP0_RIVER;
    improvedb = road_at(xs, ys);
    regions = land_region_at(xs, ys);
    if (regions >= 0)
        regstatex = g_region_state[nationd][regions];
    else
        regstatex = 5;
    resource_at(xs, ys);
    routetotalq = unit_build_another(nationd, u);
    return NEXT_STEP;
}

/* Whether the unit looks for work (wantworkk): pioneers and colonists do, soldiers far from
 * danger and scouts now and then; never in the War of Independence. */
static void decide_work(MovePlan &p)
{
    int16_t &routetotalq = p.routetotalq, &regions = p.regions, &isshipw = p.isshipw,
            &mycoldist_ = p.mycoldist_, &mycolregion_ = p.mycolregion_, &regstatex = p.regstatex,
            &wantworkk = p.wantworkk, &anycoldist_ = p.anycoldist_, &ys = p.ys, &u = p.u,
            &nationd = p.nationd, &xs = p.xs, &mycol = p.mycol;

    wantworkk = (g_units[u].type == UNIT_PIONEERS || g_units[u].type == UNIT_COLONISTS);
    if ((int16_t)g_units[u].spec == JOB_CONVERT)
        wantworkk = 0;
    if (g_units[u].type == UNIT_SOLDIERS || g_units[u].type == UNIT_DRAGOONS) {
        if (g_units[u].orders == ORDERS_NONE)
            wantworkk = 1;
        if (g_units[u].orders == ORDERS_MISSION) {
            if (map_dist(xs, ys, g_units[u].dest_x, g_units[u].dest_y) > 12)
                wantworkk = 1;
        }
        if (region_build_factor(nationd, regions) > 2)
            wantworkk = 1;
        if (menaced(xs, ys, nationd, 0) >= 0)
            wantworkk = 0;
        if ((int16_t)g_units[u].spec == JOB_SOLDIER)
            wantworkk = 0;
        if (g_region_colony_count[nationd][regions] == 0 && g_region_attack[nationd][regions] < 8)
            wantworkk = 1;
        if (g_units[u].type == UNIT_DRAGOONS && (g_region_flags[regions] & REGION_RIVAL_COLONY))
            wantworkk = 0;
    }
    if (g_units[u].type == UNIT_SCOUTS) {
        if ((int16_t)g_units[u].mission == AIM_TO_SITE)
            wantworkk = 1;
        if (regstatex == 0)
            wantworkk = 0;
        if (g_region_colony_count[nationd][regions] == 0 && g_game.turn_counter % 15 == 0)
            wantworkk = 1;
        if (mycoldist_ > 12 && anycoldist_ > 2)
            wantworkk = 1;
        if (menaced(xs, ys, nationd, 0) >= 0 || g_game.year > 1650)
            wantworkk = 0;
    }
    if (isshipw == 0 && unit_type_of(u).attack > 1 && (int16_t)unit_home(u) < 0 && mycoldist_ <= 8
        && mycolregion_ == regions)
        unit_home(u) = mycol;
    wantworkk = (wantworkk != 0 && routetotalq != 0);
    if (g_units[u].type == UNIT_COLONISTS && mycoldist_ == 0) {
        set_colony(mycol);
        if (g_cur_colony_rec->ai_flags & COLONY_AI_HAS_ROOM)
            wantworkk = 0;
    }
    if (wantworkk != 0 && regions >= 0) {
        if (++g_region_unit_tally[regions] > (g_units[u].type == UNIT_COLONISTS ? 2 : 3))
            wantworkk = 0;
    }
    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
        wantworkk = 0;
}

/* Whether a ship carries goods (aggrl) and passengers (aggr2z): a man-o-war carries no goods,
 * a frigate none when its nation has cargo ships enough or a foreigner is next to it, a
 * privateer only while colonies are blockaded. */
static void cargo_duties(MovePlan &p)
{
    int16_t &ys = p.ys, &aggr2z = p.aggr2z, &aggrl = p.aggrl, &good = p.good, &u = p.u, &nationd = p.nationd,
            &xs = p.xs;

    aggrl = 1;
    if (g_units[u].type == UNIT_MAN_O_WAR)
        aggrl = 0;
    if (g_units[u].type == UNIT_FRIGATE) {
        good = g_nation_cargo_capacity[nationd];
        good -= (int16_t)(g_unit_tally[nationd][g_units[u].type] * 3);
        good -= g_unit_tally[nationd][UNIT_PRIVATEER];
        if (good >= 4)
            aggrl = 0;
        if (zoc_4(xs, ys, nationd) != 0)
            aggrl = 0;
    }
    if (g_units[u].type == UNIT_PRIVATEER)
        aggrl = (g_colonies_blockaded > 1 || g_pop_blockaded > 6);
    aggr2z = aggrl;
    if (g_units[u].type == UNIT_MAN_O_WAR) {
        if ((u & 1) != 0 || g_unit_tally[nationd][UNIT_MAN_O_WAR] == 1)
            aggr2z = 1;
    }
}

/* A soldier in its colony, which wants defenders: it stays as one (mission 71), unless the
 * colony has another, when it goes on to look for a fight (retflagv). */
static MoveNext defend_colony(MovePlan &p)
{
    int16_t &isshipw = p.isshipw, &mycoldist_ = p.mycoldist_, &dirz = p.dirz, &u = p.u, &mycol = p.mycol,
            &retflagv = p.retflagv, &v_das = p.v_das;
    int16_t defendersx;
    int16_t saveux;

    if (v_das != 0)
        bad_defense(LIT("AI1"), 0, 0, 0);
    if (isshipw == 0 && unit_type_of(u).attack > 1 && g_units[u].type != UNIT_DRAGOONS
        && g_units[u].type != UNIT_CAVALRY && mycoldist_ == 0) {
        set_colony(mycol);
        if ((int16_t)g_cur_colony_rec->want_defenders > 0
            || (int16_t)g_units[u].mission == AIM_CLAIMED_DEFENDER) {
            defendersx = 0;
            saveux = u;
            for (u = top_unit(u); u >= 0; u = next_unit(u)) {
                if (unit_type_of(u).attack > 1 && !unit_is_ship(u) && g_units[u].type != UNIT_DRAGOONS
                    && g_units[u].type != UNIT_CAVALRY)
                    defendersx++;
            }
            u = saveux;
            if ((int16_t)g_units[u].mission != AIM_CLAIMED_DEFENDER) {
                if (defendersx > 1) {
                    retflagv = 1;
                    return NEXT_ROAM;
                }
                g_cur_colony_rec->want_defenders--;
                g_units[u].mission = AIM_DEFENDER;
            }
            dirz = 8;
            return NEXT_MOVE;
        }
    }
    return NEXT_STEP;
}

/* In a region its colonies fill, a pioneer or a soldier goes to its colony and stays
 * (mission 86). */
static MoveNext stay_home(MovePlan &p)
{
    int16_t &ismissions = p.ismissions, &regions = p.regions, &isshipw = p.isshipw,
            &mycoldist_ = p.mycoldist_, &mycolregion_ = p.mycolregion_, &regstatex = p.regstatex,
            &dirz = p.dirz, &u = p.u, &mycol = p.mycol, &v_das = p.v_das;

    if (v_das != 0)
        bad_defense(LIT("AI2"), 0, 0, 0);
    if (regstatex == 0 && ismissions == 0 && isshipw == 0
        && (g_units[u].type == UNIT_PIONEERS || unit_type_of(u).attack > 1) && mycolregion_ == regions) {
        if (mycoldist_ != 0) {
            set_colony(mycol);
            order_to(u, AIM_STAY_HOME, g_cur_colony_rec->x, g_cur_colony_rec->y);
            return NEXT_ORDERS;
        } else {
            g_units[u].mission = AIM_STAY_HOME;
            dirz = 8;
            return NEXT_MOVE;
        }
    }
    return NEXT_STEP;
}

/* Next to a village: a scout goes in to speak with the chief, a servant or a free colonist
 * to be taught (mission 76), if the tribe is not angry. */
static MoveNext visit_village(MovePlan &p)
{
    int16_t &vill_angerd = p.vill_angerd, &attqn = p.attqn, &dirz = p.dirz, &villdistq = p.villdistq,
            &ys = p.ys, &u = p.u, &xs = p.xs, &v_das = p.v_das;

    if (v_das != 0)
        bad_defense(LIT("AI3"), 0, 0, 0);
    if (g_units[u].type == UNIT_SCOUTS && villdistq == 1
        && !(g_cur_settlement_rec->flags & SETTLEMENT_CHIEF_SPOKE) && attqn < 25 && vill_angerd == 0) {
        dirz = which_move(g_cur_settlement_rec->x - xs, g_cur_settlement_rec->y - ys);
        g_units[u].mission = AIM_ENTER_VILLAGE;
        return NEXT_MOVE;
    }
    if (v_das != 0)
        bad_defense(LIT("AI4"), 0, 0, 0);
    if (is_colonist(u) && unit_type_of(u).attack <= 1 && g_units[u].type != UNIT_SCOUTS
        && g_units[u].type != UNIT_MISSIONARIES
        && ((int16_t)g_units[u].spec == JOB_COLONIST_ALT
            || (int16_t)g_units[u].spec == JOB_INDENTURED_SERVANT)
        && villdistq == 1 && !(g_cur_settlement_rec->flags & SETTLEMENT_TAUGHT) && attqn < 25
        && vill_angerd < 64) {
        dirz = which_move(g_cur_settlement_rec->x - xs, g_cur_settlement_rec->y - ys);
        g_units[u].mission = AIM_ENTER_VILLAGE;
        return NEXT_MOVE;
    }
    return NEXT_STEP;
}

/* What a colony at txx, tyx would be worth to the unit (ds); false where none can be:
 * off its region, taken, a mountain, far from the ocean, too close to a colony or to another
 * unit building one. Colonies and villages near it cost, a good site and its idling pay. */
static bool site_value(MovePlan &p, int16_t txx, int16_t bandx, int16_t &ds)
{
    int16_t &tyx = p.tyx, &plane3d = p.plane3d, &tblmax_ = p.tblmax_, &regions = p.regions,
            &wantworkk = p.wantworkk, &occupant = p.occupant, &ddq = p.ddq, &dd2n = p.dd2n, &u = p.u,
            &nationd = p.nationd, &anycolw = p.anycolw, &vill = p.vill, &idle = p.idle;
    int16_t nxn;
    int16_t freeflagx;
    int16_t adjocean;
    int16_t nyn;
    int16_t dists;
    int16_t vregionn;
    int16_t base;
    int16_t saveux;
    int16_t limit;
    int16_t score;

    if (on_map(txx, tyx) == 0)
        return false;
    occupant = is_anything(txx, tyx);
    if (occupant >= 0 && occupant != nationd)
        return false;
    if (land_region_at(txx, tyx) != regions)
        return false;
    plane3d = site_get(txx, tyx) & 0xf;
    ds = plane3d << 2;
    if (txx == 0 && tyx == 0)
        ds += 16;
    if (terrain_at(txx, tyx) == TERRAIN_MOUNTAINS)
        return false;
    adjocean = water_access(txx, tyx);
    if (adjocean != 0) {
        if (continent_at(g_ocean_x, g_ocean_y) != 1)
            adjocean = 0;
    }
    if (adjocean == 0) {
        plane3d = 0;
        if (dd2n == 8)
            ds = 0;
        return false;
    }
    find_close_colony(txx, tyx, -1, regions);
    if (g_cur_colony_idx >= 0) {
        if (g_nearest_dist <= 1)
            return false;
        if (g_cur_colony_rec->nation != (uint8_t)nationd) {
            if (g_nearest_dist == 2)
                ds -= 20;
            limit = 7;
            if (g_region_colony_count[nationd][regions] < 1)
                limit = 5;
            dists = g_nearest_dist;
            if (dists < limit)
                ds -= (int16_t)((limit - dists) * (limit - dists));
        } else {
            if (g_nearest_dist == 2)
                return false;
            limit = 9;
            dists = g_nearest_dist;
            if (dists < limit)
                ds -= (int16_t)((limit - dists) * (limit - dists));
        }
    }
    set_colony(anycolw);
    freeflagx = 1;
    saveux = u;
    for (ddq = 0; freeflagx != 0 && ddq < 9; ddq++) {
        nxn = g_dir_dx[ddq] + txx;
        nyn = g_dir_dy[ddq] + tyx;
        u = top_unit_in_square(nxn, nyn);
        while (u >= 0) {
            if (g_units[u].orders == ORDERS_BUILD_COLONY && u != saveux)
                freeflagx = 0;
            u = next_unit(u);
        }
    }
    u = saveux;
    if (freeflagx == 0)
        return false;
    find_close_village(txx, tyx, -1, -1);
    if (g_cur_settlement >= 0) {
        vregionn = land_region_at(g_cur_settlement_rec->x, g_cur_settlement_rec->y);
        dists = g_nearest_dist;
        if (g_region_colony_count[nationd][vregionn] == 0)
            dists++;
        if (dists < 6) {
            base = ((piss_factor(pissed(g_cur_tribe, nationd)) + g_cur_tribe_rec->level) + 3) << 1;
            if (regions != vregionn)
                base = base >> 1;
            score = 0;
            score += base >> 1;
            if (dists <= 4)
                score += base;
            if (dists <= 3)
                score += (int16_t)(base * 2);
            if (dists <= 2)
                score += (int16_t)(base << 2);
            if (dists <= 1)
                score += (int16_t)(base << 3);
            if (g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL)
                score = score * 2;
            if (nationd == NATION_FRANCE)
                score = score >> 1;
            if (has_father(nationd, FATHER_POCAHONTAS))
                score = score >> 1;
            if (nationd == NATION_SPAIN)
                score = score >> 2;
            if (idle > 40)
                score = score >> 1;
            score -= g_region_attack[nationd][vregionn];
            score = max(score, 0);
            ds -= score;
        }
    }
    set_village(vill);
    if (wantworkk != 0 && plane3d >= 4) {
        if (g_region_colony_count[nationd][regions] == 0)
            ds += ds >> 1;
        if (g_units[u].type == UNIT_COLONISTS)
            ds = ds * 2;
        ds += idle >> bandx;
        if (tblmax_ != 0)
            ds += 16;
    }
    return true;
}

/* A unit looking for work and no work in hand looks for a colony site near it, the further
 * the longer it has looked (idle): there it builds one, or it goes there (mission 50). */
static MoveNext look_for_site(MovePlan &p)
{
    int16_t &routetotalq = p.routetotalq, &tyx = p.tyx, &plane3d = p.plane3d, &regions = p.regions,
            &wantworkk = p.wantworkk, &dirz = p.dirz, &ys = p.ys, &u = p.u, &nationd = p.nationd, &xs = p.xs,
            &idle = p.idle, &v_das = p.v_das;
    int16_t txx;
    int16_t bestp3s;
    int16_t bestx;
    int16_t ds;
    int16_t besty;
    int16_t best_;
    int16_t bandx;
    int16_t radius;

    if (v_das != 0)
        bad_defense(LIT("AI5"), 0, 0, 0);
    if (wantworkk != 0) {
        if (g_units[u].hold.w.work_turns != 0) {
            g_units[u].hold.w.work_turns--;
            return NEXT_STEP;
        }
        g_units[u].hold.w.work_dir = 0xff;
        if (routetotalq != 0 && g_units[u].hold.amount[0] < 127)
            g_units[u].hold.amount[0]++;
        idle = g_units[u].hold.amount[0] + (g_region_pop[regions] << 3);
    }
    if (wantworkk != 0) {
        dirz = 8;
        best_ = -999;
        bestp3s = 0;
        bandx = 3;
        if (g_region_farmland[regions] <= 8)
            bandx = 0;
        else if (g_region_farmland[regions] <= 24)
            bandx = 1;
        else if (g_region_farmland[regions] <= 48)
            bandx = 2;
        radius = 3;
        if (idle >= 32)
            radius = 2;
        if (idle >= 64)
            radius = 1;
        for (tyx = ys - radius; (int16_t)(ys + radius) >= tyx; tyx++) {
            for (txx = xs - radius; (int16_t)(xs + radius) >= txx; txx++) {
                if (!site_value(p, txx, bandx, ds))
                    continue;
                if (ds >= best_) {
                    best_ = ds;
                    bestp3s = plane3d;
                    bestx = txx;
                    besty = tyx;
                }
            }
        }
        if (bestp3s > 0) {
            if (wantworkk != 0) {
                if (xs == bestx && ys == besty) {
                    g_units[u].orders = ORDERS_BUILD_COLONY;
                    return NEXT_ORDERS;
                } else {
                    order_to(u, AIM_TO_SITE, bestx, besty);
                    return NEXT_ORDERS;
                }
            } else {
                add_strategy(nationd, g_dir_dx[dirz] + xs, g_dir_dy[dirz] + ys, PLAN_COLONY_SITE, 2);
            }
        }
    }
    return NEXT_STEP;
}

/* A colonist with no site to found joins the nearest colony of its region with room: in it, or
 * on its way (mission 51). With none, in a colony it takes tools as a pioneer (mission 61);
 * elsewhere it looks for a site after all (NEXT_RETRY). */
static MoveNext join_colony(MovePlan &p)
{
    int16_t &regions = p.regions, &mycoldist_ = p.mycoldist_, &wantworkk = p.wantworkk, &ys = p.ys, &u = p.u,
            &nationd = p.nationd, &xs = p.xs, &v_das = p.v_das;
    int16_t bestcolz;
    int16_t ds;
    int16_t defendersx;
    int16_t ci_;
    int16_t ringtx;
    int16_t best_;

    if (v_das != 0)
        bad_defense(LIT("AI6"), 0, 0, 0);
    if (g_units[u].type == UNIT_COLONISTS && wantworkk == 0) {
        bestcolz = -1;
        best_ = 9999;
        for (ci_ = 0; g_game.colony_count > ci_; ci_++) {
            set_colony(ci_);
            if (g_cur_colony_rec->nation != (uint8_t)nationd)
                continue;
            if (land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y) != regions)
                continue;
            if (!(g_cur_colony_rec->ai_flags & COLONY_AI_HAS_ROOM) && (int16_t)g_units[u].spec != JOB_CONVERT)
                continue;
            ringtx = colony_max_size();
            ringtx = min(ringtx, 16);
            ds = map_dist(xs, ys, g_cur_colony_rec->x, g_cur_colony_rec->y) >> 1;
            defendersx = ringtx - (int16_t)g_cur_colony_rec->pop;
            if (defendersx > 0)
                ds = defendersx * ds;
            if ((char)g_cur_colony_rec->pop >= (char)ringtx)
                ds = ds * 2;
            if ((int16_t)(stack_check(top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y), 2)
                          + (int16_t)g_cur_colony_rec->pop)
                >= (int16_t)(ringtx + 2))
                continue;
            if (ds < best_) {
                best_ = ds;
                bestcolz = ci_;
            }
        }
        if (bestcolz >= 0) {
            set_colony(bestcolz);
            if (g_units[u].x == g_cur_colony_rec->x && g_units[u].y == g_cur_colony_rec->y) {
                end_unit_turn(u);
                colony_add_unit_2(bestcolz, u);
                return NEXT_GONE;
            } else {
                order_to(u, AIM_JOIN_COLONY, g_cur_colony_rec->x, g_cur_colony_rec->y);
                return NEXT_ORDERS;
            }
        } else if (mycoldist_ == 0) {
            g_units[u].mission = AIM_TAKE_TOOLS;
            g_units[u].type = UNIT_PIONEERS;
            g_units[u].hold.w.tools = 20;
            end_unit_turn(u);
            return NEXT_ORDERS;
        } else if (!(g_game.game_flags & GAMEFLAG_INDEPENDENCE)) {
            wantworkk = 1;
            return NEXT_RETRY;
        }
    }
    return NEXT_STEP;
}

/* A ship that carries passengers takes aboard, in the room it has (capy), the soldiers not
 * guarding the colony while its region is full (regstatex 0), and the pioneers: they sentry. */
static void board_passengers(MovePlan &p, int16_t &capy)
{
    int16_t &routetotalq = p.routetotalq, &isshipw = p.isshipw, &regstatex = p.regstatex, &aggr2z = p.aggr2z,
            &u = p.u, &nationd = p.nationd;
    int16_t saveux;
    int16_t takex;

    if (isshipw != 0 && aggr2z != 0 && !(g_units[u].flags2 & 0x20)) {
        saveux = u;
        for (u = top_unit(u); u >= 0 && g_colony_tally[nationd] < 25; u = next_unit(u)) {
            if (unit_is_ship(u))
                continue;
            if (unit_type_of(u).size > (uint8_t)capy)
                continue;
            takex = 0;
            if (!unit_is_ship(u) && unit_type_of(u).attack > 1 && (int16_t)g_units[u].mission != AIM_DEFENDER
                && (int16_t)g_units[u].mission != AIM_CLAIMED_DEFENDER && regstatex == 0)
                takex = 1;
            if (g_units[u].type == UNIT_PIONEERS) {
                if (routetotalq == 0 && regstatex != 0)
                    continue;
                takex = 1;
            }
            if (takex != 0) {
                g_units[u].orders = ORDERS_SENTRY;
                capy -= unit_type_of(u).size;
            }
        }
        u = saveux;
        g_colony_tally[nationd] = 0;
    }
}

/* Then goods, one hold at a time while it has room: a ship the colony's best by their price
 * in Europe, a wagon train 50 or more of one its nation sells cheap. */
static void load_goods(MovePlan &p, int16_t capy)
{
    int16_t &amounts = p.amounts, &isshipw = p.isshipw, &aggrl = p.aggrl, &good = p.good, &u = p.u,
            &nationd = p.nationd, &mycol = p.mycol;
    int16_t bestcolz;
    int16_t ds;
    int16_t defendersx;
    int16_t saveux;
    int16_t ringtx;
    int16_t best_;

    while (capy != 0 && aggrl != 0) {
        bestcolz = -1;
        best_ = -1;
        ringtx = get_warehouse();
        for (good = 0; good < 16; good++) {
            amounts = g_cur_colony_rec->stock[good];
            if (amounts >= ringtx && good != GOODS_FOOD)
                amounts = amounts * 2;
            else if (good == GOODS_HORSES) {
                amounts = 25 - (ringtx - amounts);
                amounts = max((int16_t)(amounts - 2), 0);
            }
            if (good == GOODS_LUMBER)
                continue;
            if (good == GOODS_TOOLS || good == GOODS_MUSKETS) {
                if (isshipw == 0)
                    continue;
                if (!(g_cur_colony_rec->changed & ((int16_t)(1 << good))))
                    continue;
                amounts -= 100;
            }
            if (isshipw != 0 && good == GOODS_TRADE_GOODS)
                continue;
            if (isshipw != 0 && good == GOODS_FOOD)
                continue;
            if (amounts == 0)
                continue;
            if (isshipw != 0)
                ds = g_goods_value[nationd][good] * amounts;
            else {
                ds = g_goods_value[nationd][good];
                while (ds >= 2 && rand_range(0, 3) == 0)
                    ds--;
                saveux = (good == GOODS_TRADE_GOODS) ? 8 : 4;
                if (ds < saveux) {
                    defendersx = ds;
                    ds = saveux - ds;
                    ds = amounts * ds;
                    ds -= (int16_t)((defendersx * 5) - 5);
                } else
                    ds = -1;
                if (amounts < 50)
                    ds = -1;
            }
            if (ds > best_) {
                best_ = ds;
                bestcolz = good;
            }
        }
        if (bestcolz >= 0) {
            amounts = min(g_cur_colony_rec->stock[bestcolz], 100);
            if (bestcolz == GOODS_FOOD && amounts > 10 && g_cur_colony_rec->stock[bestcolz] < 110)
                amounts -= 10;
            if (bestcolz == GOODS_HORSES)
                amounts = 25 - (ringtx - g_cur_colony_rec->stock[GOODS_HORSES]);
            if (bestcolz == GOODS_TOOLS || bestcolz == GOODS_MUSKETS)
                amounts = min((int16_t)(g_cur_colony_rec->stock[bestcolz] - 100), amounts);
            amounts = max(amounts, 0);
            /* opencol: the rule option loads what was planned above, a hold at most. The original's
             * rule takes up to 100 again, whatever it planned: the colony's breeding horses, its
             * 100 tools and muskets, its last 10 food (a 1994 bug) */
            if (rule(RULE_AI_LOADS_WHAT_IT_PLANS))
                amounts = min(amounts, 100);
            else
                amounts = min(g_cur_colony_rec->stock[bestcolz], 100);
            g_cur_colony_rec->stock[bestcolz] -= amounts;
            stow_cargo(u, bestcolz, amounts);
            capy--;
            if (isshipw != 0)
                unit_home(u) = mycol;
            if (isshipw == 0)
                g_units[u].hold.w.trade_loaded = 1;
        } else
            capy = 0;
    }
}

/* A ship in a colony, or a wagon train in its home colony, unloads what it carries there and
 * wakes the units sentried with it; a small ship in a blockaded colony waits there a while
 * (mission 67); then it loads. */
static MoveNext load_at_colony(MovePlan &p)
{
    int16_t &isshipw = p.isshipw, &mycoldist_ = p.mycoldist_, &dirz = p.dirz, &good = p.good, &u = p.u,
            &nationd = p.nationd, &mycol = p.mycol, &v_das = p.v_das;
    int16_t saveux;
    int16_t capy;

    if (v_das != 0)
        bad_defense(LIT("AI7"), 0, 0, 0);
    if (unit_type_of(u).holds > 0 && mycoldist_ == 0 && (unit_is_ship(u) || unit_home(u) == mycol)) {
        saveux = u;
        for (u = top_unit(u); u >= 0; u = next_unit(u)) {
            if (g_units[u].orders == ORDERS_SENTRY)
                g_units[u].orders = ORDERS_NONE;
        }
        u = saveux;
        set_colony(mycol);
        set_europe(nationd);
        while (g_units[u].cargo_count != 0) {
            good = unload_cargo(u, 0);
            g_cur_colony_rec->stock[good] += g_cargo_amount;
        }
        if (isshipw != 0)
            unit_home(u) = -1;
        if (isshipw != 0)
            g_cur_colony_rec->turns_since_ship = 0;
        capy = unit_type_of(u).holds - g_units[u].cargo_count;
        if (g_units[u].type == UNIT_WAGON_TRAIN)
            capy = min(capy, 1);
        if (isshipw != 0 && (g_cur_colony_rec->ai_flags & COLONY_AI_BLOCKADED)
            && g_units[u].type < UNIT_GALLEON) {
            g_units[u].counter++;
            if (g_units[u].counter < (10 - unit_type_of(u).holds)) {
                g_units[u].mission = AIM_WAIT_BLOCKADED;
                dirz = 8;
                return NEXT_MOVE;
            }
        }
        board_passengers(p, capy);
        load_goods(p, capy);
    }
    return NEXT_STEP;
}

/* What plan_ship (below) counts aboard its ship, for its steps. Its pioneers (n3v), its
 * soldiers (n4u) and its passengers (nland) are plan_move's. */
struct ShipLoad {
    int16_t n5q = 0;     /* the scouts aboard */
    int16_t n6s = 0;     /* the soldiers, with the colonists armed as soldiers */
    int16_t tots = 0;    /* the others: colonists, unless they go with the pioneers (n3v) */
    int16_t n3copyq = 0; /* the pioneers, before the colonists joined them */
    int16_t tm7 = 0;     /* its square is one of its nation's plans of kind 7 */
    int16_t t74k = 0;    /* the colonists that went with the pioneers, to found a colony */
};

/* Which of a ship's passengers would land on the shore square in direction dd2n (flags_, as
 * the unit types' bits): its pioneers and colonists (0x40), its scouts (0x20), its soldiers
 * (0x10), each where their region has use for them. Each square starts the flags anew. */
static void landing_flags(MovePlan &p, ShipLoad &s)
{
    int16_t &tyx = p.tyx, &n3v = p.n3v, &n4u = p.n4u, &mycoldist_ = p.mycoldist_,
            &mycolregion_ = p.mycolregion_, &occupant = p.occupant, &anycoldist_ = p.anycoldist_,
            &flags_ = p.flags_, &tm1k = p.tm1k, &ys = p.ys, &dd2n = p.dd2n, &u = p.u, &nationd = p.nationd,
            &xs = p.xs, &mycol = p.mycol;
    int16_t &n5q = s.n5q, &n6s = s.n6s, &tm7 = s.tm7, &t74k = s.t74k;
    int16_t txx;
    int16_t vregionn;
    int16_t defendersx;
    int16_t okflagx;

    txx = g_dir_dx[dd2n] + xs;
    tyx = g_dir_dy[dd2n] + ys;
    if (on_map(txx, tyx) == 0)
        return;
    if (terrain_is_ocean(txx, tyx) != 0)
        return;
    occupant = is_anything(txx, tyx);
    if (occupant >= 0 && occupant != nationd)
        return;
    vregionn = land_region_at(txx, tyx);
    flags_ = 0;
    if (g_region_state[nationd][vregionn] == 0)
        return;
    if (tyx < 2 || (int16_t)(g_map_size.h - 3) < tyx)
        return;
    if (g_units[u].orders == ORDERS_MISSION
        && land_region_at(g_units[u].dest_x, g_units[u].dest_y) == vregionn)
        flags_ = -1;
    if (n5q != 0 && g_region_state[nationd][vregionn] != 0) {
        if ((g_region_colony_count[nationd][vregionn] < 1 && g_region_size[vregionn] > 10)
            || (g_region_size[vregionn] >> 3) > g_region_unit_count[nationd][vregionn])
            flags_ |= 0x20;
    }
    if (n3v != 0) {
        if (region_build_factor(nationd, vregionn) > 0)
            flags_ |= 0x40;
        if (g_region_unit_count[nationd][vregionn] == 0)
            flags_ |= 0x40;
        okflagx = 1;
        if (mycol >= 0 && mycolregion_ == vregionn) {
            if (((int16_t)(8 - g_region_colony_count[nationd][vregionn])) > mycoldist_)
                flags_ &= ~0x40;
            if (mycoldist_ >= 12)
                okflagx = 0;
        }
        if (okflagx != 0) {
            defendersx = g_game.turn_counter >> 4;
            if (g_unclaimed_regions != 0
                && (int16_t)(((int16_t)(g_region_colony_count[nationd][vregionn] << 2))
                             + g_region_unit_count[nationd][vregionn])
                    > defendersx
                && g_colony_tally[nationd] < 20)
                flags_ &= ~0x40;
        }
        if (t74k != 0 && g_region_unit_tally[vregionn] > 1)
            flags_ &= ~0x40;
        if (tm7 != 0)
            flags_ |= 0x40;
        if (tm1k != 0)
            flags_ |= 0x40;
        if (g_sea_claim & ((int16_t)(1 << vregionn)))
            flags_ |= 0x40;
    }
    if (n4u != 0 && (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
        && g_region_colony_count[g_game.player_nation][vregionn] != 0)
        flags_ |= 0x10;
    if (n4u != 0 && !(g_game.game_flags & GAMEFLAG_INDEPENDENCE)) {
        if (g_region_state[nationd][vregionn] == 4)
            flags_ |= 0x10;
        if (n6s == 0) {
            defendersx = g_game.turn_counter >> 4;
            if (g_unclaimed_regions != 0
                && (int16_t)(((int16_t)(g_region_colony_count[nationd][vregionn] << 2))
                             + g_region_unit_count[nationd][vregionn])
                    > defendersx
                && g_colony_tally[nationd] < 20)
                flags_ &= ~0x10;
        }
        if (g_region_colony_count[nationd][vregionn] == 0 && (g_region_flags[vregionn] & REGION_RIVAL_COLONY)
            && anycoldist_ < 7)
            flags_ |= 0x10;
        if (g_region_flags[vregionn] & REGION_GARRISONED)
            flags_ |= 0x10;
    }
    if (n4u != 0) {
        if (at_plan(nationd, xs, ys, PLAN_ARMY_LANDING) != 0)
            flags_ |= 0x10;
        if (at_plan(nationd, xs, ys, PLAN_SETTLE_LANDING) != 0)
            flags_ |= 0x10;
        if (g_land_claim & ((int16_t)(1 << vregionn)))
            flags_ |= 0x10;
    }
}

/* The passengers flags_ names go ashore, each to the beach find_beach chooses, until none
 * moves; the ship ends its turn if one did. */
static void land_passengers(MovePlan &p, ShipLoad &s)
{
    int16_t &ismissions = p.ismissions, &anymoveds = p.anymoveds, &dirz = p.dirz, &flags_ = p.flags_,
            &tm1k = p.tm1k, &ys = p.ys, &u = p.u, &nationd = p.nationd, &xs = p.xs, &v_das = p.v_das;
    int16_t &tm7 = s.tm7;
    int16_t moved;
    int16_t saveux;

    if (tm1k != 0 || tm7 != 0)
        ismissions = 0;
    saveux = u;
    moved = 0;
    do {
        if (v_das != 0)
            bad_defense(LIT("h"), 0, 0, 0);
        anymoveds = 0;
        dirz = -1;
        for (u = top_unit(saveux); dirz != 8 && anymoveds == 0 && u >= 0; u = next_unit(u)) {
            if (!unit_is_ship(u)) {
                dirz = find_beach(nationd, xs, ys, flags_ & 0x40, g_units[u].type == UNIT_ARTILLERY);
                if ((uint8_t)(unit_type_of(u).bits & flags_) && dirz != 8) {
                    moved = 1;
                    g_units[u].moves_used = 0;
                    move_a_unit(u, dirz);
                    end_unit_turn(u);
                    if ((char)g_units[u].x != (char)xs || (char)g_units[u].y != (char)ys)
                        anymoveds = 1;
                }
            }
        }
    } while (anymoveds != 0);
    u = saveux;
    if (moved != 0)
        end_unit_turn(u);
}

/* A ship with passengers that stay aboard sails to the colony of its nation that wants them
 * most (mission 52): soldiers where colonies are threatened, colonists where colonies are
 * small and have room. */
static MoveNext sail_with_passengers(MovePlan &p, ShipLoad &s)
{
    int16_t &ismissions = p.ismissions, &tyx = p.tyx, &n3v = p.n3v, &n4u = p.n4u, &flags_ = p.flags_,
            &ys = p.ys, &nland = p.nland, &u = p.u, &nationd = p.nationd, &xs = p.xs;
    int16_t &tots = s.tots, &n3copyq = s.n3copyq;
    int16_t txx;
    int16_t bestx;
    int16_t ds;
    int16_t vregionn;
    int16_t besty;
    int16_t defendersx;
    int16_t ci_;
    int16_t ringtx;
    int16_t best_;
    int16_t mul_;

    if (ismissions == 0) {
        if (tots != 0 || (((int16_t)(nland - n3v) != 0 || g_colony_tally[nationd] >= 25) && flags_ == 0)) {
            bestx = g_units[u].x;
            besty = g_units[u].y;
            best_ = -9999;
            for (ci_ = 0; g_game.colony_count > ci_; ci_++) {
                set_colony(ci_);
                if (g_cur_colony_rec->nation != (uint8_t)nationd)
                    continue;
                if (g_units[u].x == g_cur_colony_rec->x && g_units[u].y == g_cur_colony_rec->y)
                    continue;
                vregionn = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
                if (n3copyq != 0 && g_region_state[nationd][vregionn] == 0)
                    continue;
                ringtx = colony_max_size();
                if (ringtx > 12)
                    ringtx = 16;
                mul_ = 1;
                if (n4u != 0) {
                    ds = 0;
                    if (g_region_state[nationd][vregionn] == 0)
                        continue;
                    defendersx = g_region_flags[land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y)] & 7;
                    defendersx = defendersx << 3;
                    ds += defendersx;
                    if (g_garrisoned_regions != 0 && n4u > 1)
                        ds -= (int16_t)((g_garrisoned_regions * n4u) << 3);
                    if (g_region_colony_count[g_game.player_nation][vregionn] != 0)
                        ds += 50;
                    if (g_cur_colony_rec->ai_flags & COLONY_AI_HAS_SOLDIERS)
                        ds += 60;
                    else if (g_unclaimed_regions > 1 && g_colony_tally[nationd] < 20)
                        ds -= 45;
                    else if (g_cur_colony_rec->ai_flags & COLONY_AI_UNDER_LIMIT)
                        ds += 45;
                    else
                        ds -= 15;
                } else {
                    ds = 17 - min((int16_t)g_cur_colony_rec->pop, 16);
                    ds = ds * ds;
                    ds = ds << 2;
                    ds += (int16_t)(rand_range(0, 8) + 8);
                    ds += (int16_t)((ringtx - (int16_t)g_cur_colony_rec->pop) * 2);
                    if (g_region_colony_count[g_game.player_nation][vregionn] != 0)
                        ds += 20;
                    ds += (g_cur_colony_rec->ai_flags & COLONY_AI_HAS_ROOM) ? 25 : -25;
                }
                ds += (int16_t)g_cur_colony_rec->turns_since_ship;
                if (g_cur_colony_rec->ai_flags & COLONY_AI_BLOCKADED) {
                    if (g_units[u].type != UNIT_FRIGATE)
                        ds -= 50;
                } else if (g_cur_colony_rec->ai_flags & COLONY_AI_BESIEGED) {
                    if (g_units[u].type < UNIT_FRIGATE)
                        ds -= 20 - unit_type_of(u).defence * 2;
                }
                if (!(g_colonies[g_cur_colony_idx].status & 0x40))
                    find_close_colony(g_cur_colony_rec->x, g_cur_colony_rec->y, nationd, -2);
                if (g_cur_colony_idx >= 0) {
                    txx = g_cur_colony_rec->x;
                    tyx = g_cur_colony_rec->y;
                    ds = ds - (((int16_t)(map_dist(xs, ys, txx, tyx) * mul_) >> 1) + 1);
                    if (ds >= best_) {
                        best_ = ds;
                        bestx = txx;
                        besty = tyx;
                    }
                }
            }
            if ((n4u != 0 ? 0 : -999) < best_) {
                order_to(u, 52, bestx, besty);
                return NEXT_ORDERS;
            }
        }
    }
    return NEXT_STEP;
}

/* A ship with cargo sails it to the colony of its nation that wants it most (mission 80);
 * with none, it sells its goods where it is, at the prices in Europe. Full, or with more
 * than one hold of goods, it sails for Europe. */
static MoveNext deliver_cargo(MovePlan &p)
{
    int16_t &ismissions = p.ismissions, &hnn = p.hnn, &maxtype_ = p.maxtype_, &mycoldist_ = p.mycoldist_,
            &ddq = p.ddq, &ys = p.ys, &dd2n = p.dd2n, &good = p.good, &u = p.u, &nationd = p.nationd,
            &xs = p.xs, &mycol = p.mycol;
    char (&cargo)[16] = p.cargo;
    int16_t nxn;
    int16_t freeflagx;
    int16_t nyn;
    int16_t bestcolz;
    int16_t cap;
    int16_t ds;
    int16_t vregionn;
    int16_t best_;

    if (good != 0 && ismissions == 0) {
        if (maxtype_ >= 0) {
            bestcolz = -1;
            best_ = -1;
            for (dd2n = 0; g_game.colony_count > dd2n; dd2n++) {
                set_colony(dd2n);
                if (g_cur_colony_rec->nation != (uint8_t)nationd)
                    continue;
                if (dd2n == mycol && mycoldist_ == 0)
                    continue;
                if (!(g_colonies[dd2n].status & 0x40))
                    continue;
                if ((int16_t)unit_home(u) == dd2n)
                    continue;
                if (maxtype_ == 8) {
                    if (get_warehouse() < (int16_t)(g_cur_colony_rec->stock[GOODS_HORSES] + cargo[8]))
                        continue;
                }
                vregionn = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
                ds = 0;
                cap = get_warehouse();
                freeflagx = 1;
                for (good = 0; good < 16; good++) {
                    if (cargo[good] == 0)
                        continue;
                    if ((g_cur_colony_rec->changed & ((int16_t)(1 << good)))
                        && g_cur_colony_rec->stock[good] >= 100) {
                        freeflagx = 0;
                        break;
                    }
                    if ((int16_t)(g_cur_colony_rec->stock[good] + cargo[good]) >= cap)
                        ds -= (int16_t)(((g_cur_colony_rec->stock[good] + cargo[good]) - cap)
                                        * (g_goods_value[nationd][good] << 2));
                    if ((char)g_cur_colony_rec->wanted_goods == (char)good)
                        ds += (int16_t)(((int16_t)g_cur_colony_rec->turns_since_ship << 2) + 0x20);
                    ds += (int16_t)(cap - (g_cur_colony_rec->stock[good] + 1));
                }
                if (freeflagx == 0)
                    continue;
                if (maxtype_ == 15) {
                    if (g_region_colony_count[g_game.player_nation][vregionn] != 0)
                        ds += 16;
                    for (ddq = 0; ddq < 20; ddq++) {
                        nxn = g_cur_colony_rec->x + g_ring_dx[ddq];
                        nyn = g_cur_colony_rec->y + g_ring_dy[ddq];
                        if (on_map(nxn, nyn) == 0)
                            continue;
                        hnn = is_anything(nxn, nyn);
                        if (hnn >= NATION_EUROPEAN_COUNT)
                            ds += (int16_t)(piss_factor(pissed(hnn - 4, nationd)) << 4);
                        else
                            ds += 24;
                    }
                }
                if (g_cur_colony_rec->ai_flags & COLONY_AI_BLOCKADED) {
                    if (g_units[u].type < UNIT_PRIVATEER)
                        ds -= 0x50 - (unit_type_of(u).defence << 3);
                } else if (g_cur_colony_rec->ai_flags & COLONY_AI_BESIEGED) {
                    if (g_units[u].type < UNIT_PRIVATEER)
                        ds -= 20 - unit_type_of(u).defence * 2;
                }
                ds = ds / ((map_dist(xs, ys, g_cur_colony_rec->x, g_cur_colony_rec->y) >> 2) + 1);
                if (ds >= best_) {
                    best_ = ds;
                    bestcolz = dd2n;
                }
            }
            if (bestcolz >= 0) {
                set_colony(bestcolz);
                order_to(u, AIM_DELIVER_GOODS, g_cur_colony_rec->x, g_cur_colony_rec->y);
                return NEXT_ORDERS;
            }
            while (g_units[u].cargo_count != 0) {
                good = unload_cargo(u, 0);
                traffic_to_europe(good, g_cargo_amount);
                g_cur_nation_rec->gold += (int32_t)((int16_t)(g_goods_value[nationd][good] * g_cargo_amount));
                g_cur_nation_rec->trade_gold[good] +=
                    (int32_t)((int16_t)(g_goods_value[nationd][good] * g_cargo_amount));
                g_cur_nation_rec->trade_tons[good] += (int32_t)g_cargo_amount;
            }
            g_units[u].cargo_count = 0;
        }
        if (unit_type_of(u).holds - g_units[u].cargo_count == 0 || g_units[u].cargo_count > 1) {
            set_course_for_europe(u);
            return NEXT_ORDERS;
        }
    }
    return NEXT_STEP;
}

/* A ship: what it carries and whom, then where it takes them. Its passengers land where
 * their region wants them, or it sails them to a colony; a man-o-war in the War of
 * Independence, or an empty ship with units waiting in Europe, sails for Europe; then its
 * cargo. NEXT_ORDERS when it has its orders. */
static MoveNext plan_ship(MovePlan &p)
{
    ShipLoad s;
    int16_t &ismissions = p.ismissions, &n3v = p.n3v, &n4u = p.n4u, &maxtype_ = p.maxtype_,
            &isshipw = p.isshipw, &ctype = p.ctype, &flags_ = p.flags_, &tm1k = p.tm1k, &ys = p.ys,
            &aggr2z = p.aggr2z, &dd2n = p.dd2n, &good = p.good, &nland = p.nland, &u = p.u,
            &nationd = p.nationd, &xs = p.xs, &v_das = p.v_das;
    char (&cargo)[16] = p.cargo;
    int16_t &n5q = s.n5q, &n6s = s.n6s, &tots = s.tots, &n3copyq = s.n3copyq, &tm7 = s.tm7, &t74k = s.t74k;
    int16_t hfz;
    int16_t defendersx;
    int16_t ci_;

    if (v_das != 0)
        bad_defense(LIT("AI8"), 0, 0, 0);
    if (isshipw != 0) {
        good = g_units[u].cargo_count;
        memset(cargo, 0, 16);
        maxtype_ = -1;
        for (ci_ = 0; ci_ < good; ci_++) {
            ctype = get_cargo(u, ci_);
            if (ctype < GOODS_TRADE_GOODS && ctype != GOODS_HORSES)
                continue;
            if (maxtype_ < ctype)
                maxtype_ = ctype;
            cargo[ctype] += get_cargo_amount(u, ci_);
        }
        if (v_das != 0)
            bad_defense(LIT("a"), 0, 0, 0);
        stack_ship(u);
        nland = stack_check(u, 2) - 1;
        n3v = stack_check(u, 3);
        n4u = stack_check(u, 4);
        n6s = stack_check(u, 6);
        n5q = stack_check(u, 5);
        tots = nland - ((n3v + n4u) + n5q);
        n3copyq = n3v;
        if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
            n4u += stack_check(u, 12);
        relocate_stacked_units(u, xs, ys);
        if (v_das != 0)
            bad_defense(LIT_AT("b", 0x1764), 0, 0, 0);
        tm7 = at_plan(nationd, xs, ys, PLAN_ARMY_LANDING);
        tm1k = at_plan(nationd, xs, ys, PLAN_SETTLE_LANDING);
        hfz = passenger(u);
        if (hfz >= 0) {
            defendersx = build_another_colony(nationd) + unit_build_factor(nationd, hfz, -1);
            if (defendersx > 0) {
                t74k = tots;
                n3v += tots;
                tots = 0;
            } else if (tm1k == 0) {
                tots += n3v;
                n3v = 0;
            }
        }
        if (v_das != 0)
            bad_defense(LIT("c"), n3v, n4u, nland);
        if (nland != 0) {
            flags_ = 0;
            if (n3v != 0 || n4u != 0 || n5q != 0) {
                if (v_das != 0)
                    bad_defense(LIT_AT("d", 0x1768), 0, 0, 0);
                for (dd2n = 0; dd2n < 8; dd2n++) {
                    landing_flags(p, s);
                }
            }
            if (v_das != 0)
                bad_defense(LIT("e"), flags_, g_units_expelled, 0);
            if (g_units_expelled != 0)
                flags_ = 0;
            if (flags_ != 0) {
                land_passengers(p, s);
            }
            if (v_das != 0)
                bad_defense(LIT("i"), 0, 0, 0);
            if (sail_with_passengers(p, s) == NEXT_ORDERS)
                return NEXT_ORDERS;
        }
        if (v_das != 0)
            bad_defense(LIT("j"), 0, 0, 0);
        if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && g_units[u].type == UNIT_MAN_O_WAR
            && ismissions == 0 && nland == 0 && g_game.royal_forces[ROYAL_MAN_O_WAR] == 0
            && g_nation_ships_in_transit[nationd] == 0
            && (int16_t)((g_game.royal_forces[ROYAL_REGULARS] + g_game.royal_forces[ROYAL_CAVALRY])
                         + g_game.royal_forces[ROYAL_ARTILLERY])
                != 0) {
            set_course_for_europe(u);
            return NEXT_ORDERS;
        }
        if (v_das != 0)
            bad_defense(LIT("k"), 0, 0, 0);
        if (nland == 0 && maxtype_ < 0 && aggr2z != 0 && ismissions == 0
            && g_europe_land_units[nationd] > g_nation_ships_in_transit[nationd]) {
            set_course_for_europe(u);
            return NEXT_ORDERS;
        }
        if (v_das != 0)
            bad_defense(LIT_AT("l", 0x1774), 0, 0, 0);
        if (deliver_cargo(p) == NEXT_ORDERS)
            return NEXT_ORDERS;
        if (v_das != 0)
            bad_defense(LIT("m"), 0, 0, 0);
    }
    return NEXT_STEP;
}

/* An empty ship goes for the cargo a colony has waiting that pays it best, the nearer the
 * better (mission 53); one that carries no goods only for troops. */
static MoveNext pick_up_cargo(MovePlan &p)
{
    int16_t &ismissions = p.ismissions, &aggr2z = p.aggr2z, &dd2n = p.dd2n, &aggrl = p.aggrl,
            &nland = p.nland, &u = p.u, &v_das = p.v_das;
    int16_t bestcolz;
    int16_t ds;
    int16_t amtz;
    int16_t best_;

    if (v_das != 0)
        bad_defense(LIT("AI9"), 0, 0, 0);
    if (unit_is_ship(u) && (aggrl != 0 || aggr2z != 0) && nland == 0 && ismissions == 0) {
        bestcolz = -1;
        best_ = -1;
        for (dd2n = 0; dd2n < 16; dd2n++) {
            if (g_cargo_pickups[dd2n].colony < 0)
                continue;
            if ((int16_t)g_cargo_pickups[dd2n].loads <= 0)
                continue;
            set_colony(g_cargo_pickups[dd2n].colony);
            ds = g_cargo_pickups[dd2n].value;
            if ((int16_t)unit_home(u) == g_cur_colony_idx)
                continue;
            if ((g_cur_colony_rec->ai_flags & COLONY_AI_BLOCKADED) && g_units[u].type < UNIT_PRIVATEER)
                continue;
            ds = ds
                / ((map_dist(g_units[u].x, g_units[u].y, g_cur_colony_rec->x, g_cur_colony_rec->y) >> 2) + 1);
            if (ds >= best_ && (aggrl != 0 || g_cargo_pickups[dd2n].troops != 0)) {
                best_ = ds;
                bestcolz = dd2n;
            }
        }
        if (bestcolz >= 0) {
            amtz = (int16_t)g_cargo_pickups[bestcolz].loads;
            amtz -= unit_type_of(u).holds - g_units[u].cargo_count;
            amtz = max(amtz, 0);
            g_cargo_pickups[bestcolz].value =
                (int16_t)(g_cargo_pickups[bestcolz].value * amtz) /* a 16-bit product: it wraps */
                / (int16_t)g_cargo_pickups[bestcolz].loads;
            g_cargo_pickups[bestcolz].loads = amtz;
            set_colony(g_cargo_pickups[bestcolz].colony);
            if (amtz == 0)
                g_cargo_pickups[bestcolz].colony = -1;
            if (v_das != 0)
                bad_defense(g_cur_colony_rec->name, g_cur_colony_rec->x, g_cur_colony_rec->y, 0);
            order_to(u, 53, g_cur_colony_rec->x, g_cur_colony_rec->y);
            return NEXT_ORDERS;
        }
    }
    return NEXT_STEP;
}

/* An empty ship that carries passengers sails for Europe now and then, or when it has to. */
static MoveNext europe_bound(MovePlan &p)
{
    int16_t &ismissions = p.ismissions, &maxtype_ = p.maxtype_, &aggr2z = p.aggr2z, &nland = p.nland,
            &u = p.u;

    if (unit_is_ship(u) && nland == 0 && maxtype_ < 0 && aggr2z != 0 && ismissions == 0
        && ((g_units[u].flags2 & 0x20) || (((int16_t)((char)u + g_game.turn_counter)) & 0x1f) == 0)) {
        set_course_for_europe(u);
        return NEXT_ORDERS;
    }
    return NEXT_STEP;
}

/* A wagon train with goods takes them to the nearest village of its region, a capital
 * counted at half the distance (mission 52); an empty one goes home to its colony (mission
 * 53) or waits there (mission 85). One with nowhere to go is disbanded. */
static MoveNext wagon_train(MovePlan &p)
{
    int16_t &regions = p.regions, &mycoldist_ = p.mycoldist_, &mycolregion_ = p.mycolregion_, &dirz = p.dirz,
            &ys = p.ys, &dd2n = p.dd2n, &u = p.u, &xs = p.xs, &mycol = p.mycol, &v_das = p.v_das;
    int16_t bestcolz;
    int16_t dists;
    int16_t best_;
    int16_t capital_;

    if (v_das != 0)
        bad_defense(LIT("AI10"), 0, 0, 0);
    if (g_units[u].type == UNIT_WAGON_TRAIN) {
        if (g_units[u].hold.w.trade_loaded != 0) {
            bestcolz = -1;
            best_ = 9999;
            for (dd2n = 0; g_game.settlement_count > dd2n; dd2n++) {
                set_village(dd2n);
                if (land_region_at(g_cur_settlement_rec->x, g_cur_settlement_rec->y) != regions)
                    continue;
                dists = map_dist(xs, ys, g_cur_settlement_rec->x, g_cur_settlement_rec->y);
                capital_ = g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL;
                if (capital_ != 0)
                    dists = max(dists >> 1, 1);
                if (dists < best_) {
                    bestcolz = dd2n;
                    best_ = dists;
                }
            }
            if (bestcolz >= 0) {
                set_village(bestcolz);
                order_to(u, 52, g_cur_settlement_rec->x, g_cur_settlement_rec->y);
                return NEXT_ORDERS;
            }
            delete_unit(u);
            return NEXT_GONE;
        } else {
            if (mycoldist_ == 0) {
                if ((int16_t)unit_home(u) < 0)
                    unit_home(u) = mycol;
                if (unit_home(u) == mycol) {
                    g_units[u].mission = AIM_WAGON_WAIT;
                    dirz = 8;
                    return NEXT_MOVE;
                }
            }
            if ((int16_t)unit_home(u) >= 0) {
                set_colony((int16_t)unit_home(u));
                order_to(u, 53, g_cur_colony_rec->x, g_cur_colony_rec->y);
                return NEXT_ORDERS;
            }
            if (regions == mycolregion_) {
                unit_home(u) = mycol;
                set_colony(mycol);
                order_to(u, 53, g_cur_colony_rec->x, g_cur_colony_rec->y);
                return NEXT_ORDERS;
            }
            delete_unit(u);
            return NEXT_GONE;
        }
    }
    return NEXT_STEP;
}

/* A treasure train in a colony is its nation's gold; elsewhere it goes to a colony of its
 * region (mission 53) or to a unit of its nation there (mission 33). Menaced by the player
 * with nowhere to go, it is lost. */
static MoveNext treasure_train(MovePlan &p)
{
    int16_t &regions = p.regions, &mycoldist_ = p.mycoldist_, &mycolregion_ = p.mycolregion_, &ys = p.ys,
            &u = p.u, &nationd = p.nationd, &xs = p.xs, &mycol = p.mycol, &v_das = p.v_das;
    int16_t nxn;
    int16_t nyn;
    int16_t saveux;
    int16_t amountl;

    if (v_das != 0)
        bad_defense(LIT("AI11"), 0, 0, 0);
    if (g_units[u].type == UNIT_TREASURE_TRAIN) {
        if (mycoldist_ == 0) {
            amountl = (uint8_t)g_units[u].spec * 100;
            g_cur_nation_rec->gold += (uint16_t)amountl;
            if (!(g_game.game_flags & GAMEFLAG_INDEPENDENCE)) {
                popup_say(0, get_adjective(nationd));
                popup_say(1, g_nation_name_word[nationd]);
                set_text_arg_l(0, (uint16_t)amountl);
                popm(LIT("LOOTFOREIGN"), DUDE_TRADE);
            }
            delete_unit(u);
            return NEXT_GONE;
        } else {
            if (regions == mycolregion_) {
                set_colony(mycol);
                order_to(u, 53, g_cur_colony_rec->x, g_cur_colony_rec->y);
                return NEXT_ORDERS;
            }
            saveux = u;
            u = find_my_close_unit(nationd, u, xs, ys);
            if (u >= 0 && land_region_at(g_units[u].x, g_units[u].y) == regions) {
                nxn = g_units[u].x;
                nyn = g_units[u].y;
                u = saveux;
                order_to(u, AIM_TO_UNIT, nxn, nyn);
                return NEXT_ORDERS;
            }
            u = saveux;
            if (menaced(xs, ys, nationd, 0) == g_game.player_nation) {
                delete_unit(u);
                return NEXT_GONE;
            }
        }
    }
    return NEXT_STEP;
}

/* A missionary goes to the village of its region whose tribe likes its nation best, the
 * nearer the better (mission 74); with none it becomes a colonist. */
static MoveNext missionary(MovePlan &p)
{
    int16_t &regions = p.regions, &cell = p.cell, &ys = p.ys, &dd2n = p.dd2n, &u = p.u, &nationd = p.nationd,
            &xs = p.xs, &v_das = p.v_das;
    int16_t bestcolz;
    int16_t infl_;
    int16_t best_;
    int16_t capital_;
    int16_t score2_ = 0; /* read before it is written: the line after replaces it */

    if (v_das != 0)
        bad_defense(LIT("AI12"), 0, 0, 0);
    if (g_units[u].type == UNIT_MISSIONARIES) {
        bestcolz = -1;
        best_ = -999;
        for (dd2n = 0; g_game.settlement_count > dd2n; dd2n++) {
            set_village(dd2n);
            if (land_region_at(g_cur_settlement_rec->x, g_cur_settlement_rec->y) != regions)
                continue;
            if ((g_cur_settlement_rec->mission & 0xf) == nationd) {
                if (g_cur_nation_rec->gold < 2500L)
                    continue;
                if (pissed(g_cur_tribe, g_game.player_nation) >= TRIBE_ATTITUDE_WAR)
                    continue;
                if (!(get_treaty(g_cur_tribe, g_game.player_nation) & TREATY_CONTACT))
                    continue;
                if (g_rank[nationd] >= g_rank[g_game.player_nation])
                    continue;
            }
            capital_ = g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL;
            infl_ = village_anger(dd2n, &cell);
            if (infl_ >= 0)
                score2_ += (int16_t)(cell << 5);
            score2_ = pissed(g_cur_tribe, nationd);
            score2_ = score2_ << 3;
            score2_ =
                score2_ / ((int16_t)(map_dist(xs, ys, g_cur_settlement_rec->x, g_cur_settlement_rec->y) + 1));
            if (capital_ != 0)
                score2_ += score2_ >> 1;
            if (score2_ > best_) {
                best_ = score2_;
                bestcolz = dd2n;
            }
        }
        if (bestcolz >= 0) {
            set_village(bestcolz);
            order_to(u, AIM_TO_VILLAGE, g_cur_settlement_rec->x, g_cur_settlement_rec->y);
            return NEXT_ORDERS;
        }
        g_units[u].type = UNIT_COLONISTS;
    }
    return NEXT_STEP;
}

/* A scout or a pioneer in a region its colonies fill goes back to its colony (mission 78);
 * a unit that looks for work and found none explores, four squares at a time in a
 * direction of its own (mission 56). */
static MoveNext explore_or_return(MovePlan &p)
{
    int16_t &tyx = p.tyx, &regions = p.regions, &mycolregion_ = p.mycolregion_, &regstatex = p.regstatex,
            &wantworkk = p.wantworkk, &ys = p.ys, &dd2n = p.dd2n, &u = p.u, &xs = p.xs, &mycol = p.mycol,
            &v_das = p.v_das;
    int16_t txx;

    if (v_das != 0)
        bad_defense(LIT("AI13"), 0, 0, 0);
    if ((g_units[u].type == UNIT_SCOUTS || g_units[u].type == UNIT_PIONEERS) && regstatex == 0
        && mycolregion_ == regions) {
        set_colony(mycol);
        order_to(u, AIM_RETURN_HOME, g_cur_colony_rec->x, g_cur_colony_rec->y);
        return NEXT_ORDERS;
    }
    if (v_das != 0)
        bad_defense(LIT("AI14"), 0, 0, 0);
    if (wantworkk != 0) {
        if (g_units[u].orders == ORDERS_MISSION)
            return NEXT_ORDERS;
        if ((int16_t)g_units[u].hold.w.work_dir < 0)
            g_units[u].hold.w.work_dir = (uint8_t)(rand_range(1, 20) - 1);
        dd2n = (uint8_t)g_units[u].hold.w.work_dir;
        if ((int16_t)g_units[u].mission == AIM_EXPLORE && g_units[u].hold.w.work_turns != 0) {
            txx = g_units[u].dest_x;
            tyx = g_units[u].dest_y;
        } else {
            txx = (g_ring_dx[dd2n] << 2) + xs;
            tyx = (g_ring_dy[dd2n] << 2) + ys;
        }
        if (on_map(txx, tyx) != 0 && !(g_sketch[txx >> 2][tyx >> 2] & 6)
            && land_region_at(txx, tyx) == regions && is_anything(txx, tyx) < 0) {
            g_units[u].hold.w.work_turns =
                max((int16_t)(g_ring_dy[dd2n] << 2), (int16_t)(g_ring_dx[dd2n] << 2));
            if (g_units[u].hold.amount[0] > 8)
                g_units[u].hold.amount[0] -= 8;
            order_to(u, AIM_EXPLORE, txx, tyx);
            return NEXT_ORDERS;
        }
    }
    return NEXT_STEP;
}

/* A soldier whose home colony needs it goes back (mission 87); a pioneer with no other work
 * builds a road, away from the natives and the other nations (mission 82). */
static MoveNext defend_or_build_road(MovePlan &p)
{
    int16_t &regions = p.regions, &wantworkk = p.wantworkk, &attqn = p.attqn, &anycoldist_ = p.anycoldist_,
            &villdistq = p.villdistq, &u = p.u, &nationd = p.nationd, &anycolw = p.anycolw, &vill = p.vill,
            &v_das = p.v_das;
    int16_t freeflagx;
    int16_t lvl;

    if (v_das != 0)
        bad_defense(LIT("AI15"), 0, 0, 0);
    if (!unit_is_ship(u) && unit_type_of(u).attack > 1 && (int16_t)unit_home(u) >= 0) {
        set_colony((int16_t)unit_home(u));
        if ((g_cur_colony_rec->ai_flags & COLONY_AI_OVER_LIMIT)
            && (g_cur_colony_rec->want_defenders_threat != 0 || g_units[u].type != UNIT_DRAGOONS)
            && land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y) == regions) {
            g_cur_colony_rec->ai_flags &= ~COLONY_AI_OVER_LIMIT;
            if (g_cur_colony_rec->want_defenders_threat != 0)
                g_cur_colony_rec->want_defenders_threat--;
            order_to(u, AIM_REINFORCE, g_cur_colony_rec->x, g_cur_colony_rec->y);
            return NEXT_ORDERS;
        }
    }
    if (v_das != 0)
        bad_defense(LIT("AI16"), 0, 0, 0);
    if (g_units[u].type == UNIT_PIONEERS && wantworkk == 0) {
        freeflagx = 1;
        if (vill >= 0) {
            set_village(vill);
            lvl = tribe_radius(g_cur_tribe);
            if (villdistq <= lvl && attqn < 3)
                freeflagx = 0;
        }
        if (anycolw >= 0) {
            set_colony(anycolw);
            if (g_cur_colony_rec->nation != (uint8_t)nationd && anycoldist_ < 3)
                freeflagx = 0;
        }
        if (freeflagx != 0) {
            g_units[u].orders = ORDERS_BUILD_ROAD;
            g_units[u].mission = AIM_BUILD_ROAD;
            return NEXT_ORDERS;
        }
    }
    return NEXT_STEP;
}

/* A unit with orders keeps them, unless a foreigner is next to it; one at its destination
 * chooses a move. */
static MoveNext keep_orders(MovePlan &p)
{
    int16_t &ys = p.ys, &u = p.u, &nationd = p.nationd, &xs = p.xs;

    if (g_units[u].orders != ORDERS_NONE && g_units[u].orders != 10 && g_units[u].orders != ORDERS_FORTIFY
        && g_units[u].orders != ORDERS_FORTIFIED) {
        if (g_units[u].orders == ORDERS_MISSION && (char)g_units[u].dest_x == (char)xs
            && (char)g_units[u].dest_y == (char)ys)
            return NEXT_ROAM;
        if (zoc_4(xs, ys, nationd) == 0)
            return NEXT_ORDERS;
    }
    return NEXT_STEP;
}

/* The unit's work: a colony site to found, or a colony to join. */
static MoveNext find_colony_work(MovePlan &p)
{
    int16_t &tblmax_ = p.tblmax_, &wantworkk = p.wantworkk, &ys = p.ys, &nationd = p.nationd, &xs = p.xs;

    MoveNext next;

    tblmax_ = at_plan(nationd, xs, ys, PLAN_COLONY_SITE);
    if (wantworkk != 0)
        kill_strategy(nationd, PLAN_COLONY_SITE, xs, ys, 0);
    do {
        next = look_for_site(p);
        if (next == NEXT_STEP)
            next = join_colony(p);
    } while (next == NEXT_RETRY);
    return next;
}

/* Whether the unit is safe where it is (tm1k), so that it may explore; a safe ship with
 * pioneers or soldiers aboard and no shore for them now and then cruises to an ocean square
 * far away (mission 68). */
static MoveNext ship_cruise(MovePlan &p)
{
    int16_t &tyx = p.tyx, &n3v = p.n3v, &n4u = p.n4u, &flags_ = p.flags_, &tm1k = p.tm1k, &ys = p.ys,
            &u = p.u, &nationd = p.nationd, &xs = p.xs, &v_das = p.v_das;
    int16_t txx;

    if (v_das != 0)
        bad_defense(LIT("AI17"), 0, 0, 0);
    tm1k = 0;
    if (menaced(xs, ys, nationd, 1) < 0 || (!unit_is_ship(u) && unit_type_of(u).attack == 0))
        tm1k = 1;
    if (unit_is_ship(u) && (g_game.game_flags & GAMEFLAG_INDEPENDENCE))
        tm1k = 0;
    if (unit_is_ship(u) && tm1k != 0 && (int16_t)(n3v + n4u) != 0 && flags_ == 0
        && !(g_game.game_flags & GAMEFLAG_INDEPENDENCE)) {
        if (!(g_units[u].flags2 & 0x10)) {
            if (rand_range(0, 16) == 0) {
                txx = rand_range(2, g_map_size.w - 3);
                tyx = rand_range(2, g_map_size.h - 3);
                if (terrain_is_ocean(txx, tyx) != 0 && continent_at(txx, tyx) == 1
                    && map_dist(xs, ys, txx, tyx) >= 8) {
                    g_units[u].flags2 |= 0x10;
                    order_to(u, AIM_CRUISE, txx, tyx);
                    return NEXT_ORDERS;
                }
            }
        } else {
            if (rand_range(0, 48) == 0)
                g_units[u].flags2 &= ~0x10;
        }
    }
    return NEXT_STEP;
}

/* What attacking the units at txx, tyx is worth (ds): its odds, more against a colony or a
 * village; false where the unit may not attack, or a colony's artillery would outgun its
 * nation's forces around it. */
static bool attack_value(MovePlan &p, int16_t txx, int16_t &ds, int16_t &attackedx)
{
    int16_t &bonusz = p.bonusz, &hnn = p.hnn, &tyx = p.tyx, &regions = p.regions, &mycoldist_ = p.mycoldist_,
            &regstatex = p.regstatex, &occupant = p.occupant, &ddq = p.ddq, &v7a_ = p.v7a_, &u = p.u,
            &nationd = p.nationd;
    int16_t minex;
    int16_t ny2n;
    int16_t nx2_;
    int16_t saveux;
    int16_t ress;
    int16_t art;

    if (occupant >= 0 || is_anything(txx, tyx) >= 0) {
        if (hnn != nationd) {
            if (hnn >= NATION_EUROPEAN_COUNT) {
                if (pissed(hnn - 4, nationd) < TRIBE_ATTITUDE_WAR && !(get_treaty(nationd, hnn) & 2))
                    return false;
                if (get_treaty(nationd, hnn) & 2)
                    ds = ds * 2;
                if (g_region_colony_count[nationd][regions] == 0)
                    return false;
            } else {
                if ((get_treaty(nationd, hnn) & TREATY_PEACE) && g_units[u].type != UNIT_PRIVATEER
                    && g_units[occupant].type != UNIT_PRIVATEER)
                    return false;
                if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
                    if (hnn >= NATION_EUROPEAN_COUNT || !nation_is_human(hnn)) {
                        if (hnn < NATION_EUROPEAN_COUNT)
                            return false;
                    }
                }
            }
            if (unit_type_of(u).attack == 0)
                return false;
            attackedx = 1;
            v7a_ = 1;
            ress = combat_fight(u, txx, tyx, 0, 0);
            ress = ((int16_t)(stack_check(occupant, 0) + 1))
                / (1 > stack_check(occupant, 2) ? 1 : stack_check(occupant, 2)) * ress;
            ress = ress / max(unit_type_of(u).hammers, 1);
            bonusz = 0;
            if (is_colony(txx, tyx) >= 0) {
                ress *= 3;
                bonusz = 1;
            }
            if (is_village(txx, tyx) >= 0) {
                ress *= 2;
                bonusz = 1;
            }
            if (g_units[u].type == UNIT_ARTILLERY && bonusz == 0)
                ress = 0;
            if (g_game.mother_country_idx == nationd && bonusz == 0 && mycoldist_ == 0)
                ress >>= 1;
            if ((unit_type_of(u).bits & 0x10) && regstatex == 4)
                ress = ress * 3;
            if ((g_units[u].type == UNIT_SOLDIERS || g_units[u].type == UNIT_DRAGOONS)
                && is_colony(txx, tyx) >= 0) {
                art = stack_check(occupant, 11);
                if (art != 0) {
                    minex = 0;
                    saveux = u;
                    for (ddq = 0; ddq < 8; ddq++) {
                        nx2_ = g_dir_dx[ddq] + txx;
                        ny2n = g_dir_dy[ddq] + tyx;
                        u = top_unit_in_square(nx2_, ny2n);
                        if (u >= 0 && unit_nation(u) == (uint8_t)nationd)
                            minex += stack_check(u, 11);
                    }
                    u = saveux;
                    if (minex <= art)
                        return false;
                }
            }
            if (ress >= 1000 || ress < 0)
                ress = 1000;
            if (ress >= 12 || unit_is_ship(u))
                ds += max(ress, 1) << 2;
            else
                ds -= 999;
        }
    }
    return true;
}

/* Next to txx, tyx: an unarmed unit fears the armed units of a nation at war with its own, a
 * ship with cargo the forts and artillery of its colonies (ds). */
static void neighbour_cost(MovePlan &p, int16_t txx, int16_t &ds)
{
    int16_t &hnn = p.hnn, &tyx = p.tyx, &ddq = p.ddq, &u = p.u, &nationd = p.nationd;
    int16_t ny2n;
    int16_t nx2_;
    int16_t defendersx;
    int16_t uub;
    int16_t coln;
    int16_t penz;

    for (ddq = 0; ddq < 8; ddq++) {
        nx2_ = g_dir_dx[ddq] + txx;
        ny2n = g_dir_dy[ddq] + tyx;
        hnn = is_unit(nx2_, ny2n);
        if (hnn >= 0 && hnn != nationd && TREATY_AT_WAR(get_treaty(nationd, hnn))
            && unit_type_of(u).attack == 0) {
            uub = top_unit_in_square(nx2_, ny2n);
            while (uub >= 0) {
                if (unit_type_of(uub).attack != 0)
                    ds -= 10;
                uub = next_unit(uub);
            }
        }
        if (unit_is_ship(u)) {
            coln = find_colony(nx2_, ny2n);
            if (coln >= 0) {
                hnn = g_colonies[coln].nation;
                penz = 0;
                if (TREATY_AT_WAR(get_treaty(nationd, hnn))) {
                    if (colony_has_building(coln, 1))
                        penz = 20;
                    if (colony_has_building(coln, 2))
                        penz = 40;
                    for (defendersx = top_unit_in_square(nx2_, ny2n); defendersx >= 0;
                         defendersx = next_unit(defendersx)) {
                        if (g_units[defendersx].type == UNIT_ARTILLERY)
                            penz += 30;
                    }
                    penz = g_units[u].cargo_count * penz;
                    ds -= penz;
                }
            }
        }
    }
}

/* A safe unit (tm1k) prefers to move towards land its nation has not seen, four squares
 * on (ds); a ship in the east half also towards the west. */
static void explore_bonus(MovePlan &p, int16_t &txx, int16_t &ds)
{
    int16_t &tyx = p.tyx, &isshipw = p.isshipw, &wantworkk = p.wantworkk, &ddq = p.ddq, &tm1k = p.tm1k,
            &ys = p.ys, &dd2n = p.dd2n, &nationd = p.nationd, &xs = p.xs;
    int16_t ny2n;
    int16_t nx2_;

    if (tm1k != 0) {
        txx = (g_dir_dx[dd2n] << 2) + xs;
        tyx = (g_dir_dy[dd2n] << 2) + ys;
        if (g_sketch[txx >> 2][tyx >> 2] == 0 && terrain_is_ocean(txx, tyx) == 0 && on_map(txx, tyx) != 0)
            ds += 8;
        if (isshipw != 0 && dd2n >= 5 && dd2n <= 7 && (g_map_size.w >> 1) < xs)
            ds += 4;
        for (ddq = 0; ddq < 8; ddq++) {
            nx2_ = g_dir_dx[ddq] + txx;
            ny2n = g_dir_dy[ddq] + tyx;
            if (on_map(nx2_, ny2n) == 0)
                continue;
            if (nationd < NATION_EUROPEAN_COUNT && !(((int16_t)(0x10 << nationd)) & site_get(nx2_, ny2n))
                && (terrain_is_ocean(nx2_, ny2n) == 0 || isshipw != 0))
                ds += 2;
            if (is_unit(nx2_, ny2n) >= 0)
                ds -= 2;
            if (wantworkk != 0)
                ds += g_terrain_rows[terrain_at(nx2_, ny2n)].value;
        }
    }
}

/* What a move in direction dd2n is worth to the unit (ds), with a little chance in it: the
 * terrain by the unit's kind, a colony to garrison, an attack (attackedx), the units and
 * colonies around the square, the land to explore; false where it cannot go. */
static bool direction_value(MovePlan &p, int16_t &ds, int16_t &attackedx)
{
    int16_t &hnn = p.hnn, &tyx = p.tyx, &terrain = p.terrain, &isshipw = p.isshipw, &wantworkk = p.wantworkk,
            &occupant = p.occupant, &ys = p.ys, &iswaterm = p.iswaterm, &dd2n = p.dd2n, &u = p.u,
            &nationd = p.nationd, &xs = p.xs, &mycol = p.mycol, &rivers = p.rivers, &improvedb = p.improvedb;
    int16_t txx;
    int16_t delta_;

    txx = g_dir_dx[dd2n] + xs;
    tyx = g_dir_dy[dd2n] + ys;
    if (on_map(txx, tyx) == 0)
        return false;
    terrain = terrain_at(txx, tyx);
    if (terrain == TERRAIN_OCEAN || terrain == TERRAIN_SEA_LANE) {
        if (isshipw == 0)
            return false;
        if (continent_at(txx, tyx) != 1)
            return false;
    }
    hnn = owner_of(txx, tyx);
    occupant = top_unit_in_square(txx, tyx);
    if (iswaterm != 0 && isshipw == 0 && occupant >= 0 && hnn != nationd)
        return false;
    if (isshipw != 0 && terrain != TERRAIN_OCEAN && terrain != TERRAIN_SEA_LANE) {
        if (is_colony(txx, tyx) < 0)
            return false;
        if (g_units[u].type != UNIT_FRIGATE)
            return false;
        return false;
    }
    if (g_units[u].type == UNIT_SCOUTS) {
        ds = rand_range(1, 8);
        if (rivers != 0 && (map_get(txx, tyx) & MAP0_RIVER) && !(dd2n & 1))
            ds += 2;
        else if (improvedb != 0 && road_at(txx, tyx))
            ds++;
        else
            ds -= g_terrain_rows[terrain].movement * 3;
    } else if (wantworkk != 0)
        ds = ((int16_t)(rand_range(1, 4) + (site_get(txx, tyx) & 0xf))) >> 1;
    else if (!(g_units[u].flags >> 4) && iswaterm == 0) {
        if ((unit_type_of(u).bits & 0x20) || (unit_type_of(u).bits & 0x10)) {
            ds = rand_range(1, 3);
            if (rivers != 0 && (map_get(txx, tyx) & MAP0_RIVER) && !(dd2n & 1))
                ds++;
            else if (improvedb != 0 && road_at(txx, tyx))
                ds++;
            else
                ds -= g_terrain_rows[terrain].movement;
        } else {
            ds = rand_range(1, 3);
            if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
                ds -= g_terrain_rows[terrain].defence;
            else
                ds += g_terrain_rows[terrain].defence;
        }
    } else {
        ds = rand_range(1, 5);
        if (occupant >= 0 && hnn == nationd)
            ;
        else
            ds += g_terrain_rows[terrain].defence << 2;
    }
    if (terrain == TERRAIN_SEA_LANE)
        ds -= 16;
    if (!unit_is_ship(u) && unit_type_of(u).attack > 1 && is_colony(txx, tyx) >= 0) {
        if (hnn == nationd) {
            set_colony(mycol);
            if (g_cur_colony_rec->ai_flags & COLONY_AI_HAS_SOLDIERS)
                ds += 10;
            else if (g_cur_colony_rec->ai_flags & COLONY_AI_OVER_LIMIT)
                ds += 6;
            else if (g_cur_colony_rec->ai_flags & COLONY_AI_HAS_ROOM)
                ds += 3;
        } else
            ds += 16;
    }
    attackedx = 0;
    if (!attack_value(p, txx, ds, attackedx))
        return false;
    if ((int16_t)g_units[u].last_dir >= 0 && (int16_t)g_units[u].last_dir < 8) {
        delta_ = ABS((int16_t)((int16_t)g_units[u].last_dir - dd2n));
        if (delta_ > 4)
            delta_ = 8 - delta_;
        ds -= (int16_t)((delta_ * delta_) * 2);
    }
    neighbour_cost(p, txx, ds);
    explore_bonus(p, txx, ds);
    return true;
}

/* The direction the unit moves in: the one worth most, or 8, to stay. */
static void choose_direction(MovePlan &p)
{
    int16_t &dirz = p.dirz, &dd2n = p.dd2n, &attackdirv = p.attackdirv, &v_das = p.v_das;
    int16_t ds;
    int16_t attackedx;
    int16_t best_;

    if (v_das != 0)
        bad_defense(LIT("AI18"), 0, 0, 0);
    best_ = -999;
    dirz = 8;
    for (dd2n = 0; dd2n < 8; dd2n++) {
        if (!direction_value(p, ds, attackedx))
            continue;
        if (ds > best_) {
            best_ = ds;
            dirz = dd2n;
            attackdirv = attackedx;
        }
    }
}

/* Where the best move is no move: a defender its colony spared stays as one (mission 71),
 * a ship or a unit at one of its nation's plans stays there (missions 66, 101), a lone soldier
 * that weighed an attack next to a foreign colony waits (mission 70); else it goes (mission
 * 57). An attack needs three moves left. */
static MoveNext hold_or_go(MovePlan &p)
{
    int16_t &hnn = p.hnn, &tyx = p.tyx, &tblmax_ = p.tblmax_, &mycoldist_ = p.mycoldist_, &dirz = p.dirz,
            &v7a_ = p.v7a_, &ys = p.ys, &dd2n = p.dd2n, &u = p.u, &nationd = p.nationd, &xs = p.xs,
            &mycol = p.mycol, &retflagv = p.retflagv, &attackdirv = p.attackdirv, &v_das = p.v_das;
    int16_t txx;

    if (v_das != 0)
        bad_defense(LIT("AI19"), 0, 0, 0);
    if (attackdirv != 0) {
        if ((move_rate(u) - g_units[u].moves_used) < 3)
            dirz = 8;
        g_units[u].mission = AIM_ROAM;
        return NEXT_MOVE;
    }
    if (retflagv != 0) {
        set_colony(mycol);
        g_cur_colony_rec->want_defenders--;
        g_units[u].mission = AIM_DEFENDER;
        dirz = 8;
        return NEXT_MOVE;
    }
    if ((unit_type_of(u).bits & 1) && mycoldist_ != 0) {
        tblmax_ = at_plan(nationd, xs, ys, PLAN_NAVAL);
        if (tblmax_ != 0 && tblmax_ <= 4 && stack_check(u, 2) < 2) {
            g_units[u].mission = AIM_ON_STATION;
            dirz = 8;
            return NEXT_MOVE;
        }
    }
    if ((unit_type_of(u).bits & 4) && at_plan(nationd, xs, ys, PLAN_ESCORT) != 0 && stack_check(u, 2) < 2) {
        g_units[u].mission = AIM_ESCORT;
        dirz = 8;
        return NEXT_MOVE;
    }
    if (unit_type_of(u).attack > 1 && !unit_is_ship(u) && v7a_ != 0 && top_unit(u) == bottom_unit(u)) {
        for (dd2n = 0; dd2n < 8; dd2n++) {
            txx = g_dir_dx[dd2n] + xs;
            tyx = g_dir_dy[dd2n] + ys;
            hnn = is_colony(txx, tyx);
            if (hnn < 0 || hnn == nationd)
                continue;
            g_units[u].mission = AIM_WAIT_BY_COLONY;
            dirz = 8;
            return NEXT_MOVE;
        }
    }
    g_units[u].mission = AIM_ROAM;
    return NEXT_MOVE;
}

/* The unit's orders for its move: fortify where it stays, else go to the square chosen. */
static void take_direction(MovePlan &p)
{
    int16_t &dirz = p.dirz, &ys = p.ys, &u = p.u, &xs = p.xs;

    g_units[u].last_dir = dirz;
    if (dirz == 8) {
        if (g_units[u].orders != ORDERS_FORTIFY && g_units[u].orders != ORDERS_FORTIFIED)
            g_units[u].orders = ORDERS_FORTIFY;
        if (g_units[u].flags2 & 2)
            g_units[u].orders = ORDERS_FORTIFIED;
    } else {
        xs += g_dir_dx[dirz];
        ys += g_dir_dy[dirz];
        if (on_map(xs, ys) != 0) {
            g_units[u].orders = 12;
            g_units[u].dest_x = xs;
            g_units[u].dest_y = ys;
        }
    }
}

/* The last checks on the unit's orders: one with none fortifies (mission 48), but not next
 * to the colony of a nation at war with its own; one at its destination ends its turn. */
static void finish_orders(MovePlan &p)
{
    int16_t &hnn = p.hnn, &tyx = p.tyx, &ys = p.ys, &dd2n = p.dd2n, &u = p.u, &nationd = p.nationd,
            &xs = p.xs;
    int16_t txx;

    if (g_units[u].orders == 10 || g_units[u].orders == ORDERS_NONE) {
        g_units[u].mission = AIM_FORTIFY;
        g_units[u].orders = ORDERS_FORTIFY;
    }
    if (g_units[u].orders == ORDERS_FORTIFY) {
        xs = g_units[u].x;
        ys = g_units[u].y;
        for (dd2n = 0; dd2n < 8; dd2n++) {
            txx = g_dir_dx[dd2n] + xs;
            tyx = g_dir_dy[dd2n] + ys;
            hnn = is_colony(txx, tyx);
            if (hnn < 0 || hnn == nationd)
                continue;
            if (!(get_treaty(nationd, hnn) & TREATY_PEACE))
                continue;
            g_units[u].orders = ORDERS_NONE;
            break;
        }
    }
    if (g_units[u].orders == ORDERS_MISSION && g_units[u].dest_x == g_units[u].x
        && g_units[u].dest_y == g_units[u].y) {
        if (unit_is_ship(u) && (int16_t)g_units[u].mission == AIM_TO_PLAN)
            g_units[u].mission = AIM_ON_STATION;
        end_unit_turn(u);
    }
}

/* How a European nation's unit moves this turn: its orders, or the square it moves to. The
 * steps below run in the original's order; the first that decides ends them. 1 when the
 * unit is gone, or joined a colony. */
int16_t plan_move(int16_t u)
{
    /* the original's locals on the DOS stack, in its frame's order: MovePlan holds them */
    DOS_LOCAL(int16_t, ismissions, );
    DOS_LOCAL(int16_t, bonusz, );
    DOS_LOCAL(int16_t, routetotalq, );
    DOS_LOCAL(int16_t, hnn, );
    DOS_LOCAL(int16_t, tyx, );
    DOS_LOCAL(int16_t, anymoveds, );
    DOS_LOCAL(int16_t, plane3d, );
    DOS_LOCAL(int16_t, n3v, );
    DOS_LOCAL(int16_t, n4u, );
    DOS_LOCAL(int16_t, maxtype_, );
    DOS_LOCAL(int16_t, tblmax_, );
    DOS_LOCAL(int16_t, vill_angerd, );
    DOS_LOCAL(int16_t, terrain, );
    DOS_LOCAL(int16_t, regions, );
    DOS_LOCAL(int16_t, amounts, );
    DOS_LOCAL(int16_t, isshipw, );
    DOS_LOCAL(int16_t, mycoldist_, );
    DOS_LOCAL(int16_t, mycolregion_, );
    DOS_LOCAL(int16_t, regstatex, );
    DOS_LOCAL(int16_t, wantworkk, );
    DOS_LOCAL(int16_t, occupant, );
    DOS_LOCAL(int16_t, attqn, );
    DOS_LOCAL(int16_t, ctype, );
    DOS_LOCAL(int16_t, dirz, );
    DOS_LOCAL(int16_t, anycoldist_, );
    DOS_LOCAL(int16_t, ddq, );
    DOS_LOCAL(int16_t, cell, );
    DOS_LOCAL(int16_t, villdistq, );
    DOS_LOCAL(int16_t, flags_, );
    DOS_LOCAL(int16_t, tm1k, );
    DOS_LOCAL(int16_t, v7a_, );
    DOS_LOCAL(int16_t, ys, );
    DOS_LOCAL(int16_t, iswaterm, );
    DOS_LOCAL(int16_t, aggr2z, );
    DOS_LOCAL(int16_t, dd2n, );
    DOS_LOCAL(int16_t, aggrl, );
    DOS_LOCAL(char, cargo, [16]);
    DOS_LOCAL(int16_t, good, );
    DOS_LOCAL(int16_t, nland, );
    MovePlan p = {ismissions,  bonusz,       routetotalq, hnn,         tyx,      anymoveds, plane3d, n3v,
                  n4u,         maxtype_,     tblmax_,     vill_angerd, terrain,  regions,   amounts, isshipw,
                  mycoldist_,  mycolregion_, regstatex,   wantworkk,   occupant, attqn,     ctype,   dirz,
                  anycoldist_, ddq,          cell,        villdistq,   flags_,   tm1k,      v7a_,    ys,
                  iswaterm,    aggr2z,       dd2n,        aggrl,       cargo,    good,      nland};
    MoveNext next;

    p.u = u;
    next = survey_square(p);
    if (next == NEXT_STEP) {
        decide_work(p);
        cargo_duties(p);
        next = defend_colony(p);
    }
    if (next == NEXT_STEP)
        next = stay_home(p);
    if (next == NEXT_STEP)
        next = visit_village(p);
    if (next == NEXT_STEP)
        next = find_colony_work(p);
    if (next == NEXT_STEP)
        next = load_at_colony(p);
    if (next == NEXT_STEP)
        next = plan_ship(p);
    if (next == NEXT_STEP)
        next = pick_up_cargo(p);
    if (next == NEXT_STEP && ismissions != 0) /* on its way to a plan, it keeps its orders */
        next = NEXT_ORDERS;
    if (next == NEXT_STEP)
        next = europe_bound(p);
    if (next == NEXT_STEP)
        next = wagon_train(p);
    if (next == NEXT_STEP)
        next = treasure_train(p);
    if (next == NEXT_STEP)
        next = missionary(p);
    if (next == NEXT_STEP)
        next = explore_or_return(p);
    if (next == NEXT_STEP)
        next = defend_or_build_road(p);
    if (next == NEXT_STEP)
        next = keep_orders(p);
    if (next == NEXT_STEP || next == NEXT_ROAM) {
        next = ship_cruise(p);
        if (next == NEXT_STEP) {
            choose_direction(p);
            next = hold_or_go(p);
        }
    }
    if (next == NEXT_GONE)
        return 1;
    if (next == NEXT_MOVE)
        take_direction(p);
    finish_orders(p);
    return 0;
}

/* foreign_unit's carrying out of the unit's orders. */
static void foreign_unit_orders(int16_t u)
{
    switch (g_units[u].orders) {
    case ORDERS_PLOW:
        perform_orders_clear(u);
        break;
    case ORDERS_BUILD_ROAD:
        perform_orders_road(u);
        break;
    case ORDERS_BUILD_COLONY:
        perform_orders_build(u);
        break;
    case ORDERS_MISSION:
    case 12:
        perform_orders_move_to(u);
        break;
    case 10:
    default:
        end_unit_turn(u);
        break;
    }
}

void foreign_unit(int16_t u)
{
    if (g_units[u].moves_used != 0 && g_units[u].orders == ORDERS_MISSION) {
        /* a unit already on its way keeps its orders, unless its type has bit 1 and zoc_4 finds others near */
        if (!(unit_type_of(u).bits & 1) || zoc_4(g_units[u].x, g_units[u].y, unit_nation(u)) == 0) {
            foreign_unit_orders(u);
            return;
        }
        if (g_units[u].mission == AIM_TO_EUROPE)
            g_nation_ships_in_transit[unit_nation(u)]--;
    }
    if (plan_move(u) != 0)
        return;
    foreign_unit_orders(u);
}

int16_t purchase_available(int16_t kind)
{
    return 1;
}

int16_t try_to_purchase(int16_t kind, int16_t unused1)
{
    int16_t ok;
    int16_t price;
    int16_t u;

    ok = 0;
    if (purchase_available(kind) == 0)
        return ok;
    price = g_recruit[kind].price;
    if ((int32_t)price > g_cur_nation_rec->gold)
        return ok;
    u = create_unit(g_recruit[kind].type, g_game.turn_nation, g_game.turn_nation - 20,
                    g_game.turn_nation - 20);
    if (u < 0)
        return ok;
    g_units[u].dest_x = g_cur_nation_rec->start_x;
    g_units[u].dest_y = g_cur_nation_rec->start_y;
    g_units[u].orders = unit_is_ship(u) ? 0 : 1;
    g_cur_nation_rec->gold -= price;
    ok = 1;
    return ok;
}

void foreign_colony(int16_t colony)
{
    colony_plan(colony);
}

void foreign_country(int16_t nation)
{
    /* block-scope re-declaration: puts g_nation_colony_count's addend first in the crowded test */
    DOS_LOCAL(int16_t, has_collegek, );
    int16_t base;
    DOS_LOCAL(int16_t, want_privateerv, );
    DOS_LOCAL(int16_t, want_frigatev, );
    int16_t specialist;
    int16_t boughtx;
    DOS_LOCAL(int16_t, want_pioneerss, );
    DOS_LOCAL(int16_t, low_rankd, );
    DOS_LOCAL(int16_t, skipz, );
    int16_t slot;
    int16_t firstz;
    DOS_LOCAL(int16_t, no_ships, );
    int16_t loadedz;
    int16_t agains;
    int16_t costz;
    DOS_LOCAL(int16_t, bought_toolsk, );
    int16_t ties_;
    DOS_LOCAL(int16_t, cap, );
    int16_t n_troops;
    int16_t taxx;
    DOS_LOCAL(int16_t, has_landk, );
    int16_t swapz;
    int16_t bestx;
    int16_t n_artillerys;
    DOS_LOCAL(int16_t, crowded, );
    DOS_LOCAL(int16_t, threat, );
    int16_t phasex;
    int16_t pricev = 0;
    int16_t i;
    /* read unset when the purchases are skipped: the original reads its stack slot, zeroed in the tests */
    int16_t got = 0;
    DOS_LOCAL(int16_t, uw, );
    DOS_LOCAL(int16_t, room_, );
    int16_t goods;
    int16_t wants;

    bought_toolsk = 0;
    has_landk = 0;
    boughtx = 0;
    has_collegek = 0;
    n_artillerys = 0;
    crowded = 0;
    loadedz = 0;
    skipz = 0;
    set_europe(nation);
    base = g_nation_colony_count[nation];
    base += ((int16_t)(g_game.year - 1500)) / 50;
    if (g_game.turn_counter < 20)
        base = 0;
    if (g_game.year >= 1700)
        base <<= 1;
    taxx = g_game.difficulty * base;
    if (g_game.difficulty == DIFFICULTY_GOVERNOR)
        taxx += taxx >> 1;
    if (g_game.difficulty == DIFFICULTY_VICEROY)
        taxx <<= 1;
    taxx <<= 2;
    g_cur_nation_rec->gold += taxx;
    for (i = 0; g_game.colony_count > i && has_collegek == 0; i++) {
        set_colony(i);
        if (g_cur_colony_rec->nation != (uint8_t)nation)
            continue;
        if (has_building(BUILDING_COLLEGE) == 0)
            continue;
        has_collegek = 1;
    }
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) != 0) {
        for (uw = top_unit_in_square(nation - 20, nation - 20); uw >= 0; uw = next_unit(uw)) {
            if (unit_nation(uw) != (uint8_t)nation)
                continue;
            if (g_units[uw].type != UNIT_MAN_O_WAR)
                continue;
            delete_unit(uw);
            g_game.royal_forces[ROYAL_MAN_O_WAR]++;
            break;
        }
    }
    no_ships = (g_nation_ship_count[nation] < 1);
    threat = 0;
    for (i = 0; i < 4; i++) {
        if (i == nation)
            continue;
        threat += g_unit_tally[i][16];
        threat += (int16_t)(g_unit_tally[i][17] << 2);
    }
    threat = threat >> 2;
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) != 0)
        threat = 0;
    want_frigatev = ((g_colonies_blockaded != 0 || g_colonies_besieged != 0) && threat != 0
                     && ((((int16_t)(g_nation_colony_count[nation] >> 1) <= g_colonies_blockaded
                           || (g_pop_by_nation[nation] >> 1) <= g_pop_blockaded
                           || (g_game.turn_counter > 200 && g_cur_nation_rec->gold >= 2000L))
                          && g_unit_tally[nation][17] == 0 && g_unit_tally[g_game.player_nation][17] != 0)
                         || 0));
    want_privateerv =
        ((g_colonies_blockaded != 0 || g_colonies_besieged != 0) && threat != 0 && want_frigatev == 0
         && ((((int16_t)(g_nation_colony_count[nation] >> 1) <= g_colonies_besieged
               || (g_pop_by_nation[nation] >> 1) <= g_pop_besieged
               || (g_game.turn_counter > 100 && g_cur_nation_rec->gold >= 1000L))
              && g_unit_tally[nation][16] < 2 && g_unit_tally[g_game.player_nation][16] != 0)
             || 0));
    if (no_ships != 0 && (int32_t)g_recruit[1].price > g_cur_nation_rec->gold)
        g_cur_nation_rec->gold = g_recruit[1].price;
    if (want_privateerv != 0 && (int32_t)g_recruit[4].price > g_cur_nation_rec->gold)
        g_cur_nation_rec->gold = g_recruit[4].price;
    if (want_frigatev != 0 && (int32_t)g_recruit[5].price > g_cur_nation_rec->gold)
        g_cur_nation_rec->gold = g_recruit[5].price;
    bestx = ties_ = 0;
    for (i = 0; i < 4; i++)
        bestx = max(g_nation_armed_ships[i], bestx);
    for (i = 0; i < 4; i++)
        if (g_nation_armed_ships[i] == bestx)
            ties_++;
    low_rankd = (want_frigatev != 0 || g_nation_armed_ships[nation] < bestx || ties_ > 1);
    if ((uint8_t)(((int16_t)((g_nation_population[nation] >> 1)
                             + (int16_t)(g_nation_colony_count[nation] * 2)))
                  >> 1)
            >= g_nation_cargo_capacity[nation]
        && (g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0)
        crowded = 1;
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0
        && ((int16_t)((g_nation_population[nation] >> 1) + g_nation_colony_count[nation]))
            >= g_nation_cargo_capacity[nation]) {
        got = 0;
        if (want_frigatev != 0)
            got = try_to_purchase(5, 100);
        if (got == 0 && want_frigatev != 0)
            return;
        if (want_privateerv != 0)
            got = try_to_purchase(4, 100);
        if (got == 0 && want_privateerv != 0)
            return;
        if (got == 0 && g_nation_armed_ships[nation] < 8 && rand_range(0, 1) != 0 && low_rankd != 0)
            got = try_to_purchase(5, 35);
        if (got == 0 && rand_range(0, 3) != 0)
            got = try_to_purchase(3, 50);
        if (got == 0 && rand_range(0, 1) == 0 && g_nation_cargo_capacity[nation] < 12)
            got = try_to_purchase(2, 20);
        if (got == 0 && g_nation_cargo_capacity[nation] <= 2)
            got = try_to_purchase(1, 20);
        if (got == 0 && g_nation_armed_ships[nation] < 4 && rand_range(0, 3) == 0 && low_rankd != 0
            && crowded == 0)
            got = try_to_purchase(4, 30);
    }
    if (got == 0 && no_ships != 0)
        return;
    firstz = top_unit_in_square(nation - 20, nation - 20);
    n_artillerys = stack_check(firstz, 12);
    if (n_artillerys == 0 && (g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0 && (int16_t)g_want_muskets > 0
        && rand_range(0, 3) == 0 && crowded == 0 && g_nation_cargo_capacity[nation] > 4) {
        try_to_purchase(0, 20);
        firstz = top_unit_in_square(nation - 20, nation - 20);
        n_artillerys = stack_check(firstz, 12);
    }
    want_pioneerss = build_another_colony(nation);
    for (uw = firstz; uw >= 0; uw = next_unit(uw))
        if (!unit_is_ship(uw))
            has_landk = 1;
    if (g_game.turn_counter % 3 == 0)
        skipz = 1;
    if ((g_units[uw].flags2 & 0x20) != 0)
        skipz = 1;
    if (g_nation_colony_count[nation] == 0)
        skipz = 0;
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0 && has_landk == 0 && crowded == 0 && skipz == 0
        && ((int16_t)g_colonies_with_room[nation] - g_nation_free_colonists[nation])
            >= (g_nation_colony_count[nation] >> 1)) {
        pricev = ((7 - g_game.difficulty) + g_cur_nation_rec->recruit_count) * 20;
        pricev -=
            (int16_t)((int32_t)pricev * g_cur_nation_rec->crosses / ((int32_t)g_cur_nation_rec->need + 1));
        if ((int32_t)(max((int16_t)(g_nation_population[nation] * 60 - (g_game.turn_counter * 2)), 0)
                      + pricev)
            <= g_cur_nation_rec->gold) {
            g_cur_nation_rec->gold -= pricev;
            slot = rand_range(0, 2);
            uw = unit_from_docks(g_cur_nation_rec->recruit[slot]);
            if (uw >= 0) {
                firstz = uw;
                g_cur_nation_rec->recruit[slot] = fill_docks(0);
            }
        }
    }
    for (phasex = 0; phasex < 2; phasex++) {
        firstz = top_unit_in_square(nation - 20, nation - 20);
        for (uw = firstz; uw >= 0; uw = next_unit(uw)) {
            if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) != 0)
                continue;
            if (job_of_unit(uw) < 0)
                continue;
            if (any_spec((int16_t)g_units[uw].spec) != 0) {
                if (phasex == 0)
                    continue;
            } else {
                if (phasex != 0)
                    continue;
            }
            if (g_units[uw].type == UNIT_PIONEERS)
                bought_toolsk |= want_pioneerss;
            if (g_units[uw].type == UNIT_COLONISTS && skipz == 0) {
                specialist = 0;
                if (any_spec((int16_t)g_units[uw].spec) != 0)
                    specialist = 1;
                if (((int16_t)g_want_muskets > 0 && rand_range(0, specialist + 1) == 0)
                    || (want_pioneerss != 0 && rand_range(0, specialist + 2) == 0
                        && g_game.turn_counter >= 100)) {
                    costz = europe_ask_price(GOODS_MUSKETS) * 50;
                    if (g_cur_nation_rec->muskets != 0)
                        costz = 0;
                    if ((int32_t)costz <= g_cur_nation_rec->gold && crowded == 0) {
                        if (g_cur_nation_rec->muskets != 0)
                            g_cur_nation_rec->muskets--;
                        else
                            traffic_from_europe(15, 50);
                        g_cur_nation_rec->gold -= costz;
                        g_units[uw].type = UNIT_SOLDIERS;
                        if (any_spec((int16_t)g_units[uw].spec) != 0) {
                            swapz = 28;
                            for (i = 0; i < 3; i++) {
                                if (any_spec(g_cur_nation_rec->recruit[i]) == 0) {
                                    swapz = g_cur_nation_rec->recruit[i];
                                    g_cur_nation_rec->recruit[i] = g_units[uw].spec;
                                    break;
                                }
                            }
                            g_units[uw].spec = (char)swapz;
                        }
                        want_pioneerss = 0;
                        boughtx = 1;
                        g_want_muskets--;
                        if (has_collegek != 0
                            && rand_range(0, g_unit_tally[nation][1] + g_unit_tally[nation][4])
                                <= g_ai_military_target[nation])
                            g_units[uw].spec = JOB_SOLDIER;
                        costz = europe_ask_price(GOODS_HORSES) * 50;
                        if (g_cur_nation_rec->horses >= 50)
                            costz = 0;
                        if ((int32_t)costz <= g_cur_nation_rec->gold) {
                            g_cur_nation_rec->gold -= costz;
                            g_units[uw].type = UNIT_DRAGOONS;
                            if (g_cur_nation_rec->horses >= 50)
                                g_cur_nation_rec->horses -= 50;
                            else
                                traffic_from_europe(8, 50);
                        }
                        continue;
                    }
                }
                if (g_units[uw].type == UNIT_COLONISTS
                    && (int16_t)(want_pioneerss - g_unit_tally[nation][2]) > 0 && rand_range(0, 2) == 0
                    && bought_toolsk == 0) {
                    if (g_game.turn_counter >= 100 && rand_range(0, 2) <= g_unit_tally[nation][2])
                        continue;
                    if (any_spec((int16_t)g_units[uw].spec) != 0 && rand_range(0, 4) != 0)
                        continue;
                    costz = europe_ask_price(GOODS_TOOLS) * 100;
                    if ((int32_t)costz <= g_cur_nation_rec->gold) {
                        g_cur_nation_rec->gold -= costz;
                        traffic_from_europe(14, 100);
                        g_units[uw].type = UNIT_PIONEERS;
                        bought_toolsk |= want_pioneerss;
                        want_pioneerss = 0;
                        boughtx = 1;
                        g_want_tools--;
                        continue;
                    }
                }
            }
            if (g_units[uw].type == UNIT_COLONISTS && g_unit_tally[nation][3] == 0 && g_game.turn_counter > 50
                && (g_game.turn_counter < 200 || rand_range(0, 3) == 0) && g_game.turn_counter % 7 == 0
                && (any_spec((int16_t)g_units[uw].spec) == 0 || rand_range(0, 7) == 0)) {
                g_units[uw].type = UNIT_MISSIONARIES;
                g_unit_tally[nation][3]++;
            }
        }
    }
    n_troops = stack_check(firstz, 4);
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) != 0)
        n_troops += stack_check(firstz, 12);
    if (n_troops != 0 && crowded == 0 && skipz == 0 && (g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0) {
        cap = stack_check(firstz, 14);
        room_ = cap - n_troops;
        if (g_game.turn_counter > 80) {
            while (g_cur_nation_rec->horses / 50 > g_cur_nation_rec->muskets + 1) {
                g_cur_nation_rec->horses -= 50;
                g_cur_nation_rec->muskets++;
            }
            while (g_cur_nation_rec->muskets > g_cur_nation_rec->horses / 50 + 1) {
                g_cur_nation_rec->muskets--;
                g_cur_nation_rec->horses += 50;
            }
        }
        if (n_artillerys == 0 && cap >= 6) {
            if (g_game.turn_counter >= 40)
                pricev = 1000 - g_game.difficulty * 100;
            if (g_cur_nation_rec->artillery_credit != 0) {
                g_cur_nation_rec->artillery_credit--;
                pricev = 0;
            }
            if ((int32_t)pricev <= g_cur_nation_rec->gold) {
                uw = create_unit(UNIT_ARTILLERY, nation, nation - 20, nation - 20);
                if (uw >= 0) {
                    firstz = uw;
                    room_--;
                    g_cur_nation_rec->gold -= pricev;
                }
            }
        }
        do {
            agains = 0;
            pricev = (7 - (g_game.difficulty >> 1) + g_cur_nation_rec->recruit_count) * 20;
            pricev -= (int16_t)((int32_t)pricev * g_cur_nation_rec->crosses
                                / ((int32_t)g_cur_nation_rec->need + 1));
            if (g_cur_nation_rec->muskets == 0)
                pricev += (int16_t)(europe_ask_price(GOODS_MUSKETS) * 50);
            if (g_game.turn_counter >= 100)
                pricev -= (int16_t)((g_game.difficulty * pricev) * 10) / 100;
            if ((int32_t)pricev <= g_cur_nation_rec->gold) {
                slot = rand_range(0, 2);
                uw = unit_from_docks(g_cur_nation_rec->recruit[slot]);
                if (uw < 0)
                    break;
                firstz = uw;
                if (g_units[uw].type == UNIT_SOLDIERS || g_units[uw].type == UNIT_DRAGOONS) {
                    if (g_cur_nation_rec->muskets == 0) {
                        pricev -= (int16_t)(europe_ask_price(GOODS_MUSKETS) * 50);
                        traffic_to_europe(15, 50);
                    } else
                        g_cur_nation_rec->muskets++;
                } else if (g_units[uw].type == UNIT_PIONEERS) {
                    pricev -= (int16_t)(europe_bid_price(GOODS_TOOLS) * 100);
                    traffic_to_europe(14, 100);
                } else if (g_units[uw].type == UNIT_SCOUTS)
                    g_units[uw].type = UNIT_DRAGOONS;
                if (g_units[uw].type != UNIT_DRAGOONS) {
                    g_units[uw].type = UNIT_SOLDIERS;
                    if (any_spec((int16_t)g_units[uw].spec) != 0) {
                        swapz = 28;
                        for (i = 0; i < 3; i++) {
                            if (any_spec(g_cur_nation_rec->recruit[i]) == 0) {
                                swapz = g_cur_nation_rec->recruit[i];
                                g_cur_nation_rec->recruit[i] = g_units[uw].spec;
                                break;
                            }
                        }
                        g_units[uw].spec = (char)swapz;
                    }
                }
                g_cur_nation_rec->gold -= pricev;
                if (g_cur_nation_rec->muskets == 0)
                    traffic_from_europe(15, 50);
                else
                    g_cur_nation_rec->muskets--;
                if (has_collegek != 0 && (int16_t)g_units[uw].spec != JOB_SOLDIER
                    && rand_range(0, g_unit_tally[nation][1] + g_unit_tally[nation][4])
                        <= g_ai_military_target[nation])
                    g_units[uw].spec = JOB_SOLDIER;
                costz = europe_ask_price(GOODS_HORSES) * 50;
                if (g_game.turn_counter >= 100)
                    costz -= (int16_t)((g_game.difficulty * costz) * 10) / 100;
                if (g_cur_nation_rec->horses >= 50)
                    costz = 0;
                if ((int32_t)costz <= g_cur_nation_rec->gold)
                    g_cur_nation_rec->gold -= costz;
                g_units[uw].type = UNIT_DRAGOONS;
                if (g_cur_nation_rec->horses >= 50)
                    g_cur_nation_rec->horses -= 50;
                else
                    traffic_from_europe(8, 50);
                g_cur_nation_rec->recruit[slot] = fill_docks(0);
                loadedz = 1;
                agains = 1;
                room_ -= unit_type_of(uw).size;
            }
        } while (agains != 0 && room_ > 0);
    }
    wants = (g_europe_land_units[nation] != 0) ? g_europe_land_units[nation] : 0;
    wants += ((g_game.turn_counter & 1) != 0) ? 1 : 0;
    do {
        agains = 0;
        for (uw = top_unit_in_square(nation - 20, nation - 20); agains == 0 && uw >= 0; uw = next_unit(uw)) {
            if ((g_units[uw].flags2 & 0x80) != 0 && g_units[uw].type != UNIT_ARTILLERY)
                continue;
            if (unit_is_ship(uw)) {
                unit_home(uw) = -1;
                while (g_units[uw].cargo_count != 0) {
                    goods = get_cargo(uw, 0);
                    if (goods == GOODS_MUSKETS) {
                        g_cargo_amount = get_cargo_amount(uw, 0);
                        g_cargo_amount = ((int16_t)(g_cargo_amount + 49)) / 50;
                        g_cur_nation_rec->muskets = g_cur_nation_rec->muskets + g_cargo_amount;
                        unload_cargo(uw, 0);
                    } else if (goods == GOODS_HORSES) {
                        unload_cargo(uw, 0);
                        g_cur_nation_rec->horses += g_cargo_amount;
                    } else
                        add_gold(g_cur_nation, (int32_t)cargo_to_europe(uw, 0, 100));
                }
                if (loadedz != 0 && unit_type_of(uw).holds == (uint8_t)cap) {
                    loadedz = 0;
                    agains = 1;
                    set_course_for_new_world(uw);
                    continue;
                }
                for (goods = 15; goods >= 0 && (unit_type_of(uw).holds - g_units[uw].cargo_count) != 0
                     && crowded == 0 && g_nation_colony_count[nation] != 0;
                     goods--) {
                    if (g_goods_wanted[goods] >= (int8_t)wants || skipz != 0) {
                        if ((boughtx == 0 && bought_toolsk == 0)
                            || (unit_type_of(uw).holds - g_units[uw].cargo_count) > 2 || skipz != 0) {
                            costz = europe_ask_price(goods) * g_cargo_amount;
                            if ((int32_t)costz <= g_cur_nation_rec->gold) {
                                cargo_from_europe(uw, goods, 100);
                                g_goods_wanted[goods]--;
                            }
                        }
                    }
                }
                set_course_for_new_world(uw);
                agains = 1;
            }
        }
    } while (agains != 0);
}

void foreign_turn(int16_t nation)
{
    /* block-scope re-declaration: g_game's position for this function (see the notes) */
    DOS_LOCAL(int16_t, repeat, );
    int16_t acted;
    int16_t countx = 0;
    int16_t priority_;
    DOS_LOCAL(int16_t, special, );
    int16_t pass;
    int16_t i;
    int32_t tv;
    DOS_LOCAL(int16_t, uv, );
    int16_t cargo_;
    int16_t dbgn;
    int16_t colourx;
    int16_t keys;

    g_ai_repeat_unit = -1;
    g_units_expelled = dbgn = 0;
    random_activate(g_random_seed);
    g_game.turn_nation = nation;
    set_europe(nation);
    bottom_box(g_nation_colour[nation]);
    colourx = g_nation_colour[nation] - 8;
    memset(g_goods_wanted, 0, 16);
    g_colonies_with_room[nation] = 0;
    g_garrisoned_regions = 0;
    for (i = 0; i < 16; i++)
        if (g_region_flags[i] & REGION_GARRISONED)
            g_garrisoned_regions++;
    bottom_box_column(0, colourx);
    for (i = 0; i < g_game.colony_count; i++) {
        if (g_colonies[i].nation == (uint8_t)nation) {
            foreign_colony(i);
            if (g_cur_colony_rec->wanted_goods >= 0)
                g_goods_wanted[g_cur_colony_rec->wanted_goods]++;
            if (g_cur_colony_rec->wanted_goods == GOODS_MUSKETS)
                g_goods_wanted[GOODS_MUSKETS]++;
            if (g_cur_colony_rec->stock[GOODS_MUSKETS] == 0)
                g_goods_wanted[GOODS_MUSKETS]++;
            if (g_cur_colony_rec->stock[GOODS_HORSES] == 0)
                g_goods_wanted[GOODS_HORSES]++;
            if (g_cur_colony_rec->stock[GOODS_TOOLS] == 0)
                g_goods_wanted[GOODS_TOOLS]++;
            if (g_cur_colony_rec->ai_flags & COLONY_AI_HAS_ROOM)
                g_colonies_with_room[nation]++;
            g_cur_colony_rec->status &= ~0x20;
        }
    }
    bottom_box_column(1, colourx);
    memcpy(g_goods_wanted_prev, g_goods_wanted, 16); /* its low bytes: nothing reads it */
    for (uv = 0; uv < g_game.unit_count; uv++) {
        if (unit_nation(uv) == (uint8_t)nation) {
            if (g_units[uv].type == UNIT_WAGON_TRAIN && unit_home(uv) >= 0) {
                set_colony(unit_home(uv));
                if (g_cur_colony_rec->nation == (uint8_t)nation)
                    g_cur_colony_rec->status |= 0x20;
            }
            if (unit_is_ship(uv)) {
                for (i = 0; i < g_units[uv].cargo_count; i++) {
                    cargo_ = get_cargo(uv, i);
                    g_goods_wanted[cargo_]--;
                }
            }
            if (g_units[uv].type == UNIT_PIONEERS)
                g_goods_wanted[GOODS_TOOLS]--;
        }
    }
    for (i = 0; i < 4; i++) {
        if ((get_treaty(nation, i) & 8) && g_nations[nation].timer[i] == 0 && rand_range(0, 3) == 0) {
            g_nations[nation].rel[i] &= ~0x48;
            g_nations[nation].rel[i] |= 1;
        }
        if (g_nations[nation].timer[i] != 0)
            g_nations[nation].timer[i]--;
    }
    bottom_box_column(2, colourx);
    check_music();
    foreign_country(nation);
    bottom_box_column(3, colourx);
    check_music();
    clear_plan(nation);
    plan_strategy(nation);
    bottom_box_column(4, colourx);
    check_music();
    input_reset();
    do {
        check_music();
        poll_input(0);
        if (g_debug_mode != 0) {
            if (g_mouse_clicked != 0 || key_ready() != 0) {
                keys = 0x1b;
                /* the 1994 bug: the original tests key_ready's address, not its result (always
                 * true), so it reads a key after a click too */
                keys = key_get();
                keys = toupper(keys);
                if (keys == 'J')
                    g_debug_jump = 1;
                else {
                    demo_stop(5);
                    g_game.game_in_progress = 0;
                }
            }
        }
        for (pass = 0; pass < 2; pass++) {
            acted = 0;
            for (uv = g_game.unit_count - 1; acted == 0 && uv >= 0; uv--) {
                special = g_units[uv].type == UNIT_WAGON_TRAIN || g_units[uv].type == UNIT_TREASURE_TRAIN
                    || g_units[uv].type == UNIT_ARTILLERY;
                repeat = pass != 0 || special != 0;
                while (enemy_is_active(uv) != 0 && repeat != 0) {
                    if (g_ai_repeat_unit == uv) {
                        g_ai_repeat_count++;
                        if (g_ai_repeat_count > 20)
                            end_unit_turn(uv);
                    } else {
                        g_ai_repeat_unit = uv;
                        g_ai_repeat_count = 0;
                    }
                    if (g_autoplay != 0 && (g_game.view_nation == nation || g_game.reveal_all != 0)) {
                        g_game.view_mode = VIEWMODE_UNIT;
                        g_game.selected_unit = uv;
                        if (on_map(g_units[uv].x, g_units[uv].y)) {
                            g_cursor_x = g_units[uv].x;
                            g_cursor_y = g_units[uv].y;
                        }
                        status_redraw(1, 0);
                        countx = g_game.unit_count;
                    }
                    if (dbgn != 0) {
                        bad_defense(LIT("Pass, Unit, Special"), pass, uv, g_units[uv].spec);
                        bad_defense(LIT("CLASS, Locx, Locy"), g_units[uv].type, g_units[uv].x, g_units[uv].y);
                    }
                    foreign_unit(uv);
                    if (g_game.unit_count == countx && special != 0 && enemy_is_active(uv) == 0) {
                        switch (g_units[uv].type) {
                        case UNIT_ARTILLERY:
                            priority_ = 3;
                            break;
                        case UNIT_TREASURE_TRAIN:
                            priority_ = 2;
                            break;
                        case UNIT_WAGON_TRAIN:
                        default:
                            priority_ = 1;
                            break;
                        }
                        add_plan(nation, g_units[uv].x, g_units[uv].y, PLAN_ESCORT, priority_);
                    }
                    if (g_autoplay != 0 && (g_game.view_nation == nation || g_game.reveal_all != 0)
                        && (g_game.unit_count != countx || enemy_is_active(uv) == 0)) {
                        tv = get_ticks();
                        while (get_ticks() < tv + 30)
                            ;
                    }
                    acted = 1;
                    if (g_debug_mode != 0)
                        g_game.view_mode = VIEWMODE_VIEW;
                }
            }
        }
        sync_frame(0, acted);
    } while (acted != 0);
    bottom_box_column(5, colourx);
}

/* colony/colony_rules.cpp -- colonies: buildings, jobs, production, cargo.
 *
 * From decomp/src/root_05eb. */
#include "port.h"
#include "colony/colony.h"
#include "data/data.h"
#include "lib/lib.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"

int16_t any_spec(int16_t job)
{
    return job != JOB_COLONIST_ALT && job != JOB_COLONIST && job != JOB_INDENTURED_SERVANT
        && job != JOB_CRIMINAL && job != JOB_CONVERT;
}

void set_colony(int16_t colony)
{
    int16_t oob = 0;

    g_cur_colony_idx = colony;
    if (colony < 0 || g_game.colony_count <= colony) {
        colony = 0;
        oob = 1;
    }
    g_cur_colony_rec = &g_colonies[colony];
    g_cur_colony_is_players = (char)(g_cur_colony_rec->nation == (uint8_t)g_game.view_nation)
        && g_cur_colony_rec->nation < NATION_EUROPEAN_COUNT && nation_is_human(g_cur_colony_rec->nation)
        && oob == 0;
    g_abandon_flag = 0;
    g_grid_marks_done = 0;
}

int16_t water_access(int16_t x, int16_t y)
{
    int16_t best = -1;
    int16_t water_id;
    int16_t dir;
    int16_t nx;
    int16_t found = 0;
    int16_t ny;

    for (dir = 0; dir < 8; dir++) {
        nx = g_dir_dx[dir] + x;
        ny = g_dir_dy[dir] + y;
        if (on_map(nx, ny) != 0 && terrain_is_ocean(nx, ny) != 0) {
            found = 1;
            water_id = continent_at(nx, ny);
            if (water_id == 0)
                water_id = 16;
            if (best < 0 || water_id < best) {
                best = water_id;
                g_ocean_x = nx;
                g_ocean_y = ny;
            }
        }
    }
    return found;
}

int16_t find_close_colony(int16_t x, int16_t y, int16_t nation, int16_t land)
{
    int16_t colony_idx;
    int16_t dist;
    int16_t best = -1;
    int16_t bestd = 9999;
    int16_t nib;
    int16_t need_coast = 0;

    if (land == -2) {
        need_coast = 1;
        land = land_region_at(x, y);
    }
    for (colony_idx = 0; colony_idx < g_game.colony_count; colony_idx++) {
        if (nation >= 0 && g_colonies[colony_idx].nation != (uint8_t)nation)
            continue;
        if (land >= 0) {
            nib = land_region_at(g_colonies[colony_idx].x, g_colonies[colony_idx].y);
            if (nib != land)
                continue;
        }
        if (need_coast != 0 && !(g_colonies[colony_idx].status & 0x40))
            continue;
        dist = xy_dist(x - g_colonies[colony_idx].x, y - g_colonies[colony_idx].y);
        if (dist <= bestd) {
            best = colony_idx;
            bestd = dist;
        }
    }
    g_nearest_dist = bestd;
    set_colony(best);
    return best;
}

int16_t job_index(int16_t spec)
{
    if (spec == JOB_COLONIST_ALT)
        spec = 19;
    return spec;
}

int16_t job_name(int16_t spec)
{
    return g_spec_recs[job_index(spec)].name;
}

int16_t job_desc(int16_t spec)
{
    return g_spec_recs[job_index(spec)].expert;
}

int16_t colony_region(int16_t colony)
{
    return land_region_at(g_colonies[colony].x, g_colonies[colony].y);
}

int16_t colony_rebel(void)
{
    int32_t rebels = 0;
    int32_t bells = g_cur_colony_rec->bells;
    int16_t pct;

    if (g_cur_colony_rec->bells_cap > 0)
        rebels = bells * 100 / g_cur_colony_rec->bells_cap;
    pct = rebels;
    if (has_father(g_cur_colony_rec->nation, FATHER_SIMON_BOLIVAR)
        && g_cur_colony_rec->nation < NATION_EUROPEAN_COUNT && nation_is_human(g_cur_colony_rec->nation))
        pct += 20;
    return pct > 100 ? 100 : pct;
}

int16_t custom_sell(int16_t n)
{
    return g_cur_colony_rec->flags2[n >> 3] & (1 << (n & 7));
}

/* opencol: the current colony's Custom House keeps good n in store although it is ticked, under the
 * rule option RULE_CUSTOM_HOUSE_OBEYS_BOYCOTTS (rules.h, issue #19; its callers ask rule() first):
 * a human's good Parliament boycotts, until the Declaration. A computer player is never boycotted */
int16_t custom_held(int16_t n)
{
    int16_t who = g_cur_colony_rec->nation;
    return who < NATION_EUROPEAN_COUNT && nation_is_human(who)
        && (g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0
        && (g_nations[who].boycott & (int16_t)(1 << n)) != 0;
}

void custom_set(int16_t bit, int16_t on)
{
    int16_t idx = bit >> 3;
    int16_t bits = 1 << (bit & 7);
    uint8_t *p = (uint8_t *)(&g_cur_colony_rec->flags2[idx]);

    if (on != 0)
        *p |= bits;
    else
        *p &= ~bits;
}

int16_t colony_has_building(int16_t colony, int16_t bit)
{
    if (bit < 0)
        return 0;
    return g_colonies[colony].flags[bit >> 3] & (1 << (bit & 7));
}

int16_t has_building(int16_t bit)
{
    return colony_has_building(g_cur_colony_idx, bit);
}

int16_t building_level(int16_t bit)
{
    int16_t n = 0;

    do {
        if (has_building(bit))
            n++;
        bit = g_buildings[bit].next_level;
    } while (bit >= 0);
    return n;
}

int16_t colony_building_level(int16_t colony, int16_t bit)
{
    int16_t n = 0;

    do {
        if (colony_has_building(colony, bit))
            n++;
        bit = g_buildings[bit].next_level;
    } while (bit >= 0);
    return n;
}

int16_t top_building(int16_t building)
{
    while (g_buildings[building].next_level >= 0)
        building = g_buildings[building].next_level;
    return building;
}

int16_t best_building(int16_t bit)
{
    int16_t top = -1;

    while (bit >= 0) {
        if (!has_building(bit))
            break;
        top = bit;
        bit = g_buildings[bit].next_level;
    }
    return top;
}

int16_t colony_map_status(void)
{
    int16_t n;

    n = building_level(BUILDING_TOWN_HALL_2);
    return (n > 2 ? 2 : n) + 2;
}

int16_t colony_max_size(void)
{
    int16_t r;

    switch (colony_map_status()) {
    case 1:
        r = 4;
        break;
    case 2:
        r = 8;
        break;
    case 3:
        r = 12;
        break;
    default:
        r = 32;
        break;
    }
    return r;
}

int16_t colony_owns_tile(int16_t x, int16_t y)
{
    int16_t owns = 0;
    int16_t n;
    int16_t i;

    if (on_map(x, y) == 0)
        return owns;
    n = g_ring_tile_count[colony_map_status() - 1];
    if (g_cur_colony_rec->x == (uint8_t)x && g_cur_colony_rec->y == (uint8_t)y)
        owns = 1;
    for (i = 0; owns == 0 && i < n; i++)
        if ((uint8_t)(g_ring_dx[i] + g_cur_colony_rec->x) == (uint8_t)x
            && (uint8_t)(g_ring_dy[i] + g_cur_colony_rec->y) == (uint8_t)y)
            owns = 1;
    return owns;
}

int32_t check_gold(int16_t nation)
{
    return g_nations[nation].gold;
}

void add_gold(int16_t n, int32_t amount)
{
    int32_t gold;

    gold = check_gold(n) + amount;
    gold = gold > 0L ? gold : 0L;
    gold = gold > 999999L ? 999999L : gold;
    g_nations[n].gold = gold;
}

void subtract_gold(int16_t nation, int32_t amount)
{
    add_gold(nation, -amount);
}

void say_my_bucks(int16_t nation, char *buf)
{
    say_bucks(buf, check_gold(nation));
}

void AddMyBucksToMessage(int16_t nation)
{
    AddBucksToMessage(check_gold(nation));
}

int16_t field_index(int16_t x, int16_t y)
{
    int16_t r = -1;
    int16_t i;

    x -= 2;
    y -= 2;
    for (i = 0; i < 20; i++) {
        if (g_ring_dx[i] == (int8_t)x && g_ring_dy[i] == (int8_t)y) {
            r = i;
            break;
        }
    }
    return r;
}

int16_t get_indian(int16_t x, int16_t y)
{
    int16_t r = 0;
    int16_t field;

    field = field_index(x, y);
    if (field < 0)
        return r;
    x += g_cur_colony_rec->x - 2;
    y += g_cur_colony_rec->y - 2;
    r = feature_get(x, y) & MAP1_CLAIM_SETTLED;
    return r;
}

void set_indian(int16_t x, int16_t y, int16_t bits)
{
    int16_t i;

    i = field_index(x, y);
    if (i >= 0) {
        x += g_cur_colony_rec->x - 2;
        y += g_cur_colony_rec->y - 2;
        feature_set(x, y, MAP1_CLAIM_SETTLED, bits);
    }
}

char get_field(int16_t x, int16_t y)
{
    char r = -1;
    int16_t i;

    i = field_index(x, y);
    if (i >= 0)
        r = g_cur_colony_rec->slots[i];
    return r;
}

void set_field(int16_t col, int16_t row, char colonist)
{
    int16_t wy; /* names chosen for the frame slots */
    int16_t xx;
    int16_t total;
    int16_t bribe;
    int16_t region;
    int16_t idx;
    int16_t alert;
    int16_t owner;
    int16_t base;

    idx = field_index(col, row);
    region = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
    if (idx >= 0) {
        g_cur_colony_rec->slots[idx] = colonist;
        if (colonist >= 0 && g_trial_placement == 0) {
            xx = g_cur_colony_rec->x + col - 2;
            wy = g_cur_colony_rec->y + row - 2;
            if (is_unit(xx, wy) < 0 && is_city(xx, wy) < 0)
                owner_set(xx, wy, g_cur_colony_rec->nation);
            owner = g_tile_tribe[col][row];
            if (owner >= 0) {
                find_close_village(xx, wy, -1, region);
                bribe = 0;
                if (g_cur_colony_rec->nation >= NATION_EUROPEAN_COUNT
                    || !nation_is_human(g_cur_colony_rec->nation)) {
                    bribe = village_bribe(g_cur_settlement, g_cur_colony_rec->nation, xx, wy);
                    if (check_gold(g_cur_colony_rec->nation) - bribe >= bribe >> 1) {
                        g_cur_tribe_rec->count++;
                        subtract_gold(g_cur_colony_rec->nation, (int32_t)bribe);
                    } else
                        bribe = 0;
                }
                if (bribe == 0) {
                    base = (g_game.turn_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_game.turn_nation)
                                ? g_game.difficulty
                                : 0)
                        + 5;
                    alert = base;
                    if (g_nearest_dist <= 2)
                        alert += base;
                    if (g_nearest_dist <= 1)
                        alert += base;
                    total = alert;
                    if (resource_at(xx, wy) != -1)
                        total = total * 2;
                    piss_off(owner - NATION_EUROPEAN_COUNT, g_cur_colony_rec->nation, total, 0);
                }
                g_tile_tribe[col][row] = -1;
            }
            set_indian(col, row, 1);
        }
    }
}

int16_t is_colonist(int16_t u)
{
    return g_unit_type_class[g_units[u].type] >= 0;
}

int16_t job_of_unit(int16_t u)
{
    return g_unit_type_class[g_units[u].type];
}

int16_t unit_of_job(int16_t n)
{
    return g_building_of_job[n + 1];
}

int16_t nth_unit_with_job(int16_t n)
{
    int16_t found = -1;
    int16_t i = -1;
    int16_t u;

    for (u = g_tile_first_unit; u >= 0 && found < 0; u = next_unit(u)) {
        if (is_colonist(u) != 0) {
            i++;
            if (i == n)
                found = u;
        }
    }
    return found;
}

int16_t guy_number_of_unit(int16_t target)
{
    int16_t result = -1;
    int16_t index = -1;
    int16_t u;

    for (u = g_tile_first_unit; u >= 0 && result < 0; u = next_unit(u)) {
        if (is_colonist(u) != 0) {
            index++;
            if (u == target)
                result = g_cur_colony_rec->pop + index;
        }
    }
    return result;
}

void reset_colony_units(void)
{
    int16_t u;

    g_tile_colonists = 0;
    g_tile_units = 0;
    g_tile_noncarriers = 0;
    g_tile_first_unit = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
    for (u = g_tile_first_unit; u >= 0; u = next_unit(u)) {
        if (is_colonist(u) != 0)
            g_tile_colonists++;
        if (unit_type_of(u).holds == 0)
            g_tile_noncarriers++;
        g_tile_units++;
    }
    g_tile_colonists = g_tile_colonists > 50 ? 50 : g_tile_colonists;
    if (g_tile_noncarriers != 0 && g_tile_sel >= g_tile_noncarriers)
        g_tile_sel = 0;
}

int16_t get_warehouse(void)
{
    int16_t cap = 100;

    if (g_cur_colony_rec->warehouses != 0)
        cap = (g_cur_colony_rec->warehouses + 1) * 100;
    return cap;
}

int16_t find_colony(int16_t x, int16_t y)
{
    int16_t i;
    int16_t found = -1;

    if (!on_map(x, y))
        return found;
    if (is_colony(x, y) < 0)
        return found;
    for (i = 0; found < 0 && g_game.colony_count > i; i++)
        if (g_colonies[i].x == (uint8_t)x && g_colonies[i].y == (uint8_t)y)
            found = i;
    if (found < 0 && draw_may_ask()) /* (a pure draw asks nothing, draw_check.h) */
        show_text_dialog(LIT("COLONYFLAG"));
    return found;
}

int16_t building_of_job(int16_t job)
{
    int16_t r = -1;

    if (job < 19)
        r = g_building_of_job[job];
    return r;
}

int16_t net_cargo_change(int16_t i, int16_t *out)
{
    int16_t n = g_prod[i] - g_consumption[i];

    if (g_goods_input[i] >= 0) {
        n -= g_shortfall[g_goods_input[i]];
        if (out != 0)
            *out = g_shortfall[g_goods_input[i]];
    }
    return n;
}

void set_shortfall(int16_t i, int16_t have, int16_t need, int16_t stock)
{
    g_shortfall[i] = g_deficit[i] = 0;
    g_consumption[i] = need;
    if (need > have)
        g_deficit[i] = need - have;
    if ((int16_t)(stock + have) < need)
        g_shortfall[i] = (need - stock) - have;
}

void simple_cash_flow(int16_t i, int16_t need)
{
    int16_t have = g_prod[i];

    if (i == GOODS_TOOLS && g_shortfall[GOODS_ORE] != 0)
        have -= g_shortfall[GOODS_ORE];
    set_shortfall(i, have, need, g_cur_colony_rec->stock[i]);
}

void factory_cash_flow(int16_t i, int16_t job)
{
    int16_t have;
    DOS_LOCAL(int16_t, base, );

    have = base = g_prod[job];
    if (building_level(building_of_job(job)) > 2)
        have = (int16_t)(have * 2) / 3;
    simple_cash_flow(i, have);
    if (g_shortfall[i] != 0 && base != have)
        g_shortfall[i] = g_shortfall[i] == have ? base : (int16_t)(g_shortfall[i] * 3) / 2;
}

int16_t cargo_free(int16_t i)
{
    return (int16_t)(g_cur_colony_rec->stock[i] + g_prod[i]) > g_consumption[i];
}

int16_t get_progress(int16_t colonist)
{
    int16_t r;

    if (g_cur_colony_rec->pop > colonist) {
        r = g_cur_colony_rec->teach_progress[colonist >> 1];
        if (colonist & 1)
            r = r >> 4;
        r = r & 0xf;
    } else {
        r = 0;
    }
    return r;
}

void set_progress(int16_t colonist, int16_t progress)
{
    int16_t mask;

    if (g_cur_colony_rec->pop > colonist) {
        mask = 0xf0;
        progress = progress > 15 ? 15 : progress;
        if (colonist & 1) {
            mask = mask >> 4;
            progress = progress << 4;
        }
        g_cur_colony_rec->teach_progress[colonist >> 1] &= mask;
        g_cur_colony_rec->teach_progress[colonist >> 1] |= progress;
    }
}

void delete_colonist(int16_t colonist)
{
    int16_t j;
    int16_t slot;

    for (j = colonist; j < g_cur_colony_rec->pop - 1; j++) {
        g_cur_colony_rec->jobs[j] = g_cur_colony_rec->jobs[j + 1];
        g_cur_colony_rec->spec[j] = g_cur_colony_rec->spec[j + 1];
        set_progress(j, get_progress(j + 1));
    }
    for (slot = 0; slot < 20; slot++) {
        if (g_cur_colony_rec->slots[slot] == (int8_t)colonist)
            g_cur_colony_rec->slots[slot] = -1;
        else if (g_cur_colony_rec->slots[slot] > (int8_t)colonist)
            g_cur_colony_rec->slots[slot]--;
    }
    g_cur_colony_rec->pop--;
    g_cur_colony_rec->bells_cap -= 100;
}

int16_t job_cargo(int16_t *goods, int16_t job)
{
    int16_t n = 0;

    switch (job) {
    case JOB_COLONIST:
        break;
    case JOB_SOLDIER:
        goods[n] = GOODS_MUSKETS;
        n++;
        break;
    case JOB_PIONEER:
        goods[n] = GOODS_TOOLS;
        n++;
        break;
    case JOB_SCOUT:
        goods[n] = GOODS_HORSES;
        n++;
        break;
    case JOB_DRAGOON:
        goods[n] = GOODS_MUSKETS;
        n++;
        goods[n] = GOODS_HORSES;
        n = n + 1;
        break;
    case JOB_MISSIONARY:
        break;
    }
    return n;
}

int16_t get_job(int16_t colonist)
{
    int16_t r;

    if (g_cur_colony_rec->pop > colonist)
        r = (uint8_t)g_cur_colony_rec->jobs[colonist];
    else
        r = job_of_unit(nth_unit_with_job(colonist - g_cur_colony_rec->pop));
    return r;
}

int16_t get_specialty(int16_t u)
{
    int16_t r;

    if (g_cur_colony_rec->pop > u)
        r = g_cur_colony_rec->spec[u];
    else
        r = g_units[nth_unit_with_job(u - g_cur_colony_rec->pop)].spec;
    return r;
}

void set_specialty(int16_t i, int16_t s)
{
    if (s == JOB_DRAGOON)
        s = JOB_SOLDIER;
    if (g_cur_colony_rec->pop > i)
        g_cur_colony_rec->spec[i] = s;
    else
        g_units[nth_unit_with_job(i - g_cur_colony_rec->pop)].spec = s;
}

int16_t progress_stage(int16_t colonist)
{
    int16_t p;
    int16_t r;

    p = get_progress(colonist);
    if (p >= 15)
        r = 3;
    else if (p >= 8)
        r = 2;
    else if (p >= 4)
        r = 1;
    else
        r = 0;
    return r;
}

int16_t get_icon(int16_t colonist)
{
    DOS_LOCAL(int16_t, job, );
    int16_t icon;
    int16_t spec;
    int16_t expert;

    job = get_job(colonist);
    spec = get_specialty(colonist);
    if (job <= JOB_COLONIST) {
        if (spec == JOB_COLONIST_ALT)
            spec = JOB_COLONIST;
        icon = ColonistIcon(spec);
    } else {
        icon = job + 82;
        expert = spec == job;
        if (spec == JOB_SOLDIER && job == JOB_DRAGOON)
            expert = 1;
        if (expert == 0)
            icon = job + 54;
        if (job == JOB_SOLDIER || job == JOB_DRAGOON) {
            colonist = nth_unit_with_job(colonist - g_cur_colony_rec->pop);
            if (g_units[colonist].type == UNIT_CONTINENTAL_ARMY
                || g_units[colonist].type == UNIT_CONTINENTAL_CAVALRY)
                icon = unit_type_of(colonist).icon;
        }
    }
    return icon;
}

int16_t job_transfer_type(int16_t colonist, int16_t job)
{
    int16_t r;

    if (g_cur_colony_rec->pop > colonist) {
        if (job < 19)
            r = 0;
        else
            r = 2;
    } else {
        if (job >= 19)
            r = 1;
        else
            r = 3;
    }
    return r;
}

void set_building(int16_t bit, int16_t on)
{
    int16_t idx = bit >> 3;
    int16_t bits = 1 << (bit & 7);
    uint8_t *p = (uint8_t *)(&g_cur_colony_rec->flags[idx]);

    if (on != 0)
        *p |= bits;
    else
        *p &= ~bits;
}

int16_t set_job(int16_t colonist, int16_t job)
{
    int16_t canon; /* names chosen for the frame slots */
    int16_t result = 0;
    DOS_LOCAL(int16_t, goods, [3]);
    int16_t count;
    int16_t i;
    int16_t old_job;
    int16_t idx;
    int16_t u;
    DOS_LOCAL(uint8_t, keep, [16]);
    int16_t take;
    int16_t mode;
    int16_t sp;

    canon = job;
    if (canon == JOB_DRAGOON)
        canon = JOB_SOLDIER;
    old_job = get_job(colonist);
    count = job_cargo(goods, old_job);
    for (i = 0; i < count; i++) {
        u = nth_unit_with_job(colonist - g_cur_colony_rec->pop);
        switch (goods[i]) {
        case GOODS_TOOLS:
            take = g_units[u].hold.w.tools;
            break;
        case GOODS_HORSES:
            take = 50;
            break;
        case GOODS_FOOD:
            take = 0;
            break;
        case GOODS_MUSKETS:
        default:
            take = 50;
            break;
        }
        g_cur_colony_rec->stock[goods[i]] += take;
    }
    memset(keep, 0, 16);
    take = g_cur_colony_rec->stock[GOODS_TOOLS] / 20;
    keep[GOODS_TOOLS] = (int16_t)(take * 20) > 100 ? 100 : (int16_t)(take * 20);
    keep[GOODS_MUSKETS] = 50;
    keep[GOODS_HORSES] = 50;
    if (job != old_job)
        set_progress(colonist, 0);
    mode = job_transfer_type(colonist, job);
    switch (mode) {
    case 0:
        g_cur_colony_rec->jobs[colonist] = job;
        result = colonist;
        break;
    case 2:
        u = create_unit(unit_of_job(job), g_cur_colony_rec->nation, g_cur_colony_rec->x, g_cur_colony_rec->y);
        if (u >= 0) {
            end_unit_turn(u);
            sp = get_specialty(colonist);
            g_units[u].spec = sp;
            if (job == JOB_PIONEER)
                g_units[u].hold.w.tools = keep[GOODS_TOOLS];
            delete_colonist(colonist);
            result = g_cur_colony_rec->pop;
            reset_colony_units();
        }
        break;
    case 1:
        u = nth_unit_with_job(colonist - g_cur_colony_rec->pop);
        g_units[u].type = unit_of_job(job);
        g_units[u].orders = ORDERS_NONE;
        if (job == JOB_PIONEER)
            g_units[u].hold.w.tools = keep[GOODS_TOOLS];
        end_unit_turn(u);
        result = colonist;
        reset_colony_units();
        break;
    case 3:
    default:
        if (g_cur_colony_rec->pop < 32) {
            u = nth_unit_with_job(colonist - g_cur_colony_rec->pop);
            g_cur_colony_rec->bells_cap += 100;
            idx = g_cur_colony_rec->pop++;
            set_job(idx, job);
            set_specialty(idx, g_units[u].spec);
            delete_unit(u);
            result = idx;
            if (g_cur_colony_rec->pop >= 3 && g_menu_active == 0
                && has_father(g_cur_colony_rec->nation, FATHER_LA_SALLE) != 0)
                set_building(BUILDING_STOCKADE, 1);
            reset_colony_units();
        } else
            idx = g_cur_colony_rec->pop - 1;
        break;
    }
    count = job_cargo(goods, job);
    for (i = 0; i < count; i++) {
        take = keep[goods[i]];
        g_cur_colony_rec->stock[goods[i]] = (int16_t)(g_cur_colony_rec->stock[goods[i]] - take) >= 0
            ? (int16_t)(g_cur_colony_rec->stock[goods[i]] - take)
            : 0;
    }
    if (g_cur_colony_rec->pop == 0)
        g_abandon_flag = 1;
    return result;
}

int16_t job_count(int16_t job)
{
    int16_t count = 0;
    int16_t colonist;

    for (colonist = 0; colonist < g_cur_colony_rec->pop; colonist++)
        if (get_job(colonist) == job)
            count++;
    return count;
}

int16_t specialty_count(int16_t spec)
{
    int16_t count = 0;
    int16_t colonist;

    for (colonist = 0; colonist < g_cur_colony_rec->pop; colonist++)
        if (get_specialty(colonist) == spec)
            count++;
    return count;
}

int16_t count_experts(void)
{
    int16_t count = 0;
    int16_t job;
    int16_t colonist;
    int16_t skill;

    for (colonist = 0; colonist < g_cur_colony_rec->pop; colonist++) {
        skill = get_specialty(colonist);
        job = get_job(colonist);
        if (skill < 19 && skill == job)
            count++;
    }
    return count;
}

int16_t nth_guy_in_job(uint8_t job, int16_t nth)
{
    int16_t result = -1;
    int16_t k = -1;
    int16_t guy;

    for (guy = 0; result < 0 && guy < g_cur_colony_rec->pop; guy++) {
        if (g_cur_colony_rec->jobs[guy] == job) {
            k++;
            if (k == nth)
                result = guy;
        }
    }
    return result;
}

void reset_building_sequence(void)
{
    int32_t seed;

    random_activate(g_event_seed);
    seed = (int32_t)((int16_t)(g_cur_colony_rec->y << 8)) + g_cur_colony_rec->x + g_seed_base;
    random_reseed(seed);
}

int16_t base_building(int16_t building)
{
    if (building < 0)
        return building;
    while (g_buildings[building].prev_level >= 0)
        building = g_buildings[building].prev_level;
    return building;
}

int16_t job_of_building(int16_t building)
{
    int16_t r;

    r = g_job_of_building[building];
    return r;
}

int16_t building_site(int16_t b)
{
    int16_t r = -1;

    b = base_building(b);
    if (has_building(b))
        r = g_site_slot[g_buildings[b].family];
    return r;
}

int16_t building_site_if_top(int16_t b)
{
    int16_t r = -1;
    int16_t slot;

    if (has_building(b)) {
        slot = g_site_slot[g_buildings[b].family];
        if (g_site_building[slot] == (int8_t)b)
            r = slot;
    }
    return r;
}

int16_t guys_at_building(int16_t building)
{
    int16_t who;
    int16_t count = 0;
    int16_t job;

    if (base_building(building) == BUILDING_STOCKADE) {
        for (who = g_tile_first_unit; who >= 0; who = next_unit(who))
            if (is_colonist(who) != 0)
                count++;
        count = -count;
    } else {
        job = job_of_building(building);
        if (job < 0)
            return count;
        count = job_count(job);
    }
    return count;
}

int16_t job_is_useful(int16_t job)
{
    int16_t r = 0;
    int16_t b;

    if (job >= 0) {
        b = building_of_job(job);
        if (b >= 0) {
            r = 1;
            b = g_buildings[b].next_level;
            if (b >= 0)
                r = 2;
        }
    }
    return r;
}

int16_t food_box_size(int16_t *pa, int16_t *pb)
{
    int16_t step = 20;
    int16_t result = step * 10;

    if (pb != 0)
        *pb = step;
    if (pa != 0)
        *pa = (int16_t)(((g_icons__far_i16[0xa9] + 1) * step) - 1) > 118
            ? 118
            : (int16_t)(((g_icons__far_i16[0xa9] + 1) * step) - 1);
    return result;
}

int16_t colonist_find(int16_t colonist, int16_t *px, int16_t *py)
{
    int16_t found = 0;
    int16_t j;
    int16_t i;

    for (j = 0; j < 5; j++) {
        for (i = 0; i < 5; i++) {
            if (get_field(i, j) == (char)colonist) {
                *px = i;
                *py = j;
                found = 1;
            }
        }
    }
    return found;
}

void pick_up_colonist(int16_t id)
{
    DOS_LOCAL(int16_t, x, );
    DOS_LOCAL(int16_t, y, );

    if (colonist_find(id, &x, &y))
        set_field(x, y, -1);
}

int16_t get_yield_type(int16_t x, int16_t y, int16_t *spec)
{
    int16_t r = -1;
    int16_t c;

    c = get_field(x, y);
    if (c >= 0) {
        r = get_job(c);
        *spec = get_specialty(c);
    }
    return r;
}

int16_t terrain_between(int16_t x, int16_t y, uint8_t lo, uint8_t hi)
{
    int16_t r = 0;
    uint8_t t;

    if (on_map(x, y)) {
        t = map_get(x, y) & 0x1f;
        if (t >= lo && t <= hi)
            r = 1;
    }
    return r;
}

int16_t scan_for_terrain(int16_t x, int16_t y, uint8_t lo, uint8_t hi)
{
    int16_t i;
    int16_t count = 0;

    for (i = 0; i < 8; i++)
        count += terrain_between(g_dir_dx[i] + x, g_dir_dy[i] + y, lo, hi);
    return count;
}

int16_t tile_has_feature(int16_t x, int16_t y, uint8_t mask)
{
    int16_t r = 0;

    if (on_map(x, y) && (feature_get(x, y) & mask))
        r = 1;
    return r;
}

int16_t count_feature_around(int16_t x, int16_t y, uint8_t mask)
{
    int16_t i;
    int16_t count = 0;

    for (i = 0; i < 8; i++)
        count += tile_has_feature(g_dir_dx[i] + x, g_dir_dy[i] + y, mask);
    return count;
}

/* job: the yield column, an outdoor job; 0..7 are also the goods they make, 8 is the fisherman */
int16_t resource_bonus(int16_t resource, int16_t job)
{
    int16_t r = 0;

    if (resource == RESOURCE_GAME && job == JOB_FARMER)
        r += 2;
    if (resource == RESOURCE_OASIS && job == JOB_FARMER)
        r += 2;
    if (resource == RESOURCE_WHEAT && job == JOB_FARMER)
        r += 2;
    if (resource == RESOURCE_GAME && job == JOB_FUR_TRAPPER)
        r += 2;
    if (resource == RESOURCE_BEAVER && job == JOB_FUR_TRAPPER)
        r += 3;
    if (resource == RESOURCE_PRIME_COTTON && job == JOB_COTTON_PLANTER)
        r = -1;
    if (resource == RESOURCE_PRIME_TOBACCO && job == JOB_TOBACCO_PLANTER)
        r = -1;
    if (resource == RESOURCE_PRIME_SUGAR && job == JOB_SUGAR_PLANTER)
        r = -1;
    if (resource == RESOURCE_PRIME_TIMBER && job == JOB_LUMBERJACK)
        r += 2;
    if (resource == RESOURCE_MINERALS && job == JOB_ORE_MINER)
        r += 3;
    if (resource == RESOURCE_ORE_DEPOSIT && job == JOB_ORE_MINER)
        r += 2;
    if (resource == RESOURCE_MINERALS && job == JOB_SILVER_MINER)
        r += 1;
    if (resource == RESOURCE_SILVER_DEPOSIT && job == JOB_SILVER_MINER)
        r += 2;
    if (resource == RESOURCE_FISHERY && job == JOB_FISHERMAN)
        r += 3;
    return r;
}

int16_t compute_yield(int16_t col, int16_t row, int16_t *kind_out, int16_t flag)
{
    /* names chosen for the frame slots (21 locals, 16 buckets) */
    int16_t divisor;
    int16_t tories;
    int16_t step;
    int16_t convert;
    int16_t ty;
    int16_t tx;
    int16_t water;
    DOS_LOCAL(int16_t, farmfish7, );
    DOS_LOCAL(int16_t, kind, );
    DOS_LOCAL(int16_t, bonus, );
    int16_t expert;
    uint8_t mapbyte9;
    DOS_LOCAL(int16_t, amount, );
    int16_t colonist;
    int16_t spec;
    int16_t terr;
    int16_t sol;
    DOS_LOCAL(int16_t, morale, );
    DOS_LOCAL(int16_t, deco, );
    DOS_LOCAL(int16_t, spec_at, );
    DOS_LOCAL(int16_t, unworked, );

    amount = 0;
    farmfish7 = 0;
    unworked = 0;
    *kind_out = kind = get_yield_type(col, row, &spec_at);
    if (kind < 0)
        return amount;
    tx = g_cur_colony_rec->x + col - 2;
    ty = g_cur_colony_rec->y + row - 2;
    mapbyte9 = map_get(tx, ty);
    terr = terrain_type(mapbyte9);
    deco = resource_at(tx, ty);
    amount = g_terrain_rows[terr].yield[kind];
    if (amount != 0) {
        if (kind >= 8) {
            water = scan_for_terrain(tx, ty, TERRAIN_OCEAN, TERRAIN_SEA_LANE);
            if (water >= 8)
                amount -= 2;
            else if (water >= 6)
                amount--;
            else if (water < 6)
                amount++;
            else if (water < 4)
                amount += 2;
            else if (water < 3)
                amount += 3;
            else if (water < 1)
                amount += 4;
        }
        if (kind == GOODS_FURS) {
            if (road_at(tx, ty))
                amount++;
            if (mapbyte9 & MAP0_RIVER) {
                amount++;
                if (mapbyte9 & MAP0_MAJOR_RIVER)
                    amount++;
            }
        }
    }
    amount = amount < 0 ? 0 : amount;
    colonist = get_field(col, row);
    spec = get_specialty(colonist);
    expert = spec == kind ? 1 : 0;
    convert = spec == JOB_CONVERT ? 1 : 0;
    farmfish7 = kind == JOB_FARMER || kind == JOB_FISHERMAN ? 1 : 0;
    sol = colony_rebel();
    tories = ((int16_t)((g_cur_colony_rec->pop * (100 - sol)) + 50)) / 100;
    divisor = g_cur_colony_rec->nation < NATION_EUROPEAN_COUNT && nation_is_human(g_cur_colony_rec->nation)
        ? 10 - g_game.difficulty
        : 10;
    if (g_cur_colony_rec->nation >= NATION_EUROPEAN_COUNT || !nation_is_human(g_cur_colony_rec->nation))
        tories = 0;
    morale = -(tories / divisor);
    if (g_cur_colony_rec->status & COLONY_REBEL_MAJORITY)
        morale++;
    if (g_cur_colony_rec->status & COLONY_REBEL_UNANIMOUS)
        morale++;
    if (amount != 0 && morale > 0)
        amount += morale;
    if (expert != 0) {
        if (amount != 0) {
            if (farmfish7 != 0) {
                amount += 2;
                if (morale > 0)
                    amount += morale;
            } else
                amount = amount * 2;
        }
    }
    bonus = resource_bonus(deco, *kind_out);
    if (deco == RESOURCE_FISHERY && amount <= 0)
        bonus = 0;
    if (bonus < 0)
        amount = amount * 2;
    else {
        if (expert != 0)
            bonus = bonus * 2;
        amount += bonus;
    }
    if (deco == RESOURCE_MINERALS) {
        if (*kind_out == GOODS_ORE)
            g_depletion_rolls++;
        if (*kind_out == GOODS_SILVER)
            g_depletion_rolls += 2;
    }
    if (deco == RESOURCE_SILVER_DEPOSIT && *kind_out == GOODS_SILVER)
        g_depletion_rolls++;
    if (*kind_out == GOODS_SILVER && deco == -1) {
        if (!(feature_get(tx, ty) & MAP1_DEPLETED))
            unworked = 1;
        if (*kind_out == GOODS_SILVER && !(feature_get(tx, ty) & MAP1_DEPLETED) && amount != 0)
            amount = road_at(tx, ty) || expert != 0 ? 1 : 0;
    }
    if (kind == GOODS_LUMBER)
        amount = amount * 2;
    if (amount > 0 && unworked == 0) {
        step = 1;
        if ((expert != 0 && farmfish7 == 0) || kind == GOODS_LUMBER)
            step = 2;
        bonus = 0;
        if (kind == GOODS_FOOD)
            bonus += step;
        if (road_at(tx, ty) && kind > GOODS_COTTON)
            bonus += step;
        if ((feature_get(tx, ty) & MAP1_PLOWED) && kind <= GOODS_COTTON)
            bonus += step;
        if (mapbyte9 & MAP0_RIVER) {
            bonus += step;
            if ((mapbyte9 & MAP0_MAJOR_RIVER) && bonus == step)
                bonus += step;
        }
        amount += bonus;
    }
    if (kind >= 8 && has_building(BUILDING_DOCKS) == 0)
        amount = 0;
    if (kind == GOODS_FURS && has_father(g_cur_colony_rec->nation, FATHER_HENRY_HUDSON) != 0)
        amount += amount;
    if (convert != 0 && amount > 0
        && (kind == GOODS_FOOD || kind == GOODS_TOBACCO || kind == GOODS_COTTON || kind == GOODS_SUGAR
            || kind == GOODS_FURS || kind >= 8))
        amount++;
    amount = amount < 0 ? 0 : amount;
    if (flag != 0 && kind >= 8)
        *kind_out = 0;
    if (amount != 0 && morale < 0) {
        amount += morale;
        amount = amount < 0 ? 0 : amount;
    }
    return amount;
}

int16_t compute_colonist_yield(int16_t colonist, int16_t *good)
{
    /* names chosen for the frame slots */
    int16_t slot;
    int16_t rate;
    int16_t sol;
    int16_t pen;
    int16_t n5;
    int16_t div;
    int16_t tories;
    int16_t base;
    int16_t expert;
    int16_t out;
    int16_t job;
    int16_t spec;

    job = get_job(colonist);
    spec = get_specialty(colonist);
    expert = spec == job ? 1 : 0;
    sol = colony_rebel();
    tories = ((int16_t)((g_cur_colony_rec->pop * (100 - sol)) + 50)) / 100;
    div = g_cur_colony_rec->nation < NATION_EUROPEAN_COUNT && nation_is_human(g_cur_colony_rec->nation)
        ? 10 - g_game.difficulty
        : 10;
    if (g_cur_colony_rec->nation >= NATION_EUROPEAN_COUNT || !nation_is_human(g_cur_colony_rec->nation))
        tories = 0;
    pen = -(tories / div);
    if (g_cur_colony_rec->status & COLONY_REBEL_MAJORITY)
        pen++;
    if (g_cur_colony_rec->status & COLONY_REBEL_UNANIMOUS)
        pen++;
    base = expert ? 3 : 1;
    out = -1;
    slot = building_of_job(job);
    best_building(slot);
    switch (spec) {
    case JOB_CRIMINAL:
    case JOB_CONVERT:
        rate = 1;
        break;
    case JOB_INDENTURED_SERVANT:
        rate = 2;
        break;
    default:
        rate = 3;
        break;
    }
    switch (job) {
    case JOB_CARPENTER:
        out = PROD_HAMMERS;
        base = expert ? 6 : rate;
        base += pen;
        if (has_building(BUILDING_LUMBER_MILL))
            base = base * 2;
        break;
    case JOB_PREACHER:
        base = expert ? 6 : rate;
        out = PROD_CROSSES;
        base += pen;
        if (has_building(BUILDING_CATHEDRAL))
            base = base * 2;
        if (has_father(g_cur_colony_rec->nation, FATHER_WILLIAM_PENN))
            base += base >> 1;
        break;
    case JOB_DISTILLER:
    case JOB_TOBACCONIST:
    case JOB_WEAVER:
    case JOB_FUR_TRADER:
    case JOB_BLACKSMITH:
    case JOB_GUNSMITH:
        out = job;
        base = rate;
        base += pen;
        n5 = building_level(slot);
        if (n5 > 1)
            base += rate;
        if (n5 > 2)
            base += base >> 1;
        if (expert)
            base = base * 2;
        break;
    case JOB_STATESMAN:
        base = rate;
        base += pen;
        out = PROD_BELLS;
        if (expert)
            base = base * 2;
        break;
    }
    if (good != 0)
        *good = out;
    base = base < 0 ? 0 : base;
    return base;
}

void compute_colony_yield(void)
{
    /* names chosen for the frame slots */
    int16_t eat;
    int16_t p0;
    int16_t breed;
    int16_t bamt;
    int16_t surplus;
    int16_t amount;
    int16_t amt;
    int16_t bonus;
    int16_t row;
    int16_t col;
    DOS_LOCAL(int16_t, kind, );
    int16_t deco;
    int16_t river;
    int16_t i;
    DOS_LOCAL(int16_t, bkind4, );
    DOS_LOCAL(int16_t, terrain, );
    int16_t horse_food4;
    int16_t used;
    int16_t step;
    int16_t cap;

    g_fish_food = 0;
    g_depletion_rolls = 0;
    terrain = terrain_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
    if (terrain == TERRAIN_ARCTIC)
        g_center_food = 0;
    else if (terrain == TERRAIN_DESERT || terrain == TERRAIN_SCRUB_FOREST_2
             || terrain == TERRAIN_SCRUB_FOREST)
        g_center_food = 1;
    else if (terrain == TERRAIN_MOUNTAINS || terrain == TERRAIN_HILLS
             || (terrain >= TERRAIN_BOREAL_FOREST && terrain < TERRAIN_BOREAL_FOREST_2)
             || (terrain >= TERRAIN_BOREAL_FOREST_2 && terrain < TERRAIN_ARCTIC))
        g_center_food = 2;
    else
        g_center_food = 3;
    if (g_game.difficulty == DIFFICULTY_DISCOVERER)
        g_center_food = g_center_food + 2;
    if (g_game.difficulty == DIFFICULTY_EXPLORER)
        g_center_food++;
    if (feature_get(g_cur_colony_rec->x, g_cur_colony_rec->y) & MAP1_PLOWED)
        g_center_food++;
    deco = resource_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
    river = 0;
    p0 = map_get(g_cur_colony_rec->x, g_cur_colony_rec->y);
    if (p0 & MAP0_RIVER) {
        river++;
        if (p0 & MAP0_MAJOR_RIVER)
            river++;
    }
    if (deco == RESOURCE_OASIS || deco == RESOURCE_GAME || deco == RESOURCE_WHEAT)
        g_center_food = g_center_food + 2;
    if (g_cur_colony_rec->status & COLONY_REBEL_MAJORITY)
        g_center_food++;
    if (g_cur_colony_rec->status & COLONY_REBEL_UNANIMOUS)
        g_center_food++;
    g_center_kind = -1;
    g_center_amount = 0;
    for (i = 1; i < 8; i++) {
        if (i == GOODS_LUMBER)
            continue;
        amount = g_terrain_rows[terrain].yield[i];
        bonus = resource_bonus(deco, i);
        if (bonus < 0)
            amount <<= 1;
        else
            amount += bonus;
        if (g_center_amount < amount) {
            g_center_kind = i;
            g_center_amount = amount;
        }
    }
    if (g_center_kind >= 0) {
        if (g_game.difficulty == DIFFICULTY_DISCOVERER)
            g_center_amount++;
        g_center_amount = g_center_amount + river;
        if (g_cur_colony_rec->status & COLONY_REBEL_MAJORITY)
            g_center_amount++;
        if (g_cur_colony_rec->status & COLONY_REBEL_UNANIMOUS)
            g_center_amount++;
    }
    for (i = 0; i < 20; i++)
        g_prod[i] = 0;
    g_prod[GOODS_FOOD] += g_center_food;
    if (g_center_kind >= 0)
        g_prod[g_center_kind] += g_center_amount;
    for (row = 0; row < 5; row++)
        for (col = 0; col < 5; col++) {
            amt = compute_yield(col, row, &kind, 1);
            if (kind >= 0) {
                if (g_cur_colony_rec->jobs[get_field(col, row)] == JOB_FISHERMAN)
                    g_fish_food = g_fish_food + amt;
                g_prod[kind] += amt;
            }
        }
    for (i = 0; g_cur_colony_rec->pop > i; i++) {
        bamt = compute_colonist_yield(i, &bkind4);
        if (bkind4 >= 0)
            g_prod[bkind4] += bamt;
    }
    g_prod[PROD_CROSSES]++;
    if (has_building(BUILDING_CHURCH))
        g_prod[PROD_CROSSES]++;
    if (has_building(BUILDING_CATHEDRAL))
        g_prod[PROD_CROSSES]++;
    g_bells_extra = 0;
    g_prod[PROD_BELLS]++;
    if (has_father(g_cur_colony_rec->nation, FATHER_THOMAS_JEFFERSON))
        g_prod[PROD_BELLS] += (uint16_t)g_prod[PROD_BELLS] >> 1;
    if (has_father(g_cur_colony_rec->nation, FATHER_THOMAS_PAINE))
        g_prod[PROD_BELLS] +=
            (uint16_t)(g_nations[g_cur_colony_rec->nation].tax * (uint16_t)g_prod[PROD_BELLS]) / 100;
    if (has_father(g_cur_colony_rec->nation, FATHER_SIMON_BOLIVAR)
        && (g_cur_colony_rec->nation >= NATION_EUROPEAN_COUNT || !nation_is_human(g_cur_colony_rec->nation)))
        g_prod[PROD_BELLS] += (g_cur_colony_rec->pop + 3) / 5;
    g_prod[PROD_BELLS] += g_bells_extra;
    if (has_building(BUILDING_NEWSPAPER))
        g_prod[PROD_BELLS] <<= 1;
    else if (has_building(BUILDING_PRINTING_PRESS))
        g_prod[PROD_BELLS] += (uint16_t)g_prod[PROD_BELLS] >> 1;
    if (g_cur_colony_rec->stock[GOODS_HORSES] >= 2) {
        step = 25;
        if (has_building(BUILDING_STABLES) == 0)
            step <<= 1;
        horse_food4 = ((int16_t)((g_cur_colony_rec->stock[GOODS_HORSES] + step) - 1)) / step * 2;
        breed = horse_food4;
    } else
        breed = horse_food4 = 0;
    eat = g_cur_colony_rec->pop * 2;
    surplus = g_prod[GOODS_FOOD] - eat;
    surplus = surplus < 0 ? 0 : surplus;
    horse_food4 = ((int16_t)(surplus + 1)) >> 1 > breed ? breed : ((int16_t)(surplus + 1)) >> 1;
    cap = get_warehouse();
    used = ((int16_t)(cap - g_cur_colony_rec->stock[GOODS_HORSES]) >= 0
                ? (int16_t)(cap - g_cur_colony_rec->stock[GOODS_HORSES])
                : 0)
            > horse_food4
        ? horse_food4
        : ((int16_t)(cap - g_cur_colony_rec->stock[GOODS_HORSES]) >= 0
               ? (int16_t)(cap - g_cur_colony_rec->stock[GOODS_HORSES])
               : 0);
    eat += used;
    g_prod[GOODS_HORSES] += breed;
    g_shortfall[GOODS_HORSES] = breed - used;
    simple_cash_flow(0, eat);
    simple_cash_flow(5, g_prod[PROD_HAMMERS]);
    factory_cash_flow(GOODS_ORE, JOB_BLACKSMITH);
    factory_cash_flow(GOODS_TOBACCO, JOB_TOBACCONIST);
    factory_cash_flow(GOODS_COTTON, JOB_WEAVER);
    factory_cash_flow(GOODS_FURS, JOB_FUR_TRADER);
    factory_cash_flow(GOODS_SUGAR, JOB_DISTILLER);
    simple_cash_flow(14, g_prod[GOODS_MUSKETS]);
}

int16_t colony_field_status(int16_t cx, int16_t cy)
{
    /* names chosen for the frame slots */
    int16_t x;
    DOS_LOCAL(int16_t, ady, );
    int16_t u4;
    int16_t adx;
    int16_t ring;
    int16_t i;
    int16_t rdyj;
    int16_t rdxk;
    int16_t flagsl;
    int16_t y;
    DOS_LOCAL(int16_t, owner, );

    flagsl = 0;
    x = g_cur_colony_rec->x + cx - 2;
    y = g_cur_colony_rec->y + cy - 2;
    adx = ABS((int16_t)(cx - 2));
    ady = ABS((int16_t)(cy - 2));
    if (on_map(x, y) == 0 || near_enough(adx, ady, colony_map_status()) == 0) {
        flagsl |= 0x10;
        return flagsl;
    }
    if (g_cur_colony_rec->nation < NATION_EUROPEAN_COUNT
        && (site_get(x, y) & ((int16_t)(0x10 << g_cur_colony_rec->nation))) == 0) {
        flagsl |= 0x10;
        return flagsl;
    }
    owner = is_unit(x, y);
    if (owner >= 0 && owner != g_cur_colony_rec->nation && terrain_is_ocean(x, y) == 0 && owner < 4) {
        u4 = top_unit_in_square(x, y);
        while (u4 >= 0) {
            if ((unit_type_of(u4).attack > 1
                 || (g_units[u4].type == UNIT_PIONEERS && unit_nation(u4) < 4
                     && nation_is_human(unit_nation(u4))))
                && (g_units[u4].orders == ORDERS_FORTIFY || g_units[u4].orders == ORDERS_FORTIFIED)) {
                flagsl |= 0x80;
                spot_unit(u4, g_cur_colony_rec->nation);
            }
            u4 = next_unit(u4);
        }
    }
    if (lost_city_at(x, y))
        flagsl |= 2;
    for (i = 0; g_game.settlement_count > i; i++)
        if (g_settlements[i].x == (uint8_t)x && g_settlements[i].y == (uint8_t)y)
            flagsl |= 4;
    for (i = 0; g_game.colony_count > i; i++) {
        if (i != g_cur_colony_idx) {
            if (g_colonies[i].x == (uint8_t)x && g_colonies[i].y == (uint8_t)y)
                flagsl |= 0x20;
            if (ABS((int16_t)(g_colonies[i].x - x)) <= 2 && ABS((int16_t)(g_colonies[i].y - y)) <= 2) {
                rdxk = g_cur_colony_rec->x - g_colonies[i].x + cx;
                rdyj = g_cur_colony_rec->y - g_colonies[i].y + cy;
                ring = field_index(rdxk, rdyj);
                if (ring >= 0 && g_colonies[i].slots[ring] >= 0)
                    flagsl |= 0x40;
            }
        }
    }
    if (adx == 0 && ady == 0)
        flagsl |= 8;
    return flagsl;
}

void colony_field_table(void)
{
    int16_t i;
    int16_t j;

    if (g_grid_marks_done == 0) {
        for (j = 0; j < 5; j++)
            for (i = 0; i < 5; i++)
                g_grid_marks[i][j] = colony_field_status(i, j);
    }
    g_grid_marks_done = 1;
}

void colony_indian_table(void)
{
    /* names chosen for the frame slots */
    int16_t x;
    int16_t i;
    int16_t village;
    int16_t region;
    int16_t ownern;
    int16_t y;
    int16_t j;
    int16_t lvl;

    region = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
    colony_field_table();
    for (j = 0; j < 5; j++) {
        for (i = 0; i < 5; i++) {
            ownern = -1;
            x = g_cur_colony_rec->x + i - 2;
            y = g_cur_colony_rec->y + j - 2;
            if (on_map(x, y) != 0) {
                village = find_close_village(x, y, -1, region);
                if (village >= 0) {
                    lvl = tribe_radius(g_cur_tribe);
                    if (g_nearest_dist <= lvl)
                        ownern = g_cur_settlement_rec->owner;
                }
            }
            if (get_field(i, j) >= 0)
                ownern = -1;
            if (terrain_is_ocean(x, y) != 0)
                ownern = -1;
            if (get_indian(i, j) != 0)
                ownern = -1;
            if (ownern >= 0 && (get_treaty(g_cur_colony_rec->nation, ownern) & TREATY_CONTACT) == 0)
                ownern = -1;
            if (has_father(g_cur_colony_rec->nation, FATHER_PETER_MINUIT) != 0)
                ownern = -1;
            g_cell_claim[i][j] = g_tile_tribe[i][j] = ownern;
            if (ownern >= 0 && g_grid_marks[i][j] == 0 && is_unit(x, y) < 0 && is_city(x, y) < 0)
                owner_set(x, y, ownern);
        }
    }
}

void pick_up_invalid_colonists(void)
{
    int16_t i;
    int16_t j;

    for (j = 0; j < 5; j++)
        for (i = 0; i < 5; i++)
            if (g_grid_marks[i][j] != 0)
                set_field(i, j, -1);
}

/* preassign_colonist_to_field's last steps: the best job's amount and score where the callers
 * read them, and the best job in kind (a local on the DOS stack) */
static int16_t preassign_result(int16_t result, int16_t amount, int16_t score, int16_t &kind,
                                int16_t best_kind)
{
    g_best_job_amount = amount;
    g_best_job_score = score;
    kind = best_kind;
    return result;
}

int16_t preassign_colonist_to_field(int16_t colonist, int16_t want)
{
    /* names chosen for the frame slots */
    int16_t room;
    int16_t capacity;
    int16_t value3;
    int16_t tcost9;
    int16_t region2;
    int16_t result;
    int16_t claim;
    int16_t best_kind6;
    int16_t i;
    int16_t armed;
    int16_t best_score;
    int16_t best_row6;
    int16_t best_col;
    int16_t best_amountk;
    DOS_LOCAL(int16_t, score, );
    DOS_LOCAL(int16_t, kind, );
    int16_t penalty;
    int16_t nation5;
    int16_t weight;
    int16_t food_short7;
    DOS_LOCAL(int16_t, job, );
    DOS_LOCAL(int16_t, terrain, );
    int16_t saved;
    int16_t amount;
    int16_t row;
    int16_t orig_kind8;
    int16_t ring_n;
    DOS_LOCAL(int16_t, human, );
    int16_t col;

    result = 1;
    armed = 0;
    region2 = 0;
    nation5 = g_cur_colony_rec->nation;
    human = nation5 < NATION_EUROPEAN_COUNT && nation_is_human(nation5);
    capacity = get_warehouse();
    if (human == 0) {
        saved = colonist;
        for (colonist = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y); colonist >= 0;
             colonist = next_unit(colonist))
            if (unit_type_of(colonist).defence > 1)
                armed++;
        colonist = saved;
        region2 = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
    }
    best_score = 0;
    best_amountk = 0;
    best_kind6 = -1;
    orig_kind8 = get_job(colonist);
    set_job(colonist, JOB_TEACHER);
    compute_colony_yield();
    food_short7 = (int16_t)g_prod[GOODS_FOOD] < g_consumption[GOODS_FOOD];
    if (g_ai_managing_colony != 0)
        food_short7 = 0;
    if (human == 0) {
        if (get_warehouse() < g_cur_colony_rec->stock[GOODS_FOOD])
            food_short7 = 0;
        if ((int16_t)(g_deficit[GOODS_FOOD] << 4) < g_cur_colony_rec->stock[GOODS_FOOD])
            food_short7 = 0;
    }
    if (food_short7 == 0 && want < 0 && human != 0 && job_count(JOB_CARPENTER) == 0
        && g_cur_colony_rec->pop >= 3
        && *((int8_t *)g_cur_colony_rec + offsetof(Colony, flags) + 0x10)
            >= 0) { /* flags[0x10]: past flags[6], in the record, as shipped */
        set_job(colonist, JOB_CARPENTER);
        result = 0;
        return preassign_result(result, best_amountk, best_score, kind, best_kind6);
    }
    g_trial_placement = 1;
    ring_n = g_ring_tile_count[colony_map_status() - 1];
    for (i = 0; i < ring_n; i++) {
        col = g_ring_dx[i] + 2;
        row = g_ring_dy[i] + 2;
        if (g_grid_marks[col][row] != 0)
            continue;
        if (human != 0 && g_tile_tribe[col][row] >= 0)
            continue;
        if (g_cur_colony_rec->slots[i] >= 0)
            continue;
        set_field(col, row, colonist);
        for (job = 0; job < 9; job++) {
            if (want >= 0 && job != want)
                continue;
            set_job(colonist, job);
            amount = compute_yield(col, row, &kind, 0);
            score = amount;
            if (want < 0) {
                room = capacity - g_cur_colony_rec->stock[kind];
                room = room < 1 ? 1 : room;
                score = room > score ? score : room;
            }
            score = score << 3;
            if (score != 0)
                score += (int16_t)((7 - ABS((int16_t)(col - 2))) - ABS((int16_t)(row - 2)));
            if (want < 0 && job == orig_kind8 && human != 0)
                score = score * 2;
            if (want >= 0) {
                /* the job asked for: its yield is the score */
            } else if (food_short7 != 0) {
                if (job == JOB_FARMER || job == JOB_FISHERMAN) {
                    if (job == JOB_FISHERMAN && score != 0)
                        score += 8;
                    score = score << 5;
                    if (score != 0) {
                        terrain = terrain_at(g_cur_colony_rec->x + col - 2, g_cur_colony_rec->y + row - 2);
                        tcost9 = (uint8_t)g_terrain_rows[terrain].best_goods_value;
                        if (terrain >= TERRAIN_BOREAL_FOREST && terrain < TERRAIN_ARCTIC
                            && g_cur_colony_rec->stock[GOODS_LUMBER] <= 10 && g_prod[GOODS_LUMBER] == 0)
                            tcost9 += 24;
                        score = (int16_t)(score - tcost9) < 1 ? 1 : (int16_t)(score - tcost9);
                    }
                }
                if (g_tile_tribe[col][row] >= 0)
                    score = score >> 1;
            } else {
                if (job == JOB_FISHERMAN || job == JOB_FARMER) {
                    if (g_cur_colony_rec->pop < (int8_t)(ring_n * 2) && g_ai_managing_colony != 0)
                        value3 = 4;
                    else
                        value3 = 0;
                    if (human != 0 || want >= 0)
                        value3 = value3 < 1 ? 1 : value3;
                } else {
                    value3 = g_goods_value[nation5][kind];
                    if (human == 0 && kind == GOODS_ORE && g_cur_colony_rec->pop >= 8
                        && g_game.turn_counter >= 80) {
                        value3 += 2;
                        if (g_rank[g_game.player_nation] <= g_rank[nation5]) {
                            value3 += building_level(BUILDING_BLACKSMITHS_SHOP);
                            value3 += (int16_t)(building_level(BUILDING_ARMORY) * 2);
                        }
                    }
                }
                weight = value3 + 1;
                if (want < 0) {
                    if (g_deficit[kind] != 0 || g_shortfall[kind] != 0) {
                        weight++;
                        if (g_shortfall[kind] != 0)
                            score = score * 2;
                    } else if (job == JOB_LUMBERJACK
                               && (uint16_t)(g_cur_colony_rec->stock[GOODS_LUMBER] + g_prod[GOODS_LUMBER])
                                   >= 2)
                        weight--;
                    weight += job_is_useful(g_paired_job[job]);
                    claim = g_tile_tribe[col][row];
                    if (claim >= 0) {
                        penalty = 4 - pissed(claim, nation5);
                        if (g_tribe_region[claim][region2] > g_nation_region[nation5][region2])
                            penalty = penalty * 2;
                        if (g_tribe_strength[claim] > g_nation_land_strength[nation5])
                            penalty = ((int16_t)((penalty * 2) + penalty)) >> 1;
                        penalty = (int16_t)(penalty - armed) >= 0 ? (int16_t)(penalty - armed) : 0;
                        weight -= penalty;
                    }
                }
                weight = weight < 0 ? 0 : weight;
                score = (weight + value3) * score;
                if (want < 0 && kind != GOODS_LUMBER && terrain >= TERRAIN_BOREAL_FOREST
                    && terrain < TERRAIN_ARCTIC && g_cur_colony_rec->stock[GOODS_LUMBER] <= 10
                    && g_prod[GOODS_LUMBER] == 0)
                    score -= 10;
            }
            if (best_score < score) {
                best_score = score;
                best_kind6 = kind;
                best_amountk = amount;
                best_col = col;
                best_row6 = row;
            }
        }
        set_field(col, row, -1);
    }
    g_trial_placement = 0;
    if (best_kind6 >= 0)
        result = 0;
    if (best_kind6 >= 0 && want > -2) {
        set_field(best_col, best_row6, colonist);
        set_job(colonist, best_kind6);
    } else {
        set_job(colonist, orig_kind8);
        best_amountk = 0;
    }
    return preassign_result(result, best_amountk, best_score, kind, best_kind6);
}

void preassign_colonists_to_fields(void)
{
    char slot;
    DOS_LOCAL(char, done, [32]);
    int16_t j;

    for (j = 0; j < g_cur_colony_rec->pop; j++)
        done[j] = 0;
    for (slot = 0; slot < 20; slot++)
        if (g_cur_colony_rec->slots[slot] >= 0)
            done[g_cur_colony_rec->slots[slot]] = 1;
    for (j = 0; j < g_cur_colony_rec->pop; j++) {
        if (done[j] == 0) {
            if (get_job(j) < 9) {
                if (preassign_colonist_to_field(j, -1) == 0)
                    done[j] = 1;
                else
                    set_job(j, JOB_CARPENTER);
            }
        }
    }
}

int16_t colony_cargo_units(void)
{
    int16_t num = 0;
    int16_t u;

    u = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
    while (u >= 0) {
        if (unit_type_of(u).holds != 0)
            num++;
        u = next_unit(u);
    }
    return num;
}

int16_t nth_cargo_vessel(int16_t carrier)
{
    int16_t i = -1;
    int16_t r = -1;
    int16_t who;

    who = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
    while (who >= 0) {
        if (unit_type_of(who).holds != 0) {
            i++;
            if (i == carrier)
                r = who;
        }
        who = next_unit(who);
    }
    return r;
}

int16_t get_cargo(int16_t u, int16_t slot)
{
    int16_t idx;
    int16_t contents;

    if (g_units[u].cargo_count <= slot) {
        contents = -1;
    } else {
        idx = slot >> 1;
        contents = g_units[u].cargo[idx];
        if (slot & 1)
            contents = contents >> 4;
        else
            contents = contents & 0xf;
    }
    return contents;
}

int16_t get_cargo_amount(int16_t u, int16_t slot)
{
    return g_units[u].hold.amount[slot];
}

void set_cargo_amount(int16_t u, int16_t slot, int16_t amt)
{
    g_units[u].hold.amount[slot] = amt;
}

int16_t set_cargo(int16_t unit, int16_t slot, int16_t type)
{
    int16_t off; /* names chosen for the frame slots */
    DOS_LOCAL(int16_t, cur, );
    int16_t mask;

    mask = 0xf0;
    off = slot >> 1;
    cur = g_units[unit].cargo[off];
    if (slot & 1) {
        mask = mask >> 4;
        type = type << 4;
    }
    cur = (mask & cur) | type;
    g_units[unit].cargo[off] = cur;
    return cur;
}

int16_t stow_cargo(int16_t u, int16_t goods, int16_t amount)
{
    int16_t take; /* names chosen for the frame slots */
    /* returned unset when the amount fits the cargo already held: the original reads its stack
     * slot, zeroed in the tests */
    int16_t count = 0;
    int16_t room;
    int16_t have;
    int16_t cargo_slot;

    for (cargo_slot = 0; cargo_slot < g_units[u].cargo_count; cargo_slot++) {
        if (get_cargo(u, cargo_slot) == goods) {
            have = get_cargo_amount(u, cargo_slot);
            room = 100 - have;
            if (room != 0) {
                take = room > amount ? amount : room;
                set_cargo_amount(u, cargo_slot, have + take);
                amount -= take;
            }
        }
    }
    if (amount != 0) {
        count = g_units[u].cargo_count;
        if (unit_type_of(u).holds > count) {
            set_cargo(u, count, goods);
            set_cargo_amount(u, count, amount);
            g_units[u].cargo_count++;
        }
    }
    return count;
}

int16_t unload_cargo(int16_t u, int16_t slot)
{
    int16_t index;
    int16_t cargo;

    cargo = get_cargo(u, slot);
    if (cargo < 0)
        return cargo;
    g_cargo_amount = get_cargo_amount(u, slot);
    for (index = slot; index < g_units[u].cargo_count - 1; index++) {
        set_cargo(u, index, get_cargo(u, index + 1));
        set_cargo_amount(u, index, get_cargo_amount(u, index + 1));
    }
    g_units[u].cargo_count--;
    return cargo;
}

int16_t cargo_holds_free(int16_t u, int16_t goods, int16_t *room)
{
    int16_t free;
    int16_t cargo_slot;

    free = unit_type_of(u).holds - g_units[u].cargo_count;
    *room = free * 100;
    if (free == 0) {
        for (cargo_slot = 0; cargo_slot < g_units[u].cargo_count; cargo_slot++) {
            if (get_cargo(u, cargo_slot) == goods) {
                if (get_cargo_amount(u, cargo_slot) < 100) {
                    free++;
                    *room += (int16_t)(100 - get_cargo_amount(u, cargo_slot));
                }
            }
        }
    }
    return free;
}

int16_t find_cargo(int16_t u, int16_t goods)
{
    DOS_LOCAL(int16_t, i3, );
    int16_t found = -1;
    int16_t cargo;

    for (i3 = 0; found < 0 && i3 < g_units[u].cargo_count; i3++) {
        cargo = get_cargo(u, i3);
        if (cargo == goods)
            found = i3;
    }
    if (found >= 0)
        g_cargo_amount = get_cargo_amount(u, found);
    return found;
}

int16_t get_production_class(int16_t item, int16_t *idx)
{
    int16_t kind = 0;
    int16_t i;

    if (item < 0) {
        kind = 0;
        i = 0;
    } else if (item < 42) {
        kind = 1;
        i = item;
    } else {
        i = item - 42;
        if (i < 7) {
            kind = 2;
            i += 11;
        }
    }
    if (idx != 0)
        *idx = i;
    return kind;
}

char *get_production_name(int16_t item)
{
    char *str = 0L;
    int16_t idx;
    int16_t kind;

    kind = get_production_class(item, &idx);
    switch (kind) {
    case 1:
        str = strings(g_buildings[idx].name);
        break;
    case 2:
        str = strings(g_unit_types[idx].name);
        break;
    default:
        str = strings(g_misc_words[MISC_NOTHING]);
        break;
    }
    return str;
}

int16_t get_production_cost(int16_t item, int16_t *tools)
{
    int16_t tool_cost7 = 0;
    int16_t idx;
    int16_t hammers;
    int16_t kind;

    kind = get_production_class(item, &idx);
    switch (kind) {
    case 1:
        hammers = g_buildings[idx].hammers;
        tool_cost7 = g_buildings[idx].tools * 10;
        break;
    case 2:
        hammers = g_unit_types[idx].hammers << 5;
        if (hammers < 40)
            hammers = 40;
        else if (hammers < 52)
            hammers = 52;
        tool_cost7 = g_unit_types[idx].tools * 10;
        break;
    case 0:
    default:
        hammers = 0;
        break;
    }
    if (tools != 0)
        *tools = tool_cost7;
    return hammers;
}

int16_t job_available(int16_t job)
{
    int16_t need; /* names chosen for the frame slots */
    int16_t r;
    int16_t kind;
    int16_t i;
    int16_t slot;
    DOS_LOCAL(int16_t, spec, );
    DOS_LOCAL(int16_t, inputsk, [3]);
    int16_t n;

    r = -2;
    if (job < 19) {
        slot = building_of_job(job);
        if (slot >= 0 && has_building(slot) == 0)
            r = 0;
        if (job == JOB_TEACHER) {
            spec = get_specialty(g_selected_colonist);
            if (spec == JOB_COLONIST_ALT)
                spec = JOB_INDENTURED_SERVANT;
            kind = g_spec_recs[spec].school;
            if (kind == SCHOOL_NONE)
                r = 0;
            if (kind == SCHOOL_UNIVERSITY && has_building(BUILDING_UNIVERSITY) == 0)
                r = 0;
            if (kind == SCHOOL_COLLEGE && has_building(BUILDING_COLLEGE) == 0)
                r = 0;
        }
    } else {
        n = job_cargo(inputsk, job);
        spec = get_specialty(g_selected_colonist);
        if (job > 19 && spec == JOB_CONVERT) {
            r = 0;
            return r;
        }
        switch (job) {
        case JOB_COLONIST:
            if (spec == JOB_MISSIONARY && g_cur_colony_idx < NATION_EUROPEAN_COUNT
                && nation_is_human(g_cur_colony_idx)) {
                r = 0;
                return r;
            }
            break;
        case JOB_MISSIONARY:
            if (has_building(BUILDING_CHURCH) == 0 && spec != JOB_MISSIONARY) {
                r = 0;
                return r;
            }
            break;
        }
        if (n >= 0) {
            for (i = 0; i < n; i++) {
                switch (inputsk[i]) {
                case GOODS_TOOLS:
                    need = 20;
                    break;
                case GOODS_HORSES:
                    need = 50;
                    break;
                case GOODS_FOOD:
                    need = 0;
                    break;
                case GOODS_MUSKETS:
                default:
                    need = 50;
                    break;
                }
                if (g_cur_colony_rec->stock[inputsk[i]] < need)
                    r = -1;
            }
        }
    }
    return r;
}

int16_t cargo_to_ship(int16_t u, int16_t goods, int16_t max)
{
    /* never set: the original returns its stack slot, zeroed in the tests */
    int16_t result = 0;

    g_cargo_amount = (g_cur_colony_rec->stock[goods] > 100 ? 100 : g_cur_colony_rec->stock[goods]) > max
        ? max
        : (g_cur_colony_rec->stock[goods] > 100 ? 100 : g_cur_colony_rec->stock[goods]);
    g_cur_colony_rec->stock[goods] -= g_cargo_amount;
    stow_cargo(u, goods, g_cargo_amount);
    if (g_units[u].orders != ORDERS_TRADE_ROUTE)
        g_units[u].orders = ORDERS_NONE;
    return result;
}

int16_t colony_unload_slot(int16_t u, int16_t slot)
{
    int16_t goods;
    /* never set: the original returns its stack slot, zeroed in the tests */
    int16_t result = 0;

    goods = unload_cargo(u, slot);
    if (goods < 0)
        return result;
    g_cur_colony_rec->stock[goods] += g_cargo_amount;
    return result;
}

int16_t eligible_to_build(int16_t item)
{
    /* names chosen for the frame slots */
    DOS_LOCAL(int16_t, i7, );
    int16_t kind;
    int16_t req;
    DOS_LOCAL(int16_t, idx, );
    int16_t nj;
    int16_t found;
    int16_t x;
    int16_t y;
    int16_t ok;

    ok = 1;
    kind = get_production_class(item, &idx);
    if (kind == 0)
        return ok;
    if (kind == 1) {
        ok = 1;
        if (g_buildings[idx].min_pop > g_cur_colony_rec->pop)
            ok = 0;
        req = g_buildings[idx].prev_level;
        if (req >= 0 && has_building(req) == 0)
            ok = 0;
        req = g_buildings[idx].prereq2;
        if (has_building(idx) != 0)
            ok = 0;
        if (idx == 6) {
            nj = g_ring_tile_count[colony_map_status() - 1];
            found = 0;
            for (i7 = 0; found == 0 && i7 < nj; i7++) {
                x = g_cur_colony_rec->x + g_ring_dx[i7];
                y = g_cur_colony_rec->y + g_ring_dy[i7];
                if (on_map(x, y) == 0)
                    continue;
                if (terrain_is_ocean(x, y) != 0)
                    found = 1;
            }
            if (found == 0)
                ok = 0;
        }
        if (idx == 7 && !(g_cur_colony_rec->status & 0x40))
            ok = 0;
        if (idx == 18 && has_father(g_cur_colony_rec->nation, FATHER_PETER_STUYVESANT) == 0)
            ok = 0;
        if (idx == 10)
            ok = 0;
        if (idx == 11)
            ok = 0;
        if (idx == 30)
            ok = 0;
        if (idx == 16 && get_warehouse() >= 300)
            ok = 0;
        if ((idx == 23 || idx == 26 || idx == 29 || idx == 34 || idx == 5 || idx == 41)
            && has_father(g_cur_colony_rec->nation, FATHER_ADAM_SMITH) == 0)
            ok = 0;
    }
    if (kind == 2) {
        ok = 1;
        if (idx >= 13 && idx <= 18) {
            if (has_building(BUILDING_SHIPYARD) == 0)
                ok = 0;
        } else if (idx == 12) {
            ok = 1;
        } else if (idx == 11) {
            ok = has_building(BUILDING_ARMORY);
        } else if (has_building(BUILDING_LUMBER_MILL) == 0) {
            ok = 0;
        }
        if (idx == 12
            && g_unit_tally[g_cur_colony_rec->nation][UNIT_WAGON_TRAIN]
                >= g_nation_colony_count[g_cur_colony_rec->nation])
            ok = 0;
    }
    if (g_cur_colony_rec->item == (int8_t)item) {
        if (g_units[item].type != UNIT_SOLDIERS)
            ok = 1;
        else if (has_building(idx) == 0)
            ok = 1;
    }
    return ok;
}

int16_t count_eligible_builds(void)
{
    int16_t i5;
    int16_t n;

    n = 0;
    for (i5 = -1; i5 < 49; i5++)
        if (eligible_to_build(i5) != 0)
            n++;
    return n;
}

int16_t nth_eligible_build(int16_t nth)
{
    DOS_LOCAL(int16_t, i, );
    int16_t r9;
    int16_t k;

    r9 = -2;
    i = k = -1;
    for (i = -1; r9 < -1 && i < 49; i++) {
        if (eligible_to_build(i) != 0) {
            k++;
            if (k == nth)
                r9 = i;
        }
    }
    return r9;
}

void compute_colony_base_parameters(void)
{
    colony_field_table();
    pick_up_invalid_colonists();
    preassign_colonists_to_fields();
    g_carrier_count = colony_cargo_units();
    g_selected_carrier = 0;
    g_carrier_highlight = 0;
}

void compute_colony_dynamic(void)
{
    reset_colony_units();
    compute_colony_yield();
}

void compute_colony_parameters(void)
{
    compute_colony_base_parameters();
    compute_colony_dynamic();
}

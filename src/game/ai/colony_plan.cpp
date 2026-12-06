/* ai/colony_plan.cpp -- the computer's colony planning.
 *
 * From decomp/src/ovl14_53820. */
#include "port.h"
#include "ai/ai.h"
#include "colony/colony.h"
#include "combat/combat.h"
#include "europe/europe.h"
#include "lib/lib.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "units/units.h"

int16_t try_connect(void)
{
    int16_t r;
    int16_t chance;
    int16_t region;
    int16_t okay;
    int16_t colx;
    DOS_LOCAL(int16_t, owner, );
    int16_t dir;
    int16_t region2;
    int16_t coly;
    int16_t x;
    int16_t tt;
    int16_t i;
    int16_t nation;
    DOS_LOCAL(int16_t, y, );
    int16_t u4;
    int16_t cost;

    r = 0;
    x = g_cur_colony_rec->x;
    y = g_cur_colony_rec->y;
    region = land_region_at(x, y);
    nation = g_cur_colony_rec->nation;
    if (g_region_colony_count[nation][region] < 2)
        return r;
    chance = g_region_colony_count[nation][region] - 2;
    for (i = 0; g_game.colony_count > i; i++) {
        if (g_colonies[i].nation != (uint8_t)nation)
            continue;
        if (g_cur_colony_idx == i)
            continue;
        colx = g_colonies[i].x;
        coly = g_colonies[i].y;
        if (ABS((int16_t)(colx - x)) >= 7 && ABS((int16_t)(coly - y)) >= 7)
            continue;
        region2 = land_region_at(colx, coly);
        if (region != region2)
            continue;
        if (rand_range(0, chance) != 0)
            continue;
        g_flat_step_cost = 1;
        g_moving_nation = -1;
        g_grid_x = colx;
        g_grid_y = coly;
        g_path_unit_type = 1;
        okay = 1;
        do {
            dir = close_move(x, y, 99);
            if (dir < 0 || dir == 8)
                break;
            x += g_dir_dx[dir];
            y += g_dir_dy[dir];
            if (x == colx && y == coly)
                break;
            if (is_city(x, y) < 0 && !road_at(x, y))
                okay = 0;
        } while (okay != 0);
        g_flat_step_cost = 0;
        if (okay != 0)
            continue;
        owner = is_anything(x, y);
        if (owner >= 0 && owner != nation)
            continue;
        owner = is_hostile(x, y, nation);
        if (owner >= 0 && owner != nation)
            continue;
        tt = terrain_at(x, y);
        cost = g_terrain_rows[tt].work_turns + 2;
        if (g_cur_colony_rec->ai_idle_turns >= (int8_t)cost) {
            u4 = make_fake_unit(g_unit_types[UNIT_PIONEERS].icon, x, y, nation, 0);
            g_units[u4].counter = 99;
            perform_orders_road(u4);
            blow_fake_unit();
            r = 1;
        }
        break;
    }
    return r;
}

int16_t try_to_build(int16_t item)
{
    int16_t ok;

    ok = 1;
    if (item < 0)
        return ok;
    if (has_building(item) != 0)
        return ok;
    ok = 0;
    if (eligible_to_build(item) != 0)
        g_cur_colony_rec->item = item;
    else if (try_to_build(g_buildings[item].prev_level) != 0) /* it builds the level below first */
        ok = 1;
    if (ok == 0)
        g_cur_colony_rec->status &= 0x7f;
    return ok;
}

int16_t needs_a_building(int16_t idx)
{
    int16_t need;
    int16_t goods;
    int16_t bld;
    int16_t have;

    need = 0;
    goods = g_build_needs[idx].goods;
    bld = g_build_needs[idx].building;
    have = building_level(bld);
    if ((uint16_t)g_prod__i16[goods] >= 3)
        need = 2;
    if ((uint16_t)g_prod__i16[goods] >= 8)
        need = 3;
    if (g_cur_colony_rec->stock[goods] >= 100)
        need = 3;
    return have < need;
}

char build_me_a(int16_t n)
{
    g_cur_colony_rec->status &= 0x7f;
    return n + 31;
}

void ask_for_cargo(int16_t goods, int16_t flag)
{
    if (get_warehouse() <= g_cur_colony_rec->stock[goods])
        flag = 0;
    if (g_prod__i16[goods] != 0)
        flag = 0;
    if (flag != 0)
        g_cur_colony_rec->wanted_goods = goods;
    else if (g_cur_colony_rec->wanted_goods == (int8_t)goods)
        g_cur_colony_rec->wanted_goods = -1;
}

/* What colony_plan's steps share: references to its locals, each one written by a step and read
 * by a later one. Those it keeps on the original's stack (DOS_LOCAL) stay declared there, in the
 * original's order; so do the scratch ones the steps use in turn (job, spc_n, bestidx1, passs,
 * terrain_v, nlist9). */
struct ColonyPlan {
    /* The colony's square; the land survey and the pioneer's search leave them on the last
     * square they looked at, which the artillery count of choose_late_build reads. */
    int16_t &x, &y;
    int16_t &nation_v; /* the colony's nation, until improve_tile reuses it */
    int16_t &region;   /* the colony's land region */
    /* g_region_state of the nation in that region: 0 full (many colonies for its size) and
     * safe, 6 room, 4 enemies it outnumbers (or nothing of its own there), 3 enemies at least as
     * strong */
    int16_t &region_state;
    int16_t &ring_v;        /* colony_map_status: the ring of squares the colony works */
    int16_t &tiles;         /* the squares of that ring, the colony's own first */
    int16_t &cap;           /* what the warehouse holds of each goods */
    int16_t &have_tools_;   /* the colony has 20 tools (or bought them) */
    int16_t &build_another; /* build_another_colony for the nation */
    int16_t &threat;        /* the strength of the foreign units within five squares */
    int16_t &adj_threat_n;  /* the Europeans of some strength next to the colony */
    int16_t &soldiers;      /* the soldiers the colony still wants, beyond those on its square */
    int16_t &mycountx;      /* the nation's armed units of this home, less those on its square */
    int16_t &tories;        /* the colonists who are not rebels (none after independence) */
    int16_t &val;           /* the ring's poor squares: off the map, water, forest, under 2 food */
    int16_t &unworkable;    /* the ring's squares off the map or water (none with docks) */
    int16_t &water;         /* the ring's water squares */
    int16_t &forest;        /* the ring's forest squares */
    int16_t &primes;        /* those whose cleared land gives 3 food or more */
    int16_t &food_richs;    /* the squares that give 3 food or more, and the water */
    int16_t &unimproved;    /* the worked squares without a road */
    int16_t &unplowed;      /* the worked squares of plains to swamp, not plowed */
    /* The colonists of each specialty (at JOB_COLONIST those without one); train_an_expert
     * makes it the list of those a school could teach. */
    int16_t (&listx)[25];
    int16_t (&count)[25];     /* the colonists put to each job in a building */
    int16_t (&spec)[32];      /* each colonist's specialty */
    int16_t (&assigned)[32];  /* the colonist has his job */
    int16_t (&verdict_n)[19]; /* job_available, for each job */
    int16_t &got59;           /* a lumberjack was placed */
    /* Once set, an expert lumberjack goes to the forest only when lumber is short or the land is
     * to be cleared. */
    int16_t &f9c;
    int16_t &farmers_;       /* the farmers and fishermen */
    int16_t &farm_experts;   /* the expert farmers and fishermen */
    int16_t &need_food_bld4; /* the colony needs more food: docks, an expert from Europe */
    int16_t &experts;        /* the colonists and the units on its square with a specialty */
    int16_t &maxrankk;       /* the highest school among their specialties */
    int16_t &job, &spc_n, &bestidx1, &passs, &terrain_v, &nlist9;
};

/* The threat to the colony: the strength of every foreign land unit within five squares,
 * weighed by its distance and halved in a colony of its own. A European counts when his strength
 * is over 1, a human player's half again; a brave only when his tribe is angry with the nation
 * and his village with the colony. adj_threat_n counts the Europeans next to the colony. */
static void count_threat(ColonyPlan &p)
{
    int16_t dy;
    int16_t dx;
    int16_t tx_v;
    int16_t ty;
    int16_t u9;
    int16_t str_;
    int16_t att_v;

    for (dy = -5; dy <= 5; dy++) {
        for (dx = -5; dx <= 5; dx++) {
            tx_v = p.x + dx;
            ty = p.y + dy;
            if (on_map(tx_v, ty) == 0)
                continue;
            u9 = top_unit_in_square(tx_v, ty);
            if (u9 < 0)
                continue;
            if (unit_nation(u9) == (uint8_t)p.nation_v)
                continue;
            for (; u9 >= 0; u9 = next_unit(u9)) {
                str_ = get_combat(u9, 1);
                if (unit_is_ship(u9))
                    continue;
                if (unit_nation(u9) < 4) {
                    if (str_ <= 1)
                        str_ = 0;
                    if (unit_nation(u9) < 4 && nation_is_human(unit_nation(u9)))
                        str_ += str_ >> 1;
                    if (str_ != 0 && ABS(dx) <= 1 && ABS(dy) <= 1)
                        p.adj_threat_n++;
                } else {
                    att_v = pissed(unit_nation(u9) - 4, p.nation_v);
                    if (att_v < 25)
                        str_ = 0;
                    if (g_settlements[unit_home(u9)].anger[p.nation_v] < 128)
                        str_ = 0;
                }
                if (is_city(tx_v, ty) >= 0)
                    str_ >>= 1;
                str_ = (int16_t)((8 - xy_dist(dx, dy)) * str_) >> 3;
                p.threat += str_;
            }
        }
    }
}

/* The defenders the colony wants (want_defenders): an eighth of the threat, divided by its
 * stockade's level, held between half its people; one more after independence, at least one
 * with an enemy next to it. soldiers is what it still wants beyond the armed units on its
 * square, which take the colony as their home if they have none; mycountx counts the nation's
 * armed units of this home, less those. */
static void plan_defenders(ColonyPlan &p)
{
    int16_t tmp;
    int16_t u9;

    tmp = MIN(p.threat, 16);
    p.threat = p.threat / ((int16_t)(building_level(BUILDING_STOCKADE) + 1));
    p.threat = MAX(p.threat, tmp);
    p.soldiers = p.threat >> 3;
    g_cur_colony_rec->want_defenders_threat = p.soldiers;
    p.soldiers = MAX(((int16_t)((g_cur_colony_rec->pop + g_tile_colonists) - 1)) / 2, p.soldiers);
    p.soldiers = MIN(((int16_t)(g_cur_colony_rec->pop + g_tile_colonists)) >> 1, p.soldiers);
    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
        p.soldiers++;
    if (p.adj_threat_n != 0 && (int16_t)(g_cur_colony_rec->pop + g_tile_colonists) > 1)
        p.soldiers = MAX(p.soldiers, 1);
    g_cur_colony_rec->want_defenders = p.soldiers;
    for (u9 = top_unit_in_square(p.x, p.y); u9 >= 0; u9 = next_unit(u9)) {
        if (!unit_is_ship(u9)) {
            if (unit_home(u9) < 0)
                unit_home(u9) = g_cur_colony_idx;
            if (unit_type_of(u9).attack > 1 && p.soldiers != 0)
                p.soldiers--;
        }
    }
    for (u9 = 0; g_game.unit_count > u9; u9++) {
        if (unit_nation(u9) != (uint8_t)p.nation_v)
            continue;
        if (unit_home(u9) != g_cur_colony_idx)
            continue;
        if (unit_is_ship(u9))
            continue;
        if (unit_type_of(u9).attack <= 1)
            continue;
        p.mycountx++;
    }
    p.mycountx -= (int16_t)(g_cur_colony_rec->want_defenders - p.soldiers);
}

/* The survey of the colony's ring of squares: what is off the map, water, forest, rich or poor
 * in food, and which worked squares want a road or a plow. */
static void survey_land(ColonyPlan &p)
{
    int16_t i;
    int16_t plane16;

    p.val = 0;
    p.unworkable = 0;
    p.water = 0;
    p.forest = 0;
    p.unimproved = 0;
    p.food_richs = 0;
    p.primes = 0;
    p.unplowed = 0;
    for (i = 0; i < p.tiles; i++) {
        p.x = g_cur_colony_rec->x + g_ring_dx[i];
        p.y = g_cur_colony_rec->y + g_ring_dy[i];
        if (on_map(p.x, p.y) == 0) {
            p.unworkable++;
            p.val++;
            continue;
        }
        p.terrain_v = terrain_at(p.x, p.y);
        if (p.terrain_v == TERRAIN_OCEAN || p.terrain_v == TERRAIN_SEA_LANE) {
            p.val++;
            p.water++;
            p.unworkable++;
            p.food_richs++;
        }
        if ((p.terrain_v >= TERRAIN_FOREST_FIRST && p.terrain_v < TERRAIN_FOREST_2_FIRST)
            || (p.terrain_v >= TERRAIN_FOREST_2_FIRST && p.terrain_v < TERRAIN_ARCTIC)) {
            p.forest++;
            p.val++;
            if (g_terrain_rows[p.terrain_v & 7].yield[GOODS_FOOD] >= 3)
                p.primes++;
        } else {
            if (g_terrain_rows[p.terrain_v].yield[GOODS_FOOD] >= 3)
                p.food_richs++;
            else if (g_terrain_rows[p.terrain_v].yield[GOODS_FOOD] < 2)
                p.val++;
        }
        plane16 = road_at(p.x, p.y);
        if (g_cur_colony_rec->slots[i] >= 0) {
            if (plane16 == 0)
                p.unimproved++;
            if (p.terrain_v <= TERRAIN_SWAMP) {
                if ((feature_get(p.x, p.y) & MAP1_PLOWED) == 0)
                    p.unplowed++;
            }
        }
    }
}

/* The colony's ai_flags, which the computer's other plans read: room for more colonists,
 * soldiers wanted, fewer or more armed units than its region warrants, forest to clear, land to
 * improve. In a region of a tribe, a nation strong there against a weak tribe that is angry with
 * it (Spain whatever its mood) goes to war with the tribe of the nearest village (treaty bit 2,
 * the one foreign_turn reads as war). */
static void set_ai_flags(ColonyPlan &p)
{
    int16_t quota_n;
    int16_t wx;
    int16_t limit;
    int16_t tmp2_v;

    if (has_building(BUILDING_DOCKS))
        p.unworkable = 0;
    g_cur_colony_rec->ai_flags &= 7;
    if ((g_cur_colony_rec->status & COLONY_AI_SMALL) && g_cur_colony_rec->pop < 32) {
        g_cur_colony_rec->ai_flags |= COLONY_AI_HAS_ROOM;
        g_cur_colony_rec->status &= ~COLONY_AI_SMALL;
    }
    if (p.soldiers > 0)
        g_cur_colony_rec->ai_flags |= COLONY_AI_HAS_SOLDIERS;
    quota_n = ((int16_t)((g_cur_colony_rec->pop + g_tile_colonists) * 3) >> 1)
        - (g_leader_traits[p.nation_v][2] + (g_game.turn_counter >> 7));
    wx = g_leader_traits[p.nation_v][2] + 5;
    if (p.soldiers != 0)
        wx++;
    if (p.region_state == 4)
        wx--;
    if (p.region_state == 0)
        quota_n += 2;
    if (p.region_state == 3)
        quota_n++;
    limit = quota_n / wx;
    if (g_region_flags[p.region] == 0 && p.region_state != 0)
        limit = 0;
    if (g_region_flags[p.region] & REGION_NATIVE_SETTLEMENT) {
        if (!(g_region_flags[p.region] & (REGION_RIVAL_UNITS | REGION_RIVAL_COLONY))
            || p.nation_v == NATION_SPAIN) {
            if (g_nation_region_strength[p.nation_v][p.region] >= 2) {
                quota_n = g_military_power__i16[p.nation_v] * 2;
                if (p.nation_v == NATION_SPAIN)
                    quota_n = quota_n * 2;
                tmp2_v = g_nation_region_strength[p.nation_v][p.region] << 2;
                if (p.nation_v == NATION_SPAIN)
                    tmp2_v = tmp2_v * 2;
                if (g_tribe_strength[g_cur_tribe] <= quota_n && g_tribe_region[g_cur_tribe][p.region] < tmp2_v
                    && (pissed(g_cur_tribe, p.nation_v) > TRIBE_ATTITUDE_MEDIUM
                        || p.nation_v == NATION_SPAIN))
                    treaty_on(p.nation_v, g_cur_tribe_nation, 2);
            }
        } else
            limit = MIN(limit, 1);
    }
    if (p.mycountx < limit)
        g_cur_colony_rec->ai_flags |= COLONY_AI_UNDER_LIMIT;
    if ((limit > 1 ? 1 : 0) + limit < p.mycountx)
        g_cur_colony_rec->ai_flags |= COLONY_AI_OVER_LIMIT;
    if ((int16_t)(p.tiles - 1) <= p.val && p.forest > 1)
        g_cur_colony_rec->ai_flags |= 0xa0;
    if ((g_cur_colony_rec->pop + 3) >> 2 > p.food_richs && p.primes != 0 && p.forest > 1)
        g_cur_colony_rec->ai_flags |= 0xa0;
    if (p.unimproved != 0 || p.unplowed != 0)
        g_cur_colony_rec->ai_flags |= COLONY_AI_LAND_UNIMPROVED;
    p.build_another = build_another_colony(g_cur_colony_rec->nation);
    if (g_cur_colony_rec->pop < 32 && (char)(colony_max_size() + (p.ring_v * 2)) > g_cur_colony_rec->pop
        && (int16_t)(g_cur_colony_rec->pop - (p.ring_v * 2)) < (int16_t)(p.tiles - p.unworkable))
        g_cur_colony_rec->ai_flags |= COLONY_AI_HAS_ROOM;
}

/* listx: the colony's colonists of each specialty, JOB_COLONIST for those without one. */
static void tally_specialties(ColonyPlan &p)
{
    int16_t i;

    memset(p.listx, 0, 50);
    memset(p.count, 0, 50);
    for (i = 0; g_cur_colony_rec->pop > i; i++) {
        p.spc_n = get_specialty(i);
        if (any_spec(p.spc_n) == 0)
            p.spc_n = JOB_COLONIST;
        p.listx[p.spc_n]++;
    }
}

/* The colonists on the colony's square (soldiers, pioneers, scouts, free colonists) join it while
 * it has room: set_job to a job of the colony takes one in. A soldier or dragoon joins when no
 * more are wanted, when he is an expert and a free colonist or a veteran can take his place, or
 * when the region has too many; a pioneer when the land needs work and there are no tools, or
 * the region is full (region_state 0); a scout when the region is full, or horses are short; a colonist
 * always. One at a time, until none joins. */
static void take_in_square_colonists(ColonyPlan &p)
{
    int16_t i;
    int16_t changed;

    reset_colony_units();
    if (g_tile_colonists != 0 && (g_cur_colony_rec->ai_flags & COLONY_AI_HAS_ROOM)) {
        do {
            changed = 0;
            for (i = g_cur_colony_rec->pop; changed == 0
                 && (int16_t)(g_cur_colony_rec->pop + g_tile_colonists) > i && g_cur_colony_rec->pop < 32;
                 i++) {
                p.job = get_job(i);
                p.spc_n = get_specialty(i);
                if (p.job == JOB_SOLDIER || p.job == JOB_DRAGOON) {
                    if ((p.soldiers < 0 && !(g_cur_colony_rec->ai_flags & COLONY_AI_UNDER_LIMIT))
                        || ((any_spec(p.spc_n) && p.spc_n != JOB_SOLDIER)
                            && (p.listx[19] != 0 || p.listx[21] != 0))
                        || (g_cur_colony_rec->ai_flags & COLONY_AI_OVER_LIMIT)) {
                        set_job(i, JOB_TEACHER);
                        p.soldiers++;
                        changed = 1;
                        g_cur_colony_rec->ai_flags &= ~COLONY_AI_OVER_LIMIT;
                        if (p.listx[21] != 0)
                            p.listx[21]--;
                        else if (p.listx[19] != 0)
                            p.listx[19]--;
                    }
                }
                if (p.job == JOB_PIONEER) {
                    if (((g_cur_colony_rec->ai_flags & COLONY_AI_LAND_UNIMPROVED) && p.have_tools_ == 0)
                        || p.region_state == 0) {
                        set_job(i, JOB_TEACHER);
                        p.have_tools_ = 1;
                        changed = 1;
                    }
                }
                if (p.job == JOB_SCOUT) {
                    if (p.region_state == 0 || g_cur_colony_rec->stock[GOODS_HORSES] < 52) {
                        set_job(i, JOB_TEACHER);
                        changed = 1;
                    }
                }
                if (p.job == JOB_COLONIST) {
                    set_job(i, JOB_TEACHER);
                    changed = 1;
                }
            }
        } while (changed != 0);
    }
}

/* One of the colony's colonists leaves it as a unit: a scout when it is large or full, has horses
 * and no room; a pioneer, now and then, for a large colony with tools in a full region
 * (region_state 0), while the nation has none and may build another colony; a soldier, or a
 * dragoon with horses, when it wants soldiers and has muskets. The one chosen is the expert of
 * the job, else a criminal, a servant, a free colonist (the last of the best); never a convert,
 * and an expert of another trade becomes a soldier only while the colony wants soldiers. Whether
 * he loses his specialty is decided by the specialty of the last colonist looked at, not his own:
 * the 1994 code's, kept. */
static void send_out_a_colonist(ColonyPlan &p)
{
    int16_t i;
    int16_t val;
    int16_t best;
    int16_t want_job4;
    int16_t want_flagj;
    int16_t want_specj;
    int16_t wantcustoms;

    if (g_cur_colony_rec->pop > 1) {
        want_job4 = JOB_COLONIST;
        want_flagj = 0;
        if (g_cur_colony_rec->stock[GOODS_HORSES] >= 102) {
            if (g_cur_colony_rec->pop >= 10 || (char)colony_max_size() <= g_cur_colony_rec->pop) {
                if (!(g_cur_colony_rec->ai_flags & COLONY_AI_HAS_ROOM)) {
                    want_job4 = JOB_SCOUT;
                    want_flagj = 1;
                }
            }
        }
        wantcustoms = (p.region_state == 0 && g_cur_colony_rec->pop > 10 && rand_range(0, 3) == 0
                       && !(g_cur_colony_rec->ai_flags & COLONY_AI_HAS_ROOM));
        if (wantcustoms != 0 && g_unit_tally[p.nation_v][UNIT_PIONEERS] == 0 && p.build_another != 0
            && g_cur_colony_rec->stock[GOODS_TOOLS] >= 20) {
            want_job4 = JOB_PIONEER;
            want_flagj = 1;
        }
        if ((g_cur_colony_rec->ai_flags & (COLONY_AI_UNDER_LIMIT | COLONY_AI_HAS_SOLDIERS))
            || wantcustoms != 0) {
            if (g_cur_colony_rec->stock[GOODS_MUSKETS] >= 50) {
                want_job4 = JOB_SOLDIER;
                if (g_cur_colony_rec->stock[GOODS_HORSES] >= 52)
                    want_job4 = JOB_DRAGOON;
                want_flagj = 1;
            }
        }
        if (want_flagj != 0) {
            want_specj = want_job4;
            if (want_job4 == JOB_DRAGOON)
                want_specj = JOB_SOLDIER;
            best = -1;
            p.bestidx1 = -1;
            for (i = 0; g_cur_colony_rec->pop > i; i++) {
                val = 0;
                p.spc_n = get_specialty(i);
                if (p.spc_n == want_specj)
                    val += 4;
                else if (any_spec(p.spc_n) == 0)
                    val++;
                else if (want_specj == JOB_SOLDIER && !(g_cur_colony_rec->ai_flags & COLONY_AI_HAS_SOLDIERS))
                    val = -99;
                if (p.spc_n == JOB_INDENTURED_SERVANT)
                    val++;
                if (p.spc_n == JOB_CRIMINAL)
                    val += 2;
                if (p.spc_n == JOB_CONVERT)
                    continue;
                if (val >= best) {
                    best = val;
                    p.bestidx1 = i;
                }
            }
            if (p.bestidx1 >= 0) {
                if (any_spec(p.spc_n) && p.spc_n != want_specj)
                    set_specialty(p.bestidx1, JOB_COLONIST_ALT);
                set_job(p.bestidx1, want_job4);
            }
        }
    }
}

/* The goods the colony asks its nation's ships for (wanted_goods: muskets, trade goods, horses,
 * tools); and with 200 muskets and no soldiers wanted, 50 of them go to the nation's stock. */
static void ask_for_supplies(ColonyPlan &p)
{
    int16_t wants_muskets;

    reset_colony_units();
    ask_for_cargo(GOODS_MUSKETS,
                  (g_leader_traits[p.nation_v][0] + 2) * 50 > g_cur_colony_rec->stock[GOODS_MUSKETS]);
    wants_muskets = (g_cur_colony_rec->wanted_goods == GOODS_MUSKETS);
    ask_for_cargo(GOODS_TRADE_GOODS,
                  (g_cur_colony_rec->stock[GOODS_TRADE_GOODS] < 100 && g_goods_value[p.nation_v][13] <= 3
                   && (g_cur_colony_rec->status & 0x20)));
    ask_for_cargo(GOODS_HORSES, g_cur_colony_rec->stock[GOODS_HORSES] < 50);
    ask_for_cargo(GOODS_TOOLS,
                  (p.have_tools_ == 0 && (g_cur_colony_rec->ai_flags & COLONY_AI_LAND_UNIMPROVED)));
    ask_for_cargo(
        GOODS_MUSKETS,
        ((p.soldiers > 0 && g_cur_colony_rec->stock[GOODS_MUSKETS] < 50)
         || (g_cur_colony_rec->want_defenders == 1 && g_cur_colony_rec->stock[GOODS_MUSKETS] < 50
             && g_cur_colony_rec->wanted_goods != GOODS_TOOLS)
         || ((g_cur_colony_rec->ai_flags & COLONY_AI_UNDER_LIMIT)
             && g_cur_colony_rec->stock[GOODS_MUSKETS] < 50 && g_cur_colony_rec->wanted_goods != GOODS_TOOLS)
         || (wants_muskets != 0 && g_cur_colony_rec->wanted_goods == GOODS_MUSKETS)));
    if (p.soldiers == 0 && g_cur_colony_rec->stock[GOODS_MUSKETS] >= 200 && g_cur_nation_rec->muskets < 20) {
        g_cur_nation_rec->muskets++;
        g_cur_colony_rec->stock[GOODS_MUSKETS] -= 50;
    }
}

/* A colony without tools buys 20 from Europe, at the nation's price, when its land needs work
 * (and every tenth turn). colony_field_table first fills g_grid_marks, the state of each square
 * of the colony's field, which the pioneer's search reads. */
static void buy_tools(ColonyPlan &p)
{
    int16_t cost;

    g_grid_marks_done = 0;
    colony_field_table();
    if (((g_cur_colony_rec->ai_flags & COLONY_AI_LAND_UNIMPROVED) || g_game.turn_counter % 10 == 0)
        && p.have_tools_ == 0) {
        cost = g_goods_value[g_cur_colony_rec->nation][14] * 20;
        if (cost <= g_cur_nation_rec->gold) {
            g_cur_nation_rec->gold -= cost;
            traffic_from_europe(14, 20);
            g_cur_colony_rec->stock[GOODS_TOOLS] += 20;
            p.have_tools_ = 1;
        }
    }
}

/* The square of the colony's ring a pioneer improves (bestidx1, or -1), the one of the highest
 * value (its resource's, if it has one) among the land squares g_grid_marks leaves free: doubled
 * for forest when the land is to be cleared, else for a worked square without the plow (a
 * farm's) or the road (any other's), and a square with both is passed over. A tribe's claim
 * changes it by 4 less the tribe's anger (twice that for a resource), counted twice, or a half
 * once the nation has 2000 gold; in a region of a tribe, unless the colony's status has 0x20, a
 * claimed square is passed over, or minded twice as much when there is forest to clear. */
static void choose_tile_to_improve(ColonyPlan &p)
{
    int16_t kj;
    int16_t tx_v;
    int16_t ty;
    int16_t deco_n;
    int16_t tval;
    int16_t claim;
    int16_t att_v;
    int16_t best;

    p.bestidx1 = -1;
    best = -1;
    for (kj = 0; kj < p.tiles; kj++) {
        p.x = g_cur_colony_rec->x + g_ring_dx[kj];
        p.y = g_cur_colony_rec->y + g_ring_dy[kj];
        tx_v = g_ring_dx[kj] + 2;
        ty = g_ring_dy[kj] + 2;
        if (on_map(p.x, p.y) == 0)
            continue;
        if (terrain_is_ocean(p.x, p.y) != 0)
            continue;
        if (g_grid_marks[tx_v][ty] != 0)
            continue;
        p.terrain_v = terrain_at(p.x, p.y);
        deco_n = resource_at(p.x, p.y);
        tval = g_terrain_rows[p.terrain_v].value;
        if (deco_n != -1)
            tval = g_resource_value[deco_n];
        if ((g_cur_colony_rec->ai_flags & 0x20) && p.terrain_v >= TERRAIN_FOREST_FIRST
            && p.terrain_v < TERRAIN_ARCTIC)
            tval <<= 1;
        else {
            if (g_cur_colony_rec->slots[kj] >= 0) {
                p.job = get_job(g_cur_colony_rec->slots[kj]);
                if (p.job < 4) {
                    if (!(feature_get(p.x, p.y) & MAP1_PLOWED))
                        tval <<= 1;
                } else {
                    if (!road_at(p.x, p.y))
                        tval <<= 1;
                }
            }
            if (road_at(p.x, p.y) && (feature_get(p.x, p.y) & MAP1_PLOWED))
                continue;
        }
        claim = g_tile_tribe[tx_v][ty];
        if (claim >= 0) {
            att_v = pissed(claim, p.nation_v);
            att_v = 4 - att_v;
            if (deco_n != -1)
                att_v <<= 1;
            if ((g_region_flags[p.region] & REGION_NATIVE_SETTLEMENT) && !(g_cur_colony_rec->status & 0x20)) {
                if (!(g_cur_colony_rec->ai_flags & 0x20))
                    continue;
                att_v <<= 1;
            }
            if (g_cur_nation_rec->gold < 2000L)
                tval -= (int16_t)(att_v * 2);
            else
                tval -= att_v >> 1;
        }
        if (tval > best) {
            best = tval;
            p.bestidx1 = kj;
        }
    }
}

/* A pioneer improves the chosen square, unless a human player's unit stands next to it (and none
 * of the colony's nation on it), once the colony has been idle for the work's turns (two more to
 * clear forest): forest is cleared when the land is to be cleared; a farm's square is plowed,
 * another worked square given a road; else plains to swamp are plowed, other land given a road.
 * Returns 1 when the pioneer worked. The search for a human player's unit leaves nation_v, the
 * colony's nation until then, on the owner of the last square it looked at: the steps after read
 * that (the 1994 code's, kept). */
static int16_t improve_tile(ColonyPlan &p)
{
    int16_t kj;
    int16_t tx_v;
    int16_t ty;
    int16_t ok6;
    int16_t forest_flagx;
    int16_t val;
    int16_t u9;
    int16_t didworkj;

    didworkj = 0;
    p.x = g_cur_colony_rec->x + g_ring_dx[p.bestidx1];
    p.y = g_cur_colony_rec->y + g_ring_dy[p.bestidx1];
    ok6 = 1;
    for (kj = 0; kj < 8; kj++) {
        tx_v = g_dir_dx[kj] + p.x;
        ty = g_dir_dy[kj] + p.y;
        p.nation_v = is_anything(tx_v, ty);
        if (p.nation_v >= 0 && p.nation_v < NATION_EUROPEAN_COUNT && nation_is_human(p.nation_v))
            ok6 = 0;
    }
    if (is_anything(p.x, p.y) == g_cur_colony_rec->nation)
        ok6 = 1;
    if (ok6 == 0)
        return didworkj;
    p.terrain_v = terrain_at(p.x, p.y);
    val = g_terrain_rows[p.terrain_v].work_turns + 2;
    forest_flagx = (((p.terrain_v >= TERRAIN_FOREST_FIRST && p.terrain_v < TERRAIN_FOREST_2_FIRST)
                     || (p.terrain_v >= TERRAIN_FOREST_2_FIRST && p.terrain_v < TERRAIN_ARCTIC))
                    && (g_cur_colony_rec->ai_flags & 0x20));
    if (forest_flagx != 0)
        val += 2;
    if (g_cur_colony_rec->ai_idle_turns >= (char)val) {
        u9 = make_fake_unit(g_unit_types[UNIT_PIONEERS].icon, p.x, p.y, g_cur_colony_rec->nation, 0);
        g_units[u9].counter = 99;
        if (forest_flagx != 0) {
            perform_orders_clear(u9);
            didworkj = 1;
        } else {
            p.job = -1;
            if (g_cur_colony_rec->slots[p.bestidx1] >= 0)
                p.job = get_job(g_cur_colony_rec->slots[p.bestidx1]);
            if (p.job >= 0 && p.job < 4 && !(feature_get(p.x, p.y) & MAP1_PLOWED)) {
                perform_orders_clear(u9);
                didworkj = 1;
            } else if (p.job >= 4 && !road_at(p.x, p.y)) {
                perform_orders_road(u9);
                didworkj = 1;
            } else if (p.terrain_v >= TERRAIN_PLAINS && p.terrain_v <= TERRAIN_SWAMP) {
                if (!(feature_get(p.x, p.y) & MAP1_PLOWED)) {
                    perform_orders_clear(u9);
                    didworkj = 1;
                }
            } else if (!road_at(p.x, p.y)) {
                perform_orders_road(u9);
                didworkj = 1;
            }
        }
        blow_fake_unit();
    }
    return didworkj;
}

/* The colony's pioneer work, done at once by a pioneer made for it and removed, for 20 tools and
 * the colony's idle turns: every seventh turn a road towards another of its colonies
 * (try_connect); on the other turns, when its land needs work, the best square of its ring is
 * cleared, plowed or given a road. */
static void send_a_pioneer(ColonyPlan &p)
{
    if (p.have_tools_ != 0 && g_game.turn_counter % 7 == 0 && try_connect() != 0) {
        g_cur_colony_rec->stock[GOODS_TOOLS] -= MIN(g_cur_colony_rec->stock[GOODS_TOOLS], 20);
        g_cur_colony_rec->ai_idle_turns = 0;
    }
    if ((g_cur_colony_rec->ai_flags & COLONY_AI_LAND_UNIMPROVED) && p.have_tools_ != 0
        && g_game.turn_counter % 7 != 0) {
        choose_tile_to_improve(p);
        if (p.bestidx1 >= 0 && improve_tile(p) != 0) {
            g_cur_colony_rec->stock[GOODS_TOOLS] -= MIN(g_cur_colony_rec->stock[GOODS_TOOLS], 20);
            g_cur_colony_rec->ai_idle_turns = 0;
        }
    }
}

/* Every colonist's job is chosen again: each is put to JOB_TEACHER, unplaced, with his
 * specialty (spec) and no progress, the ring's squares freed, and verdict_n says which jobs the
 * colony offers. */
static void reset_jobs(ColonyPlan &p)
{
    int16_t i;

    for (i = 0; g_cur_colony_rec->pop > i; i++) {
        p.assigned[i] = 0;
        p.spec[i] = get_specialty(i);
        set_progress(i, 0);
        set_job(i, JOB_TEACHER);
    }
    for (i = 0; i < 20; i++)
        g_cur_colony_rec->slots[i] = -1;
    for (i = 0; i < 19; i++)
        p.verdict_n[i] = job_available(i);
    memset(g_cur_colony_rec->slots, -1, 20);
    compute_colony_yield();
}

/* The colony's food first, while it is small for its land, breeds horses, or eats what it makes
 * (unless it has 75 food and neither): its expert farmers and fishermen (with docks) to their
 * squares; then, while its food runs short (its deficit would empty the stock within 16 turns)
 * or it is small or breeding, the others: the non-experts on the first pass and everyone on the
 * second, or, when the stock holds out, the converts and then the non-experts. A colonist whose
 * best square gives under 3 food (5 when the stock holds out) leaves the land, and the placing
 * ends. */
static void place_food_workers(ColonyPlan &p)
{
    int16_t small_pop;
    int16_t horses_breeding;
    int16_t either_v;
    int16_t i;
    int16_t quota_n;

    small_pop = (g_cur_colony_rec->pop < (int16_t)(p.tiles * 2));
    horses_breeding =
        (g_cur_colony_rec->stock[GOODS_HORSES] > 1 && g_cur_colony_rec->stock[GOODS_HORSES] < p.cap);
    either_v = (small_pop != 0 || horses_breeding != 0);
    if (either_v == 0 && g_cur_colony_rec->stock[GOODS_FOOD] >= 75)
        return;
    for (i = 0; g_cur_colony_rec->pop > i
         && (small_pop != 0 || g_prod__i16[GOODS_FOOD] <= g_consumption[GOODS_FOOD] || horses_breeding != 0);
         i++) {
        if (p.assigned[i] != 0)
            continue;
        if (p.spec[i] == JOB_FARMER || (p.spec[i] == JOB_FISHERMAN && has_building(BUILDING_DOCKS))) {
            if (preassign_colonist_to_field(i, p.spec[i]) == 0) {
                if (g_best_job_amount < 3) {
                    pick_up_colonist(i);
                    set_job(i, JOB_TEACHER);
                    return;
                }
                p.assigned[i] = 1;
                compute_colony_yield();
            }
        }
    }
    for (p.passs = 0; p.passs < 2; p.passs++) {
        for (i = 0; g_cur_colony_rec->pop > i
             && ((g_deficit[GOODS_FOOD] != 0
                  && ((int16_t)(g_deficit[GOODS_FOOD] << 4)) >= g_cur_colony_rec->stock[GOODS_FOOD])
                 || either_v != 0);
             i++) {
            if (p.assigned[i] != 0)
                continue;
            quota_n = (((int16_t)(g_deficit[GOODS_FOOD] << 4)) < g_cur_colony_rec->stock[GOODS_FOOD]);
            if (any_spec(p.spec[i])) {
                if (quota_n != 0)
                    continue;
                if (p.passs == 0)
                    continue;
            }
            if (quota_n != 0 && p.passs == 0 && p.spec[i] != JOB_CONVERT)
                continue;
            if (preassign_colonist_to_field(i, -1) == 0) {
                if (g_best_job_amount < 3 || (quota_n != 0 && g_best_job_amount < 5)) {
                    pick_up_colonist(i);
                    set_job(i, JOB_TEACHER);
                    return;
                }
                p.assigned[i] = 1;
                compute_colony_yield();
            }
        }
    }
}

/* One more colonist to the land, while the colony has squares and room, the one whose best square
 * scores the most (non-experts and the colony's g_wanted_specialty first) among those making 2
 * or more; got59 when he is a lumberjack. */
static void place_best_outdoor(ColonyPlan &p)
{
    int16_t best;
    int16_t i;

    if (p.unworkable != 0 && (int16_t)(p.tiles - p.unworkable) <= g_cur_colony_rec->pop)
        return;
    if ((char)colony_max_size() <= g_cur_colony_rec->pop)
        return;
    best = -1;
    p.bestidx1 = -1;
    for (i = 0; g_cur_colony_rec->pop > i; i++) {
        if (p.assigned[i] != 0)
            continue;
        if (preassign_colonist_to_field(i, -2) == 0) {
            g_best_job_score <<= 2;
            if (any_spec(p.spec[i]) == 0)
                g_best_job_score++;
            if (p.spec[i] == g_wanted_specialty)
                g_best_job_score += 2;
            if (g_best_job_score > best && g_best_job_amount >= 2) {
                best = g_best_job_score;
                p.bestidx1 = i;
            }
        }
    }
    if (p.bestidx1 >= 0 && preassign_colonist_to_field(p.bestidx1, -1) == 0) {
        p.assigned[p.bestidx1] = 1;
        compute_colony_yield();
        if (get_job(p.bestidx1) == JOB_LUMBERJACK)
            p.got59 = 1;
    }
}

/* Lumber and hammers, unless ai_plan_flags 0x80 says the colony builds nothing (f9c then stays
 * 0): without a lumberjack and with under 10 lumber, one is placed (an expert first, then a
 * non-expert, then anyone); with under 2 lumber, every eighth turn 100 lumber is given (for 200
 * gold when the nation has it). With lumber, a carpenter until hammers are made (expert carpenters
 * first, then the plain colonists, the servants, anyone; criminals and servants lose their
 * standing, and a plain colonist may be made an expert carpenter). */
static void supply_lumber_and_hammers(ColonyPlan &p)
{
    int16_t i;
    int16_t lumber_supply1;

    p.f9c = 0;
    if (g_cur_colony_rec->ai_plan_flags & 0x80)
        return;
    p.f9c = 1;
    if (p.got59 == 0 && g_cur_colony_rec->stock[GOODS_LUMBER] < 10) {
        for (p.passs = 0; p.passs < 3; p.passs++) {
            for (i = 0; g_cur_colony_rec->pop > i && g_prod__i16[GOODS_LUMBER] == 0; i++) {
                if (p.assigned[i] != 0)
                    continue;
                switch (p.passs) {
                case 0:
                    if (p.spec[i] != JOB_LUMBERJACK)
                        continue;
                    break;
                case 1:
                    if (any_spec(p.spec[i]))
                        continue;
                    break;
                }
                if (preassign_colonist_to_field(i, 5) == 0) {
                    p.assigned[i] = 1;
                    p.got59 = 1;
                    compute_colony_yield();
                }
            }
        }
    }
    if (p.got59 == 0 && g_cur_colony_rec->stock[GOODS_LUMBER] < 2 && (g_game.turn_counter & 7) == 0) {
        g_cur_colony_rec->stock[GOODS_LUMBER] += 100;
        if (g_cur_nation_rec->gold >= 200L)
            g_cur_nation_rec->gold -= 200L;
    }
    lumber_supply1 = g_cur_colony_rec->stock[GOODS_LUMBER] + g_prod__i16[GOODS_LUMBER];
    if (lumber_supply1 >= 2) {
        for (p.passs = 0; p.passs < 4; p.passs++) {
            for (i = 0; g_cur_colony_rec->pop > i && g_prod__i16[PROD_HAMMERS] == 0; i++) {
                if (p.assigned[i] != 0)
                    continue;
                switch (p.passs) {
                case 0:
                    if (p.spec[i] != JOB_CARPENTER)
                        continue;
                    break;
                case 1:
                    if (p.spec[i] != JOB_COLONIST_ALT)
                        continue;
                    break;
                case 2:
                    if (p.spec[i] != JOB_INDENTURED_SERVANT)
                        continue;
                    break;
                }
                if (p.spec[i] == JOB_CRIMINAL || p.spec[i] == JOB_INDENTURED_SERVANT)
                    set_specialty(i, JOB_COLONIST_ALT);
                if (any_spec(p.spec[i]) == 0 && p.listx[13] == 0 && g_cur_colony_rec->pop >= 6
                    && rand_range(0, 16 - g_game.difficulty) == 0)
                    set_specialty(i, JOB_CARPENTER);
                set_job(i, JOB_CARPENTER);
                p.count[13]++;
                p.assigned[i] = 1;
                compute_colony_yield();
            }
        }
    }
}

/* The outdoor experts to their own squares (farmers and fishermen were placed with the food):
 * a lumberjack after the first only when the lumber is short or the land is to be cleared, and
 * none whose goods fill the warehouse. */
static void place_outdoor_experts(ColonyPlan &p)
{
    int16_t i;

    for (i = 0; g_cur_colony_rec->pop > i; i++) {
        if (p.assigned[i] != 0)
            continue;
        if (any_spec(p.spec[i]) == 0 || p.spec[i] >= 9)
            continue;
        if (p.spec[i] == JOB_FARMER || p.spec[i] == JOB_FISHERMAN)
            continue;
        if (p.spec[i] == JOB_LUMBERJACK) {
            if (p.f9c == 0)
                p.f9c = 1;
            else if (!(g_cur_colony_rec->ai_flags & 0x20) && g_shortfall[GOODS_LUMBER] == 0)
                continue;
        }
        if (g_cur_colony_rec->stock[p.spec[i]] > p.cap)
            continue;
        if (preassign_colonist_to_field(i, p.spec[i]) == 0) {
            p.assigned[i] = 1;
            compute_colony_yield();
        }
    }
}

/* The indoor experts to their own jobs where the colony offers them, three at most to a job: a
 * craftsman when his raw goods are in stock or made and not short; a preacher, a statesman before
 * independence (after it, a preacher loses his specialty); a carpenter with lumber, though in a
 * colony that builds nothing (ai_plan_flags 0x80) a second one loses his. */
static void place_indoor_experts(ColonyPlan &p)
{
    int16_t i;
    int16_t quota_n;
    int16_t want_n;

    for (i = 0; g_cur_colony_rec->pop > i; i++) {
        if (p.assigned[i] != 0)
            continue;
        if (any_spec(p.spec[i]) == 0 || p.spec[i] < 9 || p.spec[i] >= 19)
            continue;
        if (p.verdict_n[p.spec[i]] == 0)
            continue;
        if (p.count[p.spec[i]] >= 3)
            continue;
        want_n = 0;
        switch (p.spec[i]) {
        case JOB_DISTILLER:
        case JOB_TOBACCONIST:
        case JOB_WEAVER:
        case JOB_FUR_TRADER:
        case JOB_BLACKSMITH:
        case JOB_GUNSMITH:
            quota_n = g_goods_input[p.spec[i]];
            if (g_shortfall[quota_n] == 0
                && (g_cur_colony_rec->stock[quota_n] > 0 || g_prod__i16[quota_n] != 0))
                want_n = 1;
            break;
        case JOB_PREACHER:
            want_n = !(g_game.game_flags & GAMEFLAG_INDEPENDENCE);
            if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
                p.spec[i] = JOB_COLONIST_ALT;
                set_specialty(i, JOB_COLONIST_ALT);
                p.listx[16]--;
                continue;
            }
            break;
        case JOB_STATESMAN:
            want_n = !(g_game.game_flags & GAMEFLAG_INDEPENDENCE);
            break;
        case JOB_CARPENTER:
            if ((g_cur_colony_rec->ai_plan_flags & 0x80) && p.listx[13] > 1) {
                p.spec[i] = JOB_COLONIST_ALT;
                set_specialty(i, JOB_COLONIST_ALT);
                p.listx[13]--;
                continue;
            }
            if (g_shortfall[GOODS_LUMBER] == 0
                && (int16_t)(g_cur_colony_rec->stock[GOODS_LUMBER] + g_prod__i16[GOODS_LUMBER]) != 0)
                want_n = 1;
            break;
        }
        if (want_n != 0) {
            set_job(i, p.spec[i]);
            p.count[p.spec[i]]++;
            p.assigned[i] = 1;
            compute_colony_yield();
        }
    }
}

/* What a colonist's work at indoor job kj is worth, by what he makes (bestidx1, as
 * compute_colonist_yield names it): a statesman's bells by the tories, the printing press, the
 * capitols, Jefferson, the year, the colony's size and the nation's rank against the human
 * player's, less the bells it makes (nothing before 1540 or after independence); a carpenter's
 * hammers and a preacher's crosses less what it makes of them; a craft's goods by their price
 * over their raw goods', tools and muskets more, and twice that from turn 50 for a nation ranked
 * at or above the human player. */
static int16_t job_weight(ColonyPlan &p, int16_t kj)
{
    int16_t wx;

    if (p.bestidx1 >= 16) {
        wx = 3;
        if (kj == JOB_STATESMAN) {
            wx += p.tories;
            wx += 4;
            wx += (int16_t)(building_level(BUILDING_PRINTING_PRESS) << 2);
            wx += g_cur_colony_rec->capitols << 2;
            if (p.tories >= 10)
                wx <<= 1;
            if (has_father(g_cur_colony_rec->nation, FATHER_THOMAS_JEFFERSON))
                wx <<= 1;
            if (g_game.year < 1540)
                wx = 0;
            if (g_game.year > 1600)
                wx <<= 1;
            if (g_game.year > 1700)
                wx <<= 1;
            if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
                wx = 0;
            if (g_cur_colony_rec->pop <= 3)
                wx >>= 1;
            if (g_cur_colony_rec->pop < 6)
                wx >>= 1;
            if (g_rank[p.nation_v] > g_rank[g_game.player_nation])
                wx >>= 1;
            if (g_rank[p.nation_v] < g_rank[g_game.player_nation])
                wx <<= 1;
            if (g_cur_nation_rec->flags & 4)
                wx >>= 1;
            wx -= g_prod__i16[p.bestidx1];
            wx = minimax(wx, 1, 100);
        }
        if (kj == JOB_CARPENTER) {
            wx = 5;
            wx -= (uint16_t)g_prod__i16[p.bestidx1] / 3;
            if (g_cur_colony_rec->ai_plan_flags & 0x80)
                wx = wx >> 1;
            wx = MAX(wx, 1);
        }
        if (kj == JOB_PREACHER) {
            wx += 6;
            wx -= g_game.turn_counter / 100;
            wx -= (uint16_t)g_prod__i16[p.bestidx1] >> 1;
            wx = MAX(wx, 1);
        }
    } else {
        wx = g_goods_value[g_cur_colony_rec->nation][p.bestidx1];
        if (p.bestidx1 != 15 && p.bestidx1 != 14)
            wx -= g_goods_value[g_cur_colony_rec->nation][p.bestidx1 - 8];
        if (p.bestidx1 == 14 || p.bestidx1 == 15) {
            wx += 4;
            if (g_game.turn_counter >= 50 && g_rank[p.nation_v] >= g_rank[g_game.player_nation])
                wx <<= 1;
        }
    }
    return wx;
}

/* Every colonist still unplaced to the indoor job worth the most (job_weight times what he would
 * make there, held to the input in stock), three at most to a job, unless his best square scores
 * as much: then the land, or with no land to give, a preacher (a church, room for crosses, under
 * three of them) or a carpenter. */
static void place_the_rest(ColonyPlan &p)
{
    int16_t i;
    int16_t kj;
    int16_t best;
    int16_t good_v;
    int16_t need = 0; /* read before it is written when the first job a colonist weighs has no input */
    int16_t val;
    int16_t wx;

    for (i = 0; g_cur_colony_rec->pop > i; i++) {
        if (p.assigned[i] != 0)
            continue;
        preassign_colonist_to_field(i, -2);
        best = 0;
        p.job = JOB_CARPENTER;
        for (kj = 9; kj < 19; kj++) {
            if (p.verdict_n[kj] == 0)
                continue;
            if (kj == JOB_TEACHER)
                continue;
            if (p.count[kj] >= 3)
                continue;
            set_job(i, kj);
            good_v = g_paired_job[kj];
            if (kj == JOB_GUNSMITH)
                good_v = 14;
            if (kj == JOB_CARPENTER)
                good_v = 5;
            if (good_v >= 0) {
                need = g_cur_colony_rec->stock[good_v] - g_consumption[good_v] + g_prod__i16[good_v];
                if (need < 0)
                    continue;
                if (need == 0)
                    need++;
            }
            val = compute_colonist_yield(i, &p.bestidx1);
            val = MIN(val, need);
            wx = job_weight(p, kj);
            val = ((val << 3) + 5) * wx;
            if (val > best) {
                best = val;
                p.job = kj;
            }
        }
        set_job(i, JOB_TEACHER);
        if (g_best_job_score >= best) {
            preassign_colonist_to_field(i, -1);
            if (g_best_job_amount == 0) {
                if (!has_building(BUILDING_CHURCH) || !cargo_free(5) || p.count[16] >= 3)
                    p.job = JOB_CARPENTER;
                else
                    p.job = JOB_PREACHER;
                set_job(i, p.job);
                p.count[p.job]++;
            }
        } else {
            set_job(i, p.job);
            p.count[p.job]++;
        }
        compute_colony_yield();
    }
}

/* After the placing: the farmers and fishermen and their experts, the experts among the colonists
 * and the units on the square with the highest school that teaches them (maxrankk), and whether
 * the colony needs more food (need_food_bld4: half its people farm or fish, or food is short).
 * The building chosen is cleared, and ai_plan_flags 0x80 (the colony builds nothing). */
static void count_experts(ColonyPlan &p)
{
    int16_t i;

    p.farmers_ = job_count(JOB_FARMER) + job_count(JOB_FISHERMAN);
    p.farm_experts = specialty_count(0) + specialty_count(8);
    p.need_food_bld4 = 0;
    g_cur_colony_rec->ai_plan_flags &= 0x7f;
    g_cur_colony_rec->item = -1;
    p.experts = 0;
    p.maxrankk = 0;
    for (i = 0; (int16_t)(g_cur_colony_rec->pop + g_tile_colonists) > i; i++) {
        if (g_cur_colony_rec->pop > i)
            p.spc_n = p.spec[i];
        else
            p.spc_n = get_specialty(i);
        if (any_spec(p.spc_n) == 0)
            continue;
        p.experts++;
        p.maxrankk = MAX(g_spec_recs[p.spc_n].school % 4, p.maxrankk);
    }
    if ((g_cur_colony_rec->pop >> 1) < p.farmers_ && p.farmers_ > 1)
        p.need_food_bld4 = 1;
    if (g_shortfall[GOODS_FOOD] != 0)
        p.need_food_bld4 = 1;
}

/* The first of what the colony builds (item), each when it lacks it: docks when its land is
 * full of people, or partly water and food is short; a stockade; stables with horses; nothing
 * more under 4 people (ai_plan_flags 0x80); a warehouse for 6 people; a custom house when
 * blockaded, besieged, outgunned at sea by the human player, or at 12 people; a wagon train
 * (build_me_a: a unit) before 1600 in a region of a tribe that is not angry with it, with no enemy
 * next to it; a schoolhouse with experts to teach; then (under 6 people, ai_plan_flags 0x80) an
 * armory, a church for a preacher, a lumber mill, a fort, a blacksmith's, more warehouses, a
 * newspaper with bells, a college; nothing more under 8 people. try_to_build returns 0 when it
 * set item (to the building, or to the one it needs first). Returns true when the choice is
 * made. */
static bool choose_early_build(ColonyPlan &p)
{
    int16_t want_warehouses_;

    if ((int16_t)(p.tiles - p.unworkable) <= g_cur_colony_rec->pop
        || (p.unworkable != 0 && p.need_food_bld4 != 0)) {
        if (try_to_build(BUILDING_DOCKS) == 0) {
            p.need_food_bld4 = 0;
            return true;
        }
    }
    if (try_to_build(BUILDING_STOCKADE) == 0)
        return true;
    if (g_cur_colony_rec->stock[GOODS_HORSES] >= 2 && try_to_build(BUILDING_STABLES) == 0)
        return true;
    if (g_cur_colony_rec->pop < 4) {
        g_cur_colony_rec->ai_plan_flags |= 0x80;
        return true;
    }
    want_warehouses_ = g_cur_colony_rec->pop / 6;
    if (g_cur_colony_rec->warehouses < (uint8_t)want_warehouses_ && g_cur_colony_rec->warehouses < 1
        && try_to_build(BUILDING_WAREHOUSE_EXPANSIONS) == 0)
        return true;
    if (g_cur_colony_rec->pop >= 6
        && ((g_cur_colony_rec->ai_flags & (COLONY_AI_BESIEGED | COLONY_AI_BLOCKADED))
            || (int16_t)(g_nation_armed_ships[g_game.player_nation] - 2) > g_nation_armed_ships[p.nation_v]
            || g_cur_colony_rec->pop >= 12)) {
        if (try_to_build(BUILDING_CUSTOM_HOUSE) == 0)
            return true;
    }
    if (!(g_cur_colony_rec->status & 0x20) && g_game.year < 1600
        && (g_region_flags[p.region] & REGION_NATIVE_SETTLEMENT)
        && pissed(g_cur_tribe, p.nation_v) < TRIBE_ATTITUDE_BAD && p.adj_threat_n == 0) {
        g_cur_colony_rec->item = build_me_a(12);
        return true;
    }
    if (p.maxrankk >= 1 && (int16_t)(g_cur_colony_rec->pop + p.experts) >= 4
        && try_to_build(BUILDING_SCHOOLHOUSE) == 0)
        return true;
    if (g_cur_colony_rec->pop < 6)
        g_cur_colony_rec->ai_plan_flags |= 0x80;
    if (((g_goods_value[p.nation_v][15] + (g_game.difficulty >> 1) >= 4 || g_game.turn_counter > 80)
         && g_cur_colony_rec->pop >= 6
         && (g_cur_colony_rec->stock[GOODS_TOOLS] >= 40 || g_prod__i16[GOODS_TOOLS] != 0))
        || p.listx[15] != 0) {
        if (try_to_build(BUILDING_ARMORY) == 0)
            return true;
    }
    if (p.listx[16] != 0 && try_to_build(BUILDING_CHURCH) == 0)
        return true;
    if (try_to_build(BUILDING_LUMBER_MILL) == 0)
        return true;
    if (try_to_build(BUILDING_FORT) == 0)
        return true;
    if (g_goods_value[p.nation_v][15] >= 4 && g_cur_colony_rec->pop >= 4
        && (g_cur_colony_rec->stock[GOODS_ORE] >= 40 || g_prod__i16[GOODS_ORE] != 0)) {
        if (try_to_build(BUILDING_BLACKSMITHS_SHOP) == 0)
            return true;
    }
    if (g_cur_colony_rec->warehouses < (uint8_t)want_warehouses_
        && try_to_build(BUILDING_WAREHOUSE_EXPANSIONS) == 0)
        return true;
    if ((uint16_t)g_prod__i16[PROD_BELLS] >= 24 && try_to_build(BUILDING_NEWSPAPER) == 0)
        return true;
    if ((uint16_t)g_prod__i16[PROD_BELLS] >= 4 && try_to_build(BUILDING_NEWSPAPER) == 0)
        return true;
    if (p.maxrankk >= 2 && (int16_t)(g_cur_colony_rec->pop + p.experts) >= 10
        && try_to_build(BUILDING_COLLEGE) == 0)
        return true;
    if (g_cur_colony_rec->pop < 8) {
        g_cur_colony_rec->ai_plan_flags |= 0x80;
        return true;
    }
    if (p.maxrankk >= 3 && (int16_t)(g_cur_colony_rec->pop + p.experts) >= 16
        && try_to_build(BUILDING_UNIVERSITY) == 0)
        return true;
    if (try_to_build(BUILDING_CHURCH) == 0)
        return true;
    if (g_cur_colony_rec->pop >= 10 && try_to_build(BUILDING_FORTRESS) == 0)
        return true;
    return false;
}

/* What a colony of 8 people or more builds when the first list is done: a university, a church,
 * a fortress at 10; with a building at level 3, a shipyard and ships (a galleon, a privateer, a
 * frigate, by the nation's cargo room and warships) and, short of artillery or soldiers, an
 * armory or artillery; the next level of the buildings its goods need (needs_a_building); a
 * cathedral; more ships; then artillery with an armory or arsenal while it has fewer than 3, or
 * nothing at all. The artillery counted are on the square the steps before left x and y on
 * (the last the land survey or the pioneer's search looked at), not the colony's: the 1994
 * code's, kept. */
static void choose_late_build(ColonyPlan &p)
{
    int16_t have3_n;
    int16_t artillery;
    int16_t i;
    int16_t u9;

    have3_n = 0;
    for (i = 5; i >= 0; i--) {
        if (building_level(g_build_needs[i].building) == 3)
            have3_n = 1;
    }
    if (have3_n != 0 && (g_cur_colony_rec->status & 0x40)) {
        if (try_to_build(BUILDING_SHIPYARD) == 0)
            return;
        if (has_building(BUILDING_SHIPYARD)) {
            if ((int16_t)((g_nation_population[p.nation_v] >> 1) + g_nation_colony_count[p.nation_v])
                >= g_nation_cargo_capacity[p.nation_v]) {
                g_cur_colony_rec->item = build_me_a(15);
                return;
            }
            if ((g_unit_tally[p.nation_v][UNIT_FRIGATE] > 0 || g_nation_armed_ships[p.nation_v] == 0)
                && g_nation_armed_ships[p.nation_v] < 4) {
                g_cur_colony_rec->item = build_me_a(16);
                return;
            }
            if (g_unit_tally[p.nation_v][UNIT_FRIGATE] < 1) {
                g_cur_colony_rec->item = build_me_a(17);
                return;
            }
        }
    }
    artillery = 0;
    for (u9 = top_unit_in_square(p.x, p.y); u9 >= 0; u9 = next_unit(u9)) {
        if (g_units[u9].type == UNIT_ARTILLERY)
            artillery++;
    }
    if (have3_n != 0 && (artillery == 0 || p.soldiers == 0)) {
        if (g_cur_colony_rec->stock[GOODS_TOOLS] != 0 && try_to_build(BUILDING_ARMORY) == 0)
            return;
        g_cur_colony_rec->item = build_me_a(11);
        return;
    }
    for (i = 5; i >= 0; i--) {
        if (needs_a_building(i)) {
            if (try_to_build(top_building(g_build_needs[i].building)) == 0)
                return;
        }
    }
    if (try_to_build(BUILDING_CATHEDRAL) == 0)
        return;
    if (has_building(BUILDING_SHIPYARD)) {
        if (g_unit_tally[p.nation_v][UNIT_GALLEON] < (uint8_t)MIN(g_nation_armed_ships[p.nation_v], 8)) {
            g_cur_colony_rec->item = build_me_a(15);
            return;
        }
        if (g_nation_armed_ships[p.nation_v] < 8) {
            g_cur_colony_rec->item = build_me_a(17);
            return;
        }
    }
    if (g_cur_colony_rec->pop < 10)
        g_cur_colony_rec->status |= COLONY_AI_SMALL;
    if (artillery < 3) {
        if (try_to_build(BUILDING_ARMORY) == 0)
            return;
        if (g_prod__i16[GOODS_MUSKETS] == 0 || try_to_build(BUILDING_ARSENAL) != 0)
            g_cur_colony_rec->item = build_me_a(11);
        return;
    }
    g_cur_colony_rec->item = -1;
    g_cur_colony_rec->ai_plan_flags |= 0x80;
}

/* A school teaches, once the colony has been idle for its level's turns (4, 8, 16): a colonist
 * without a specialty, or not working at it (never a convert), picked by the dice from a list
 * kept in listx, gets the specialty of his job; or, in a small colony with no more expert farmers
 * and fishermen than farmers and fishermen, an expert fisherman (fewer of them than water
 * squares) or farmer; or, where a building of g_build_needs works and its goods are made with
 * none of its experts in the colony, the specialty numbered by that building's row (0-5), not
 * the row's expert_job: the 1994 code's, kept. */
static void train_an_expert(ColonyPlan &p)
{
    int16_t i;
    int16_t school_level9;
    int16_t limit2_n;
    int16_t newspecs;
    int16_t pick2l;
    int16_t pick_n;

    school_level9 = building_level(BUILDING_SCHOOLHOUSE);
    limit2_n = ((school_level9 == 3) + school_level9) << 2;
    if (school_level9 != 0 && g_cur_colony_rec->ai_idle_turns >= (char)limit2_n) {
        newspecs = -1;
        if (g_cur_colony_rec->pop < 10 && p.farm_experts <= p.farmers_) {
            if (specialty_count(8) < p.water)
                newspecs = JOB_FISHERMAN;
            else
                newspecs = JOB_FARMER;
        }
        for (i = 0; i < 6; i++) {
            if (building_level(g_build_needs[i].building) < (g_build_needs[i].building == 3 ? 1 : 2))
                continue;
            if (g_prod__i16[g_build_needs[i].goods] == 0)
                continue;
            if (p.listx[g_build_needs[i].expert_job] != 0)
                continue;
            newspecs = i;
        }
        p.nlist9 = 0;
        for (i = 0; (int16_t)(g_cur_colony_rec->pop + g_tile_colonists) > i; i++) {
            p.job = get_job(i);
            p.spc_n = get_specialty(i);
            if (any_spec(p.spc_n) == 0 || (p.spc_n != p.job && p.job != JOB_COLONIST)) {
                if (p.spc_n != JOB_CONVERT && p.nlist9 < 25) {
                    p.listx[p.nlist9] = i;
                    p.nlist9++;
                }
            }
        }
        if (p.nlist9 != 0) {
            pick2l = rand_range(0, p.nlist9 - 1);
            pick_n = p.listx[pick2l];
            p.job = newspecs >= 0 ? newspecs : get_job(pick_n);
            set_specialty(pick_n, p.job);
            g_cur_colony_rec->ai_idle_turns = 0;
        }
    }
}

/* A colony that needs food, of a nation with a tax of 25% or less and the gold of an expert
 * farmer, buys a specialty for a colonist without one (not a convert): an expert fisherman with
 * docks and none, else an expert farmer if it has none; the king raises the tax (KINGTAX). The
 * price paid is g_spec_recs[pick_n].price, the colonist's number for the profession: the 1994
 * code's, kept. */
static void buy_a_food_expert(ColonyPlan &p)
{
    int16_t i;
    int16_t pick_n;
    int16_t experts;

    if (p.need_food_bld4 != 0 && g_cur_nation_rec->tax <= 25
        && g_spec_recs[JOB_FARMER].price <= g_cur_nation_rec->gold) {
        experts = 0;
        pick_n = -1;
        for (i = 0; g_cur_colony_rec->pop > i; i++) {
            p.job = get_specialty(i);
            if (p.job == JOB_FARMER)
                experts |= 1;
            if (p.job == JOB_FISHERMAN)
                experts |= 2;
            if (any_spec(p.job) == 0 && p.job != JOB_CONVERT)
                pick_n = i;
        }
        p.job = JOB_COLONIST_ALT;
        if (pick_n >= 0) {
            if (!(experts & 2) && has_building(BUILDING_DOCKS))
                p.job = JOB_FISHERMAN;
            else if (!(experts & 1))
                p.job = JOB_FARMER;
        }
        if (p.job != JOB_COLONIST_ALT) {
            set_specialty(pick_n, p.job);
            g_cur_nation_rec->gold -= g_spec_recs[pick_n].price;
            raise_taxes(LIT("KINGTAX"), 1);
        }
    }
}

/* From turn 40 a colony without 2 horses gets them for 10 gold, when the top unit on its square
 * has holds (the top unit read even when there is none: g_units[-1]). */
static void buy_horses(void)
{
    int16_t u9;

    if (g_cur_colony_rec->stock[GOODS_HORSES] < 2 && g_game.turn_counter >= 40) {
        u9 = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
        if (unit_type_of(u9).holds != 0 && g_cur_nation_rec->gold >= 10L) {
            g_cur_nation_rec->gold -= 10L;
            g_cur_colony_rec->stock[GOODS_HORSES] = 2;
        }
    }
}

/* A computer player's plan for one of its colonies, each turn: the threat and the defenders it
 * wants, its land, the colonists that join it or leave it, the goods it asks for, its pioneer
 * work, every colonist's job, what it builds, and the experts it trains or buys. */
void colony_plan(int16_t colony)
{
    DOS_LOCAL(int16_t, build_another, );
    DOS_LOCAL(int16_t, adj_threat_n, );
    DOS_LOCAL(int16_t, count, [25]);
    int16_t x;
    int16_t unimproved;
    int16_t f9c;
    int16_t food_richs;
    DOS_LOCAL(int16_t, nlist9, );
    DOS_LOCAL(int16_t, tiles, );
    int16_t maxrankk;
    DOS_LOCAL(int16_t, primes, );
    int16_t region;
    DOS_LOCAL(int16_t, listx, [25]);
    DOS_LOCAL(int16_t, spec, [32]);
    DOS_LOCAL(int16_t, farm_experts, );
    DOS_LOCAL(int16_t, need_food_bld4, );
    int16_t water;
    DOS_LOCAL(int16_t, soldiers, );
    int16_t cap;
    DOS_LOCAL(int16_t, job, );
    int16_t threat;
    DOS_LOCAL(int16_t, bestidx1, );
    int16_t tories;
    DOS_LOCAL(int16_t, spc_n, );
    int16_t sol;
    int16_t mycountx;
    DOS_LOCAL(int16_t, nation_v, );
    DOS_LOCAL(int16_t, assigned, [32]);
    int16_t y;
    DOS_LOCAL(int16_t, region_state, );
    DOS_LOCAL(int16_t, have_tools_, );
    DOS_LOCAL(int16_t, verdict_n, [19]);
    int16_t ring_v;
    DOS_LOCAL(int16_t, terrain_v, );
    int16_t village;
    DOS_LOCAL(int16_t, forest, );
    int16_t val;
    int16_t unworkable;
    int16_t unplowed;
    int16_t got59;
    int16_t experts;
    DOS_LOCAL(int16_t, farmers_, );
    DOS_LOCAL(int16_t, passs, );

    ColonyPlan p = {
        x,          y,           nation_v,      region,       region_state,   ring_v,   tiles,
        cap,        have_tools_, build_another, threat,       adj_threat_n,   soldiers, mycountx,
        tories,     val,         unworkable,    water,        forest,         primes,   food_richs,
        unimproved, unplowed,    listx,         count,        spec,           assigned, verdict_n,
        got59,      f9c,         farmers_,      farm_experts, need_food_bld4, experts,  maxrankk,
        job,        spc_n,       bestidx1,      passs,        terrain_v,      nlist9};

    got59 = 0;
    mycountx = 0;
    set_colony(colony);
    memset(g_cur_colony_rec->flags2, 0, 2);
    colony_indian_table();
    compute_colony_parameters();
    cap = get_warehouse();
    ring_v = colony_map_status();
    tiles = g_ring_tile_count[ring_v - 1];
    if (g_cur_colony_rec->ai_idle_turns < 127)
        g_cur_colony_rec->ai_idle_turns++;
    if (g_cur_colony_rec->turns_since_ship < 127)
        g_cur_colony_rec->turns_since_ship++;
    have_tools_ = (g_cur_colony_rec->stock[GOODS_TOOLS] >= 20);
    x = g_cur_colony_rec->x;
    y = g_cur_colony_rec->y;
    nation_v = g_cur_colony_rec->nation;
    region = land_region_at(x, y);
    region_state = g_region_state[nation_v][region];
    soldiers = 0;
    threat = 0;
    adj_threat_n = 0;
    sol = colony_rebel();
    tories = ((int16_t)((g_cur_colony_rec->pop * (100 - sol)) + 50)) / 100;
    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
        tories = 0;
    village = find_close_village(x, y, -1, region);
    if (village >= 0)
        pissed(g_cur_tribe, nation_v); /* the attitude it reads is not used */
    count_threat(p);
    plan_defenders(p);
    survey_land(p);
    set_ai_flags(p);
    tally_specialties(p);
    take_in_square_colonists(p);
    send_out_a_colonist(p);
    ask_for_supplies(p);
    buy_tools(p);
    send_a_pioneer(p);
    reset_jobs(p);
    place_food_workers(p);
    g_ai_managing_colony = 1;
    place_best_outdoor(p);
    supply_lumber_and_hammers(p);
    place_outdoor_experts(p);
    place_indoor_experts(p);
    place_the_rest(p);
    count_experts(p);
    if (!choose_early_build(p))
        choose_late_build(p);
    train_an_expert(p);
    buy_a_food_expert(p);
    buy_horses();
    g_ai_managing_colony = 0;
}

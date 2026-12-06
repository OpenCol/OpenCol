/* natives/natives.cpp -- the natives' turn.
 *
 * From decomp/src/ovl12_46de0. */
#include "port.h"
#include "natives/natives.h"
#include "ai/ai.h"
#include "colony/colony.h"
#include "combat/combat.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "map/map.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"
#include "village_notes.h" /* opencol: what a nation was told at a village */

int16_t base_defenders(int16_t i)
{
    int16_t tribe = g_settlements[i].owner - 4;
    int16_t r = ((g_tribes[tribe].level + 1) << 1) + 1;
    if (g_settlements[i].flags & 4)
        r += g_tribes[tribe].level + 1;
    return r;
}

int16_t create_village(int16_t nation, int16_t x, int16_t y)
{
    int16_t s = -1;

    if (g_game.settlement_count >= g_limits.settlements)
        return s;
    s = g_game.settlement_count;
    g_game.settlement_count++;
    side_tables_created(SIDE_SETTLEMENTS, s); /* opencol: OpenCol's own rows follow (tables.h) */
    set_village(s);
    set_tribe(nation - 4);
    g_cur_settlement_rec->owner = nation;
    g_cur_settlement_rec->x = x;
    g_cur_settlement_rec->y = y;
    g_cur_settlement_rec->size = base_defenders(s);
    g_cur_settlement_rec->mission = 0xff;
    g_cur_settlement_rec->growth = 0;
    *feature_loc(x, y) |= 2;
    owner_set(x, y, nation);
    g_settlements[s].flags = 0;
    g_settlements[s].refused = 0xff;
    g_settlements[s].sold = 0xff;
    g_settlements[s].bought = 0xff;
    return s;
}

void delete_village(int16_t s)
{
    int16_t i;

    set_village(s);
    feature_set(g_settlements[s].x, g_settlements[s].y, MAP1_SETTLEMENT, 0);
    for (i = g_game.unit_count - 1; i >= 0; i--) {
        if (unit_nation(i) >= 4) {
            if (unit_home(i) == s)
                delete_unit(i);
            else if (unit_home(i) > s)
                unit_home(i)--;
        }
    }
    for (i = s; (int16_t)(g_game.settlement_count - 1) > i; i++)
        g_settlements[i] = g_settlements[i + 1];
    side_tables_deleted(SIDE_SETTLEMENTS, s, g_game.settlement_count); /* opencol (tables.h) */
    g_game.settlement_count--;
    g_tribe_settlement_count[g_cur_tribe]--;
    if (g_tribe_settlement_count[g_cur_tribe] > 0) {
        g_cur_tribe_rec->horse_herds -=
            g_cur_tribe_rec->horse_herds / ((int16_t)(g_tribe_settlement_count[g_cur_tribe] + 1));
        g_cur_tribe_rec->horses -=
            g_cur_tribe_rec->horses / ((int16_t)(g_tribe_settlement_count[g_cur_tribe] + 1));
    } else {
        g_cur_tribe_rec->flags |= 0x80;
        popup_say(0, get_adjective(g_cur_tribe_nation));
        popm(LIT("EXTINCT"), DUDE_SCOUT);
    }
}

void kill_tribe(int16_t tribe)
{
    int16_t nation = tribe + 4;
    int16_t i;

    for (i = g_game.settlement_count - 1; i >= 0; i--)
        if (g_settlements[i].owner == (uint8_t)nation)
            delete_village(i);
}

/* indian_move's frame, shared by its steps: the unit, what it knows of its village and of the
 * colony near, and the square it is weighing. The references are indian_move's DOS_LOCALs,
 * which stay in its frame; the other members start at 0, as its locals did. */
struct IndianMove {
    int16_t &angry, &tnn, &road, &coldist, &river, &at_war, &wnat, &ay2, &river2, &nat0, &sq_nat, &owner,
        &turnref, &grudge;

    /* the unit, its square (road, river, and claim: another's land next to it, claim2 whose),
     * and flagged: the debug view shows its scores */
    int16_t u = 0, ux = 0, uy = 0, nation = 0, tribe = 0;
    uint8_t region = 0;
    int16_t claim = 0, claim2 = 0, flagged = 0;
    /* the colony nearest on its continent; its village, -1 when that is on another; the
     * Europeans' soldiers around the village (total) and the nation of the last (worst); the
     * tribe's wars and the village's grudges (hostile); raid: a square to raid was found */
    int16_t colony = 0, settlement = 0, worst = 0, total = 0, hostile = 0, raid = 0;

    /* the square weighed: its direction (8: staying), place and terrain, road, resource; attack:
     * a foreign unit or settlement is on it; the best colony or wagon train next to it to visit
     * (wnat, worth bestw); its distance from the village; bonus: muskets or horses to take up */
    int16_t dir = 0, tx = 0, ty = 0, terr = 0, road2 = 0, decoration = 0;
    int16_t attack = 0, bestw = 0, cdist = 0, bonus = 0;
    int16_t score = 0, flags = 0;
};

/* The debug view of the natives' moves (DBG_INDIAN_AI_MOVEMENT): the unit is shown, with its
 * scores, when the player can see its square. */
static void show_unit(IndianMove &m)
{
    if ((g_debug_flags & DBG_INDIAN_AI_MOVEMENT) != 0) {
        if (g_game.reveal_all != 0 || g_game.player_nation >= NATION_EUROPEAN_COUNT
            || (((int16_t)(0x10 << g_game.player_nation)) & site_get(m.ux, m.uy)) != 0) {
            spot_unit(m.u, g_game.player_nation);
            m.flagged = 1;
        }
    }
    if (m.flagged != 0)
        force_map(m.ux, m.uy);
}

/* The unit's village becomes the current one; it counts as the unit's home only on the unit's
 * continent. coldist: the colony's distance from the village, when it is within half the
 * colony's population (at least 2), else -1. */
static void home_and_colony(IndianMove &m)
{
    int16_t colmine;

    set_village(m.settlement);
    xy_dist(m.ux - g_settlements[m.settlement].x, m.uy - g_settlements[m.settlement].y);
    if (m.settlement >= 0
        && continent_at(g_settlements[m.settlement].x, g_settlements[m.settlement].y) != m.region)
        m.settlement = -1;
    m.coldist = -1;
    if (m.colony >= 0) {
        m.coldist = map_dist(g_colonies[m.colony].x, g_colonies[m.colony].y, g_cur_settlement_rec->x,
                             g_cur_settlement_rec->y);
        colmine = g_colonies[m.colony].pop >> 1;
        colmine = max(2, colmine);
        if (m.coldist > colmine)
            m.coldist = -1;
    }
}

/* The Europeans' soldiers (land units that attack above 1) on their land around the village,
 * less a quarter of a colony's population where one stands: total counts them, worst is the
 * nation of the last square with any; none when fewer than 2. */
static void village_threat(IndianMove &m)
{
    int16_t dir;
    int16_t tx;
    int16_t ty;
    int16_t unit;
    int16_t cnt;
    int16_t colony;

    m.worst = -1;
    m.total = 0;
    for (dir = 0; dir < 8; dir++) {
        tx = g_cur_settlement_rec->x + g_dir_dx[dir];
        ty = g_cur_settlement_rec->y + g_dir_dy[dir];
        m.tnn = owner_of(tx, ty);
        if (m.tnn < 0 || m.tnn >= NATION_EUROPEAN_COUNT)
            continue;
        if (terrain_is_ocean(tx, ty) != 0)
            continue;
        unit = top_unit_in_square(tx, ty);
        if (unit < 0)
            continue;
        cnt = 0;
        for (; unit >= 0; unit = next_unit(unit))
            if (!unit_is_ship(unit) && unit_type_of(unit).attack > 1)
                cnt++;
        if (cnt > 0) {
            colony = find_colony(tx, ty);
            if (colony >= 0)
                cnt -= g_colonies[colony].pop >> 2;
        }
        if (cnt > 0) {
            m.total += cnt;
            m.worst = m.tnn;
        }
    }
    if (m.total < 2) {
        m.total = 0;
        m.worst = -1;
    }
}

/* The tribe's wars with the Europeans and the unit's village's grudges against them, counted. */
static int16_t count_hostility(int16_t tribe, int16_t u)
{
    int16_t ia;
    int16_t hostile = 0;

    for (ia = 0; ia < 4; ia++) {
        if (pissed(tribe, ia) >= TRIBE_ATTITUDE_WAR) {
            hostile++;
        }
        if (g_settlements[(int16_t)unit_home(u)].anger[ia] >= SETTLEMENT_ANGER_HOSTILE) {
            hostile++;
        }
    }
    return hostile;
}

/* The square in direction m.dir, at a score of 200: false for water, a lost city's ruins and the
 * arctic. Who owns it (tnn), whose unit (nat0) and colony or village (sq_nat) are on it, and the
 * village's grudge against its owner. Flags: 1 another's land, 4 at war with its owner, 0x40
 * angry with it (or with the nation whose soldiers are around the village), 2 a foreign unit or
 * settlement on it (attack). */
static bool survey_square(IndianMove &m)
{
    m.tx = g_dir_dx[m.dir] + m.ux;
    m.ty = g_dir_dy[m.dir] + m.uy;
    m.terr = terrain_at(m.tx, m.ty);
    m.score = 200;
    m.flags = 0;
    if (m.terr == TERRAIN_OCEAN || m.terr == TERRAIN_SEA_LANE)
        return false;
    if (lost_city_at(m.tx, m.ty) != 0)
        return false;
    if (m.terr == TERRAIN_ARCTIC)
        return false;
    m.tnn = owner_of(m.tx, m.ty);
    m.nat0 = is_unit(m.tx, m.ty);
    m.sq_nat = is_city(m.tx, m.ty);
    m.road2 = road_at(m.tx, m.ty);
    m.river2 = map_get(m.tx, m.ty) & MAP0_RIVER;
    m.decoration = (resource_at(m.tx, m.ty) != -1);
    if (m.tnn < 0 || m.tnn == m.nation) {
        m.at_war = 0;
        m.angry = 0;
        m.grudge = 0;
    } else {
        /* another tribe's land leaves angry as the last square had it */
        m.flags |= 1;
        m.grudge = g_settlements[(int16_t)unit_home(m.u)].anger[m.tnn];
        if (m.tnn >= NATION_EUROPEAN_COUNT)
            m.at_war = 0;
        else {
            m.angry = (m.grudge >= SETTLEMENT_ANGER_HOSTILE);
            m.at_war = (pissed(g_cur_tribe, m.tnn) >= TRIBE_ATTITUDE_WAR);
            if (m.at_war != 0)
                m.angry = 1;
            if (m.tnn == m.worst)
                m.angry = 1;
        }
        if (m.at_war != 0)
            m.flags |= 4;
        if (m.angry != 0)
            m.flags |= 0x40;
    }
    m.attack = 0;
    m.owner = (m.nat0 >= 0) ? m.nat0 : m.sq_nat;
    if (m.owner == m.nation)
        m.owner = -1;
    if (m.owner >= 0) {
        m.flags |= 2;
        m.attack = 1;
    }
    return true;
}

/* Next to the square (not the unit's own), a European colony, or a European wagon train at half
 * the worth: wnat is the nation of the one most worth a visit, by the tribe's tension with it,
 * and bestw its worth. */
static void find_visit(IndianMove &m)
{
    int16_t d2;
    int16_t ax2;
    int16_t wscore;
    int16_t sq_nation2;
    int16_t wn;
    int16_t unit;

    for (d2 = 0; d2 < 8; d2++) {
        ax2 = g_dir_dx[d2] + m.tx;
        m.ay2 = g_dir_dy[d2] + m.ty;
        if (ax2 == m.ux && m.ay2 == m.uy)
            continue;
        wscore = 100;
        sq_nation2 = is_city(ax2, m.ay2);
        wn = sq_nation2;
        if (wn < 0) {
            unit = top_unit_in_square(ax2, m.ay2);
            if (unit < 0)
                continue;
            if (unit_nation(unit) == (uint8_t)m.nation)
                continue;
            if (g_units[unit].type != UNIT_WAGON_TRAIN)
                continue;
            wn = unit_nation(unit);
            wscore = wscore >> 1;
        }
        if (wn < 0 || wn >= 4)
            continue;
        wscore += pissed(g_cur_tribe, wn) >> 1;
        if (wscore >= m.bestw) {
            m.bestw = wscore;
            m.wnat = wn;
        }
    }
}

/* The visit next to the square: worth its worth and twice the turns since the unit's last
 * visit, and not yet due (false) unless the tribe is angry with that nation or at war with it;
 * flag 0x80 a peaceful one. With none, and nothing to attack, a square near the colony close
 * to the village scores when that colony is due a visit. */
static bool score_visit(IndianMove &m)
{
    int16_t dist;

    if (m.wnat >= 0) {
        m.grudge = g_settlements[(int16_t)unit_home(m.u)].anger[m.wnat];
        m.angry = (m.grudge >= SETTLEMENT_ANGER_HOSTILE);
        m.at_war = (pissed(g_cur_tribe, m.wnat) >= TRIBE_ATTITUDE_WAR);
        if (m.angry == 0 && m.at_war == 0
            && (int16_t)(m.turnref - g_units[m.u].hold.n.turn_stamp) < (int16_t)((m.cdist * 2) + 5))
            return false;
        m.bestw += (int16_t)((m.turnref - g_units[m.u].hold.n.turn_stamp) * 2);
        m.score += m.bestw;
        if (m.at_war == 0)
            m.flags |= 0x80;
    }
    if (m.attack == 0 && m.wnat < 0 && m.coldist >= 0) {
        if ((int16_t)(((g_nation_population[g_colonies[m.colony].nation] >> 3) + (m.coldist * 2)) + 5)
            <= (int16_t)(m.turnref - g_units[m.u].hold.n.turn_stamp)) {
            dist = xy_dist(m.tx - g_colonies[m.colony].x, m.ty - g_colonies[m.colony].y);
            if (dist < 12)
                m.score = ((12 - dist) * 10) + m.score;
        }
    }
    return true;
}

/* An attack on the foreign unit or settlement on the square, by the tribe's tension with its
 * owner (at most 100): false on a tribe's, and when the tribe is calm and not angry and the prey
 * is not easy, or the attack neither angry nor on easy prey. The prey: a treasure train or
 * artillery, colonists, pioneers alone, a wagon train (flag 0x10 when loaded); soldiers next to
 * the village score by the soldiers around it. Flag 8: a raid. */
static bool score_attack(IndianMove &m)
{
    int16_t tension;
    int16_t civ;
    int16_t valuable;
    int16_t easy_prey;
    int16_t alone;
    int16_t u2;
    int16_t unit;
    int16_t penalty;

    if (m.tnn >= NATION_EUROPEAN_COUNT)
        return false;
    tension = pissed(m.tribe, m.tnn);
    tension = min(tension, 100);
    if (m.nat0 >= 0 || m.sq_nat >= 0) {
        civ = valuable = easy_prey = 0;
        alone = (stack_check(m.u, 2) == 1);
        if (m.nat0 >= 0) {
            u2 = top_unit_in_square(m.tx, m.ty);
            m.score += g_terrain_rows[m.terr].defence << 2;
            for (unit = u2; unit >= 0; unit = next_unit(unit)) {
                switch (g_units[unit].type) {
                case UNIT_TREASURE_TRAIN:
                    if (alone != 0) {
                        m.score += 50;
                        easy_prey = 1;
                    }
                    civ = 1;
                    break;
                case UNIT_SOLDIERS:
                case UNIT_DRAGOONS:
                    if (m.cdist <= 1)
                        m.score += (int16_t)((m.total + 5) * 4);
                    break;
                case UNIT_ARTILLERY:
                    m.score = m.score + 35;
                    valuable = 1;
                    easy_prey = alone;
                    break;
                case UNIT_COLONISTS:
                    m.score = m.score + 5;
                    easy_prey = alone;
                    break;
                case UNIT_PIONEERS:
                    m.score = m.score + 10;
                    easy_prey = alone;
                    break;
                case UNIT_SCOUTS:
                    m.score = m.score + 10;
                    break;
                case UNIT_WAGON_TRAIN:
                    m.score = m.score + 2;
                    if (g_units[unit].cargo_count != 0) {
                        valuable = 1;
                        m.flags |= 0x10;
                        m.score = m.score + 8;
                    }
                    if (valuable != 0 || rand_range(50, 100) < tension) {
                        if (g_units[unit].link < 0 && g_units[unit].link2 < 0) {
                            m.score = m.score + 10;
                            valuable = 1;
                            easy_prey = 1;
                        }
                    }
                    break;
                }
            }
        }
        if (m.sq_nat >= 0) {
            if (tension >= 75)
                m.score += 20;
            if (tension >= 50)
                m.score += 10;
        }
        if (tension <= 25 && m.angry == 0) {
            if (easy_prey == 0 || civ == 0 || rand_range(0, 7) != 0)
                return false;
        } else if (m.sq_nat < 0 && m.grudge >= 32)
            m.angry = 1;
        penalty = 50 - tension;
        m.score -= penalty;
        if (easy_prey == 0 && m.angry == 0)
            return false;
        m.flags |= 8;
        m.raid = 1;
    } else {
        penalty = 50 - tension;
        m.score = m.score - penalty;
    }
    return true;
}

/* At its own village a brave takes up muskets, and a slow unit horses, when the tribe has them:
 * +20 each, and bonus says so. */
static void score_own_village(IndianMove &m)
{
    m.bonus = 0;
    if (m.sq_nat == m.nation) {
        if ((int16_t)g_cur_tribe_rec->muskets > 0
            && (g_units[m.u].type == UNIT_BRAVES || g_units[m.u].type == UNIT_MOUNTED_BRAVES)) {
            m.score += 20;
            m.bonus = 1;
        }
        if (g_cur_tribe_rec->horses >= 25 && move_rate(m.u) <= 3) {
            m.score += 20;
            m.bonus = 1;
        }
    }
}

/* A move: false onto a square two or more of the tribe's units hold outside a village, -40 onto
 * one; +4 straight on, +3 turning a little, -6 turning back; +4 from road to road, or along a
 * river (not diagonally). Staying: -40 for each other unit in the stack, -25 after a raid was
 * found (or by chance); with no wars or grudges it stays only beside another's land (more by the
 * tribe's tension with its owner) or to take up muskets or horses (else false); with them, +16
 * beside a nation it is all but at war with. */
static bool score_move_or_stay(IndianMove &m)
{
    int16_t u2;
    int16_t tension;

    if (m.dir != 8) {
        if (m.nat0 >= 0 && m.nat0 == m.nation) {
            u2 = top_unit_in_square(m.tx, m.ty);
            if (next_unit(u2) >= 0 && m.sq_nat < 0)
                return false;
            else
                m.score = m.score - 40;
        }
    } else {
        m.score = m.score - ((stack_check(m.u, 2) * 40) - 40);
        if (m.raid != 0 || rand_range(0, (g_cur_tribe_rec->level + 1) << 2) == 0)
            m.score -= 25;
    }
    if (m.dir != 8) {
        if ((int16_t)g_units[m.u].last_dir == m.dir)
            m.score += 4;
        else if (bearing_adjacent(m.dir, (int16_t)g_units[m.u].last_dir) != 0)
            m.score += 3;
        else if (((int16_t)g_units[m.u].last_dir ^ 4) == m.dir)
            m.score -= 6;
        if (m.road2 != 0 && m.road != 0)
            m.score += 4;
        else if ((m.dir & 1) == 0 && m.river2 != 0 && m.river != 0)
            m.score += 4;
    } else {
        if (m.hostile == 0) {
            if (m.claim != 0) {
                if (m.claim2 < 4) {
                    tension = pissed(m.tribe, m.claim2);
                    if (piss_factor(tension) > 0)
                        m.score += (((int16_t)(tension - 0x32)) >> 1) + 8;
                }
            } else if (m.bonus == 0)
                return false;
        } else if (m.claim != 0) {
            if (m.claim2 < 4 && pissed(m.tribe, m.claim2) >= 95)
                m.score += 16;
            else if (m.claim2 < 4) {
                tension = pissed(m.tribe, m.claim2);
                if (piss_factor(tension) > 0)
                    m.score += (((int16_t)(tension - 0x32)) >> 1) + 5;
            }
        }
    }
    return true;
}

/* Farther than 2 from the village, a penalty of three times the distance (halved with wars or
 * grudges, halved when armed, quartered when mounted). Beside another's land: +50 toward a
 * European nation the tribe has not met (treaty bit 0x20), more by its tension; -25 beside
 * another tribe's. */
static void score_range(IndianMove &m)
{
    int16_t dist;
    int16_t retreat;
    int16_t adj_owner;
    int16_t pair;
    int16_t tension;

    if (m.settlement >= 0) {
        dist = xy_dist(m.tx - g_settlements[m.settlement].x, m.ty - g_settlements[m.settlement].y);
        if (dist > 2) {
            retreat = (dist * 2) + dist;
            if (m.hostile != 0)
                retreat = retreat >> 1;
            if (is_armed(m.u) != 0)
                retreat = retreat >> 1;
            if (is_horse(m.u) != 0)
                retreat = retreat >> 2;
            m.score -= retreat;
        }
    }
    adj_owner = zoc_4(m.tx, m.ty, m.nation);
    if (adj_owner != 0) {
        if (g_foreign_owner < 4) {
            pair = get_treaty(m.nation, g_foreign_owner);
            if ((pair & 0x20) == 0)
                m.score += 50;
            tension = pissed(m.tribe, g_foreign_owner);
            if (piss_factor(tension) > 0)
                m.score += ((int16_t)(pissed(m.tribe, g_foreign_owner) - 0x32)) >> 2;
        } else
            m.score -= 25;
    }
}

/* Angry or at war with the square's owner: +5, +10 on a resource, +500 on a colony; on a unit,
 * the odds of the unit's attack (half again its strength) against the best defender's (an
 * eighth for artillery), and the worth of the stack: +16 for a treasure train, artillery or a
 * wagon train, +8 for pioneers, missionaries or scouts, +4 for colonists, -1 and -2 for dragoons
 * and soldiers. */
static void score_enemy(IndianMove &m)
{
    int16_t col2;
    int16_t def;
    int16_t dfa;
    int16_t unit;

    m.score = m.score + 5;
    if (m.decoration != 0)
        m.score = m.score + 10;
    col2 = find_colony(m.tx, m.ty);
    if (col2 >= 0) {
        set_colony(col2);
        m.score = m.score + 500;
    } else if (m.nat0 >= 0) {
        def = top_unit_in_square(m.tx, m.ty);
        def = best_defender(def, m.nation);
        m.attack = (int16_t)(get_combat(m.u, 1) * 3) >> 1;
        dfa = get_defense(def, m.u);
        if (g_units[def].type == UNIT_ARTILLERY)
            dfa = dfa >> 3;
        for (unit = top_unit(def); unit >= 0; unit = next_unit(unit)) {
            switch (g_units[unit].type) {
            case UNIT_TREASURE_TRAIN:
            case UNIT_ARTILLERY:
            case UNIT_WAGON_TRAIN:
                m.score += 16;
                break;
            case UNIT_PIONEERS:
            case UNIT_MISSIONARIES:
            case UNIT_SCOUTS:
                m.score += 8;
                break;
            case UNIT_COLONISTS:
                m.score += 4;
                break;
            case UNIT_DRAGOONS:
                m.score--;
                break;
            case UNIT_SOLDIERS:
                m.score -= 2;
                break;
            }
        }
        if (m.attack >= dfa)
            m.score += (int16_t)((m.attack - dfa) + 30);
        else
            m.score += (int16_t)((m.attack - dfa) * 2);
    }
}

/* With no wars or grudges: +5 on unowned land, and toward the colony near (within 12, on the
 * unit's continent) by the tribe's tension with its nation. With them: the enemy's squares
 * (score_enemy), but no other's settlement (false); toward the colony near when not at war with
 * its nation, away from it when at war with one it has met. */
static bool score_colony(IndianMove &m)
{
    int16_t dist;
    int16_t tension;
    int16_t pair;

    if (m.hostile == 0) {
        if (m.tnn < 0)
            m.score += 5;
        if (m.colony >= 0 && continent_at(m.tx, m.ty) == m.region) {
            dist = xy_dist(m.tx - g_colonies[m.colony].x, m.ty - g_colonies[m.colony].y);
            tension = pissed(m.tribe, g_colonies[m.colony].nation);
            if (dist < 12)
                m.score =
                    (max(1, (int16_t)(piss_factor(tension) + 1)) * ((int16_t)(0xc - dist)) >> 2) + m.score;
        }
    } else {
        if (m.angry != 0 || m.at_war != 0)
            score_enemy(m);
        else if (m.sq_nat >= 0)
            return false;
        if (m.colony >= 0) {
            dist = xy_dist(m.tx - g_colonies[m.colony].x, m.ty - g_colonies[m.colony].y);
            if (continent_at(m.tx, m.ty) == m.region) {
                pair = get_treaty(m.nation, g_colonies[m.colony].nation);
                if (pissed(m.tribe, g_colonies[m.colony].nation) < TRIBE_ATTITUDE_WAR) {
                    tension = pissed(m.tribe, g_colonies[m.colony].nation);
                    if (dist < 12)
                        m.score = (max(1, (int16_t)(piss_factor(tension) + 1)) * ((int16_t)(0xc - dist)) >> 2)
                            + m.score;
                } else if ((pair & 0x20) != 0)
                    m.score = m.score - (dist * 2);
            }
        }
    }
    return true;
}

/* The score of the square in direction m.dir (8: staying) and its flags, by its steps above,
 * with 1 to 5 by chance; false when the unit will not go there. */
static bool score_square(IndianMove &m)
{
    if (!survey_square(m))
        return false;
    m.wnat = -1;
    m.bestw = -1;
    if (m.attack == 0)
        find_visit(m);
    m.cdist = map_dist(m.tx, m.ty, g_cur_settlement_rec->x, g_cur_settlement_rec->y);
    if (!score_visit(m))
        return false;
    if (m.attack != 0 && !score_attack(m))
        return false;
    score_own_village(m);
    if (!score_move_or_stay(m))
        return false;
    score_range(m);
    if (!score_colony(m))
        return false;
    m.score = rand_range(1, 5) + m.score;
    m.score = max(0, m.score);
    return true;
}

/* Staying, the unit fortifies; at its own village a brave takes up muskets (the tribe's stock
 * loses one by chance, by the difficulty) and a slow unit 25 horses. */
static void stay(IndianMove &m)
{
    if (g_units[m.u].orders == ORDERS_FORTIFY || g_units[m.u].orders == ORDERS_FORTIFIED)
        g_units[m.u].orders = ORDERS_FORTIFIED;
    else
        g_units[m.u].orders = ORDERS_FORTIFY;
    if (is_city(m.ux, m.uy) == m.nation) {
        if ((int16_t)g_cur_tribe_rec->muskets > 0
            && (g_units[m.u].type == UNIT_BRAVES || g_units[m.u].type == UNIT_MOUNTED_BRAVES)) {
            g_units[m.u].type++;
            if (rand_range(0, g_game.difficulty) == 0)
                g_cur_tribe_rec->muskets--;
        }
        if (g_cur_tribe_rec->horses >= 25 && move_rate(m.u) <= 3) {
            g_units[m.u].type = g_units[m.u].type + 2;
            g_cur_tribe_rec->horses -= 25;
        }
    }
}

/* With no attack, raid or visit chosen, when the colony near the village is due a visit (later
 * than a visit next door would be), the unit heads for it: the step, or -1 when there is none
 * or a foreign settlement or unit stands on that square. */
static int16_t step_to_colony(IndianMove &m, int16_t best_flags)
{
    int16_t step;
    int16_t sx;
    int16_t sy;

    if ((best_flags & 0x8a) == 0 && m.coldist >= 0
        && (int16_t)((g_nation_population[g_colonies[m.colony].nation] >> 3) + (((m.coldist * 2) + 5) << 1))
            <= (int16_t)(m.turnref - g_units[m.u].hold.n.turn_stamp)) {
        g_units[m.u].dest_x = g_colonies[m.colony].x;
        g_units[m.u].dest_y = g_colonies[m.colony].y;
        step = move_to(m.u);
        if (step >= 0) {
            sx = g_dir_dx[step] + m.ux;
            sy = g_dir_dy[step] + m.uy;
            m.sq_nat = is_city(sx, sy);
            if (m.sq_nat >= 0 && m.sq_nat != m.nation)
                return -1;
            m.owner = is_unit(sx, sy);
            if (m.owner >= 0 && m.owner != m.nation)
                return -1;
            return step;
        }
    }
    return -1;
}

/* The move the unit makes of the square chosen, from its flags: the direction, or 8 when it
 * ends its turn (ending it here too, so twice, as the original did). An attack or raid waits
 * while the tribe's mood toward that nation is 2, and needs 3 moves left; a raid on a human
 * player's land is told to the player. A visit planned last turn (flags2 bit 8) is made now,
 * through treaty_encounters, unless the unit attacks or is at war; a peaceful visit chosen
 * plans one. Else the colony near the village, if due; else a unit on another's land with
 * moves used stops. */
static int16_t make_move(IndianMove &m, int16_t chosen, int16_t best_flags)
{
    int16_t step;

    if ((best_flags & 0xa) != 0) {
        m.tx = g_dir_dx[chosen] + m.ux;
        m.ty = g_dir_dy[chosen] + m.uy;
        m.tnn = owner_of(m.tx, m.ty);
        if (g_cur_tribe_rec->mood[m.tnn] == 2) {
            end_unit_turn(m.u);
            return 8;
        } else
            g_cur_tribe_rec->mood[m.tnn] = 1;
    }
    m.angry = best_flags & 0x40;
    m.at_war = best_flags & 4;
    m.attack = best_flags & 2;
    if ((m.attack != 0 || (best_flags & 8) != 0) && (move_rate(m.u) - g_units[m.u].moves_used) < 3) {
        end_unit_turn(m.u);
        return 8;
    }
    if ((best_flags & 8) != 0 && m.tnn < NATION_EUROPEAN_COUNT && nation_is_human(m.tnn)) {
        m.colony = find_close_colony(m.tx, m.ty, m.tnn, -1);
        if (m.colony >= 0) {
            possibly_center(m.tx, m.ty, m.tx, m.ty, 0);
            popup_say(0, get_name(m.nation));
            set_name_slot(1, g_cur_colony_rec->name);
            popup_say(2, get_adjective(m.nation));
            popm(LIT("INDIANSURPRISE"), DUDE_MILITARY);
        }
    }
    if ((best_flags & 0xa) != 0 || m.at_war != 0) {
        g_units[m.u].flags2 &= 0xf7;
        best_flags &= 0xff7f;
    }
    if ((g_units[m.u].flags2 & 8) != 0) {
        g_units[m.u].flags2 &= 0xf7;
        treaty_encounters(m.u, g_units[m.u].x, g_units[m.u].y);
        end_unit_turn(m.u);
        return 8;
    }
    if ((best_flags & 0x80) != 0) {
        g_units[m.u].hold.n.turn_stamp = g_game.turn_counter;
        g_units[m.u].flags2 |= 8;
    }
    step = step_to_colony(m, best_flags);
    if (step >= 0)
        return step;
    if ((best_flags & 0x1a) != 0)
        return chosen;
    if ((best_flags & 1) != 0 && g_units[m.u].moves_used != 0) {
        end_unit_turn(m.u);
        return 8;
    }
    return chosen;
}

/* A native unit's move: each square around it and its own is scored (score_square), the best
 * is chosen, and make_move says what the unit does with it. Returns the direction, 8 when the
 * unit's turn ends, -1 when it had no village and was deleted. */
int16_t indian_move(int16_t u)
{
    DOS_LOCAL(int16_t, angry, );
    DOS_LOCAL(int16_t, tnn, );
    DOS_LOCAL(int16_t, road, );
    DOS_LOCAL(int16_t, coldist, );
    DOS_LOCAL(int16_t, river, );
    DOS_LOCAL(int16_t, at_war, );
    DOS_LOCAL(int16_t, wnat, );
    DOS_LOCAL(int16_t, ay2, );
    DOS_LOCAL(int16_t, river2, );
    DOS_LOCAL(int16_t, nat0, );
    DOS_LOCAL(int16_t, sq_nat, );
    DOS_LOCAL(int16_t, owner, );
    DOS_LOCAL(int16_t, turnref, );
    DOS_LOCAL(int16_t, grudge, );
    IndianMove m = {
        angry, tnn, road, coldist, river, at_war, wnat, ay2, river2, nat0, sq_nat, owner, turnref, grudge,
    };
    int16_t best;
    int16_t best_flags;
    int16_t chosen;

    best_flags = 0;
    m.raid = 0;
    m.flagged = 0;
    turnref = g_game.turn_counter;
    turnref -= turnref / 25;
    m.u = u;
    m.ux = g_units[u].x;
    m.uy = g_units[u].y;
    m.nation = unit_nation(u);
    m.tribe = m.nation - 4;
    set_tribe(m.tribe);
    road = road_at(m.ux, m.uy);
    river = map_get(m.ux, m.uy) & MAP0_RIVER;
    m.claim = zoc(m.ux, m.uy, m.nation);
    m.claim2 = g_foreign_owner;
    chosen = 8;
    m.region = continent_at(m.ux, m.uy);
    show_unit(m);
    m.colony = find_close_colony(m.ux, m.uy, -1, (int16_t)m.region);
    m.settlement = (int16_t)unit_home(u);
    if (m.settlement < 0 || g_game.settlement_count <= m.settlement) {
        delete_unit(u);
        return -1;
    }
    home_and_colony(m);
    village_threat(m);
    m.hostile = count_hostility(m.tribe, u);
    best = -1;
    for (m.dir = 0; m.dir < 9; m.dir++) {
        if (!score_square(m))
            continue;
        if (m.flagged != 0)
            map_number(m.tx, m.ty, m.score, 15);
        if (best < m.score) {
            best = m.score;
            chosen = m.dir;
            best_flags = m.flags;
        }
    }
    if (m.flagged != 0)
        key_get();
    g_units[u].last_dir = (char)chosen;
    if (chosen == 8)
        stay(m);
    else
        g_units[u].orders = ORDERS_NONE;
    chosen = make_move(m, chosen, best_flags);
    if (chosen == 8)
        end_unit_turn(u);
    return chosen;
}

void indian_unit(int16_t u)
{
    int16_t dir;

    dir = indian_move(u);
    if (dir != 8)
        move_a_unit(u, dir);
    else if (dir >= 0)
        end_unit_turn(u);
}

void indian_village(int16_t s)
{
    int16_t typen;
    DOS_LOCAL(int16_t, strength, );
    int16_t count;
    int16_t shift;
    int16_t sub;
    int16_t roll;
    int16_t nat;
    int16_t ud;
    int16_t ia;
    int16_t grow;
    int16_t tension;
    int16_t qm;

    grow = 0;
    set_village(s);
    if ((uint8_t)base_defenders(s) > g_cur_settlement_rec->size)
        grow = 2;
    if (g_cur_settlement_rec->flags & 1)
        grow = 1;
    if (grow != 0) {
        g_cur_settlement_rec->growth += g_cur_settlement_rec->size;
        if ((int16_t)g_cur_settlement_rec->growth >= 20) {
            g_cur_settlement_rec->growth = 0;
            if (grow == 2)
                g_cur_settlement_rec->size++;
            else {
                typen = UNIT_BRAVES;
                if ((int16_t)g_cur_tribe_rec->muskets > 0) {
                    if (rand_range(0, g_game.difficulty) == 0)
                        g_cur_tribe_rec->muskets--;
                    typen++;
                }
                if (g_cur_tribe_rec->horses >= 50) {
                    g_cur_tribe_rec->horses -= 50;
                    typen += 2;
                }
                ud = create_unit(typen, g_cur_settlement_rec->owner, g_cur_settlement_rec->x,
                                 g_cur_settlement_rec->y);
                if (ud >= 0) {
                    unit_home(ud) = s;
                    g_cur_settlement_rec->flags &= 0xfe;
                }
            }
        }
    }
    if (!(g_game.game_flags & GAMEFLAG_INDEPENDENCE)) {
        for (ia = 0; ia < NATION_EUROPEAN_COUNT; ia++) {
            if (get_treaty(ia, g_cur_tribe_nation) & TREATY_CONTACT) {
                tension = pissed(g_cur_tribe, ia);
                qm = piss_factor(tension);
                qm = qm * qm;
                count = 0;
                for (roll = 0; (int16_t)(qm + 1) > roll; roll++)
                    if (rand_range(0, 12 - qm) == 0)
                        count++;
                g_cur_tribe_rec->calm[ia] += count;
            }
        }
    }
    ia = village_anger(g_cur_settlement, &strength);
    nat = g_cur_settlement_rec->mission;
    if (nat >= 0)
        nat &= 0xf;
    if (nat >= 0 || ia >= 0) {
        shift = (g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL) ? 1 : 0;
        if (nat >= 0) {
            count = ((g_cur_settlement_rec->mission & MISSION_EXPERT) ? 4 : 1) << shift;
            if (has_father(nat, FATHER_BARTOLOME_DE_LAS_CASAS))
                count <<= 1;
            if (has_father(nat, FATHER_JUAN_DE_SEPULVEDA))
                count >>= 1;
            g_cur_tribe_rec->calm[nat] += count;
            g_cur_settlement_rec->anger[nat] -= (int16_t)((count * 2) + count);
            g_cur_settlement_rec->anger[nat] = max(0, g_cur_settlement_rec->anger[nat]);
        }
        if (ia >= 0) {
            sub = strength << shift;
            g_cur_tribe_rec->calm[ia] -= sub;
            if (ia == nat)
                sub = sub >> 1;
            sub += pissed(g_cur_tribe, ia) / 5;
            g_cur_settlement_rec->anger[ia] += sub;
        }
        if (nat >= 0) {
            while ((int16_t)g_cur_tribe_rec->calm[nat] >= 8) {
                g_cur_tribe_rec->calm[nat] += -8;
                piss_off(g_cur_tribe, nat, -1, 3);
            }
        }
        if (ia >= 0) {
            while ((int16_t)g_cur_tribe_rec->calm[ia] <= -8) {
                g_cur_tribe_rec->calm[ia] += 8;
                piss_off(g_cur_tribe, ia, 1, 5);
            }
        }
    }
    for (ia = 0; ia < NATION_EUROPEAN_COUNT; ia++) {
        while ((int16_t)g_cur_tribe_rec->calm[ia] >= 8) {
            g_cur_tribe_rec->calm[ia] += -8;
            piss_off(g_cur_tribe, ia, -1, 0);
        }
    }
}

void indian_turn(int16_t tribe)
{
    int16_t drift;
    int16_t acted;
    int16_t il;
    int16_t debuga;
    int16_t joinsg;
    int16_t alarm;

    debuga = 0;
    random_activate(g_random_seed);
    g_game.turn_nation = tribe + 4;
    set_tribe(tribe);
    bottom_box(g_tribe_colour[tribe]);
    if (debuga)
        printf(LIT("Tribe: %d\n"), tribe);
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && !(g_cur_tribe_rec->flags & 0x20)) {
        alarm = pissed(tribe, g_game.player_nation);
        joinsg = alarm >= 25 && rand_range(1, 400) <= alarm ? 1 : 0;
        if (g_cur_tribe_rec->flags & 0x40)
            joinsg = 1;
        if (joinsg && rand_range(0, 10 - g_game.difficulty * 2) == 0) {
            popup_say(0, get_adjective(g_cur_tribe_nation));
            popup_say(1, get_name(g_cur_tribe_nation));
            show_text_dialog(LIT("INDIANGRUDGE"));
            piss_off(g_cur_tribe, g_game.player_nation, 100, 0);
            piss_off(g_cur_tribe, g_game.mother_country_idx, -100, 0);
            tribe_burn_missions(g_cur_tribe, g_game.player_nation);
            g_cur_tribe_rec->muskets =
                min((int16_t)g_tribe_settlement_count[g_cur_tribe], g_cur_tribe_rec->muskets);
            g_cur_tribe_rec->muskets = g_cur_tribe_rec->muskets << 2;
            g_cur_tribe_rec->horse_herds =
                min((int16_t)g_tribe_settlement_count[g_cur_tribe], g_cur_tribe_rec->horse_herds);
            g_cur_tribe_rec->horses = g_cur_tribe_rec->horse_herds * 25;
            g_cur_tribe_rec->flags |= 0x20;
        }
    }
    g_cur_tribe_rec->muskets = max(0, g_cur_tribe_rec->muskets);
    for (il = 0; g_game.settlement_count > il; il++) {
        if (g_settlements[il].owner == (uint8_t)g_game.turn_nation) {
            if (debuga)
                printf(LIT("Village %d\n"), il);
            indian_village(il);
            check_music();
        }
    }
    for (il = 0; il < 16; il++) {
        drift = g_cur_tribe_rec->goods_drift[il];
        if (drift > 0)
            g_cur_tribe_rec->goods_drift[il] = max(0, (int16_t)(drift - (g_cur_tribe_rec->level + 1)));
        else if (drift < 0)
            g_cur_tribe_rec->goods_drift[il] = min(0, (int16_t)((g_cur_tribe_rec->level + drift) + 1));
    }
    if (debuga)
        printf(LIT("Stats\n"));
    collect_indian_stats(tribe);
    check_music();
    if (g_cur_tribe_rec->horse_herds != 0) {
        g_cur_tribe_rec->horses += g_cur_tribe_rec->horse_herds;
        g_cur_tribe_rec->horses = min(g_cur_tribe_rec->horses, g_tribe_pop[tribe] * 2 + 50);
    }
    for (il = 0; g_game.unit_count > il; il++)
        if (unit_nation(il) == (uint8_t)g_game.turn_nation)
            g_units[il].counter = 0;
    do {
        check_music();
        for (acted = 0, il = 0; acted == 0 && g_game.unit_count > il; il++) {
            while (enemy_is_active(il)) {
                g_units[il].counter++;
                if (g_units[il].counter > 20) {
                    end_unit_turn(il);
                    g_units[il].counter = 0;
                    continue;
                }
                if (debuga)
                    printf(LIT("Unit %d (%d, %d)\n"), il, g_units[il].x, g_units[il].y);
                indian_unit(il);
                acted = 1;
            }
        }
    } while (acted != 0);
    if (debuga)
        printf(LIT("Finished\n"));
    set_tribe(tribe);
}

void indian_turns(void)
{
    port_checkpoint(1); /* where tests/oracle records the original (kind 1) */
    int16_t nj;
    int16_t xh;
    int16_t jg;
    int16_t yj;
    int16_t ringe;
    int16_t cx;
    int16_t cy;
    int16_t idx;
    int16_t natione;

    for (natione = 0; natione < 8; natione++)
        for (jg = 0; jg < 4; jg++)
            g_tribes[natione].mood[jg] = 0;
    for (idx = 0; idx < 8; idx++)
        if (!(g_tribes[idx].flags & 0x80))
            indian_turn(idx);
    for (idx = 0; g_game.colony_count > idx; idx++) {
        set_colony(idx);
        natione = g_cur_colony_rec->nation;
        cx = g_cur_colony_rec->x;
        cy = g_cur_colony_rec->y;
        nj = g_ring_tile_count[colony_map_status() - 1];
        for (ringe = 0; ringe < nj; ringe++) {
            xh = g_ring_dx[ringe] + cx;
            yj = g_ring_dy[ringe] + cy;
            if ((int16_t)g_cur_colony_rec->slots[ringe] < 0)
                continue;
            jg = owner_of(xh, yj);
            if (jg < 4)
                continue;
            if (jg == natione)
                continue;
            if (is_anything(xh, yj) >= 0)
                continue;
            owner_set(xh, yj, natione);
        }
    }
}

void tribe_mission(int16_t u, int16_t nation, int16_t named)
{
    DOS_LOCAL(char, msg, [0x28]);
    int16_t tribe;
    int16_t missions;
    int16_t alarm;
    int16_t se;
    int16_t coll;
    int16_t saved;
    int16_t mood;

    missions = 0;
    alarm = 0;
    tribe = g_cur_tribe;
    saved = g_cur_settlement;
    for (se = 0; se < g_game.settlement_count; se++) {
        set_village(se);
        if (g_cur_tribe != tribe)
            continue;
        if (((int16_t)g_cur_settlement_rec->mission & MISSION_NATION_MASK) == nation)
            missions++;
    }
    set_village(saved);
    if (has_father(nation, FATHER_JUAN_DE_SEPULVEDA))
        missions += missions;
    if (has_father(nation, FATHER_BARTOLOME_DE_LAS_CASAS))
        missions >>= 1;
    if (has_father(nation, FATHER_POCAHONTAS))
        missions >>= 1;
    if (nation == NATION_FRANCE)
        missions >>= 1;
    mood = piss_factor(pissed(g_cur_tribe, nation));
    switch (mood) {
    case 0:
        alarm = (missions << 3) - 25;
        break;
    case 1:
        alarm = (missions << 3) - 15;
        break;
    case 2:
        alarm = (missions << 3) - 10;
        break;
    case 3:
    default:
        alarm = (missions << 3) - 5;
        break;
    }
    if (g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL)
        alarm += (alarm > 0 ? 1 : alarm < 0 ? -1 : 0) << 3;
    strcpy(msg, LIT("MISSION0"));
    if (alarm >= -5)
        mood = max(1, mood);
    if (alarm > 0)
        mood = max(2, mood);
    if (alarm >= 10)
        mood = 3;
    msg[7] += (char)mood;
    coll = find_close_colony(g_cur_settlement_rec->x, g_cur_settlement_rec->y, nation, -1);
    popup_say(0, g_mission_word[nation]);
    if (coll >= 0)
        set_name_slot(1, g_colonies[coll].name);
    else
        popup_say(1, g_nation_name_word[nation]);
    popup_say(2, g_season_word[g_game.season]);
    g_text_args[0] = g_game.year;
    popup_say(3, get_adjective(named));
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        sound_play(SOUND_AMEN);
        popm(msg, DUDE_RELIGION);
    }
    g_cur_settlement_rec->mission = nation;
    if ((int16_t)g_units[u].spec == JOB_MISSIONARY || has_father(nation, FATHER_JEAN_DE_BREBEUF))
        g_cur_settlement_rec->mission |= MISSION_EXPERT;
    delete_unit(u);
    piss_off(g_cur_tribe, nation, alarm, 0);
}

void tribe_heresy(int16_t u, int16_t nat, int16_t tribe)
{
    int16_t capital;
    int16_t jesuitl;
    DOS_LOCAL(int16_t, count, );
    int16_t saved;
    int16_t vn;
    int16_t alarm_ah;
    int16_t ownerk;
    int16_t alarm_bi;
    int16_t mef;
    int16_t total_bd;
    int16_t ia;
    int16_t total_ag;
    int16_t jesj;
    int16_t side;
    int16_t jesuit_thered;

    mef = nat;
    ownerk = g_cur_settlement_rec->mission & MISSION_NATION_MASK;
    total_ag = total_bd = 0;
    alarm_bi = alarm_ah = 0;
    saved = g_cur_settlement;
    for (ia = 0; g_game.settlement_count > ia; ia++) {
        set_village(ia);
        if (g_cur_settlement_rec->owner != (uint8_t)tribe)
            continue;
        vn = 0;
        side = village_anger(ia, &count);
        if (side == ownerk)
            total_ag += count;
        else if (side == mef)
            total_bd += count;
        else
            vn += count;
        if ((int16_t)g_cur_settlement_rec->mission >= 0) {
            jesj = g_cur_settlement_rec->mission & MISSION_EXPERT;
            vn += g_cur_settlement_rec->size;
            if (jesj)
                vn = vn * 2;
            if (g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL)
                vn = vn * 2;
            if (nat == ownerk)
                total_bd += vn;
            else if (nat == mef)
                total_ag += vn;
            else {
                alarm_bi += vn;
                alarm_ah += vn;
            }
        }
    }
    set_village(saved);
    jesuitl = (int16_t)g_units[u].spec == JOB_COTTON_PLANTER;
    jesuit_thered = g_cur_settlement_rec->mission & MISSION_EXPERT;
    capital = g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL;
    total_ag += (int16_t)(pissed(g_cur_tribe, ownerk) << capital);
    total_bd += pissed(g_cur_tribe, mef) >> ((int16_t)(1 - capital));
    alarm_bi += (int16_t)(piss_factor(total_bd) + 1);
    alarm_ah += (int16_t)(piss_factor(total_ag) + 1);
    if (capital != 0) {
        total_ag += rand_range(1, 20);
        total_bd += rand_range(1, 20);
        alarm_ah = alarm_ah * 2;
        alarm_bi = alarm_bi * 2;
    }
    if (jesuitl != 0) {
        total_ag = total_ag * 2;
        alarm_ah = alarm_ah * 2;
    }
    if (jesuit_thered != 0) {
        total_bd = total_bd * 2;
        alarm_bi = alarm_bi * 2;
    }
    popup_say(0, get_adjective(mef));
    popup_say(1, get_adjective(ownerk));
    popup_say(2, get_adjective(g_cur_tribe_nation));
    if (rand_range(1, total_ag + total_bd) <= total_ag) {
        sound_play(SOUND_AMEN);
        popm(LIT("HERESY0"), DUDE_RELIGION);
        g_cur_settlement_rec->mission = mef;
        if (jesuitl != 0)
            g_cur_settlement_rec->mission |= MISSION_EXPERT;
        alarm_bi *= -1;
    } else {
        sound_play(SOUND_FIRE1);
        popm(LIT("HERESY1"), DUDE_RELIGION);
        alarm_ah *= -1;
    }
    delete_unit(u);
    piss_off(g_cur_tribe, ownerk, alarm_ah, 0);
    piss_off(g_cur_tribe, mef, alarm_bi, 0);
}

void indian_supply_and_demand(void)
{
    DOS_LOCAL(int16_t, cx, );
    int16_t drift;
    int16_t sugar;
    DOS_LOCAL(char, buf, [80]);
    DOS_LOCAL(int16_t, cy, );
    int16_t cold;
    int16_t settlements;
    int16_t cold_foresto;
    int16_t keep;
    int16_t sell0d;
    int16_t cotton;
    int16_t ore;
    int16_t buy0f;
    int16_t warm;
    int16_t food_yieldi;
    int16_t col;
    int16_t idx;
    int16_t i;
    int16_t deep;
    int16_t sea;
    DOS_LOCAL(int16_t, row, );
    int16_t tobacco;
    int16_t bonus;
    DOS_LOCAL(char, grid, [25]);
    DOS_LOCAL(int16_t, terrain, );
    int16_t band;
    int16_t hillsa;
    int16_t size2a;
    int16_t mountains;
    int16_t size1c;

    band = 0;
    mountains = 0;
    hillsa = 0;
    cold_foresto = 0;
    deep = 0;
    cold = 0;
    warm = 0;
    food_yieldi = 0;
    sugar = 0;
    sea = 0;
    cotton = 0;
    tobacco = 0;
    ore = 0;
    for (i = 0; i < 25; i++)
        grid[i] = 0;
    for (i = 0; i < g_game.colony_count; i++) {
        set_colony(i);
        for (row = 0; row < 5; row++) {
            for (col = 0; col < 5; col++) {
                cx = g_cur_settlement_rec->x + col - g_cur_colony_rec->x;
                cy = g_cur_settlement_rec->y + row - g_cur_colony_rec->y;
                if (on_map(cx - 2, cy - 2) && cx >= 0 && cx < 5 && cy >= 0 && cy < 5
                    && ((col == 2 && row == 2) || (int16_t)get_field(col, row) >= 0)) {
                    idx = (row * 5) + col;
                    grid[idx] = 1;
                }
            }
        }
    }
    for (row = g_cur_settlement_rec->y - 2; row <= g_cur_settlement_rec->y + 2; row++) {
        for (col = g_cur_settlement_rec->x - 2; col <= g_cur_settlement_rec->x + 2; col++) {
            if (on_map(col, row)) {
                cx = (col - g_cur_settlement_rec->x) + 2;
                cy = (row - g_cur_settlement_rec->y) + 2;
                idx = (cy * 5) + cx;
                if (grid[idx] == 0) {
                    terrain = terrain_at(col, row);
                    if (terrain == TERRAIN_MOUNTAINS)
                        mountains++;
                    if (terrain == TERRAIN_HILLS)
                        hillsa++;
                    if (terrain == TERRAIN_ARCTIC)
                        cold += 4;
                    if ((terrain >= TERRAIN_FOREST_FIRST && terrain < TERRAIN_FOREST_2_FIRST)
                        || (terrain >= TERRAIN_FOREST_2_FIRST && terrain < TERRAIN_ARCTIC)) {
                        food_yieldi = food_yieldi + 1;
                        if (terrain >= TERRAIN_FOREST_FIRST && terrain < TERRAIN_FOREST_2_FIRST)
                            band = terrain - 8;
                        if (terrain >= TERRAIN_FOREST_2_FIRST && terrain < TERRAIN_ARCTIC)
                            band = terrain - 16;
                        if (band >= 3) {
                            deep++;
                            warm++;
                            if (band == 5)
                                sugar += 2;
                            if (band == 4)
                                tobacco += 2;
                            if (band == 3)
                                cotton += 2;
                        } else {
                            cold_foresto++;
                            cold += 2;
                        }
                    } else if (terrain == TERRAIN_OCEAN || terrain == TERRAIN_SEA_LANE) {
                        sea = g_cur_tribe_rec->level + sea + 1;
                        while (sea >= 3) {
                            food_yieldi = food_yieldi + 2;
                            sea = sea + -3;
                        }
                    } else if (terrain < TERRAIN_FOREST_FIRST) {
                        if (terrain == TERRAIN_SAVANNAH)
                            sugar += 4;
                        if (terrain == TERRAIN_SWAMP)
                            sugar += 2;
                        if (terrain == TERRAIN_GRASSLAND)
                            tobacco += 4;
                        if (terrain == TERRAIN_MARSH)
                            tobacco += 2;
                        if (terrain == TERRAIN_PRAIRIE)
                            cotton += 4;
                        if (terrain == TERRAIN_TUNDRA)
                            ore += 2;
                        if (terrain == TERRAIN_PLAINS) {
                            cotton++;
                            food_yieldi += 2;
                        }
                        if (terrain > TERRAIN_DESERT) {
                            food_yieldi += 2;
                            if (terrain < TERRAIN_MARSH) {
                                food_yieldi++;
                                if (terrain & 4)
                                    warm += 2;
                                else
                                    cold += 2;
                            } else
                                ore++;
                        } else if (terrain == TERRAIN_DESERT)
                            warm += 4;
                        else if (terrain == TERRAIN_TUNDRA)
                            cold += 3;
                    }
                }
            }
        }
    }
    size1c = g_cur_settlement_rec->size + 1;
    size2a = size1c * size1c;
    for (i = 0; i < GOODS_COUNT; i++)
        g_native_sell[i] = g_native_buy[i] = 0;
    g_native_sell[GOODS_FOOD] +=
        (int16_t)((g_cur_tribe_rec->level + size1c) * food_yieldi) / (7 - g_cur_tribe_rec->level);
    g_native_buy[GOODS_FOOD] =
        ((int16_t)(size2a << 2)) >> (g_cur_tribe_rec->level > LEVEL_AGRARIAN ? (char)1 : (char)0);
    if (g_cur_tribe_rec->level >= LEVEL_AGRARIAN) {
        if (g_cur_tribe_rec->level >= LEVEL_ADVANCED) {
            settlements = max(1, g_tribe_settlement_count[g_cur_tribe]);
            g_native_sell[GOODS_SILVER] = g_cur_tribe_rec->silver_base / settlements;
            bonus = mountains << 2;
            if (g_cur_tribe_rec->level > LEVEL_ADVANCED)
                bonus = bonus * 2;
            g_native_sell[GOODS_SILVER] += bonus;
        }
        if (g_cur_tribe_rec->level >= LEVEL_AGRARIAN)
            g_native_sell[GOODS_ORE] += (int16_t)(((hillsa * 2) + mountains) + ore);
    }
    g_native_sell[GOODS_FURS] += ((int16_t)((cold_foresto * 2) + (deep >> 1))) / (g_cur_tribe_rec->level + 1);
    g_native_sell[GOODS_COATS] = (int16_t)((g_cur_tribe_rec->level + g_native_sell[GOODS_FURS]) * 2) / 4 * 2;
    g_native_sell[GOODS_COTTON] += cotton;
    g_native_sell[GOODS_TOBACCO] += tobacco;
    g_native_sell[GOODS_SUGAR] += sugar;
    g_native_buy[GOODS_CLOTH] = (g_cur_tribe_rec->level + size1c) * size1c + (warm >> 1) + cold;
    g_native_sell[GOODS_CLOTH] =
        (int16_t)((g_cur_tribe_rec->level + g_native_sell[GOODS_COTTON]) * 2) / 4 * 2;
    g_native_buy[GOODS_COTTON] = g_native_sell[GOODS_CLOTH] + warm;
    g_native_buy[GOODS_TOBACCO] = ((((5 - g_cur_tribe_rec->level) + 1) * size1c) + (cold * 2)) + 5;
    g_native_buy[GOODS_CIGARS] = ((size1c << 2) + ((5 - g_cur_tribe_rec->level) * 2)) + 4;
    g_native_buy[GOODS_COATS] = (cold << 3) + g_native_sell[GOODS_FURS];
    g_native_buy[GOODS_RUM] = (size1c << 2) + (g_cur_tribe_rec->level << 3) + (warm * 2);
    g_native_buy[GOODS_TRADE_GOODS] = (g_cur_tribe_rec->level + 2) * (size1c + 3) + 8;
    g_native_buy[GOODS_TOOLS] = (g_cur_tribe_rec->level * size1c) << ((cold >> 1) + 1);
    g_native_sell[GOODS_MUSKETS] = 0;
    g_native_buy[GOODS_MUSKETS] = (((5 - (int16_t)g_cur_tribe_rec->muskets) + 2) - g_cur_tribe_rec->level)
        << 2;
    g_native_sell[GOODS_HORSES] =
        g_cur_tribe_rec->horses / ((g_tribe_settlement_count[g_cur_tribe] >> 1) + 1);
    g_native_buy[GOODS_HORSES] = (((5 - (int16_t)g_cur_tribe_rec->horse_herds) + 4) - g_cur_tribe_rec->level)
        << 2;
    for (i = 0; i < GOODS_COUNT; i++)
        g_native_buy[i] = minimax(g_native_buy[i], 0, 50);
    if (g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL) {
        for (i = 0; i <= 7; i++)
            g_native_buy[i] = g_native_buy[i] * 2;
        for (i = 13; i <= 15; i++)
            g_native_buy[i] += g_native_buy[i] >> 1;
        for (i = 7; i < GOODS_COUNT; i++)
            g_native_sell[i] = g_native_sell[i] * 2;
    }
    for (i = 0; i < GOODS_COUNT; i++) {
        buy0f = g_native_sell[i];
        sell0d = g_native_buy[i];
        drift = g_cur_tribe_rec->goods_drift[i];
        if (drift > 0)
            g_native_buy[i] -= ((int16_t)(drift + 50)) / 100 * 2;
        else if (drift < 0)
            g_native_sell[i] += ((int16_t)(drift + 50)) / 100 * 2;
        if ((g_debug_flags & DBG_SUPPLY_AND_DEMAND_INDIANS)
            && (g_native_sell[i] != 0 || g_native_buy[i] != 0)) {
            sprintf(buf, LIT("%Fs %d %d\n"), strings(g_goods_name_word[i]), g_native_sell[i],
                    g_native_buy[i]);
            draw_string(buf, 1, (i * 8) + 8, 15);
        }
        keep = g_native_sell[i];
        g_native_sell[i] = g_native_sell[i] - (g_native_buy[i] >> 1);
        g_native_buy[i] = g_native_buy[i] - (keep >> 1);
        g_native_sell[i] = max(buy0f > 0, g_native_sell[i]);
        g_native_buy[i] = max(sell0d > 0, g_native_buy[i]);
    }
    if (g_debug_flags & DBG_SUPPLY_AND_DEMAND_INDIANS) {
        screen_update(0, 0, 0, 0, 320, 200);
        key_get();
    }
}

/* tribe_trade's frame, shared by its steps: who trades with the village (unit, nation, and
 * human: a human player, asked at each step), the cargo it sells (goods, from hold slote,
 * amount), the round of the haggling, and okb: whether the village then sells. The pointers
 * and references are tribe_trade's DOS_LOCALs, which stay in its frame. */
struct TribeTrade {
    char *buf, *buy_orderk, *msg, *order;
    int16_t &ib, &goods;
    int16_t *pick;
    int16_t unit = 0, nation = 0, tribe_nation = 0, human = 0;
    int16_t slote = 0, amount = 0, round = 0, okb = 0;
};

/* What the village pays and asks for each of the goods (indian_supply_and_demand): food is not
 * for sale, and is bought only when trade goods ask more than it did. order lists the goods by
 * their asking price; the village buys none of the three it asks most for, and of those, food
 * is listed as coats. */
static void village_prices(TribeTrade &t)
{
    int16_t tmp;

    for (t.ib = 0; t.ib < 16; t.ib++)
        t.order[t.ib] = t.buy_orderk[t.ib] = (uint8_t)t.ib;
    random_activate(g_random_seed);
    indian_supply_and_demand();
    tmp = g_native_sell[GOODS_FOOD];
    g_native_sell[GOODS_FOOD] = 0;
    if (g_native_sell[GOODS_TRADE_GOODS] < tmp)
        g_native_buy[GOODS_FOOD] = 0;
    sort_16x16(16, t.order, (uint16_t *)(g_native_sell));
    for (t.ib = 1; t.ib <= 3; t.ib++) {
        g_native_buy[t.order[16 - t.ib]] = 0;
        if (t.order[16 - t.ib] == 0)
            t.order[16 - t.ib] = 12;
    }
    village_note_prices(t.order); /* opencol: what the village sells, as choose_goods reads it */
}

/* The cargo the unit sells: from a hold the computer picks by chance, or the player in a popup
 * (false when the player sells nothing). */
static bool choose_cargo(TribeTrade &t)
{
    void *popup;
    int16_t answer;

    t.slote = 0;
    if (g_units[t.unit].cargo_count > 1) {
        if (t.human == 0)
            t.slote = rand_range(0, g_units[t.unit].cargo_count - 1);
        else {
            popup = text_dialog_plain(g_popup_game_txt, LIT("TRADEWHICH"), 0);
            if (popup == 0)
                return false;
            for (t.ib = 0; t.ib < g_units[t.unit].cargo_count; t.ib++) {
                t.goods = get_cargo(t.unit, t.ib);
                t.amount = get_cargo_amount(t.unit, t.ib);
                itoa(t.amount, t.buf, 10);
                space_string(t.buf);
                say_string(t.buf, g_goods_name_word[t.goods]);
                Popup_item((DosPopup *)(popup), t.buf, t.ib + 1);
            }
            Popup_item((DosPopup *)(popup), strings(g_misc_words[MISC_NOTHING]), 99);
            answer = DECIDE(Ask(Q_NATIVE_SELL_HOLD).nation(t.nation).party(t.tribe_nation).unit(t.unit),
                            Popup_exec((DosPopup *)(popup)));
            Popup_dtor(popup);
            if (answer == 0 || answer == 99)
                return false;
            t.slote = answer - 1;
        }
    }
    t.goods = get_cargo(t.unit, t.slote);
    t.amount = get_cargo_amount(t.unit, t.slote);
    return true;
}

/* The village will not take the player's cargo (true): goods it sold or bought last, or does
 * not buy (it names the three it wants most), or goods it refused in the last haggle. */
static bool refuse_cargo(TribeTrade &t)
{
    if (g_cur_settlement_rec->sold == t.goods || g_cur_settlement_rec->bought == t.goods
        || g_native_buy[t.goods] == 0) {
        popup_say(0, g_goods_name_word[t.goods]);
        if ((int16_t)g_cur_settlement_rec->sold >= 0)
            g_native_buy[g_cur_settlement_rec->sold] = 0;
        if ((int16_t)g_cur_settlement_rec->bought >= 0)
            g_native_buy[g_cur_settlement_rec->bought] = 0;
        sort_16x16(16, t.buy_orderk, (uint16_t *)(g_native_buy));
        popup_say(1, g_goods_name_word[t.buy_orderk[15]]);
        popup_say(2, g_goods_name_word[t.buy_orderk[14]]);
        popup_say(3, g_goods_name_word[t.buy_orderk[13]]);
        popi(LIT("BADCARGO"), g_cur_tribe);
        return true;
    }
    if (g_cur_settlement_rec->refused == t.goods) {
        popup_say(0, g_goods_name_word[t.goods]);
        popi(LIT("BADHAGGLE1"), g_cur_tribe);
        return true;
    }
    return false;
}

/* The haggle over the cargo. The village offers what it pays for the goods, times a margin (the
 * difficulty, a bonus: muskets and horses by how few the tribe has, trade goods less by chance,
 * tools and the goods past horses more; a roll of 1 to 5; less a discount by the tribe's
 * tension, none for muskets or horses, halved when it pays 20 or more), for the amount. The
 * player (the computer: 1, or 3 at a tension of 50 or more) sells (1), haggles (2: the offer
 * rises while the village's mood lasts, else it refuses the goods and sells nothing), or gives
 * the cargo (3, in the first round; later the village sells nothing). Selling or giving calms
 * the tribe and the village; muskets and horses arm the tribe. */
static void haggle_sale(TribeTrade &t, int16_t tension)
{
    int16_t half;
    int16_t bonus;
    int16_t answer;
    int16_t price;
    int16_t again;
    int16_t discount;
    int16_t bump;
    int16_t roll;
    int16_t mood;
    int16_t tier;
    int16_t limit;
    int16_t margin;

    roll = rand_range(1, 5);
    bonus = 6;
    if (t.goods > 8)
        bonus++;
    if (t.goods == GOODS_TRADE_GOODS)
        bonus -= rand_range(0, 7);
    if (t.goods == GOODS_MUSKETS)
        bonus += 12 - g_cur_tribe_rec->muskets;
    if (t.goods == GOODS_HORSES)
        bonus += 10 - g_cur_tribe_rec->horse_herds;
    if (t.goods == GOODS_TOOLS)
        bonus++;
    discount = piss_factor(tension) * 2;
    if (t.goods == GOODS_MUSKETS || t.goods == GOODS_HORSES)
        discount = 0;
    if (g_native_buy[t.goods] >= 20)
        discount = discount >> 1;
    margin = ((((4 - g_game.difficulty) + bonus) + roll) - discount) * 2;
    price = g_native_buy[t.goods] * margin;
    price = max(0, price);
    price += (int16_t)(roll * 5);
    price = (int16_t)((int32_t)price * t.amount / 100L);
    price = price / 2;
    price = max(1, price);
    tier = ((int16_t)((g_native_buy[t.goods] + 4) - discount)) / 10;
    tier = min(tier, 3);
    mood = ((int16_t)((g_native_buy[t.goods] + 4) - discount)) >> 2;
    mood += rand_range(0, 1);
    half = t.amount;
    limit = ((g_native_buy[t.goods] + 1) << 2) + price;
    popup_say(0, g_value_word[tier]);
    popup_say(1, g_goods_name_word[t.goods]);
    t.round = 0;
    strcpy(t.msg, LIT("TRADE0"));
    do {
        again = 0;
        g_text_args[0] = price;
        g_text_args[1] = limit;
        t.msg[5] = (char)(t.round + 48);
        if (t.human != 0)
            answer = DECIDE(Ask(Q_NATIVE_SELL_PRICE)
                                .nation(t.nation)
                                .party(t.tribe_nation)
                                .unit(t.unit)
                                .goods(t.goods)
                                .amount(price),
                            popi(t.msg, g_cur_tribe));
        else {
            answer = 1;
            if (tension >= 50)
                answer = 3;
        }
        switch (answer) {
        case 1:
            unload_cargo(t.unit, t.slote);
            g_nations[t.nation].gold += price;
            g_cur_tribe_rec->goods_drift[t.goods] += g_cargo_amount;
            g_cur_settlement_rec->refused = -1;
            if (mood > 0) {
                piss_off(g_cur_tribe, t.nation, -(mood * 2), 0);
                g_cur_settlement_rec->anger[t.nation] -= g_cargo_amount;
                g_cur_settlement_rec->anger[t.nation] = max(0, g_cur_settlement_rec->anger[t.nation]);
                if (g_cargo_amount == 100)
                    g_cur_settlement_rec->anger[t.nation] = 0;
            }
            if (t.unit != 15 && t.unit != 8)
                g_cur_settlement_rec->sold = (char)t.goods;
            else
                g_cur_settlement_rec->sold = -1;
            if (t.goods == GOODS_MUSKETS) {
                if (t.amount >= 25)
                    g_cur_tribe_rec->muskets++;
                if (t.amount >= 50)
                    g_cur_tribe_rec->muskets++;
            }
            if (t.goods == GOODS_HORSES) {
                g_cur_tribe_rec->horses += t.amount >> 2;
                if (t.amount >= 25)
                    g_cur_tribe_rec->horse_herds++;
                if (t.amount >= 50)
                    g_cur_tribe_rec->horse_herds++;
            }
            break;
        case 2:
            half = half >> 1;
            if (mood > 0 && rand_range(1, mood * 8) > g_game.difficulty) {
                mood--;
                bump = rand_range((g_native_buy[t.goods] >> 1) + 1, g_native_buy[t.goods] * 2 + 1);
                bump = (int16_t)(bump * t.amount) / 100;
                bump = max(1, bump);
                price += bump;
                if (price >= limit)
                    limit = price + 10;
                t.round = 1;
                again = 1;
            } else {
                g_cur_settlement_rec->refused = (char)t.goods;
                piss_off(g_cur_tribe, t.nation, (discount >> 1) + 1, 0);
                if ((get_treaty(t.nation, t.tribe_nation) & TREATY_PEACE) != 0)
                    popi(LIT("BADHAGGLE0"), g_cur_tribe);
                t.okb = 0;
            }
            break;
        case 3:
            if (t.round == 0) {
                unload_cargo(t.unit, t.slote);
                g_cur_settlement_rec->refused = -1;
                if (t.unit != 15 && t.unit != 8)
                    g_cur_settlement_rec->sold = (char)t.goods;
                else
                    g_cur_settlement_rec->sold = -1;
                if (mood >= 0) {
                    mood++;
                    piss_off(g_cur_tribe, t.nation, -(mood * 4), 0);
                    g_cur_settlement_rec->anger[t.nation] -= (int16_t)(g_cargo_amount * 2);
                    g_cur_settlement_rec->anger[t.nation] = max(0, g_cur_settlement_rec->anger[t.nation]);
                    if (g_cargo_amount == 100)
                        g_cur_settlement_rec->anger[t.nation] = 0;
                }
                if (t.goods == GOODS_MUSKETS)
                    g_cur_tribe_rec->muskets++;
                if (t.goods == GOODS_HORSES) {
                    g_cur_tribe_rec->horses += g_cargo_amount >> 2;
                    g_cur_tribe_rec->horse_herds++;
                }
            } else
                t.okb = 0;
            break;
        default:
            t.okb = 0;
            break;
        }
    } while (again != 0);
}

/* The goods the village sells: the three it asks most for, not muskets, food, tools or trade
 * goods, after it names the three it wants most (to the player, unless it is offered one of
 * the two first). The player chooses one, the computer the one its nation values most; none
 * from a village that refused the player's haggling, or when no cargo was sold. Returns its
 * place in order, or -1 for none. */
static int16_t choose_goods(TribeTrade &t)
{
    int16_t nd;
    int16_t good;
    int16_t answer;
    int16_t best;
    int16_t tier;

    if ((int16_t)g_cur_settlement_rec->sold >= 0)
        g_native_buy[g_cur_settlement_rec->sold] = 0;
    if ((int16_t)g_cur_settlement_rec->bought >= 0)
        g_native_buy[g_cur_settlement_rec->bought] = 0;
    sort_16x16(16, t.buy_orderk, (uint16_t *)(g_native_buy));
    if (t.goods != t.buy_orderk[15] && t.goods != t.buy_orderk[14]) {
        popup_say(0, g_goods_name_word[t.buy_orderk[15]]);
        popup_say(1, g_goods_name_word[t.buy_orderk[14]]);
        popup_say(2, g_goods_name_word[t.buy_orderk[13]]);
        if (t.human != 0) {
            popi(LIT("BRING"), g_cur_tribe);
            village_note_wants(nation_num(t.nation), goods_num(t.buy_orderk[15]), goods_num(t.buy_orderk[14]),
                               goods_num(t.buy_orderk[13])); /* opencol */
        }
    }
    if (t.human != 0 && (int16_t)g_cur_settlement_rec->refused == -2) {
        popi(LIT("BADHAGGLE3"), g_cur_tribe);
        return -1;
    }
    if (t.goods < 0) {
        if (t.human != 0)
            popi(LIT("DEFICIT"), g_cur_tribe);
        return -1;
    }
    nd = 0;
    for (t.ib = 0; nd < 3 && t.ib < 16; t.ib++) {
        t.goods = t.order[16 - ((int16_t)(t.ib + 1))];
        if (t.goods == GOODS_MUSKETS)
            continue;
        if (t.goods == GOODS_FOOD)
            continue;
        if (t.goods == GOODS_TOOLS)
            continue;
        if (t.goods == GOODS_TRADE_GOODS)
            continue;
        popup_say(nd, g_goods_name_word[t.goods]);
        t.pick[nd] = 16 - (t.ib + 1);
        nd++;
    }
    if (t.human != 0) {
        answer = DECIDE(Ask(Q_NATIVE_BUY_GOODS).nation(t.nation).party(t.tribe_nation).unit(t.unit),
                        popi(LIT("BUYWHICH"), g_cur_tribe));
        village_note_sells(nation_num(t.nation)); /* opencol: as told */
    } else {
        answer = 1;
        best = -9999;
        for (t.ib = 0; t.ib < 3; t.ib++) {
            /* shipped: order[0x10 - ib], one past order on the first pass -- in the original's
             * frame (order at BP-96h) the byte there is round's low byte (BP-86h) */
            good = t.ib == 0 ? (char)t.round : t.order[16 - t.ib];
            tier = g_goods_value[t.nation][good];
            if (tier > best) {
                best = tier;
                answer = t.ib + 1;
            }
        }
    }
    if (answer < 1 || answer > 3)
        return -1;
    return t.pick[answer - 1];
}

/* The haggle over the goods the village sells (sele, their place in order): 200, more for the
 * goods past horses by the tribe's level and from silver on by their value to the nation, plus
 * a roll up to as much again, less what the village asks for them, plus four times the tribe's
 * tension, for the amount (a quarter by ship), plus the difficulty and a roll, at least 50. The
 * player (the computer: 1) buys (1, when the nation has the gold, else the tribe is angered),
 * haggles (2: the price falls by a quarter by chance, again at peace; else the tribe is angered
 * and at peace refuses to haggle again), or declines (3). */
static void haggle_purchase(TribeTrade &t, int16_t sele)
{
    int16_t step;
    int16_t answer;
    int16_t price;
    int16_t again;
    int16_t roll;
    int16_t mood;
    int16_t limit;
    int16_t margin;

    t.goods = t.order[sele];
    if (unit_is_ship(t.unit))
        g_cargo_amount = g_cargo_amount >> 2;
    price = 200;
    if (t.goods >= 8)
        price += (4 - g_cur_tribe_rec->level) * 50;
    if (t.goods >= 7)
        price += (int16_t)(g_goods_value[t.nation][t.goods] * (g_game.difficulty * 2 + 15));
    price += rand_range(0, price);
    price -= (int16_t)(g_native_sell[sele] * 4);
    price += (int16_t)(pissed(g_cur_tribe, t.nation) * 4);
    price = (int16_t)((int32_t)g_cargo_amount * price / 100L);
    roll = rand_range(0, 2);
    price += (int16_t)((g_game.difficulty + roll) * 10);
    price = max(50, price);
    popup_say(0, g_goods_name_word[t.goods]);
    g_text_args[2] = g_cargo_amount;
    set_text_arg_l(3, g_nations[t.nation].gold);
    popup_say(1, unit_is_ship(t.unit) ? g_misc_words[MISC_HOLDS] : g_misc_words[MISC_WAGONS]);
    strcpy(t.msg, LIT("BUY0"));
    t.round = 0;
    do {
        again = 0;
        limit = max(10, price >> 1);
        step = max(1, price >> 2);
        g_text_args[0] = price;
        g_text_args[1] = limit;
        t.msg[3] = (char)(t.round + 48);
        answer = 1;
        if (t.human != 0)
            answer = DECIDE(Ask(Q_NATIVE_BUY_PRICE)
                                .nation(t.nation)
                                .party(t.tribe_nation)
                                .unit(t.unit)
                                .goods(t.goods)
                                .amount(price),
                            popi(t.msg, g_cur_tribe));
        switch (answer) {
        case 1:
            if (price <= g_nations[t.nation].gold) {
                g_nations[t.nation].gold -= price;
                g_cur_settlement_rec->bought = (char)t.goods;
                if (t.goods == GOODS_RUM)
                    g_cur_settlement_rec->bought = -1;
                g_cur_tribe_rec->goods_drift[t.goods] -= g_cargo_amount;
                stow_cargo(t.unit, t.goods, g_cargo_amount);
                mood = rand_range(0, price / 25 + 1);
                piss_off(g_cur_tribe, t.nation, -mood, 0);
            } else {
                g_text_args[0] = g_nations[t.nation].gold;
                if (t.human != 0)
                    popi(LIT("NOTENOUGH"), g_cur_tribe);
                piss_off(g_cur_tribe, t.nation, 1, 0);
            }
            break;
        case 2:
            margin = g_native_sell[sele] / 25 + 8;
            roll = rand_range(0, margin);
            if (price > 10 && g_game.difficulty + 1 < roll) {
                price = price - step;
                price = max(10, price);
                if (rand_range(1, 8 - g_game.difficulty) == 1)
                    piss_off(g_cur_tribe, t.nation, 1, 0);
                if ((get_treaty(t.nation, t.tribe_nation) & TREATY_PEACE) != 0) {
                    t.round = 1;
                    again = 1;
                }
            } else {
                piss_off(g_cur_tribe, t.nation, 2, 0);
                if ((get_treaty(t.nation, t.tribe_nation) & TREATY_PEACE) != 0) {
                    g_cur_settlement_rec->refused = -2;
                    popi(LIT("BADHAGGLE2"), g_cur_tribe);
                }
            }
            break;
        case 3:
            break;
        }
    } while (again != 0);
}

/* tribe_trade's deal, the prices set: the unit sells the cargo chosen (goods), then buys while it
 * has room; it stops where the seller or the buyer declines. */
static void tribe_trade_deal(TribeTrade &t, int16_t unit, int16_t nation, int16_t &goods)
{
    int16_t tension;
    int16_t sele;

    if (g_units[unit].cargo_count != 0 && !choose_cargo(t))
        return;
    tension = pissed(g_cur_tribe, nation);
    if (goods >= 0) {
        if (t.human != 0 && refuse_cargo(t))
            return;
        haggle_sale(t, tension);
    }
    if (unit_type_of(unit).holds - g_units[unit].cargo_count < 1)
        t.okb = 0;
    if (t.okb != 0) {
        sele = choose_goods(t);
        if (sele < 0)
            return;
        haggle_purchase(t, sele);
    }
}

/* A unit trades with the current village: the village sets its prices, the unit sells its
 * cargo, then buys the village's goods while it has room, haggling over both; a human player is
 * asked, the computer decides. With no nation (-1) the village only sets its prices. */
void tribe_trade(int16_t unit, int16_t settlement, int16_t nation, int16_t tribe_nation)
{
    DOS_LOCAL(char, buf, [0x50]);
    DOS_LOCAL(char, buy_orderk, [16]);
    DOS_LOCAL(char, msg, [0x28]);
    DOS_LOCAL(char, order, [16]);
    DOS_LOCAL(int16_t, ib, );
    DOS_LOCAL(int16_t, goods, );
    DOS_LOCAL(int16_t, pick, [3]);
    TribeTrade t = {buf, buy_orderk, msg, order, ib, goods, pick};

    t.unit = unit;
    t.nation = nation;
    t.tribe_nation = tribe_nation;
    goods = -1;
    t.okb = 1;
    t.human = (nation < 0) ? 0 : (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation));
    if (t.human != 0 && rand_range(0, 3) == 0) {
        set_mood(MOOD_NATIVES);
        if (g_cur_tribe == TRIBE_INCAS)
            set_mood(MOOD_PIZARRO_AT_CUZCO);
        if (g_cur_tribe == TRIBE_AZTECS)
            set_mood(MOOD_TENOCHTITLAN);
    }
    if (!unit_is_ship(unit))
        g_units[unit].hold.w.trade_loaded = 0;
    village_prices(t);
    if (nation < 0)
        return;
    tribe_trade_deal(t, unit, nation, goods);
    g_cur_settlement_rec->anger[nation] = max(0, g_cur_settlement_rec->anger[nation]);
}

int16_t tribe_hostile(int16_t unit, int16_t settlement, int16_t nation, int16_t tribe)
{
    int16_t ret;
    int16_t threshold;
    int16_t roll;

    ret = 0;
    threshold = pissed(g_cur_tribe, nation);
    roll = rand_range(0, 500);
    popup_say(0, get_adjective(tribe));
    if (roll <= threshold) {
        popm(LIT("KILLWAGONS"), DUDE_SCOUT);
        delete_unit(unit);
        ret = 1;
    } else if ((int16_t)(threshold * 2) >= roll) {
        popi(LIT("MADATWAGONS"), g_cur_tribe);
    } else {
        popi(LIT("GRUDGEWAGONS"), g_cur_tribe);
        tribe_trade(unit, settlement, nation, tribe);
    }
    return ret;
}

int16_t tribe_live(int16_t u, int16_t nation, int16_t tribe_nation, int16_t just_skill)
{
    DOS_LOCAL(char, answer, [10]);
    int16_t show;
    int32_t seed;
    int16_t pick;
    DOS_LOCAL(int16_t, prof, );
    int16_t weight;
    int16_t sea;
    int16_t j;
    int16_t sx;
    int16_t sy;
    int16_t m;
    int16_t skill;
    DOS_LOCAL(char, whole, [20]);

    show = nation < NATION_EUROPEAN_COUNT && nation_is_human(nation) ? 1 : 0;
    if (show && rand_range(0, 3) == 0) {
        set_mood(MOOD_NATIVES);
        if (g_cur_tribe == TRIBE_INCAS)
            set_mood(MOOD_PIZARRO_AT_CUZCO);
        if (g_cur_tribe == TRIBE_AZTECS)
            set_mood(MOOD_TENOCHTITLAN);
    }
    indian_supply_and_demand();
    random_activate(g_event_seed);
    seed = g_cur_settlement_rec->x + ((int32_t)g_cur_settlement_rec->y << 8) + g_seed_base;
    random_reseed(seed);
    g_native_sell[JOB_FISHERMAN] = 0;
    if (g_cur_tribe_rec->level < LEVEL_AGRARIAN) {
        g_native_sell[JOB_FUR_TRADER] = 0;
        g_native_sell[JOB_ORE_MINER] = 0;
        g_native_sell[JOB_FARMER] = g_native_sell[JOB_FARMER] >> 1;
    }
    if (g_cur_tribe_rec->level < LEVEL_ADVANCED) {
        g_native_sell[JOB_WEAVER] = 0;
        g_native_sell[JOB_TOBACCONIST] = 0;
        g_native_sell[JOB_SILVER_MINER] = 0;
        g_native_sell[JOB_FARMER] -= g_native_sell[JOB_FARMER] >> 2;
    }
    if (g_cur_tribe_rec->level < LEVEL_CIVILIZED)
        g_native_sell[JOB_DISTILLER] = 0;
    if (g_cur_tribe_rec->level == LEVEL_CIVILIZED)
        g_native_sell[JOB_SILVER_MINER] += g_native_sell[JOB_SILVER_MINER] >> 1;
    weight = 0;
    for (m = 0; m < 16; m++)
        weight += g_native_sell[m];
    pick = rand_range(1, weight);
    skill = -1;
    do {
        skill++;
        pick -= g_native_sell[skill];
    } while (pick > 0);
    if (skill == JOB_FUR_TRAPPER && (g_cur_settlement_rec->x + g_cur_settlement_rec->y) % 3 == 0)
        skill = JOB_SCOUT;
    if (skill == JOB_FARMER) {
        sea = 0;
        for (j = 0; j < 20; j++) {
            sx = g_cur_settlement_rec->x + g_ring_dx[j];
            sy = g_cur_settlement_rec->y + g_ring_dy[j];
            if (terrain_is_ocean(sx, sy))
                sea++;
        }
        if (rand_range(1, 20) < sea)
            skill = JOB_FISHERMAN;
    }
    random_activate(g_random_seed);
    if (just_skill != 0)
        return skill;
    prof = g_units[u].spec;
    popup_say(0, get_name(tribe_nation));
    popup_say(1, g_spec_recs[skill].name);
    if (piss_factor(pissed(g_cur_tribe, nation)) > 1) {
        strcpy(answer, LIT("MAD"));
        piss_off(g_cur_tribe, nation, 3, 0);
        if (TREATY_AT_WAR(get_treaty(nation, tribe_nation)))
            return skill;
    } else if (prof == JOB_CRIMINAL) {
        strcpy(answer, LIT("CRIMINAL"));
    } else if (prof == JOB_CONVERT) {
        show_text_dialog(LIT("TEACHCONVERT"));
        return skill;
    } else if (prof != JOB_COLONIST_ALT && prof != JOB_INDENTURED_SERVANT) {
        popup_say(1, g_spec_recs[prof].name);
        strcpy(answer, LIT("MASTER"));
    } else if ((g_cur_settlement_rec->flags & SETTLEMENT_TAUGHT)
               && !(g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL)) {
        strcpy(answer, LIT("ALREADY"));
    } else {
        random_activate(g_random_seed);
        if (piss_factor(pissed(g_cur_tribe, nation)) > 0
            && rand_range(1, 1000) < (int16_t)((g_game.difficulty * 200) + 100)) {
            strcpy(answer, LIT("SLOW"));
        } else if (show
                   && DECIDE(Ask(Q_LEARN_SKILL).nation(nation).party(tribe_nation).unit(u),
                             popi(LIT("LEARNSTAY"), g_cur_tribe))
                       != 1) {
            village_note_skill(nation_num(nation), job_num(skill)); /* opencol: as told */
            strcpy(answer, LIT("LATER"));
        } else {
            if (show)
                village_note_skill(nation_num(nation), job_num(skill)); /* opencol: as told */
            strcpy(answer, LIT("DONE"));
            g_units[u].spec = skill;
            g_cur_settlement_rec->flags |= SETTLEMENT_TAUGHT;
        }
    }
    /* the village's answer */
    strcpy(whole, LIT("LEARN"));
    strcat(whole, answer);
    if (show)
        popi(whole, g_cur_tribe);
    return skill;
}

/* The chief is not impressed by the visit: returns 0, the unit unharmed. */
static int16_t camp_bored(int16_t nation)
{
    popup_say(1, get_adjective(nation));
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation))
        popi(LIT("CHIEFBORED"), g_cur_tribe);
    return 0;
}

/* The chief has the unit killed, unless Coronado is in the congress (he is then only bored):
 * returns 1 when the unit is gone. */
static int16_t camp_kill(int16_t u, int16_t nation, int16_t named)
{
    if (has_father(nation, FATHER_FRANCISCO_DE_CORONADO))
        return camp_bored(nation);
    popup_say(0, get_adjective(named));
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        sound_play(SOUND_ARROW);
        popi(LIT("CHIEFKILL"), g_cur_tribe);
    }
    delete_unit(u);
    return 1;
}

int16_t tribe_camp(int16_t u, int16_t nation, int16_t named)
{
    int16_t tmp;
    DOS_LOCAL(uint8_t, idx, [16]);
    int16_t gold;
    int16_t talent;
    int16_t i;
    int16_t gone;
    DOS_LOCAL(int16_t, alarm, );
    int16_t roll;
    int32_t clock;
    int16_t scout;

    gone = 0;
    scout = (int16_t)g_units[u].spec == JOB_SCOUT ? 1 : 0;
    alarm = pissed(g_cur_tribe, nation);
    if (alarm >= 75)
        return camp_kill(u, nation, named);
    tmp = (scout * 40) + 100;
    roll = rand_range(0, tmp);
    if (alarm >= 25 && alarm >> 2 >= roll)
        return camp_kill(u, nation, named);
    if (g_cur_tribe == NATION_ARAWAKS - NATION_INCAS) {
        tmp = (8 - g_game.difficulty) << scout;
        if (rand_range(0, tmp) == 0)
            return camp_kill(u, nation, named);
    }
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        talent = tribe_live(u, nation, named, 1);
        tribe_trade(u, g_cur_settlement, -1, named);
        for (i = 0; i < 16; i++)
            idx[i] = i;
        if ((int16_t)g_cur_settlement_rec->sold >= 0)
            g_native_buy[(int16_t)g_cur_settlement_rec->sold] = 0;
        if ((int16_t)g_cur_settlement_rec->bought >= 0)
            g_native_buy[(int16_t)g_cur_settlement_rec->bought] = 0;
        sort_16x16(16, (char *)(idx), (uint16_t *)(g_native_buy));
        popup_say(0, g_spec_recs[talent].expert);
        popup_say(1, g_goods_name_word[idx[15]]);
        popup_say(2, g_goods_name_word[idx[14]]);
        popup_say(3, g_goods_name_word[idx[13]]);
        popi(LIT("CHIEFHOWDY"), g_cur_tribe);
        village_note_chief(nation_num(nation), job_num(talent), goods_num(idx[15]), goods_num(idx[14]),
                           goods_num(idx[13])); /* opencol: as told */
    }
    popup_say(0, get_adjective(named));
    if (roll <= alarm || (g_cur_settlement_rec->flags & SETTLEMENT_CHIEF_SPOKE))
        return camp_bored(nation);
    g_cur_settlement_rec->flags |= SETTLEMENT_CHIEF_SPOKE;
    tmp = rand_range(1, 3);
    switch (tmp) {
    case 1:
        if (scout == 0) {
            popup_say(1, g_level[g_cur_tribe_rec->level].settlement);
            g_units[u].spec = JOB_SCOUT;
            if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
                popi(LIT("CHIEFGUIDES"), g_cur_tribe);
                DrawMap(1);
                popm(LIT("WELLSEASONED"), DUDE_SCOUT);
            }
            return gone;
        }
        [[fallthrough]]; /* the original's: a scout hears case 2 */
    case 2:
        if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
            set_center(g_units[u].x, g_units[u].y, 0);
            popi(LIT("CHIEFAREA"), g_cur_tribe);
        }
        explore_area(u, 6);
        if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
            DrawMap(0);
            show_map_dissolve();
            clock = get_ticks();
            while (get_ticks() < clock + 60)
                ;
        }
        return gone;
    case 3:
        popup_say(1, get_adjective(nation));
        tmp = 10 - g_game.difficulty;
        gold = (rand_range(1, tmp) + rand_range(1, tmp)) + rand_range(1, tmp);
        gold = (gold * 4) * rand_range(1, 6);
        gold = (g_cur_tribe_rec->level + 1) * gold;
        set_text_arg_l(0, (int32_t)gold);
        if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation))
            popi(LIT("CHIEFGIFT"), g_cur_tribe);
        g_nations[nation].gold += gold;
        return gone;
    default:
        return camp_bored(nation);
    }
}

void tribe_extortion(int16_t u, int16_t nat, int16_t named)
{
    int16_t region;
    int16_t amount;
    int16_t cap;
    DOS_LOCAL(uint8_t, idx, [16]);
    int16_t threat;
    int16_t x;
    int16_t y;
    int16_t i;
    DOS_LOCAL(int16_t, resist, );
    int16_t goods;
    int16_t anger;
    int16_t fear;
    int16_t col;
    DOS_LOCAL(int16_t, mood, );

    x = g_units[u].x;
    y = g_units[u].y;
    region = land_region_at(x, y);
    mood = pissed(g_cur_tribe, nat);
    threat = (g_military_power[nat] >> 1) + g_nation_region_strength[nat][region];
    if (nat == NATION_SPAIN)
        threat += threat >> 1;
    if (has_father(nat, FATHER_HERNAN_CORTES))
        threat += threat >> 1;
    resist = g_tribe_region[g_cur_tribe][region] + (g_tribe_strength[g_cur_tribe] >> 1);
    resist = (resist * 2) + (mood >> 1);
    if (nat < NATION_EUROPEAN_COUNT && nation_is_human(nat))
        anger = g_game.difficulty + 1;
    else
        anger = 1;
    {
        /* the original draws for threat, then for resist (read from the shipped code); C++ leaves
         * the order of a comparison's operands open, so it is written out */
        int16_t t_roll = rand_range(0, threat);
        int16_t r_roll = rand_range(0, resist);
        fear = t_roll > r_roll;
    }
    col = find_close_colony(x, y, nat, region);
    if (col < 0)
        fear = 0;
    if ((fear == 0 && resist >= threat) || mood >= 75) {
        if (nat < NATION_EUROPEAN_COUNT && nation_is_human(nat)) {
            popup_say(0, get_adjective(named));
            popi(LIT("EXTORTLAUGH"), g_cur_tribe);
        }
    } else if (fear == 0 && mood >= 50) {
        if (nat < NATION_EUROPEAN_COUNT && nation_is_human(nat)) {
            popup_say(0, g_difficulty_words[g_game.difficulty]);
            set_name_slot(1, g_nation_text[nat].leader);
            popup_say(2, get_name(named));
            popi(LIT("EXTORTNO"), g_cur_tribe);
        }
    } else if ((g_cur_settlement_rec->flags & SETTLEMENT_EXTORTED) || fear == 0) {
        if (nat < NATION_EUROPEAN_COUNT && nation_is_human(nat)) {
            popup_say(0, g_difficulty_words[g_game.difficulty]);
            popup_say(1, get_name(named));
            popi(LIT("EXTORTPOOR"), g_cur_tribe);
        }
        anger = 0;
    } else {
        anger = anger * 2;
        g_cur_settlement_rec->flags |= SETTLEMENT_EXTORTED;
        indian_supply_and_demand();
        for (i = 0; i < 16; i++)
            idx[i] = i;
        sort_16x16(16, (char *)(idx), (uint16_t *)(g_native_sell));
        set_colony(col);
        cap = get_warehouse();
        goods = idx[15];
        amount = g_native_sell[GOODS_MUSKETS] * 3 + 10;
        amount = min(amount, 100);
        amount = min(amount, (int16_t)(cap - g_cur_colony_rec->stock[goods]));
        amount = max(amount, 10);
        popup_say(0, g_difficulty_words[g_game.difficulty]);
        popup_say(1, get_name(named));
        set_text_arg_l(0, (int32_t)amount);
        popup_say(2, g_goods_name_word[goods]);
        set_name_slot(3, g_cur_colony_rec->name);
        if (nat < NATION_EUROPEAN_COUNT && nation_is_human(nat))
            popi(LIT("EXTORTSTUFF"), g_cur_tribe);
        g_cur_colony_rec->stock[goods] += amount;
    }
    piss_off(g_cur_tribe, nat, anger, 0);
}

void tribe_incite(int16_t u, int16_t nation, int16_t tribe_nation)
{
    void *popup;
    int16_t agree;
    int16_t saved;
    int32_t discount;
    int32_t cost;
    int16_t j;
    int16_t foe;

    cost = ((int16_t)(pissed(g_cur_tribe, nation) + 75))
        * ((int32_t)((int16_t)(g_tribe_settlement_count[g_cur_tribe] << 3))
           + (int16_t)(((int16_t)((g_tribe_strength[g_cur_tribe] >> 3)
                                  - g_tribe_settlement_count[g_cur_tribe]))
                       * 2)
           + g_cur_tribe_rec->muskets * 2 + g_cur_tribe_rec->horse_herds * 2);
    if (nation == NATION_FRANCE)
        cost = cost * 2 / 3;
    saved = g_cur_settlement;
    for (j = 0; j < g_game.settlement_count; j++) {
        set_village(j);
        if (g_cur_settlement_rec->owner != (uint8_t)tribe_nation)
            continue;
        if (((int16_t)g_cur_settlement_rec->mission & MISSION_NATION_MASK) == nation) {
            if (g_cur_settlement_rec->mission & MISSION_EXPERT)
                discount = 1000L;
            else
                discount = 250L;
            if (g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL)
                discount = discount << 1;
            cost -= discount;
        }
    }
    set_village(saved);
    if ((int16_t)g_units[u].spec == JOB_MISSIONARY)
        cost -= 1500L;
    if (g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL)
        cost -= 500L;
    cost = max(500L, cost);
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
            foe = g_game.mother_country_idx;
        } else {
            g_popup_tribe = g_cur_tribe;
            popup_say(0, get_adjective(tribe_nation));
            popup = text_dialog_plain(g_popup_game_txt, LIT("INDIANWARPATH"), 0);
            if (popup == 0)
                return;
            for (foe = 0; foe < 4; foe++) {
                if (foe == nation)
                    continue;
                if (g_game.mother_country_idx == foe)
                    continue;
                Popup_item((DosPopup *)(popup), strings(get_name(foe)), foe + 1);
            }
            foe = DECIDE(Ask(Q_INCITE_TARGET).nation(nation).party(tribe_nation).unit(u),
                         Popup_exec((DosPopup *)(popup)));
            foe = max(1, foe);
            foe--;
        }
        if (!(get_treaty(tribe_nation, foe) & TREATY_CONTACT)) {
            popup_say(0, get_name(foe));
            popi(LIT("NOCONTACT"), g_cur_tribe);
            return;
        }
        popup_say(0, get_name(foe));
        set_text_arg_l(0, cost);
        agree = DECIDE(Ask(Q_INCITE_PRICE).nation(nation).party(tribe_nation).unit(u).amount(cost),
                       popi(LIT("INDIANWARPATH2"), g_cur_tribe));
        if (agree != 1)
            return;
        if (g_nations[nation].gold < cost) {
            popi(LIT("UNFORTUNATE"), g_cur_tribe);
            return;
        }
        if (pissed(g_cur_tribe, foe) >= TRIBE_ATTITUDE_WAR) {
            popup_say(0, get_name(foe));
            popi(LIT("ALREADYSMITE"), g_cur_tribe);
            return;
        }
    } else {
        foe = g_game.player_nation;
        if (!(get_treaty(tribe_nation, foe) & TREATY_CONTACT))
            return;
        if (pissed(g_cur_tribe, foe) >= TRIBE_ATTITUDE_WAR)
            return;
        if (g_nations[nation].gold < cost)
            return;
    }
    popup_say(0, get_adjective(tribe_nation));
    popup_say(1, get_adjective(nation));
    popup_say(2, get_name(tribe_nation));
    popup_say(3, get_adjective(foe));
    popm(LIT("INDIANWARFARE"), DUDE_MILITARY);
    piss_off(g_cur_tribe, foe, 100, 0);
    g_nations[nation].gold -= cost;
}

/* tribe_village's action, chosen by the player or the computer: returns the result, 2 when the
 * unit's visit ends in its loss or a mission, 0 for an attack. */
static int16_t village_act(int16_t choice, int16_t unit, int16_t village, int16_t nation,
                           int16_t tribe_nation, int16_t result)
{
    switch (choice) {
    case VILLAGE_ACTION_TRADE:
        tribe_trade(unit, village, nation, tribe_nation);
        break;
    case VILLAGE_ACTION_ENTER_HOSTILE:
        if (tribe_hostile(unit, village, nation, tribe_nation) != 0)
            result = 2;
        break;
    case VILLAGE_ACTION_ESTABLISH_MISSION:
        result = 2;
        tribe_mission(unit, nation, tribe_nation);
        break;
    case VILLAGE_ACTION_DENOUNCE_HERESY:
        tribe_heresy(unit, nation, tribe_nation);
        break;
    case VILLAGE_ACTION_INCITE:
        tribe_incite(unit, nation, tribe_nation);
        break;
    case VILLAGE_ACTION_SPEAK_WITH_CHIEF:
        if (tribe_camp(unit, nation, tribe_nation) != 0)
            result = 2;
        break;
    case VILLAGE_ACTION_LIVE_AMONG_NATIVES:
        tribe_live(unit, nation, tribe_nation, 0);
        break;
    case VILLAGE_ACTION_DEMAND_TRIBUTE:
        tribe_extortion(unit, nation, tribe_nation);
        break;
    case VILLAGE_ACTION_ATTACK:
        treaty_on(nation, tribe_nation, 4);
        result = 0;
        break;
    default:
        break;
    }
    return result;
}

/* tribe_village's end on every path: the map is redrawn, and a unit that is still there and did
 * not act ends its turn. */
static int16_t village_done(int16_t unit, int16_t saved_unitsn, int16_t result)
{
    DrawMap(1);
    if (g_game.unit_count != saved_unitsn)
        return 2;
    if (result == 1)
        end_unit_turn(unit);
    return result;
}

int16_t tribe_village(int16_t unit, int16_t x, int16_t y)
{
    int16_t tribe_nation;
    DOS_LOCAL(char, msg, [0x50]);
    int16_t choice;
    int16_t saved_unitsn;
    int16_t result;
    void *popup;
    int16_t offeredk;
    int16_t tribe_indexk;
    int16_t village;
    int16_t mood;
    int16_t nation;
    DOS_LOCAL(char, line, [0x50]);
    DOS_LOCAL(int16_t, attitude, );

    action_cursor_seen_village(unit_num(unit)); /* OpenCol: OPENCOL_CURSOR_SELFTEST only */
    result = 1;
    offeredk = 0;
    popup = 0;
    saved_unitsn = g_game.unit_count;
    village = find_village(x, y);
    set_village(village);
    nation = unit_nation(unit);
    tribe_nation = g_cur_settlement_rec->owner;
    tribe_indexk = tribe_nation - 4;
    attitude = pissed(tribe_indexk, nation);
    mood = g_cur_settlement_rec->anger[nation];
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation) && g_sound_music == 0) {
        if (g_cur_tribe == TRIBE_INCAS)
            force_mood(MOOD_PIZARRO_AT_CUZCO);
        else if (g_cur_tribe == TRIBE_AZTECS)
            force_mood(MOOD_TENOCHTITLAN);
        else
            force_mood(MOOD_NATIVES);
    }
    if (unit_is_ship(unit)) {
        if ((get_treaty(nation, tribe_nation) & TREATY_CONTACT) == 0) {
            show_text_dialog(LIT("DONTKNOWSHIPS"));
            return village_done(unit, saved_unitsn, result);
        }
        if (attitude >= 75 || mood >= 64) {
            popup_say(0, get_adjective(tribe_nation));
            popi(LIT("MADATSHIPS"), g_cur_tribe);
            return village_done(unit, saved_unitsn, result);
        }
    }
    if (nation >= NATION_EUROPEAN_COUNT || !nation_is_human(nation)) {
        choice = -1; /* none: the computer's unit does nothing here */
        switch (g_units[unit].type) {
        case UNIT_MISSIONARIES:
            if (pissed(g_cur_tribe, g_game.player_nation) < TRIBE_ATTITUDE_WAR
                && (get_treaty(g_game.player_nation, tribe_nation) & TREATY_CONTACT)
                && g_rank[nation] < g_rank[g_game.player_nation] && g_nations[nation].gold >= 1500L
                && (rand_range(0, 4) != 0 || (int16_t)g_cur_settlement_rec->mission >= 0))
                choice = VILLAGE_ACTION_INCITE;
            else if ((int16_t)g_cur_settlement_rec->mission < 0)
                choice = VILLAGE_ACTION_ESTABLISH_MISSION;
            else if ((g_cur_settlement_rec->mission & MISSION_NATION_MASK) != nation)
                choice = VILLAGE_ACTION_DENOUNCE_HERESY;
            break;
        case UNIT_WAGON_TRAIN:
            choice = VILLAGE_ACTION_TRADE;
            break;
        case UNIT_SOLDIERS:
        case UNIT_DRAGOONS:
        case UNIT_ARTILLERY:
            land_region_at(g_units[unit].x, g_units[unit].y);
            choice = VILLAGE_ACTION_ATTACK;
            break;
        case UNIT_SCOUTS:
            choice = VILLAGE_ACTION_SPEAK_WITH_CHIEF;
            break;
        default:
            if (job_of_unit(unit) >= 0
                && ((int16_t)g_units[unit].spec == JOB_COLONIST_ALT
                    || (int16_t)g_units[unit].spec == JOB_INDENTURED_SERVANT)
                && attitude < 75)
                choice = VILLAGE_ACTION_LIVE_AMONG_NATIVES;
            break;
        }
        if (choice >= 0)
            result = village_act(choice, unit, village, nation, tribe_nation, result);
        return village_done(unit, saved_unitsn, result);
    }
    woodcut(WOODCUT_ENTERING_INDIAN_VILLAGE);
    popup_say(0, g_level[g_cur_tribe_rec->level].settlement);
    popup_say(1, get_name(tribe_nation));
    strcpy(msg, LIT("VILLAGE"));
    if (attitude >= 75)
        strcat(msg, LIT("WAR"));
    else if (attitude >= 50)
        strcat(msg, LIT("BAD"));
    else if (attitude >= 25 || g_cur_settlement_rec->anger[nation] >= SETTLEMENT_ANGER_HOSTILE)
        strcat(msg, LIT("MEDIUM"));
    else if (g_cur_tribe == TRIBE_ARAWAKS)
        strcat(msg, LIT("SAVAGE"));
    else
        strcat(msg, LIT("HAPPY"));
    if (attitude >= 50) {
        if (g_cur_tribe == TRIBE_INCAS)
            force_mood(MOOD_PIZARRO_AT_CUZCO);
        else if (g_cur_tribe == TRIBE_AZTECS)
            force_mood(MOOD_TENOCHTITLAN);
        else
            force_mood(MOOD_NATIVES);
    }
    popup = text_dialog_plain(g_popup_game_txt, msg, 0);
    if (popup == 0)
        return village_done(unit, saved_unitsn, result);
    if (g_units[unit].type == UNIT_WAGON_TRAIN || unit_is_ship(unit)) {
        if (attitude < 75)
            Popup_item((DosPopup *)(popup), strings(g_action_word[VILLAGE_ACTION_TRADE - 1]),
                       VILLAGE_ACTION_TRADE);
        else
            Popup_item((DosPopup *)(popup), strings(g_action_word[VILLAGE_ACTION_ENTER_HOSTILE - 1]),
                       VILLAGE_ACTION_ENTER_HOSTILE);
    }
    if (g_units[unit].type == UNIT_SCOUTS)
        Popup_item((DosPopup *)(popup), strings(g_action_word[VILLAGE_ACTION_SPEAK_WITH_CHIEF - 1]),
                   VILLAGE_ACTION_SPEAK_WITH_CHIEF);
    if (!unit_is_ship(unit))
        if (unit_type_of(unit).attack > 1) {
            Popup_item((DosPopup *)(popup), strings(g_action_word[VILLAGE_ACTION_ATTACK - 1]),
                       VILLAGE_ACTION_ATTACK);
            offeredk = 1;
        }
    if (get_treaty(nation, tribe_nation) & TREATY_PEACE) {
        if (g_units[unit].type == UNIT_MISSIONARIES) {
            if ((int16_t)g_cur_settlement_rec->mission < 0)
                Popup_item((DosPopup *)(popup), strings(g_action_word[VILLAGE_ACTION_ESTABLISH_MISSION - 1]),
                           VILLAGE_ACTION_ESTABLISH_MISSION);
            else if ((g_cur_settlement_rec->mission & MISSION_NATION_MASK) != nation) {
                _fstrcpy(msg, strings(g_action_word[VILLAGE_ACTION_DENOUNCE_HERESY - 1]));
                sprintf(line, msg, strings(get_name(g_cur_settlement_rec->mission & MISSION_NATION_MASK)));
                Popup_item((DosPopup *)(popup), line, VILLAGE_ACTION_DENOUNCE_HERESY);
            }
            Popup_item((DosPopup *)(popup), strings(g_action_word[VILLAGE_ACTION_INCITE - 1]),
                       VILLAGE_ACTION_INCITE);
        } else {
            if (job_of_unit(unit) >= 0 && unit_type_of(unit).attack < 2 && g_units[unit].type != UNIT_SCOUTS
                && job_of_unit(unit) != 27)
                Popup_item((DosPopup *)(popup), strings(g_action_word[VILLAGE_ACTION_LIVE_AMONG_NATIVES - 1]),
                           VILLAGE_ACTION_LIVE_AMONG_NATIVES);
            if (unit_type_of(unit).attack != 0 && !unit_is_ship(unit))
                Popup_item((DosPopup *)(popup), strings(g_action_word[VILLAGE_ACTION_DEMAND_TRIBUTE - 1]),
                           VILLAGE_ACTION_DEMAND_TRIBUTE);
        }
    }
    if (offeredk == 0 && unit_type_of(unit).attack != 0 && !unit_is_ship(unit))
        Popup_item((DosPopup *)(popup), strings(g_action_word[VILLAGE_ACTION_ATTACK - 1]),
                   VILLAGE_ACTION_ATTACK);
    Popup_item((DosPopup *)(popup), strings(g_action_word[VILLAGE_ACTION_CANCEL - 1]), VILLAGE_ACTION_CANCEL);
    choice = DECIDE(Ask(Q_VILLAGE_ACTION).nation(nation).party(tribe_nation).unit(unit),
                    Popup_exec((DosPopup *)(popup)));
    Popup_dtor(popup);
    popup = 0;
    result = village_act(choice, unit, village, nation, tribe_nation, result);
    return village_done(unit, saved_unitsn, result);
}

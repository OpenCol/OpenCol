/* politics/independence.cpp -- the declaration, the War of Independence, intervention.
 *
 * From decomp/src/ovl06_3c424. */
#include "port.h"
#include "politics/politics.h"
#include "ai/ai.h"
#include "colony/colony.h"
#include "combat/combat.h"
#include "data/data.h"
#include "europe/europe.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "map/map.h"
#include "natives/natives.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"

int16_t rebel_level(int16_t nation)
{
    int32_t sum;
    int16_t colony;
    int32_t pop;

    pop = 0;
    sum = 0;
    for (colony = 0; colony < g_game.colony_count; colony++) {
        set_colony(colony);
        if (g_cur_colony_rec->nation != (uint8_t)nation)
            continue;
        pop += g_cur_colony_rec->pop;
        sum += (int32_t)g_cur_colony_rec->pop * (int32_t)colony_rebel();
    }
    if (pop != 0)
        sum = sum / pop;
    return (int16_t)sum;
}

int16_t type_of_army(int16_t kind, int16_t nation)
{
    int16_t r;

    switch (kind) {
    case 2:
        r = UNIT_MAN_O_WAR;
        break;
    case 3:
        r = UNIT_ARTILLERY;
        break;
    case 1:
        r = (nation < 4 && nation_is_human(nation))
            ? ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) ? UNIT_CONTINENTAL_CAVALRY : UNIT_DRAGOONS)
            : UNIT_CAVALRY;
        break;
    case 0:
    default:
        r = (nation < 4 && nation_is_human(nation))
            ? ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) ? UNIT_CONTINENTAL_ARMY : UNIT_DRAGOONS)
            : UNIT_REGULARS;
        break;
    }
    return r;
}

void intern(int16_t nation)
{
    int16_t u;

    treaty_off(nation, g_game.player_nation, 11);
    treaty_off(nation, g_game.mother_country_idx, 11);
    treaty_on(nation, g_game.player_nation, 96);
    treaty_on(nation, g_game.mother_country_idx, 96);
    for (u = g_game.unit_count - 1; u >= 0; u--) {
        if (unit_nation(u) != (uint8_t)nation)
            continue;
        delete_unit(u);
    }
    g_nation_text[nation].control = CONTROL_DEFEATED;
}

void kill_offboard(int16_t nation)
{
    int16_t u;

    for (u = g_game.unit_count - 1; u >= 0; u--) {
        if (unit_nation(u) != (uint8_t)nation)
            continue;
        if (on_map(g_units[u].x, g_units[u].y) == 0) {
            if (unit_is_ship(u)) {
                popup_say(0, unit_type_of(u).name);
                popm(LIT("SEIZURE"), DUDE_NAVAL);
            }
            delete_unit(u);
        }
    }
}

void conquest(void)
{
    DOS_LOCAL(int16_t, lbitw, );
    uint8_t *p2;
    int16_t winner;
    int16_t loser;
    int16_t ux;
    uint8_t *p3k;
    int16_t x;
    int16_t y;
    int16_t wbiti;
    DOS_LOCAL(uint8_t, idsj, [4]);
    DOS_LOCAL(int16_t, score, [4]);
    DOS_LOCAL(int16_t, j, );

    if (g_game.tutorial_flags & 0x8000)
        return;
    for (j = 0; j < 4; j++) {
        idsj[j] = (uint8_t)j;
        score[j] = g_nation_population[j] + g_nation_colony_count[j] * 2 + g_nation_ship_count[j] * 3;
    }
    sort_16x16(4, (char *)(idsj), (uint16_t *)(score));
    loser = winner = -1;
    for (j = 0; loser < 0 && j < 4; j++) {
        if (idsj[j] < 4 && nation_is_human(idsj[j]))
            continue;
        loser = idsj[j];
    }
    for (j = 0; winner < 0 && j < 4; j++) {
        if (idsj[j] == (uint8_t)loser)
            continue;
        if (idsj[j] < 4 && nation_is_human(idsj[j]))
            continue;
        winner = idsj[j];
    }
    force_mood(MOOD_INDEPENDENCE);
    popup_country(0, 1, loser);
    set_name_slot(1, g_nation_text[loser].country);
    popup_say(2, get_name(winner));
    popup_say(3, get_name(loser));
    popm(LIT("SUCCESSION"), DUDE_TRADE);
    p3k = site_loc(0, 0);
    p2 = continent_loc(0, 0);
    lbitw = 0x10 << loser;
    wbiti = 0x10 << winner;
    for (y = 0; g_map_size.h > y; y++) {
        for (x = 0; g_map_size.w > x; x++) {
            if (*p3k & lbitw)
                *p3k |= (uint8_t)wbiti;
            if (((*p2 & 0xf0) >> 4) == loser) {
                *p2 &= 0xf;
                *p2 |= (uint8_t)winner << 4;
            }
            p3k++;
            p2++;
        }
    }
    for (ux = g_game.unit_count - 1; ux >= 0; ux--) {
        if (unit_nation(ux) != (uint8_t)loser)
            continue;
        x = g_units[ux].x;
        y = g_units[ux].y;
        if (!on_map(x, y)) {
            delete_unit(ux);
            continue;
        }
        g_units[ux].flags = (uint8_t)winner;
        owner_set(x, y, winner);
    }
    for (j = g_game.colony_count - 1; j >= 0; j--) {
        set_colony(j);
        if (g_cur_colony_rec->nation != (uint8_t)loser)
            continue;
        g_cur_colony_rec->nation = winner;
        g_cur_colony_rec->bells = 0L;
        owner_set(g_cur_colony_rec->x, g_cur_colony_rec->y, winner);
    }
    for (j = 0; g_game.settlement_count > j; j++) {
        set_village(j);
        if (((int16_t)g_cur_settlement_rec->mission & MISSION_NATION_MASK) != loser)
            continue;
        g_cur_settlement_rec->mission &= 0xf0;
        g_cur_settlement_rec->mission |= (uint8_t)winner;
    }
    collect_stats(loser);
    collect_stats(winner);
    g_nation_text[loser].control = CONTROL_DEFEATED;
    g_game.mother_country_idx = loser;
    DrawMap(1);
}

void purge_square(uint8_t x, uint8_t y)
{
    int16_t u;

    for (u = g_game.unit_count - 1; u >= 0; u--) {
        if (g_units[u].x != x)
            continue;
        if (g_units[u].y != y)
            continue;
        if ((char)unit_nation(u) == (char)g_game.mother_country_idx)
            continue;
        if (unit_nation(u) < 4 && nation_is_human(unit_nation(u))) {
            popup_say(0, unit_type_of(u).name);
            if (terrain_is_ocean(g_units[u].x, g_units[u].y)) {
                if (unit_is_ship(u))
                    popm(LIT("SEIZURESEA"), DUDE_NAVAL);
            } else {
                popm(LIT("SEIZURELAND"), DUDE_MILITARY);
            }
        }
        delete_unit(u);
    }
}

void revolution_setup(void)
{
    g_nation_colour[g_game.mother_country_idx] = 15;
}

void anti_revolution(void)
{
    g_nation_colour[NATION_ENGLAND] = 12;
    g_nation_colour[NATION_FRANCE] = 9;
    g_nation_colour[NATION_SPAIN] = 14;
    g_nation_colour[NATION_NETHERLANDS] = 13;
}

int16_t get_strength(void)
{
    int16_t uk;
    int16_t s;

    s = 1;
    s += ((int16_t)(g_cur_colony_rec->stock[GOODS_MUSKETS] + 50)) / 100;
    uk = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
    while (uk >= 0) {
        if (!unit_is_ship(uk))
            s += get_combat(uk, 1) >> 4;
        uk = next_unit(uk);
    }
    if (has_building(BUILDING_FORTRESS) != 0)
        s = s * 2;
    else if (has_building(BUILDING_FORT) != 0)
        s = ((int16_t)((s * 2) + s)) >> 1;
    s = max(s, 1);
    return s;
}

void tory_unrest(int16_t nation)
{
    int16_t open;
    int16_t best_colony;
    int16_t tories;
    int16_t any;
    DOS_LOCAL(int16_t, dir, );
    int16_t landed;
    int16_t nxe;
    int16_t nye;
    int16_t ux;
    int16_t score;
    int16_t best;
    int16_t colony;

    best = 0;
    best_colony = -1;
    if (rand_range(0, g_game.difficulty + 1) == 0)
        return;
    for (colony = 0; g_game.colony_count > colony; colony++) {
        set_colony(colony);
        if (g_cur_colony_rec->nation != (uint8_t)nation)
            continue;
        if (g_cur_colony_rec->status & 1)
            continue;
        tories = colony_rebel();
        tories = (100 - tories) * 2;
        score = (int16_t)(g_cur_colony_rec->pop * tories) / 100;
        score += g_game.difficulty + 1;
        ux = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
        while (ux >= 0) {
            score -= unit_type_of(ux).attack;
            ux = next_unit(ux);
        }
        open = 0;
        for (dir = 0; dir < 8; dir++) {
            nxe = g_cur_colony_rec->x + g_dir_dx[dir];
            nye = g_cur_colony_rec->y + g_dir_dy[dir];
            if (terrain_is_ocean(nxe, nye))
                continue;
            if (is_city(nxe, nye) >= 0)
                continue;
            ux = top_unit_in_square(nxe, nye);
            if (ux < 0) {
                open++;
                continue;
            }
            if (unit_nation(ux) == (uint8_t)g_game.mother_country_idx)
                score = -1;
        }
        if (open == 0)
            score = -1;
        if (score > best) {
            best = score;
            best_colony = colony;
        }
    }
    if (best_colony < 0)
        return;
    set_colony(best_colony);
    g_cur_colony_rec->status |= 1;
    any = 0;
    while (score > 0) {
        landed = 0;
        for (dir = 0; score > 0 && dir < 8; dir++) {
            nxe = g_cur_colony_rec->x + g_dir_dx[dir];
            nye = g_cur_colony_rec->y + g_dir_dy[dir];
            if (terrain_is_ocean(nxe, nye))
                continue;
            if (is_city(nxe, nye) >= 0)
                continue;
            ux = is_unit(nxe, nye);
            if (ux >= 0 && (int8_t)g_game.mother_country_idx != ux)
                continue;
            ux = create_unit(UNIT_SOLDIERS, g_game.mother_country_idx, nxe, nye);
            if (ux >= 0) {
                landed = any = 1;
                if ((score & 1) && rand_range(0, g_game.difficulty + 1))
                    g_units[ux].spec = JOB_SOLDIER;
                if (score % 3 == 0 && rand_range(0, g_game.difficulty + 1))
                    g_units[ux].type = UNIT_DRAGOONS;
            }
            score--;
        }
        if (landed == 0)
            score = 0;
    }
    if (any == 0) {
        g_cur_colony_rec->status &= ~1;
    } else {
        force_map(g_cur_colony_rec->x, g_cur_colony_rec->y);
        set_name_slot(0, g_cur_colony_rec->name);
        popm(LIT("TORYUPRISING"), DUDE_MILITARY);
    }
}

/* king_invasion's end on every path: with wipe set (the Crown's forces are 4 units or fewer,
 * or ships alone), they are all spent */
static void king_invasion_end(int16_t wipe)
{
    int16_t kind;

    if (wipe != 0) {
        for (kind = 0; kind < 4; kind++)
            g_game.royal_forces[kind] = 0;
    }
}

void king_invasion(int16_t nation)
{
    int16_t nx2jn;
    int16_t typean;
    int16_t wipenn;
    int16_t scorexn;
    int16_t totaln;
    int16_t secondxn;
    int16_t nxn;
    int16_t ny2kn;
    int16_t lxn = 0;
    DOS_LOCAL(int16_t, changedkn, );
    int16_t nyn;
    int16_t lyn = 0;
    int16_t region2n;
    int16_t cnt3an; /* before cnt1nn: the chain and the two `cnt < cap` tests */
    int16_t cnt1nn;
    int16_t foundkn;
    int16_t dirin;
    int16_t placed;
    int16_t nkn;
    int16_t d2sn;
    int16_t region2sn;
    int16_t least;
    int16_t strengthkn = 0;
    int16_t unitk_;
    int16_t contested2_;
    int16_t ajn;
    DOS_LOCAL(int16_t, passdn, );
    DOS_LOCAL(uint8_t, idskn, [10]);
    int16_t colonies_kn
        [10]; /* the colonies' whole indexes: idskn, the original's bytes, holds their low 8 bits */
    uint16_t keys_kn[10];
    int16_t kn;
    int16_t cy_n;
    int16_t bin;
    int16_t cx;
    int16_t kind;
    DOS_LOCAL(int16_t, keys_, [10]);
    int16_t tally;
    int16_t skipd_ = 0;
    DOS_LOCAL(int16_t, defence, [10]);
    int16_t colony;
    /* 11 block pads shift cap alone by 11 mod 17 (the `cnt < cap` tests load cnt); the 6 after
     * it keep best and troopsx where they were. Bytes 1-9 do nothing, 10 flips one test, 12+ flip
     * the min(g_game.royal_forces[..], cap) loads. */
    int16_t cap;
    int16_t best;
    int16_t troopsx = 0;

    wipenn = 0;
    if (g_game.royal_forces[ROYAL_MAN_O_WAR] != 0) {
        totaln = g_game.royal_forces[ROYAL_MAN_O_WAR];
        totaln += g_game.royal_forces[ROYAL_ARTILLERY];
        totaln += g_game.royal_forces[ROYAL_CAVALRY];
        totaln += g_game.royal_forces[ROYAL_REGULARS];
        if (totaln <= 4 || totaln == g_game.royal_forces[ROYAL_MAN_O_WAR])
            wipenn = 1;
        if (g_game.royal_forces[ROYAL_MAN_O_WAR] == totaln) {
            king_invasion_end(wipenn);
            return;
        }
    } else {
        if (g_unit_tally[g_game.mother_country_idx][UNIT_MAN_O_WAR] == 0)
            g_game.royal_forces[ROYAL_MAN_O_WAR]++;
        king_invasion_end(wipenn);
        return;
    }
    nkn = 0;
    for (colony = 0; g_game.colony_count > colony; colony++) {
        set_colony(colony);
        if (g_cur_colony_rec->nation != (uint8_t)nation)
            continue;
        if (!(g_cur_colony_rec->status & 0x40))
            continue;
        if (nkn < 10) {
            ajn = 100 - colony_rebel();
            bin = (ajn + 25) * (int16_t)g_cur_colony_rec->pop;
            unitk_ = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
            bin -= (int16_t)(stack_check(unitk_, 10) * 75);
            bin = max(bin, ajn);
            keys_[nkn] = bin;
            idskn[nkn] = (uint8_t)colony;
            colonies_kn[nkn] = colony;
            nkn++;
        }
    }
    if (nkn != 0) {
        memcpy(keys_kn, keys_, sizeof keys_kn);
        sort_16x16(nkn, (char *)(idskn), (uint16_t *)(keys_));
        sort_16x16_wide(nkn, colonies_kn, keys_kn); /* the same order */
    }
    for (kn = 0; kn < nkn; kn++) {
        colony = colonies_kn[kn];
        set_colony(colony);
        defence[kn] = get_strength();
        for (dirin = 0; dirin < 8; dirin++) {
            cx = g_cur_colony_rec->x + g_dir_dx[dirin];
            cy_n = g_cur_colony_rec->y + g_dir_dy[dirin];
            if (terrain_is_ocean(cx, cy_n))
                continue;
            if (unit_nation(unitk_) != (uint8_t)g_game.mother_country_idx)
                continue;
            unitk_ = top_unit_in_square(cx, cy_n);
            while (unitk_ >= 0 && defence[kn] > 0) {
                if (unit_type_of(unitk_).attack != 0)
                    defence[kn]--;
                unitk_ = next_unit(unitk_);
            }
        }
    }
    changedkn = 1;
    for (passdn = 0; changedkn != 0 && passdn < 3; passdn++) {
        skipd_ = 0;
        while (skipd_ < nkn && changedkn != 0) {
            changedkn = 0;
            colony = colonies_kn[(int16_t)(nkn - 1) - skipd_];
            set_colony(colony);
            strengthkn = defence[(int16_t)(nkn - 1) - skipd_];
            troopsx = max(strengthkn, 1);
            cap = max(troopsx >> 3, 1);
            if (g_game.royal_forces[ROYAL_REGULARS]
                >= (int16_t)(g_game.royal_forces[ROYAL_CAVALRY] + g_game.royal_forces[ROYAL_ARTILLERY]))
                cap = 1;
            cnt1nn = min(g_game.royal_forces[ROYAL_CAVALRY], cap);
            cnt3an = min(g_game.royal_forces[ROYAL_ARTILLERY], cap);
            if (passdn != 0)
                troopsx = min(g_unit_types[UNIT_MAN_O_WAR].holds, troopsx);
            if (passdn < 2) {
                if ((int16_t)((g_game.royal_forces[ROYAL_REGULARS] + cnt1nn) + cnt3an) < troopsx) {
                    skipd_++;
                    changedkn = 1;
                }
            }
        }
    }
    troopsx = min(g_unit_types[UNIT_MAN_O_WAR].holds, troopsx);
    if (skipd_ >= nkn) {
        king_invasion_end(wipenn);
        return;
    }
    region2n = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
    best = 0;
    for (dirin = 0; dirin < 8; dirin++) {
        nxn = g_cur_colony_rec->x + g_dir_dx[dirin];
        nyn = g_cur_colony_rec->y + g_dir_dy[dirin];
        scorexn = 0;
        if (!terrain_is_ocean(nxn, nyn))
            continue;
        if (continent_at(nxn, nyn) != 1)
            continue;
        for (d2sn = 0; d2sn < 8; d2sn++) {
            nx2jn = g_dir_dx[d2sn] + nxn;
            ny2kn = g_dir_dy[d2sn] + nyn;
            if (terrain_is_ocean(nx2jn, ny2kn))
                continue;
            if (land_region_at(nx2jn, ny2kn) != region2n)
                continue;
            if (is_city(nx2jn, ny2kn) >= 0)
                continue;
            scorexn++;
        }
        if (scorexn == 0)
            continue;
        unitk_ = top_unit_in_square(nxn, nyn);
        if (unitk_ >= 0 && unit_nation(unitk_) != (uint8_t)g_game.mother_country_idx) {
            do {
                if (g_units[unitk_].type == UNIT_MAN_O_WAR)
                    scorexn = 1;
                unitk_ = next_unit(unitk_);
            } while (unitk_ >= 0);
        }
        if (scorexn < 0)
            continue;
        if (scorexn > best) {
            best = scorexn;
            lxn = nxn;
            lyn = nyn;
        }
    }
    if (best <= 0) {
        king_invasion_end(wipenn);
        return;
    }
    purge_square(lxn, lyn);
    g_game.royal_forces[ROYAL_MAN_O_WAR]--;
    unitk_ = create_unit(UNIT_MAN_O_WAR, g_game.mother_country_idx, lxn, lyn);
    if (unitk_ < 0) {
        king_invasion_end(wipenn);
        return;
    }
    spot_unit(unitk_, nation);
    set_center(lxn, lyn, 0);
    force_mood(MOOD_INDEPENDENCE);
    set_name_slot(0, g_cur_colony_rec->name);
    popm(LIT("INVASION"), DUDE_MILITARY);
    wipenn = 0;
    cnt3an = 0;
    cnt1nn = 0;
    cap = max(strengthkn >> 3, 1);
    if (g_game.royal_forces[ROYAL_REGULARS] >= 2)
        cap = min(cap, 2);
    if (g_game.royal_forces[ROYAL_REGULARS]
        >= (int16_t)(g_game.royal_forces[ROYAL_CAVALRY] + g_game.royal_forces[ROYAL_ARTILLERY]))
        cap = 1;
    troopsx = max(troopsx, 3);
    foundkn = 0;
    secondxn = 0;
    least = 99;
    while (troopsx != 0) {
        placed = 0;
        for (dirin = 0; dirin < 8; dirin++) {
            nxn = g_dir_dx[dirin] + lxn;
            nyn = g_dir_dy[dirin] + lyn;
            if (terrain_is_ocean(nxn, nyn))
                continue;
            if (is_city(nxn, nyn) >= 0)
                continue;
            if (ABSDIFF(nxn, g_cur_colony_rec->x) > 1)
                continue;
            if (ABSDIFF(nyn, g_cur_colony_rec->y) > 1)
                continue;
            region2sn = land_region_at(nxn, nyn);
            if (region2n != region2sn)
                continue;
            if (troopsx > 0) {
                kind = ROYAL_REGULARS;
                contested2_ = 0;
                if ((uint8_t)owner_of(nxn, nyn) != (uint8_t)g_game.mother_country_idx) {
                    unitk_ = top_unit_in_square(nxn, nyn);
                    tally = stack_check(unitk_, 2);
                    if (secondxn == 0) {
                        if (tally < least) {
                            foundkn = 1;
                            least = tally;
                        }
                        continue;
                    }
                    if (tally > least)
                        continue;
                    contested2_ = 1;
                } else {
                    if (cnt1nn < cap && g_game.royal_forces[ROYAL_CAVALRY] != 0) {
                        cnt1nn++;
                        kind = ROYAL_CAVALRY;
                    } else if (cnt3an < cap && g_game.royal_forces[ROYAL_ARTILLERY] != 0) {
                        cnt3an++;
                        kind = ROYAL_ARTILLERY;
                    }
                }
                if (g_game.royal_forces[kind] <= 0)
                    continue;
                typean = type_of_army(kind, g_game.mother_country_idx);
                unitk_ = create_unit(typean, g_game.mother_country_idx, -2, -2);
                if (unitk_ < 0) {
                    troopsx = 0;
                    break;
                }
                end_unit_turn(unitk_);
                spot_unit(unitk_, nation);
                slide_icon(unitk_, 192, -1, lxn, lyn, nxn, nyn);
                if (contested2_ != 0) {
                    purge_square(nxn, nyn);
                    unitk_ = top_unit_in_square(-2, -2);
                }
                relocate_stacked_units(unitk_, nxn, nyn);
                DrawMapRegion(g_cur_colony_rec->x - 2, g_cur_colony_rec->y - 2, 5, 5, 1);
                g_game.royal_forces[kind]--;
                troopsx--;
                placed = 1;
            }
        }
        if (placed == 0) {
            if (foundkn == 0 || secondxn != 0)
                troopsx = 0;
            else
                secondxn = 1;
        } else {
            secondxn = 0;
            foundkn = 0;
            least = 99;
        }
    }
    king_invasion_end(wipenn);
}

void allied_invasion(int16_t mercs)
{
    int16_t sxe;
    int16_t nyi;
    int16_t land_xja = 0;
    int16_t typen;
    int16_t nxj;
    DOS_LOCAL(int16_t, owner, );
    int16_t scoreea;
    int16_t land_yka = 0;
    int16_t sywa;
    int16_t region;
    DOS_LOCAL(int16_t, ship, );
    int16_t okja;
    int16_t total;
    int16_t dirv;
    int16_t dir2ea;
    int16_t colony;
    int16_t nia;
    int16_t ud;
    int16_t roll;
    DOS_LOCAL(uint8_t, idx, [10]);
    int16_t
        colonies_x[10]; /* the colonies' whole indexes: idx, the original's bytes, holds their low 8 bits */
    int16_t countw;
    DOS_LOCAL(int16_t, i, );
    DOS_LOCAL(int16_t, popk, [10]);
    DOS_LOCAL(int16_t, cap, [4]);
    DOS_LOCAL(int16_t, kind, );
    int16_t best;
    int16_t nationv;

    nationv = g_game.player_nation;
    nia = 0;
    total = 0;
    for (colony = 0; g_game.colony_count > colony; colony++) {
        set_colony(colony);
        if (g_cur_colony_rec->nation != (uint8_t)nationv)
            continue;
        if (!(g_cur_colony_rec->status & 0x40))
            continue;
        if (nia < 10) {
            popk[nia] = g_cur_colony_rec->pop;
            total += g_cur_colony_rec->pop;
            idx[nia] = colony;
            colonies_x[nia] = colony;
            nia++;
        }
    }
    if (nia == 0)
        return;
    roll = rand_range(1, total);
    colony = -1;
    for (i = 0; colony < 0 && i < nia; i++) {
        roll -= popk[i];
        if (roll <= 0)
            colony = colonies_x[i];
    }
    if (colony < 0)
        return;
    set_colony(colony);
    region = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
    best = 0;
    for (dirv = 0; dirv < 8; dirv++) {
        sxe = g_cur_colony_rec->x + g_dir_dx[dirv];
        sywa = g_cur_colony_rec->y + g_dir_dy[dirv];
        scoreea = 1;
        if (!terrain_is_ocean(sxe, sywa))
            continue;
        if (continent_at(sxe, sywa) != 1)
            continue;
        ud = top_unit_in_square(sxe, sywa);
        if (ud >= 0 && unit_nation(ud) == (uint8_t)g_game.mother_country_idx) {
            do {
                if (g_units[ud].type == UNIT_MAN_O_WAR)
                    scoreea -= 999;
                ud = next_unit(ud);
            } while (ud >= 0);
        }
        if (scoreea < 0)
            continue;
        owner = is_unit(sxe, sywa);
        if (owner >= 0 && owner != nationv)
            continue;
        for (dir2ea = 0; dir2ea < 8; dir2ea++) {
            nxj = g_dir_dx[dir2ea] + sxe;
            nyi = g_dir_dy[dir2ea] + sywa;
            if (terrain_is_ocean(nxj, nyi))
                continue;
            if (land_region_at(nxj, nyi) != region)
                continue;
            if (is_city(nxj, nyi) >= 0)
                continue;
            scoreea++;
        }
        if (scoreea > best) {
            best = scoreea;
            land_xja = sxe;
            land_yka = sywa;
        }
    }
    if (best <= 0)
        return;
    if (mercs == 0)
        g_game.force[ROYAL_MAN_O_WAR]--;
    ship = ud = create_unit(UNIT_MAN_O_WAR, nationv, land_xja, land_yka);
    if (ud < 0)
        return;
    spot_unit(ud, nationv);
    set_center(land_xja, land_yka, 0);
    set_name_slot(0, g_cur_colony_rec->name);
    if (mercs == 0) {
        set_mood(MOOD_INDEPENDENCE);
        popup_say(1, get_adjective(g_game.intervention_nation));
        sound_play(SOUND_1812);
        popm(LIT("INTERVENE"), DUDE_MILITARY);
    } else {
        popup_say(1, get_adjective(g_game.merc_nation));
        popm(LIT("MERCS"), DUDE_MILITARY);
    }
    okja = 1;
    cap[0] = 6;
    cap[1] = 0;
    cap[3] = 0;
    if (g_game.force[ROYAL_CAVALRY] != 0)
        cap[1] = min(g_game.force[ROYAL_CAVALRY], 2);
    if (g_game.force[ROYAL_ARTILLERY] != 0)
        cap[3] = min(g_game.force[ROYAL_ARTILLERY], 2);
    cap[0] -= (int16_t)(cap[1] + cap[3]);
    for (kind = 0; okja != 0 && kind <= 3; kind++) {
        if (kind == ROYAL_MAN_O_WAR)
            continue;
        countw = min(cap[kind], g_game.force[kind]);
        typen = type_of_army(kind, nationv);
        if (mercs != 0)
            countw = g_merc[kind];
        for (i = 0; i < countw; i++) {
            ud = create_unit(typen, nationv, -2, -2);
            if (ud < 0) {
                okja = 0;
                break;
            }
            g_units[ud].spec = JOB_SOLDIER;
            spot_unit(ud, nationv);
            slide_icon(ud, 192, -1, land_xja, land_yka, g_cur_colony_rec->x, g_cur_colony_rec->y);
            relocate_stacked_units(ud, g_cur_colony_rec->x, g_cur_colony_rec->y);
            DrawMapRegion(g_cur_colony_rec->x - 2, g_cur_colony_rec->y - 2, 5, 5, 1);
            if (mercs == 0)
                g_game.force[kind]--;
        }
    }
    if (mercs != 0 && ship >= 0)
        delete_unit(ship);
}

void intervention(void)
{
    int16_t bestc;
    int16_t bestd;
    int16_t colony;

    bestd = -1;
    bestc = 0;
    for (colony = 0; colony < g_game.colony_count; colony++) {
        set_colony(colony);
        if ((char)g_cur_colony_rec->nation != (char)g_game.player_nation)
            continue;
        if (!(g_colonies[colony].status & 0x40))
            continue;
        if (g_cur_colony_rec->pop > (int8_t)bestd) {
            bestd = g_cur_colony_rec->pop;
            bestc = colony;
        }
    }
    force_mood(MOOD_INDEPENDENCE);
    popup_country(0, 1, g_game.intervention_nation);
    popup_country(1, 0, g_game.player_nation);
    text_search(g_popup_game_txt, LIT("FRIEND"), g_game.intervention_nation);
    set_name_slot(2, g_text_buf);
    set_name_slot(3, g_colonies[bestc].name);
    popup_say(4, get_adjective(g_game.intervention_nation));
    popm(LIT("INTERVENTION"), DUDE_MILITARY);
    g_game.game_flags |= GAMEFLAG_INTERVENTION;
}

/* declaration_of_independence's end, after the signature or a letter that did not load: the key,
 * and back to the map */
static void declaration_end(void)
{
    pool_setup();
    wait_for_key();
    clear_screen();
    set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
    g_water_cycling = (g_game.game_flags & 0x100) == 0;
    main_screen_redraw();
}

void declaration_of_independence(void)
{
    PageScope page; /* the wide view: this screen is a page (canvas.h) */
    int16_t framesa;
    char c;
    int16_t width;
    DOS_LOCAL(char, bufx, [0x50]);
    DosSprite__v1 *lowersj[26];
    DOS_LOCAL(char, upname, [0x50]);
    DosSprite__v1 *sprite_;
    int16_t dy;
    int16_t done;
    char *pw;
    DOS_LOCAL(char, lowflagk, [26]);
    int16_t in;
    int32_t t0d;
    DosSprite__v1 *uppers[26];
    DosSprite__v1 *squig;
    DOS_LOCAL(char, lownamew, [0x50]);
    int32_t tw;
    int16_t xd;
    DOS_LOCAL(char, pal, [0x300]);
    int16_t ye;
    int16_t first;
    DOS_LOCAL(int16_t, hit, );
    DOS_LOCAL(char, upflag, [26]);

    if (pic_load_181f_044e(LIT("DECOIND"), *(DosPort *)&g_europe_port__MapRect, 0, (void *)pal) != 0)
        return;
    clear_screen();
    g_water_cycling = 0;
    set_palette((uint8_t *)((void *)pal));
    port_blit(0, 0, 320, *(DosPort *)&g_europe_port__MapRect, *(DosPort *)&g_screen_port__MapRect, 200);
    screen_update(0, 0, 0, 0, 320, 200);
    pool_reset();
    strcpy(bufx, g_nation_text[g_game.player_nation].leader);
    strlwr(bufx);
    memset(upflag, 0, 26);
    memset(lowflagk, 0, 26);
    first = 1;
    for (pw = bufx; *pw != 0; pw++) {
        if (isalpha(*pw)) {
            if (first != 0 && islower(*pw))
                *pw -= 32;
            first = 0;
        } else
            first = 1;
    }
    for (pw = bufx; *pw != 0; pw++) {
        if (isalpha(*pw)) {
            if (isupper(*pw)) {
                c = *pw - 'A';
                upflag[c] = 1;
            } else {
                c = *pw - 'a';
                lowflagk[c] = 1;
            }
        }
    }
    strcpy(upname, LIT("DEC-UPP0"));
    strcpy(lownamew, LIT("DEC-LOW0"));
    for (in = 0; in < 26; in++) {
        upname[7] = 'A' + in;
        lownamew[7] = 'a' + in;
        if (upflag[in] != 0) {
            uppers[in] = (DosSprite__v1 *)(pool_load(upname, 0));
            if (uppers[in] == 0) {
                declaration_end();
                return;
            }
        }
        if (lowflagk[in] != 0) {
            lowersj[in] = (DosSprite__v1 *)(pool_load(lownamew, 0));
            if (lowersj[in] == 0) {
                declaration_end();
                return;
            }
        }
    }
    squig = (DosSprite__v1 *)(pool_load(LIT("DEC-SQIG"), 0));
    /* `|| 0`: a branch condition folded to a constant compiles to nothing, but it makes the
     * isupper arm below copy the char from ax (`mov si,ax`) instead of from bx. Any folded
     * term (`if (0) ;`, `|| (unsigned)xd < 0`, a nested `if (1)`) anywhere before the letter
     * loop does the same; each costs one symbol for later functions (pad_declarxb14 dropped). */
    if (squig == 0 || 0)
        return;
    xd = 126;
    ye = 148;
    done = 0;
    pw = bufx;
    while (done == 0 && *pw != 0) {
        width = 0;
        sprite_ = 0;
        if (xd < 220 && (isspace(*pw) || ispunct(*pw))) {
            width = 3;
            dy = -1;
        } else if (xd >= 220 || !isalpha(*pw)) {
            /* past the line's end, or not a letter: the flourish ends the signature */
            sprite_ = squig;
            framesa = 10;
            done = 1;
            dy = -4;
        } else if (isupper(*pw)) {
            sprite_ = uppers[*pw - 'A'];
            framesa = 10;
            dy = -3;
        } else {
            sprite_ = lowersj[*pw - 'a'];
            framesa = 7;
            dy = -2;
        }
        hit = 0;
        if (sprite_ != 0) {
            input_reset();
            width = sprite_->w;
            for (in = 0; in < framesa; in++) {
                draw_icon(in + 2, (IconSheet__v2 *)(sprite_), (DosPort *)(&g_screen_port__MapRect), xd, ye);
                screen_update(0, 0, 0, 0, 320, 200);
                g_fast_ticks = 0;
                t0d = fast_ticks();
                do {
                    poll_input(0);
                    if (g_mouse_clicked != 0)
                        hit = 1;
                    if (key_ready() != 0) {
                        key_get();
                        hit = 1;
                    }
                    sync_frame(0, hit == 0);
                    tw = fast_ticks();
                } while (tw - t0d < 5L && hit == 0);
            }
        }
        xd += width;
        ye += dy;
        pw++;
    }
    declaration_end();
}

void revolution(void)
{
    int16_t ships;
    int16_t cmask2;
    int16_t cbit;
    int16_t x;
    DOS_LOCAL(int16_t, i, );
    int16_t y;
    DOS_LOCAL(uint8_t, idsj, [4]);
    DOS_LOCAL(int16_t, score, [4]);
    DOS_LOCAL(int16_t, pbitn, );
    int16_t ux;
    DOS_LOCAL(char, pal, [0x300]);
    (void)pal; /* unused: its slot on the DOS stack places the ones after it */
    uint8_t *p3k;
    int16_t player;

    player = g_game.player_nation;
    set_europe(player);
    g_game.year_lo = g_game.year % 100;
    g_game.year_hi = g_game.year / 100;
    g_cur_nation_rec->bells = 0;
    if (g_game.mother_country_idx < 0)
        conquest();
    force_mood(MOOD_INDEPENDENCE);
    declaration_of_independence();
    for (i = 0; i < 4; i++) {
        idsj[i] = (uint8_t)i;
        score[i] = g_nation_population[i] + g_nation_colony_count[i] * 2 + g_nation_ship_count[i] * 3;
    }
    sort_16x16(4, (char *)(idsj), (uint16_t *)(score));
    g_game.merc_nation = -1;
    for (i = 0; g_game.merc_nation < 0 && i < 4; i++) {
        if (idsj[i] == (uint8_t)g_game.player_nation)
            continue;
        if (idsj[i] == (uint8_t)g_game.mother_country_idx)
            continue;
        if (g_game.intervention_nation < 0)
            g_game.intervention_nation = idsj[i];
        else
            g_game.merc_nation = idsj[i];
    }
    ships = g_unit_tally[g_game.intervention_nation][UNIT_PRIVATEER]
        + g_unit_tally[g_game.intervention_nation][UNIT_FRIGATE];
    g_game.force[ROYAL_REGULARS] =
        (4 - g_game.difficulty) + g_nation_population[g_game.intervention_nation] / 10 + 4;
    g_game.force[ROYAL_CAVALRY] =
        ((4 - g_game.difficulty) >> 1) + ((g_nation_strength[g_game.intervention_nation] + 1) >> 4) + 1;
    g_game.force[ROYAL_ARTILLERY] = (((uint16_t)(g_military_power[g_game.intervention_nation] + 1)) >> 5)
        + (((4 - g_game.difficulty) >> 1) + 3);
    g_game.force[ROYAL_MAN_O_WAR] = (((4 - g_game.difficulty) >> 1) + ships) + 3;
    g_game.force[ROYAL_REGULARS] = ((int16_t)(g_game.force[ROYAL_REGULARS] + 1)) / 2;
    g_game.force[ROYAL_CAVALRY] = ((int16_t)(g_game.force[ROYAL_CAVALRY] + 1)) / 2;
    g_game.force[ROYAL_ARTILLERY] = ((int16_t)(g_game.force[ROYAL_ARTILLERY] + 1)) / 2;
    g_game.force[ROYAL_MAN_O_WAR] = ((int16_t)(g_game.force[ROYAL_MAN_O_WAR] + 1)) / 2;
    g_game.force[ROYAL_ARTILLERY] =
        min((int16_t)(g_game.force[ROYAL_MAN_O_WAR] * 2), g_game.force[ROYAL_ARTILLERY]);
    g_game.force[ROYAL_CAVALRY] =
        min((int16_t)(g_game.force[ROYAL_MAN_O_WAR] * 2), g_game.force[ROYAL_CAVALRY]);
    g_game.force[ROYAL_REGULARS] =
        min((int16_t)(((g_game.force[ROYAL_MAN_O_WAR] * 6) - g_game.force[ROYAL_ARTILLERY])
                      - g_game.force[ROYAL_CAVALRY]),
            g_game.force[ROYAL_REGULARS]);
    for (i = 0; i < 4; i++)
        if (g_game.player_nation != i && g_game.mother_country_idx != i)
            intern(i);
    kill_offboard(g_game.player_nation);
    revolution_setup();
    g_game.game_flags |= GAMEFLAG_INDEPENDENCE;
    p3k = site_loc(0, 0);
    pbitn = 0x10 << g_game.player_nation;
    cbit = 0x10 << g_game.mother_country_idx;
    cmask2 = ~g_game.mother_country_idx;
    for (y = 0; g_map_size.h > y; y++) {
        for (x = 0; g_map_size.w > x; x++) {
            *p3k &= (uint8_t)cmask2;
            if (*p3k & pbitn)
                *p3k |= (uint8_t)cbit;
            p3k++;
        }
    }
    g_nation_text[g_game.mother_country_idx].control = CONTROL_AI;
    treaty_on(player, g_game.mother_country_idx, 34);
    treaty_off(player, g_game.mother_country_idx, TREATY_PEACE);
    DrawMap(1);
    set_name_slot(0, g_nation_text[player].leader);
    popm(LIT("INDEPENDENCE"), DUDE_MILITARY);
    for (ux = g_game.unit_count - 1; ux >= 0; ux--)
        if (unit_nation(ux) == (uint8_t)player)
            end_unit_turn(ux);
    g_nations[player].f16 = 0;
    g_nations[g_game.mother_country_idx].f16 = 0;
    g_nations[g_game.mother_country_idx].flags &= ~4;
}

void royal_edicts(int16_t nation)
{
    int16_t code;
    int16_t addx;
    int16_t total;
    int16_t kind;

    set_europe(nation);
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0) {
        addx = (g_game.difficulty << 3) + 10;
        if (g_game.year >= 1600)
            addx += addx;
        if (g_game.year >= 1700)
            addx += addx;
        if (g_game.year >= 1750)
            addx += addx;
        g_cur_nation_rec->royal_gold += addx;
        if (g_cur_nation_rec->royal_gold < 1800L)
            return;
    } else
        return;
    kind = ROYAL_REGULARS;
    if (((int16_t)(g_game.royal_forces[ROYAL_REGULARS] + 2)) / 3 > g_game.royal_forces[ROYAL_CAVALRY])
        kind = ROYAL_CAVALRY;
    if (g_game.royal_forces[ROYAL_REGULARS] / 4 > g_game.royal_forces[ROYAL_ARTILLERY])
        kind = ROYAL_ARTILLERY;
    total = g_game.royal_forces[ROYAL_REGULARS] + g_game.royal_forces[ROYAL_CAVALRY]
        + g_game.royal_forces[ROYAL_ARTILLERY];
    if (((int16_t)(total + 5)) / 10 > g_game.royal_forces[ROYAL_MAN_O_WAR])
        kind = ROYAL_MAN_O_WAR;
    code = type_of_army(kind, g_game.mother_country_idx);
    g_game.royal_forces[kind]++;
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0) {
        popup_say(0, g_unit_types[code].name);
        popm(LIT("KINGBUY"), DUDE_MILITARY);
        g_cur_nation_rec->royal_gold -= 1800L;
        g_cur_nation_rec->bells_total += g_nation_free_colonists[nation];
    } else {
        set_mood(MOOD_INDEPENDENCE);
        set_name_slot(0, g_nation_text[g_game.player_nation].country);
        popup_say(1, g_unit_types[code].name);
        popup_say(2, g_nation_name_word[g_game.player_nation]);
        popm(LIT("KINGMOBILIZE"), DUDE_MILITARY);
    }
}

void revolution_mobilize(int16_t nation)
{
    int16_t n2;
    int16_t rebel_pcte;
    int16_t count;
    DOS_LOCAL(int16_t, ue, );
    int16_t colony;

    force_mood(MOOD_INDEPENDENCE);
    for (colony = 0; g_game.colony_count > colony; colony++) {
        set_colony(colony);
        if ((char)g_cur_colony_rec->nation != (char)nation)
            continue;
        rebel_pcte = colony_rebel();
        if (rebel_pcte < 50)
            continue;
        n2 = (int16_t)(g_cur_colony_rec->pop * (rebel_pcte - 50)) / 50;
        n2 = min(n2, g_cur_colony_rec->pop >> 1);
        n2 = max(n2, 1);
        count = 0;
        for (ue = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y); n2 > 0 && ue >= 0;
             ue = next_unit(ue)) {
            if (g_units[ue].type == UNIT_SOLDIERS || g_units[ue].type == UNIT_DRAGOONS) {
                if ((int16_t)g_units[ue].spec == JOB_SOLDIER) {
                    n2--;
                    set_name_slot(0, g_cur_colony_rec->name);
                    popup_say(1, unit_type_of(ue).name);
                    if (g_units[ue].type == UNIT_SOLDIERS)
                        g_units[ue].type = UNIT_CONTINENTAL_ARMY;
                    else
                        g_units[ue].type = UNIT_CONTINENTAL_CAVALRY;
                    count++;
                }
            }
        }
        if (count != 0) {
            force_map(g_cur_colony_rec->x, g_cur_colony_rec->y);
            if (count == 1)
                popm(LIT("MOBILIZE"), DUDE_MILITARY);
            else {
                set_text_arg_l(0, (int32_t)count);
                popm(LIT("MOBILIZE2"), DUDE_MILITARY);
            }
        }
    }
}

void revolution_check(int16_t nation)
{
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t r;
    int16_t price;
    int16_t i;
    int16_t left;

    set_europe(nation);
    if (g_game.mother_country_idx == nation) {
        if (g_nations[g_game.player_nation].flags & 8)
            royal_edicts(nation);
        left = g_game.royal_forces[ROYAL_REGULARS] + (g_game.royal_forces[ROYAL_ARTILLERY] > 0)
            + (g_game.royal_forces[ROYAL_CAVALRY] > 0);
        if (left != 0)
            king_invasion(g_game.player_nation);
        else
            tory_unrest(g_game.player_nation);
    } else if (!(g_cur_nation_rec->flags & 8)) {
        revolution_mobilize(nation);
        g_cur_nation_rec->flags |= 8;
    } else if ((g_game.game_flags & GAMEFLAG_INTERVENTION) && g_game.force[ROYAL_MAN_O_WAR] != 0) {
        allied_invasion(0);
    } else {
        if (rand_range(0, 2) != 0)
            return;
        for (i = 0; i < 4; i++)
            g_merc[i] = 0;
        g_merc[ROYAL_REGULARS] = rand_range(2, ((4 - g_game.difficulty) >> 1) + 2);
        if (rand_range(0, 1) != 0)
            g_merc[ROYAL_CAVALRY] = 1;
        else
            g_merc[ROYAL_ARTILLERY] = 1;
        price = (rand_range(0, 6) + (g_game.difficulty + 3) * 2) * 100;
        price = ((g_merc[ROYAL_ARTILLERY] + g_merc[ROYAL_CAVALRY]) * 2 + g_merc[ROYAL_REGULARS]) * price;
        bufs[0] = 0;
        say_number(bufs, g_merc[ROYAL_REGULARS]);
        space_string(bufs);
        say_string(bufs, g_unit_types[UNIT_REGULARS].name);
        if (g_merc[ROYAL_CAVALRY] != 0) {
            comma_string(bufs);
            say_string(bufs, g_unit_types[UNIT_CAVALRY].name);
        }
        if (g_merc[ROYAL_ARTILLERY] != 0) {
            comma_string(bufs);
            say_string(bufs, g_unit_types[UNIT_ARTILLERY].name);
        }
        if ((int32_t)price <= g_cur_nation_rec->gold) {
            popup_country(0, 0, g_game.merc_nation);
            set_text_arg_l(0, (int32_t)price);
            set_name_slot(1, bufs);
            r = DECIDE(Ask(Q_HIRE_MERCENARIES).nation(nation).party(g_game.merc_nation).amount(price),
                       popm(LIT("MERCENARIES"), DUDE_MILITARY));
            if (r == 2) {
                g_cur_nation_rec->gold -= price;
                allied_invasion(1);
            }
        }
    }
}

void buy_mercs(void)
{
    port_scenario_hook(); /* where tests/oracle acts on its scenario, once */
    DOS_LOCAL(char, bufs, [0x50]);
    int16_t r;
    int16_t price;
    int16_t i;

    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
        return;
    if (rand_range(0, 20) != 0)
        return;
    g_game.merc_nation = rand_range(0, 3);
    if (g_game.merc_nation != g_game.player_nation
        && (get_treaty(g_game.merc_nation, g_game.player_nation) & TREATY_PEACE) == 0)
        return;
    for (i = 0; i < 4; i++)
        g_merc[i] = 0;
    g_merc[ROYAL_REGULARS] = rand_range(1, 3);
    if (rand_range(0, 1) != 0)
        g_merc[ROYAL_REGULARS]++;
    else {
        g_merc[ROYAL_ARTILLERY] = 1;
        if (rand_range(0, 1) == 0)
            g_merc[ROYAL_ARTILLERY]++;
    }
    price = (rand_range(0, 6) + (g_game.difficulty + 4) * 2) * 100;
    price = ((g_merc[ROYAL_ARTILLERY] + g_merc[ROYAL_CAVALRY]) * 2 + g_merc[ROYAL_REGULARS]) * price;
    bufs[0] = 0;
    say_number(bufs, g_merc[ROYAL_REGULARS]);
    space_string(bufs);
    say_string(bufs, g_unit_types[UNIT_DRAGOONS].name);
    if (g_merc[ROYAL_CAVALRY] != 0) {
        comma_string(bufs);
        say_string(bufs, g_unit_types[UNIT_CAVALRY].name);
    }
    if (g_merc[ROYAL_ARTILLERY] != 0) {
        comma_string(bufs);
        if (g_merc[ROYAL_ARTILLERY] > 1) {
            say_number(bufs, g_merc[ROYAL_ARTILLERY]);
            space_string(bufs);
        }
        say_string(bufs, g_unit_types[UNIT_ARTILLERY].name);
    }
    if ((int32_t)price <= g_cur_nation_rec->gold) {
        popup_country(0, 0, g_game.merc_nation);
        set_text_arg_l(0, (int32_t)price);
        set_name_slot(1, bufs);
        r = DECIDE(
            Ask(Q_HIRE_MERCENARIES).nation(g_game.player_nation).party(g_game.merc_nation).amount(price),
            popm(LIT("MERCENARIES"), DUDE_MILITARY));
        if (r == 2) {
            g_cur_nation_rec->gold -= price;
            allied_invasion(1);
        }
    }
}

void rebel_check(int16_t nation)
{
    int16_t support;
    int16_t own;

    own = g_game.player_nation == nation
        || ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && g_game.mother_country_idx == nation);
    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
        if (own)
            revolution_check(nation);
        return;
    }
    if (own)
        royal_edicts(nation);
    support = rebel_level(nation);
    g_nations[nation].support = support;
    if (!own)
        return;
    g_game.rebel_sentiment = support;
    if (g_game.rebel_sentiment >= 50 && g_game.mother_country_idx < 0)
        conquest();
    if (g_nation_population[nation] >= 4) {
        if (g_game.rebel_sentiment / 10 > g_game.rebel_step) {
            force_mood(MOOD_INDEPENDENCE);
            set_text_arg_l(0, (int32_t)g_game.rebel_sentiment);
            popup_country(0, 0, g_game.player_nation);
            if (g_game.rebel_sentiment >= 50)
                popm(LIT("REBELUP50"), DUDE_MILITARY);
            else
                popm(LIT("REBELUP"), DUDE_MILITARY);
            g_game.rebel_step = g_game.rebel_sentiment / 10;
        } else if (((int16_t)(g_game.rebel_sentiment + 4)) / 10 < g_game.rebel_step) {
            force_mood(1);
            set_text_arg_l(0, (int32_t)g_game.rebel_sentiment);
            popup_country(0, 0, g_game.player_nation);
            popm(LIT("REBELDOWN"), DUDE_MILITARY);
            g_game.rebel_step = g_game.rebel_sentiment / 10;
        }
    }
}

void liberty_declared(void)
{
    int16_t r;

    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
        popm(LIT("ALREADYREVOLUTION"), DUDE_MILITARY);
        return;
    }
    if (g_game.rebel_sentiment < 50) {
        set_text_arg_l(0, (int32_t)g_game.rebel_sentiment);
        popm(LIT("TOOTORY"), DUDE_MILITARY);
        return;
    }
    if (g_game.tutorial_flags & 0x8000) {
        r = DECIDE(Ask(Q_DECLARE_IN_MULTI).nation(g_game.turn_nation), popm(LIT("MULTIREV"), DUDE_MILITARY));
        if (r != 1)
            return;
        g_game.tutorial_flags &= 0x7fff;
        g_game.player_nation = g_game.turn_nation;
    }
    popup_country(0, 0, g_game.player_nation);
    r = DECIDE(Ask(Q_DECLARE_INDEPENDENCE).nation(g_game.player_nation), popm(LIT("DECLARE"), DUDE_MILITARY));
    if (r != 2)
        return;
    revolution();
}

/* opencol: whether the Declaration keeps nation's ships from sailing to Europe (EUROPENOTLEAVE:
 * Orders > Sail to Europe, the Go to port list's Europe, the high seas and a go-to ending on a sea
 * lane). The original: from the Declaration to the end of the game, for every nation, its message
 * saying "for the duration of the War of Independence" even once the war is won. With the rule
 * option europe-after-independence (rules.h, OPCOL-103) a human's ships sail again once the war is
 * won; the computer players' stay as the original's. */
int16_t independence_bars_europe(int16_t nation)
{
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0)
        return 0;
    if (rule(RULE_EUROPE_AFTER_INDEPENDENCE) && nation >= 0 && nation < NATION_EUROPEAN_COUNT
        && nation_is_human(nation))
        return (g_game.game_flags & GAMEFLAG_REVOLUTION_WON) == 0;
    else
        return 1; /* the original's */
}

/* opencol: whether the Declaration keeps the human from founding a colony or joining one
 * (orders_build). The original: from the Declaration to the end of the game, its message
 * NOCOLONIESEITHER saying "during the War of Independence" even once the war is won. With the
 * rule option colonies-after-independence (rules.h, OPCOL-102) only until the war is won. */
int16_t independence_bars_colonies(void)
{
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0)
        return 0;
    if (rule(RULE_COLONIES_AFTER_INDEPENDENCE))
        return (g_game.game_flags & GAMEFLAG_REVOLUTION_WON) == 0;
    else
        return 1; /* the original's */
}

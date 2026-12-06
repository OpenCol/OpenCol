/* combat/combat.cpp -- fighting, raids, captures.
 *
 * From decomp/src/ovl16_5af70. */
#include "port.h"
#include "combat/combat.h"
#include "ai/ai.h"
#include "colony/colony.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"
#include "combat_detail.h" /* opencol: the full combat analysis */

int16_t best_defender(int16_t u, int16_t attacker)
{
    int16_t best;
    int16_t have;
    uint16_t hiscore;
    int16_t settled = 0;
    int16_t x;
    int16_t sea;
    int16_t y;
    int16_t cur;
    uint16_t strength;

    best = -1;
    have = 0;
    hiscore = 0;
    if (u >= 0) {
        cur = u;
        x = g_units[cur].x;
        y = g_units[cur].y;
        settled = is_colony(x, y) >= 0;
        if (on_map(x, y) != 0) {
            sea = terrain_is_ocean(x, y);
            have = 1;
        }
    }
    for (cur = top_unit(u); cur >= 0; cur = next_unit(cur)) {
        strength = (get_defense(cur, attacker) << 8) + (0xff - get_combat(cur, 0));
        if (g_units[cur].type == UNIT_ARTILLERY) {
            if (settled == 0) {
                if (g_units[cur].orders != ORDERS_FORTIFY && g_units[cur].orders != ORDERS_FORTIFIED)
                    strength = strength >> 3;
            } else if (unit_nation(attacker) >= 4) {
                strength = strength * 2;
            }
        }
        if (settled != 0 && unit_type_of(cur).attack == 0)
            continue;
        if (have != 0 && unit_is_ship(cur) != sea)
            continue;
        if ((uint16_t)(strength) >= (uint16_t)(hiscore)) {
            hiscore = strength;
            best = cur;
        }
    }
    return best;
}

int16_t capture_cargo(int16_t loser, int16_t winner)
{
    DOS_LOCAL(char, name, [0x50]);
    DOS_LOCAL(int16_t, val, [6]);
    DosPopup__v1 *popup;
    int16_t many;
    int16_t pick;
    int16_t i;
    int16_t holds;
    int16_t owner;
    int16_t goods;
    DOS_LOCAL(char, ranks, [6]);

    pick = -1;
    popup = 0;
    owner = unit_nation(winner);
    holds = g_units[loser].cargo_count;
    g_cargo_captured = 0;
    if (holds == 0)
        return pick;
    pick = 0;
    g_cargo_captured = 1;
    if (cargo_check(winner, 1, 1) >= holds)
        return pick;
    if (owner < 4 && nation_is_human(owner)) {
        popup = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("PICKACARGO"), 0));
        if (popup == 0)
            return pick;
        Popup_item((DosPopup *)(popup), strings(g_misc_words[MISC_NOTHING]), 99);
        for (i = 0; i < holds; i++) {
            goods = get_cargo(loser, i);
            many = get_cargo_amount(loser, i);
            name[0] = 0;
            say_number(name, many);
            space_string(name);
            say_string(name, g_goods_name_word[goods]);
            Popup_item((DosPopup *)(popup), name, i + 1);
        }
        pick = DECIDE(Ask(Q_CAPTURE_CARGO).nation(owner).party(unit_nation(loser)).unit(winner),
                      Popup_exec((DosPopup *)(popup)));
        Popup_dtor(popup);
        if (pick == 99) {
            pick = -1;
            return pick;
        }
        if (pick > 0) {
            g_cargo_captured = 0;
            pick--;
        } else {
            pick = 0;
        }
        return pick;
    }
    for (i = 0; i < holds; i++) {
        goods = get_cargo(loser, i);
        many = get_cargo_amount(loser, i);
        ranks[i] = i;
        val[i] = g_goods_value[owner][goods] * many;
    }
    sort_16x16(holds, ranks, (uint16_t *)(val));
    pick = ranks[holds - 1];
    return pick;
}

int16_t special_kill(int16_t loser, int16_t winner, int16_t show, int16_t x, int16_t y)
{
    int16_t damage;
    int16_t closest;
    int16_t cut;
    int16_t ret;
    int16_t goods;
    DOS_LOCAL(int16_t, wnat, );
    DOS_LOCAL(int16_t, ci, );
    int16_t word;
    int16_t cy;
    DOS_LOCAL(int16_t, offshore, );
    int16_t cx;
    DOS_LOCAL(int16_t, ok, );
    int16_t lower;
    int16_t roll;
    int16_t home;
    int16_t armour;
    int16_t cap;
    int16_t fire;
    int16_t take;
    DOS_LOCAL(int16_t, dist, );
    int16_t wyc;
    int16_t wxd;
    int16_t which;
    int16_t s;
    int16_t naval;
    int16_t lose;
    int16_t str;
    int16_t hurt;
    DOS_LOCAL(int16_t, wtypeg, );

    ret = 0;
    naval = 0;
    offshore = 0;
    ok = 1;
    if (loser >= g_limits.units) /* past the units: a fake one */
        return 0;
    lose = unit_nation(loser);
    if (winner < 0)
        wtypeg = UNIT_PRIVATEER; /* no winning unit: straight to the ship's damage, as a privateer's */
    else {
        wnat = unit_nation(winner);
        wtypeg = g_units[winner].type;
        take = (g_units[loser].type == UNIT_TREASURE_TRAIN || g_units[loser].type == UNIT_COLONISTS
                || g_units[loser].type == UNIT_WAGON_TRAIN);
        wxd = g_units[winner].x;
        wyc = g_units[winner].y;
        if (on_map(wxd, wyc))
            offshore |= terrain_is_ocean(wxd, wyc);
        if (on_map(x, y))
            offshore |= terrain_is_ocean(g_units[loser].x, g_units[loser].y);
        if (lose >= 4) {
            if ((g_units[loser].flags2 & 0x10) != 0 || rand_range(0, 1) != 0) {
                if (g_units[loser].type == UNIT_ARMED_BRAVES || g_units[loser].type == UNIT_MOUNTED_WARRIORS)
                    g_tribes[lose - 4].muskets++;
                if (g_units[loser].type == UNIT_MOUNTED_BRAVES
                    || g_units[loser].type == UNIT_MOUNTED_WARRIORS)
                    g_tribes[lose - 4].horses += 25;
            }
        }
        if (g_unit_types[wtypeg].attack == 0)
            take = 0;
        if (unit_is_ship(winner) || offshore != 0)
            take = 0;
        if (take != 0 && on_map(wxd, wyc) && offshore != 0) {
            if (wtypeg != UNIT_GALLEON)
                ok = 0;
            else if (unit_type_of(winner).holds - g_units[winner].cargo_count < unit_type_of(loser).size)
                ok = 0;
        }
        if (take != 0 && wnat < 4 && ok != 0) {
            pick_up_unit(loser);
            set_owner(loser, wnat);
            put_down_unit(loser, wxd, wyc);
            g_units[loser].orders = ORDERS_NONE;
            if (show) {
                popup_say(0, get_adjective(lose));
                popup_say(1, get_adjective(wnat));
                set_text_arg_l(0, g_units[loser].spec * 100);
                switch (g_units[loser].type) {
                case UNIT_TREASURE_TRAIN:
                    popm(LIT("LOOTCAPTURE"), DUDE_MILITARY);
                    break;
                case UNIT_WAGON_TRAIN:
                    popm(LIT("WAGONCAPTURE"), DUDE_MILITARY);
                    break;
                case UNIT_COLONISTS:
                    if (g_units[loser].spec == JOB_SOLDIER) {
                        g_units[loser].spec = JOB_COLONIST_ALT;
                        popm(LIT("COLONISTCAPTURE2"), DUDE_MILITARY);
                    } else
                        popm(LIT("COLONISTCAPTURE"), DUDE_MILITARY);
                    break;
                }
            }
            if (offshore != 0)
                g_units[loser].orders = ORDERS_SENTRY;
            return 0;
        }
        if (!unit_is_ship(winner) && offshore == 0) {
            lower = -1;
            if (g_units[loser].type == UNIT_DRAGOONS)
                lower = UNIT_SOLDIERS;
            if (g_units[loser].type == UNIT_SOLDIERS)
                lower = UNIT_COLONISTS;
            if (g_units[loser].type == UNIT_CONTINENTAL_ARMY)
                lower = UNIT_COLONISTS;
            if (g_units[loser].type == UNIT_CONTINENTAL_CAVALRY)
                lower = UNIT_CONTINENTAL_ARMY;
            if (g_units[loser].type == UNIT_CAVALRY)
                lower = UNIT_REGULARS;
            if (lower >= 0) {
                if (lower == UNIT_COLONISTS && g_units[loser].spec == JOB_MISSIONARY)
                    lower = UNIT_MISSIONARIES;
                if (show) {
                    popup_say(0, get_adjective(lose));
                    popup_say(1, unit_type_of(loser).name);
                    popup_say(2, g_unit_types[lower].name);
                    popm(LIT("DEMOTE"), DUDE_MILITARY);
                }
                g_units[loser].type = lower;
                return ret;
            }
            if (g_units[loser].type == UNIT_ARTILLERY) {
                if (!(g_units[loser].flags2 & 0x80)) {
                    if (show) {
                        popup_say(0, get_adjective(lose));
                        popup_say(1, unit_type_of(loser).name);
                        popm(LIT("ARTILLERY"), DUDE_MILITARY);
                    }
                    g_units[loser].flags2 |= 0x80;
                    return ret;
                } else if (show) {
                    popup_say(0, get_adjective(lose));
                    popup_say(1, unit_type_of(loser).name);
                    popm(LIT("ARTILLERY2"), DUDE_MILITARY);
                }
            }
        }
        if (unit_is_ship(loser) && unit_is_ship(winner)) {
            if (show)
                sound_play(SOUND_BOARD);
            while (cargo_check(winner, 1, 1) != 0) {
                s = capture_cargo(loser, winner);
                if (s < 0)
                    break;
                goods = unload_cargo(loser, s);
                stow_cargo(winner, goods, g_cargo_amount);
                if (show && g_cargo_captured != 0) {
                    set_text_arg_l(0, g_cargo_amount);
                    popup_say(0, get_adjective(lose));
                    popup_say(1, g_goods_name_word[goods]);
                    popup_say(2, get_adjective(wnat));
                    popup_say(3, g_unit_types[wtypeg].name);
                    popm(LIT("CARGOCAPTURE"), DUDE_NAVAL);
                }
            }
            g_units[loser].cargo_count = 0;
        }
    }
    damage = 0;
    if (unit_is_ship(loser)) {
        damage = 1;
        naval = 1;
        popup_say(0, get_adjective(lose));
        popup_say(1, unit_type_of(loser).name);
        if (g_unit_types[wtypeg].guns != 0) {
            fire = g_unit_types[wtypeg].guns;
            armour = unit_type_of(loser).hull;
            cap = fire + armour;
            roll = rand_range(1, cap);
            if (roll > armour)
                damage = 0;
            if (unit_type_of(loser).attack != 0) {
                if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0) {
                    str = g_unit_tally[lose][g_units[loser].type];
                    if (g_nation_colony_count[lose] < str || g_nation_armed_ships[lose] > 8)
                        damage = 0;
                    if (g_units[loser].type == UNIT_FRIGATE && wtypeg == UNIT_FRIGATE
                        && g_unit_tally[wnat][UNIT_FRIGATE] < (uint8_t)str)
                        damage = 0;
                    if (str < 2 && g_nation_colony_count[lose] != 0)
                        damage = 1;
                }
            } else {
                str = g_nation_cargo_capacity[lose]
                    - g_unit_tally[lose][UNIT_FRIGATE] * g_unit_types[UNIT_FRIGATE].holds
                    - g_unit_tally[lose][UNIT_PRIVATEER];
                str -= unit_type_of(loser).holds;
                if ((int16_t)(g_nation_ship_count[lose] - g_nation_armed_ships[lose]) > 8)
                    damage = 0;
                if (g_units[loser].type == UNIT_CARAVEL && g_game.turn_counter >= 80)
                    damage = 0;
                cap = g_nation_population[lose] >> 2;
                cap = minimax(cap, 3, 6);
                if (str < cap)
                    damage = 1;
            }
            if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) != 0 && g_game.mother_country_idx == lose
                && g_units[loser].type == UNIT_MAN_O_WAR && g_unit_tally[lose][UNIT_MAN_O_WAR] < 2)
                damage = 1;
            if (winner < 0)
                damage = 1;
            if (damage == 0) {
                g_nation_cargo_capacity[lose] -= unit_type_of(loser).holds;
                g_unit_tally[lose][g_units[loser].type]--;
                if (unit_type_of(loser).attack != 0)
                    g_nation_armed_ships[lose]--;
            }
        }
    }
    if (damage != 0) {
        home = 999;
        closest = 9999;
        for (ci = 0; ci < g_game.colony_count; ci++) {
            if (g_colonies[ci].nation != (uint8_t)lose)
                continue;
            if (colony_has_building(ci, 7) == 0)
                continue;
            dist = map_dist(x, y, g_colonies[ci].x, g_colonies[ci].y);
            if (dist <= closest && dist != 0) {
                closest = dist;
                home = ci;
                cx = g_colonies[ci].x;
                cy = g_colonies[ci].y;
            }
        }
        if (home == 999) {
            cx = lose - 20;
            cy = lose - 20;
            if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) != 0 && g_game.player_nation == lose)
                damage = 0; /* the rebels' ship has no colony to be repaired in: it is lost */
            else {
                word = g_nation_name_word[lose];
                if (g_game.mother_country_idx == lose)
                    word = g_nation_name_word[g_game.player_nation];
                popup_say(2, word);
            }
        } else
            set_name_slot(2, g_colonies[home].name);
    }
    if (damage != 0) {
        g_units[loser].flags2 |= 0x80;
        g_units[loser].counter = 0;
        g_units[loser].cargo_count = 0;
        g_units[loser].orders = ORDERS_NONE;
        g_units[loser].dest_x = g_nations[lose].start_x;
        g_units[loser].dest_y = g_nations[lose].start_y;
        hurt = g_unit_types[wtypeg].defence;
        if (!unit_is_ship(winner))
            hurt = hurt * 2;
        if (unit_type_of(loser).defence > hurt)
            g_units[loser].counter = unit_type_of(loser).defence - hurt;
        if (g_units[loser].type == UNIT_FRIGATE)
            g_units[loser].counter = max(g_units[loser].counter, 4);
        if (g_units[loser].type == UNIT_MAN_O_WAR)
            g_units[loser].counter = max(g_units[loser].counter, 8);
        pick_up_unit(loser);
        put_down_unit(loser, cx, cy);
        if (show)
            popm(LIT("SHIPDAMAGE"), DUDE_NAVAL);
    }
    if (damage == 0) {
        if (naval != 0) {
            popup_say(2, get_adjective(wnat));
            popup_say(3, g_unit_types[wtypeg].name);
            if (show) {
                sound_play(SOUND_SHIPSINK);
                if (lose < 4 && nation_is_human(lose))
                    new_mood(1);
                if (wnat < 4 && nation_is_human(wnat))
                    new_mood(MOOD_MILITARY);
                popm(LIT("SHIPSUNK"), DUDE_NAVAL);
            }
        }
        if ((g_units[loser].flags2 & 0x40) != 0) {
            which = -1;
            for (ci = 0; which < 0 && ci < 6; ci++)
                if (g_units[loser].type == g_recruit[ci].type)
                    which = ci;
            if (which > 0) {
                cut = min(g_nations[lose].tax, g_recruit[ci].tax_cut);
                if (cut > 0) {
                    g_nations[lose].tax -= cut;
                    if (lose < 4 && nation_is_human(lose)) {
                        popup_say(0, g_difficulty_words[g_game.difficulty]);
                        set_name_slot(1, g_nation_text[lose].leader);
                        popup_say(2, unit_type_of(loser).name);
                        set_text_arg_l(0, cut);
                        set_text_arg_l(1, g_nations[lose].tax);
                    }
                }
            }
        }
        delete_unit(loser);
        ret = 1;
    }
    return ret;
}

void special_kill_stack(int16_t u, int16_t winner, int16_t show, int16_t x, int16_t y)
{
    int16_t n;

    n = top_unit(u);
    for (u = n; u >= 0; u = n) {
        n = next_unit(u);
        if (special_kill(u, winner, show, x, y)) {
            if (n > u)
                n--;
            if (winner > u)
                winner--;
        }
    }
}

void resolve_raid(int16_t native, int16_t colony, int16_t settlement, int16_t force, int16_t unused)
{
    int16_t cnk;
    int16_t unit = 0;
    int16_t goods = 0;
    int16_t job;
    int16_t defence;
    int16_t roll;
    DOS_LOCAL(int16_t, tries, );
    int16_t tribe;
    int16_t kind;
    int32_t gold = 0;
    int16_t jk;
    int16_t take;
    int16_t building = 0;
    int16_t up;
    DOS_LOCAL(int16_t, what, );
    int16_t valid;

    tribe = native - 4;
    set_tribe(tribe);
    set_colony(colony);
    cnk = g_cur_colony_rec->nation;
    popup_say(0, get_name(native));
    set_name_slot(1, g_cur_colony_rec->name);
    defence = 1;
    defence += (int16_t)(building_level(BUILDING_STOCKADE) * 3);
    random_activate(g_random_seed);
    roll = rand_range(0, 12) - 1;
    if (cnk < 4 && nation_is_human(cnk))
        roll += g_game.difficulty - 2;
    if (roll >= defence || force != 0) {
        what = rand_range(1, 4);
        if (((2 - g_game.difficulty) * 40) > g_game.turn_counter && g_game.difficulty <= 1
            && (what == RAID_BURN || what == RAID_SHIP))
            what = RAID_FAILED;
        if (what == RAID_BURN) {
            if (rand_range(0, 8) > (cnk < 4 && nation_is_human(cnk) ? g_game.difficulty : 1) + 2)
                what = RAID_STORES;
            if (has_building(BUILDING_FORT))
                what = RAID_STORES;
        }
        if (what == RAID_GOLD && has_building(BUILDING_STOCKADE))
            what = RAID_STORES;
        if (what == RAID_SHIP && has_building(BUILDING_FORTRESS))
            what = RAID_FAILED;
        if (what == RAID_STORES && has_building(BUILDING_STOCKADE) && rand_range(0, 8) > g_game.difficulty)
            what = RAID_FAILED;
        switch (what) {
        case RAID_STORES:
            tries = 0;
            do {
                tries++;
                goods = rand_range(0, 15);
                if (g_cur_tribe_rec->horse_herds == 0 && tries == 1 && g_cur_colony_rec->stock[goods] > 52
                    && rand_range(0, 1) == 0)
                    goods = GOODS_HORSES;
                if (goods == GOODS_MUSKETS
                    && (int16_t)(rand_range(0, 200) - (g_game.difficulty * tries)) > g_game.turn_counter)
                    continue;
            } while (tries < 100 && g_cur_colony_rec->stock[goods] < 10);
            if (tries >= 100)
                what = RAID_FAILED;
            break;
        case RAID_BURN:
            tries = 0;
            kind = get_production_class(g_cur_colony_rec->item, 0);
            do {
                valid = 1;
                tries++;
                building = rand_range(0, 41);
                if (building == BUILDING_CARPENTERS_SHOP)
                    valid = 0;
                if (base_building(building) == BUILDING_TOWN_HALL)
                    valid = 0;
                if (kind == 1 && base_building(building) == base_building(g_cur_colony_rec->item))
                    valid = 0;
                if (building == BUILDING_BLACKSMITHS_HOUSE || building == BUILDING_WEAVERS_HOUSE
                    || building == BUILDING_TOBACCONISTS_HOUSE || building == BUILDING_RUM_DISTILLERS_HOUSE
                    || building == BUILDING_STOCKADE || building == BUILDING_FORT
                    || building == BUILDING_FORTRESS || building == BUILDING_FUR_TRADERS_HOUSE)
                    valid = 0;
            } while (tries < 100 && (has_building(building) == 0 || valid == 0));
            if (tries >= 100 || valid == 0) {
                what = RAID_FAILED;
            } else {
                do {
                    valid = 1;
                    up = g_buildings[building].next_level;
                    if (up >= 0 && has_building(up)) {
                        building = up;
                        valid = 0;
                    }
                } while (valid == 0);
            }
            break;
        case RAID_SHIP:
            unit = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
            if (any_ship_in_stack(unit)) {
                while (!unit_is_ship(unit))
                    unit = next_unit(unit);
            } else
                what = RAID_FAILED;
            break;
        case RAID_GOLD:
            gold = g_nations[cnk].gold;
            gold = (int32_t)g_cur_colony_rec->pop * gold / ((int32_t)g_nation_population[cnk] + 1) + 10;
            gold = min(gold, 32767L);
            gold = rand_range(50, (int16_t)gold);
            if (g_nations[cnk].gold < gold || gold < 50)
                what = RAID_FAILED;
            break;
        }
    } else
        what = RAID_FAILED;
    popup_say(3, get_adjective(cnk));
    if ((cnk >= 4 || !nation_is_human(cnk)) && what != RAID_FAILED)
        popm(LIT("RAIDWREAK"), DUDE_SCOUT);
    if (cnk < 4 && nation_is_human(cnk)) {
        if (what == RAID_FAILED)
            set_mood(2);
        else
            force_music(SOUND_MUSIC_INDIAN_VICTORY);
    }
    switch (what) {
    case RAID_STORES:
        if (g_cur_colony_rec->stock[goods] == 0)
            break;
        popup_say(2, g_goods_name_word[goods]);
        take = min(g_cur_colony_rec->stock[goods] >> 1, 10);
        take = rand_range(take, g_cur_colony_rec->stock[goods] >> 1);
        take = min(g_cur_colony_rec->stock[goods], take);
        take = max(take, 1);
        g_cur_colony_rec->stock[goods] -= take;
        if (cnk < 4 && nation_is_human(cnk)) {
            sound_play(SOUND_GUNWHOOP);
            popm(LIT("RAIDSTORES"), DUDE_COLONY);
        }
        if (goods == GOODS_HORSES) {
            g_cur_tribe_rec->horse_herds++;
            g_cur_tribe_rec->horses += 25;
        }
        if (goods == GOODS_MUSKETS) {
            g_cur_tribe_rec->muskets++;
            if (take >= 50)
                g_cur_tribe_rec->muskets++;
        }
        if ((get_treaty(g_cur_tribe_nation, cnk) & 2) == 0)
            piss_off(tribe, cnk, -4, 0);
        break;
    case RAID_BURN:
        popup_say(2, g_buildings[building].name);
        if (building == BUILDING_WAREHOUSE) {
            g_cur_colony_rec->warehouses--;
            if (g_cur_colony_rec->warehouses == 0)
                set_building(BUILDING_WAREHOUSE, 0);
            else
                popup_say(2, g_buildings[BUILDING_WAREHOUSE_EXPANSIONS].name);
        } else if (building == BUILDING_CAPITOL) {
            g_cur_colony_rec->capitols--;
            if (g_cur_colony_rec->capitols == 0)
                set_building(BUILDING_CAPITOL, 0);
            popup_say(2, g_buildings[BUILDING_CAPITOL_EXPANSION].name);
        } else {
            if (g_buildings[building].prev_level < 0) {
                job = job_of_building(building);
                if (job >= 0) {
                    for (jk = 0; jk < g_cur_colony_rec->pop; jk++)
                        if (get_job(jk) == job)
                            set_job(jk, JOB_CARPENTER);
                }
            }
            set_building(building, 0);
        }
        if (cnk < 4 && nation_is_human(cnk)) {
            sound_play(SOUND_FIRE1);
            popm(LIT("RAIDBURN"), DUDE_COLONY);
        }
        if ((get_treaty(g_cur_tribe_nation, cnk) & 2) == 0)
            piss_off(tribe, cnk, -12, 0);
        break;
    case RAID_SHIP:
        popup_say(2, unit_type_of(unit).name);
        if (cnk < 4 && nation_is_human(cnk)) {
            sound_play(SOUND_BIGEXPLO);
            sound_play(SOUND_BOARD);
            popm(LIT("RAIDSHIP"), DUDE_COLONY);
        }
        special_kill(unit, -1, 1, g_units[unit].x, g_units[unit].y);
        if ((get_treaty(g_cur_tribe_nation, cnk) & 2) == 0)
            piss_off(tribe, cnk, -16, 0);
        break;
    case RAID_GOLD:
        g_text_args[0] = gold;
        g_nations[cnk].gold -= gold;
        if (cnk < 4 && nation_is_human(cnk)) {
            sound_play(SOUND_WHOOP);
            popm(LIT("RAIDGOLD"), DUDE_COLONY);
        }
        if ((get_treaty(g_cur_tribe_nation, cnk) & 2) == 0)
            piss_off(tribe, cnk, -8, 0);
        break;
    default:
        if (cnk < 4 && nation_is_human(cnk)) {
            sound_play(91);
            popm(LIT("RAIDNOTHING"), DUDE_COLONY);
        }
        break;
    }
    g_settlements[settlement].anger[cnk] = 0;
}

int16_t next_improve(int16_t job)
{
    int16_t r;

    r = 21;
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && job == JOB_SOLDIER)
        r = -1;
    if (job == JOB_CRIMINAL)
        r = 25;
    if (job == JOB_INDENTURED_SERVANT)
        r = 28;
    if (job == JOB_CONVERT)
        r = 27;
    return r;
}

void try_to_improve(int16_t unit, int16_t base, int16_t bonus)
{
    int16_t newspec;
    int16_t odds;
    int16_t spec;

    if (g_units[unit].type != UNIT_SOLDIERS && g_units[unit].type != UNIT_DRAGOONS)
        return;
    if ((int16_t)g_units[unit].spec == JOB_SOLDIER) {
        if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0)
            return;
        if (!(g_nations[g_game.player_nation].flags & 8))
            return;
    } else {
        if (any_spec(g_units[unit].spec))
            return;
    }
    odds = bonus + base;
    if (unit_nation(unit) < 4 && nation_is_human(unit_nation(unit)))
        odds += g_game.difficulty;
    else
        odds -= g_game.difficulty;
    spec = g_units[unit].spec;
    if (spec == JOB_CRIMINAL)
        odds -= 10;
    if (spec == JOB_INDENTURED_SERVANT)
        odds -= 5;
    if (has_father(unit_nation(unit), FATHER_GEORGE_WASHINGTON) == 0 && rand_range(1, odds) > bonus)
        return;
    newspec = next_improve(g_units[unit].spec);
    if (spec == newspec)
        return;
    if (newspec < 0) {
        if (unit_nation(unit) >= 4 || !nation_is_human(unit_nation(unit)))
            return;
        if (g_units[unit].type == UNIT_SOLDIERS)
            g_units[unit].type = UNIT_CONTINENTAL_ARMY;
        else
            g_units[unit].type = UNIT_CONTINENTAL_CAVALRY;
    } else {
        g_units[unit].spec = newspec;
    }
    if (unit_nation(unit) < 4 && nation_is_human(unit_nation(unit))) {
        popup_say(0, unit_type_of(unit).name);
        if (newspec < 0) {
            popm(LIT("CONTINENTAL"), DUDE_MILITARY);
        } else if (newspec == 21) {
            popm(LIT("VETERAN"), DUDE_MILITARY);
        } else {
            popup_say(1, job_desc(spec));
            popup_say(2, job_desc(newspec));
            popm(LIT("VALOR"), DUDE_MILITARY);
        }
    }
}

void free_galleon(int16_t unused) {}

void free_galleon2(int16_t u, int16_t n)
{
    DOS_LOCAL(char, name, [0x50]);
    int16_t r;
    int32_t amount;
    int16_t pct;
    uint16_t treasure;

    treasure = (uint8_t)g_units[u].spec * 100;
    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
        set_text_arg_l(0, treasure);
        popm(LIT("CASHTREASURE"), DUDE_TRADE);
        new_mood(2);
    } else {
        popup_say(0, g_difficulty_words[g_game.difficulty]);
        set_name_slot(1, g_nation_text[n].leader);
        popup_country(2, 0, n);
        set_text_arg_l(0, g_nations[n].tax);
        strcpy(name, LIT("KINGGALLEON"));
        if (has_father(n, FATHER_HERNAN_CORTES))
            strcat(name, LIT("3"));
        else
            strcat(name, LIT_AT("2", 0x1bfb));
        force_music(SOUND_MEETKING);
        r = DECIDE(Ask(Q_TREASURE_TRANSPORT).nation(n).unit(u), show_text_dialog(name));
        if (r != 1)
            return;
        pct = g_nations[n].tax;
        if (has_father(n, FATHER_HERNAN_CORTES) == 0) {
            pct = pct * 2;
            pct = max(pct, (g_game.difficulty + 10) * 5);
        }
        pct = min(pct, 90);
        amount = (int32_t)treasure * pct / 100;
        set_text_arg_l(0, treasure);
        set_text_arg_l(1, pct);
        treasure -= (uint16_t)amount;
        set_text_arg_l(2, treasure);
        popup_say(0, get_adjective(n));
        popup_say(1, g_nation_name_word[n]);
        new_mood(2);
        popm(LIT_AT("LOOTCASH", 0x1bfd), DUDE_TRADE);
        g_nations[n].royal_gold += amount;
    }
    g_nations[n].gold += treasure;
    g_nations[n].net_take += treasure;
    delete_unit(u);
}

/* One fight, as the steps of combat_fight share it. The references are combat_fight's locals that
 * live on the original's stack (DOS_LOCAL): they stay in its frame, and are listed in its order. */
struct Fight {
    int16_t &is_capital;      /* the village struck was its tribe's capital */
    int16_t &colony_taken;    /* a European beat the colony's last defender: the colony is his */
    int16_t &colony;          /* the colony on the defender's square, or -1 */
    int16_t &d_is_ship;       /* the defender is a ship */
    int16_t &sq_nation;       /* the nation whose colony or village is on the defender's square, or -1 */
    int16_t &anation;         /* the attacker's nation: 0-3 the Europeans, 4- the tribes */
    int16_t &won;             /* the attacker won */
    int16_t &atype;           /* the attacker's unit type */
    int16_t &dnation;         /* the defender's nation */
    int16_t &made_defender;   /* the settlement had no unit: one was made to defend it (a colonist, braves) */
    int16_t &village_mission; /* the struck village's mission: its nation, 0x10 a Jesuit's; or -1 */
    int16_t &dtype;           /* the defender's unit type */
    int16_t &destroyed;       /* the colony was burned, or the village destroyed */
    int16_t &raider_removed;  /* the natives won at a colony: the brave is removed after the fight */
    int16_t u;                /* the attacker; after a win, the unit of its side that stays */
    int16_t x, y;             /* the defender's square */
    int16_t show;             /* the fight is shown */
    int16_t real;             /* a fight, not a computer player's estimate of one */
    int16_t a_is_ship = 0;    /* the attacker is a ship */
    int16_t a_home = 0;       /* the attacker's home village (a brave's) */
    int16_t ux = 0, uy = 0;   /* the attacker's square */
    int16_t defender = 0;     /* the defending unit */
    int16_t village = -1;     /* the village on the defender's square, when it had no unit */
    int16_t partial_moves = 0; /* the attacker's moves left when less than a full one (1 or 2), else 0 */
    int16_t victim = 0;        /* the colonist made the colony's defender */
    int16_t victim_spec = 0;   /* and his specialty */
    int16_t roll = 0;          /* the roll, from 1 to attack + defence */
    int16_t raid_forced = 0;   /* braves that lost to a player's artillery: their raid succeeds */
    int16_t took_muskets = 0;  /* the braves beat soldiers and took their muskets */
    int16_t took_horses = 0;   /* the braves beat dragoons or scouts and took their horses */
    int16_t near_colony = 0;   /* the colony nearest the fight, or -1 */
    int16_t x0 = 0, y0 = 0;    /* the rectangle of the map the fight redrew */
    int16_t wl = 0, hl = 0;
};

/* The fight's two strengths, each with every modifier the rules give it, in the order the game
 * applies them: combat_base_strengths, combat_attack_modifiers, combat_defence_modifiers,
 * combat_war_modifiers (what a computer player's estimate weighs), then combat_handicaps (a real
 * fight only). Each modifier sets a bit in g_combat_flags (and g_combat_flags2), [0] the
 * attacker's and [1] the defender's, from which combat_analysis lists it; get_combat and
 * get_defense set the bits of a unit's own (veteran, fortified, terrain, the colony's walls). */
struct CombatStrength {
    int16_t attack;
    int16_t defence;
};

/* The attacker spends its move and the defender's best unit is chosen. With less than a full move
 * left, the attack is at partial strength: a computer player's real attack is called off, the
 * player is asked (HALF). Returns 0 when the attack does not happen. */
static int16_t combat_start(Fight &f)
{
    int16_t moves_left;
    int16_t head;

    f.atype = g_units[f.u].type;
    moves_left = move_rate(f.u) - g_units[f.u].moves_used;
    if (f.real != 0)
        g_units[f.u].moves_used = g_units[f.u].moves_used + 3;
    f.anation = unit_nation(f.u);
    f.a_home = unit_home(f.u);
    f.a_is_ship = unit_is_ship(f.u);
    head = top_unit_in_square(f.x, f.y);
    /* best_defender's second parameter is the attacking unit; the original passes the nation */
    f.defender = best_defender(head, f.anation);
    g_combat_flags[0] = 0;
    g_combat_flags2[0] = 0;
    g_combat_flags[1] = 0;
    g_combat_flags2[1] = 0;
    if (moves_left < 3) {
        f.partial_moves = moves_left;
        if (f.real != 0) {
            if (f.anation >= 4 || !nation_is_human(f.anation))
                return 0;
            set_text_arg_l(0, f.partial_moves);
            if (DECIDE(Ask(Q_ATTACK_PARTIAL_MOVE).nation(f.anation).unit(f.u).amount(f.partial_moves),
                       popm(LIT("HALF"), DUDE_MILITARY))
                != 1)
                return 0;
        }
        if (moves_left == 2)
            g_combat_flags[0] |= 0x100;
        if (moves_left == 1)
            g_combat_flags2[0] |= 8;
    }
    if (f.real != 0)
        end_unit_turn(f.u);
    f.sq_nation = is_city(f.x, f.y);
    f.colony = find_colony(f.x, f.y);
    return 1;
}

/* No unit defends the square: a colony is defended by one of its colonists, taken at random (a
 * soldier with Paul Revere and 50 muskets), a village by its braves, armed and mounted as the
 * tribe is. Returns 0, or the error bad_defense reports: 1 no settlement, 2 no village, 3 no
 * unit could be made. */
static int16_t combat_make_defender(Fight &f)
{
    int16_t fake_defence;
    int16_t portrait;
    int16_t vtype;
    int16_t newunit;

    f.made_defender = 1;
    if (f.sq_nation < 0)
        return 1;
    if (f.colony < 0) {
        f.village = find_village(f.x, f.y);
        if (f.village < 0)
            return 2;
    }
    if (f.colony >= 0) {
        set_colony(f.colony);
        f.victim = rand_range(0, g_cur_colony_rec->pop - 1);
        f.victim_spec = get_specialty(f.victim);
        fake_defence = g_unit_types[UNIT_COLONISTS].defence;
        g_combat_flags[1] |= 0x200;
        portrait = ColonistIcon(f.victim_spec);
        if (has_father(f.sq_nation, FATHER_PAUL_REVERE) && g_cur_colony_rec->stock[GOODS_MUSKETS] >= 50) {
            portrait = 75;
            fake_defence++;
            g_combat_flags[1] |= 0x400;
        }
        newunit = make_fake_unit(portrait, f.x, f.y, f.sq_nation, fake_defence);
        g_units[newunit].spec = f.victim_spec;
    } else {
        set_village(f.village);
        vtype = 19;
        if (g_cur_tribe_rec->muskets != 0)
            vtype++;
        if (g_cur_tribe_rec->horses >= 25)
            vtype += 2;
        f.village_mission = g_cur_settlement_rec->mission;
        fake_defence = g_unit_types[vtype].defence;
        newunit = make_fake_unit(g_unit_types[vtype].icon, f.x, f.y, f.sq_nation, fake_defence);
        unit_type_of(newunit).name = g_unit_types[vtype].name;
    }
    f.defender = newunit;
    if (f.defender < 0)
        return 3;
    return 0;
}

/* The square held no defender the game could find or make: it is reported (bad_defense) and
 * cleared of units, colony and village. */
static void combat_vanish(int16_t x, int16_t y, int16_t show, int16_t fail)
{
    int16_t unit;

    bad_defense(LIT("Bad defense"), x, y, fail);
    if (on_map(x, y) == 0)
        return;
    unit = top_unit_in_square(x, y);
    if (unit >= 0)
        kill_stack(unit);
    unit = find_colony(x, y);
    if (unit >= 0)
        delete_colony(unit);
    unit = find_village(x, y);
    if (unit >= 0)
        delete_village(unit);
    feature_set(x, y, MAP1_UNIT, 0);
    feature_set(x, y, MAP1_SETTLEMENT, 0);
    if (show != 0) {
        DrawMap(0);
        refresh_map(8);
    }
}

/* The defender's side, and the units' own strengths: the defence as get_defense gives it, the
 * attack as get_combat gives it, with the terrain's bonus and half again. */
static void combat_base_strengths(Fight &f, CombatStrength &s)
{
    int16_t was;

    f.dnation = unit_nation(f.defender);
    f.dtype = g_units[f.defender].type;
    s.defence = get_defense(f.defender, f.u);
    f.d_is_ship = unit_is_ship(f.defender);
    s.attack = get_combat(f.u, 1);
    was = s.attack;
    s.attack = (int16_t)((g_terrain_defence + 4) * s.attack) >> 2;
    combat_note(0, NOTE_AMBUSH, was, s.attack); /* opencol: each step for the full analysis */
    was = s.attack;
    s.attack = (int16_t)(s.attack * 3) >> 1;
    combat_note(0, NOTE_ATTACK_BONUS, was, s.attack);
}

/* The attacker's modifiers: a human player's bonus by the difficulty, a partial move's share,
 * artillery in the open (-75%), Spain against the natives' settlements (+50%). */
static void combat_attack_modifiers(Fight &f, CombatStrength &s)
{
    int16_t was;

    was = s.attack;
    if (f.anation < 4 && nation_is_human(f.anation))
        s.attack = (4 - g_game.difficulty) + s.attack;
    combat_note(0, NOTE_DIFFICULTY, was, s.attack); /* opencol: each step for the full analysis */
    was = s.attack;
    if (f.partial_moves != 0)
        s.attack = (int16_t)(s.attack * f.partial_moves) / 3;
    combat_note(0, NOTE_FATIGUE, was, s.attack);
    was = s.attack;
    if (f.sq_nation < 0 && f.atype == UNIT_ARTILLERY
        && ((g_units[f.defender].orders != ORDERS_FORTIFY && g_units[f.defender].orders != ORDERS_FORTIFIED)
            || f.dnation >= 4)) {
        s.attack = s.attack >> 2;
        g_combat_flags[0] |= 0x800;
    }
    combat_note(0, NOTE_ARTILLERY_IN_OPEN, was, s.attack);
    was = s.attack;
    if (f.anation == NATION_SPAIN && f.dnation >= 4 && f.sq_nation >= 0) {
        s.attack += s.attack >> 1;
        g_combat_flags[0] |= 0x1000;
    }
    combat_note(0, NOTE_SPAIN, was, s.attack);
}

/* The defender's modifiers: a human player's bonus by the difficulty, half for a unit that is not
 * a soldier against one that is (on land), artillery in the open (-75%), and artillery in a
 * settlement against the natives (+100%). */
static void combat_defence_modifiers(Fight &f, CombatStrength &s)
{
    int16_t was;

    was = s.defence;
    if (f.dnation < 4 && nation_is_human(f.dnation))
        s.defence = (4 - g_game.difficulty) + s.defence;
    combat_note(1, NOTE_DIFFICULTY, was, s.defence); /* opencol: each step for the full analysis */
    was = s.defence;
    if (f.a_is_ship == 0 && f.d_is_ship == 0 && g_unit_types[f.atype].attack > 1
        && g_unit_types[f.dtype].defence < 2)
        s.defence = s.defence >> 1;
    combat_note(1, NOTE_UNARMED, was, s.defence);
    was = s.defence;
    if (f.sq_nation < 0) {
        if (f.dtype == UNIT_ARTILLERY
            && ((g_units[f.defender].orders != ORDERS_FORTIFY
                 && g_units[f.defender].orders != ORDERS_FORTIFIED)
                || f.dnation >= 4)) {
            g_combat_flags[1] |= 0x800;
            s.defence = s.defence >> 2;
        }
    } else {
        if (f.dtype == UNIT_ARTILLERY && f.anation >= 4) {
            g_combat_flags2[1] |= 1;
            s.defence = s.defence * 2;
        }
    }
    combat_note(1, (g_combat_flags2[1] & 1) ? NOTE_ARTILLERY_VS_RAID : NOTE_ARTILLERY_IN_OPEN, was,
                s.defence);
}

/* The War of Independence, for a European attacker: against a colony, the Crown's (and, after
 * the intervention, everyone's) bombardment (+50%) and the colony's unrest (the share of Tories
 * for the Crown, of rebels for the others); in the open, the Crown's regulars by the difficulty. */
static void combat_war_modifiers(Fight &f, CombatStrength &s)
{
    int16_t soli;
    int16_t bit;
    int16_t was;

    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && f.anation < 4) {
        if (f.colony >= 0) {
            if (g_game.mother_country_idx == f.anation || (g_game.game_flags & GAMEFLAG_INTERVENTION)) {
                g_combat_flags[0] |= 0x8000;
                was = s.attack;
                s.attack += s.attack >> 1;
                combat_note(0, NOTE_BOMBARD, was, s.attack); /* opencol */
            }
            set_colony(f.colony);
            soli = colony_rebel();
            if (g_game.mother_country_idx == f.anation) {
                bit = 2;
                soli = 100 - soli;
            } else
                bit = 4;
            if (soli != 0) {
                g_combat_flags2[0] |= bit;
                was = s.attack;
                s.attack += (int16_t)(s.attack * soli) / 100;
                combat_note(0, g_game.mother_country_idx == f.anation ? NOTE_TORY_UNREST : NOTE_REBEL_UNREST,
                            was, s.attack); /* opencol */
            }
        } else {
            was = s.attack;
            if (g_game.mother_country_idx == f.anation && terrain_is_ocean(f.x, f.y) == 0)
                s.attack += (int16_t)(g_game.difficulty * s.attack) / 20;
            combat_note(0, NOTE_REGULARS, was, s.attack); /* opencol */
        }
    }
}

/* The rules for the player at the two easiest levels, outside the war's fights for a colony and at
 * sea: an attack on the player's colony in the first 80 turns is halved (by a quarter at
 * Discoverer, and stopped at Discoverer when the colony had no soldiers), an attack on the player
 * halved again when a European's or in the first 80 turns; at Discoverer the player's attack
 * doubles. A tribe cannot take a nation's last colony, and a player's colony with half his people
 * defends with 4 more per level below Viceroy. */
static void combat_handicaps(Fight &f, CombatStrength &s)
{
    int16_t was;

    if (g_game.difficulty <= 1) {
        if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0 || f.colony < 0
            || (f.atype >= UNIT_SHIP_FIRST && f.atype <= UNIT_SHIP_LAST)) {
            was = s.attack;
            if (f.dnation < 4 && nation_is_human(f.dnation) && g_game.turn_counter < 80 && f.colony >= 0) {
                if (g_game.difficulty != DIFFICULTY_DISCOVERER)
                    s.attack = s.attack >> 1;
                else
                    s.attack -= s.attack >> 2;
                if (f.made_defender != 0 && g_game.difficulty == DIFFICULTY_DISCOVERER)
                    s.attack = 0;
            }
            combat_note(0, NOTE_EARLY_YEARS, was, s.attack); /* opencol: each step for the full analysis */
            was = s.attack;
            if (f.dnation < 4 && nation_is_human(f.dnation) && (f.anation < 4 || g_game.turn_counter < 80))
                s.attack = s.attack >> 1;
            combat_note(0, NOTE_DIFFICULTY, was, s.attack);
        }
    }
    was = s.attack;
    if (g_game.difficulty == DIFFICULTY_DISCOVERER && f.anation < 4 && nation_is_human(f.anation))
        s.attack = s.attack * 2;
    combat_note(0, NOTE_DIFFICULTY, was, s.attack);
    if (f.colony >= 0) {
        was = s.attack;
        if (f.anation >= 4 && g_nation_colony_count[f.dnation] == 1)
            s.attack = 0;
        combat_note(0, NOTE_LAST_COLONY, was, s.attack);
        was = s.defence;
        if (f.dnation < 4 && nation_is_human(f.dnation)
            && g_colonies[f.colony].pop >= g_pop_by_nation[f.dnation] >> 1)
            s.defence += (int16_t)((4 - g_game.difficulty) << 2);
        combat_note(1, NOTE_MAIN_COLONY, was, s.defence);
    }
}

/* The attacker is set aside (stack_units) at the top of its stack, and the roll decides: the
 * attack wins on a roll up to its strength, of attack + defence. Braves never beat a player's
 * artillery: they lose, and their raid succeeds (resolve_raid). */
static void combat_roll(Fight &f, const CombatStrength &s)
{
    f.ux = g_units[f.u].x;
    f.uy = g_units[f.u].y;
    stack_units(f.u);
    move_to_top(f.u);
    f.roll = rand_range(1, s.attack + s.defence);
    f.won = (f.roll <= s.attack);
    if (f.anation >= 4 && f.dnation < 4 && nation_is_human(f.dnation) && f.atype == UNIT_BRAVES
        && f.dtype == UNIT_ARTILLERY) {
        f.won = 0;
        f.raid_forced = 1;
    }
}

/* The fight on the screen: a tribe's raid on the player shows its woodcut, the combat analysis
 * shows when a player is in the fight (or all is revealed); then the sound of the weapons, unless
 * the woodcut was shown, and the attacker's icon slides at the defender. */
static void combat_show_attack(Fight &f, const CombatStrength &s)
{
    int16_t woodcut_show;
    int16_t slide;

    woodcut_show = 0;
    if (f.anation >= 4 && f.dnation < 4 && nation_is_human(f.dnation)) {
        sound_play(f.atype + 59);
        woodcut_show = woodcut_get(WOODCUT_INDIAN_RAID);
        woodcut(WOODCUT_INDIAN_RAID);
    }
    if ((g_game.game_flags & GAMEFLAG_COMBAT_ANALYSIS)
        && ((f.anation < 4 && nation_is_human(f.anation)) || (f.dnation < 4 && nation_is_human(f.dnation))
            || g_game.reveal_all != 0)) {
        force_map(f.x, f.y);
        if (combat_detail_shown()) /* opencol: every step, the strengths and the odds */
            combat_detail_window(f.u, f.defender, f.x, f.y, g_defence_colony, g_defence_village, s.attack,
                                 s.defence, f.raid_forced);
        else
            combat_analysis(f.u, f.defender, f.ux, f.uy, f.x, f.y, f.anation, f.dnation, g_defence_colony,
                            g_defence_village, s.attack, s.defence, f.roll);
        woodcut_show = 0;
    }
    if (woodcut_show == 0) {
        if (f.a_is_ship != 0)
            sound_play(SOUND_CANNON0);
        else if (f.atype == UNIT_ARTILLERY || f.dtype == UNIT_ARTILLERY)
            sound_play(SOUND_CANNON0);
        else if (f.atype == UNIT_DRAGOONS || f.atype == UNIT_SCOUTS || f.atype == UNIT_CAVALRY
                 || f.atype == UNIT_CONTINENTAL_CAVALRY)
            sound_play(SOUND_DRAGOONS);
        else if (g_unit_types[f.atype].attack > 1 || g_unit_types[f.dtype].attack > 1)
            sound_play(SOUND_BIGGUN);
        else
            sound_play(SOUND_LILGUN);
    }
    slide = 192;
    if (is_city(f.x, f.y) < 0 || f.won != 0)
        slide = slide | 0x10;
    if (unit_nation(f.u) != (uint8_t)g_game.view_nation)
        slide |= 0x20;
    slide_icon(f.u, slide, f.defender, f.ux, f.uy, f.x, f.y);
}

/* A ship attacked by a stronger one may evade, by the two ships' speeds: the attacker goes back to
 * its square (EVASIVE). Returns 1 when the defender evades. */
static int16_t combat_evades(Fight &f)
{
    int16_t r1;
    int16_t r2;

    if (f.a_is_ship != 0 && f.d_is_ship != 0 && g_unit_types[f.dtype].attack < g_unit_types[f.atype].attack) {
        r1 = blockade_speed(f.u);
        r2 = blockade_speed(f.defender);
        if (rand_range(1, r2 + r1) <= r2) {
            relocate_stacked_units(f.u, f.ux, f.uy);
            if (f.show != 0) {
                DrawMapRegion(f.ux, f.uy, 1, 1, 1);
                popup_say(0, get_adjective(f.dnation));
                popup_say(1, g_unit_types[f.dtype].name);
                popup_say(2, get_adjective(f.anation));
                popup_say(3, g_unit_types[f.atype].name);
                popm(LIT("EVASIVE"), DUDE_NAVAL);
            }
            return 1;
        }
    }
    return 0;
}

/* A colony that had no soldiers lost: a European will take it (colony_taken); a tribe kills the
 * colonist, or burns a colony of one, taking its horses and muskets. */
static void combat_strike_colony(Fight &f)
{
    int16_t european;
    int16_t unit;

    european = (f.anation < 4);
    if (g_cur_colony_rec->pop > 1 || european != 0) {
        if (european == 0)
            delete_colonist(f.victim);
        if (f.show != 0) {
            if (f.colony_taken != 0)
                sound_play(SOUND_BIGEXPLO);
            else
                sound_play(SOUND_BOOM3);
        }
    } else {
        unit = top_unit_in_square(f.x, f.y);
        if (unit >= 0)
            special_kill_stack(unit, f.u, f.show, f.x, f.y);
        if (f.show != 0)
            sound_play(SOUND_BOOM3);
        if (f.anation >= 4) {
            set_tribe(f.anation - 4);
            if (g_cur_colony_rec->stock[GOODS_HORSES] != 0)
                g_cur_tribe_rec->horse_herds++;
            if (g_cur_colony_rec->stock[GOODS_MUSKETS] != 0)
                g_cur_tribe_rec->muskets++;
        }
        set_name_slot(3, g_cur_colony_rec->name);
        delete_colony(f.colony);
        f.destroyed = 1;
    }
}

/* A village lost: it shrinks, or at its last it is destroyed (the tribe remembers a player did
 * it), and the attacker's mission there comes out as a missionary. */
static void combat_strike_village(Fight &f)
{
    int16_t unit;

    f.is_capital = g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL;
    if (g_cur_settlement_rec->size > 1) {
        g_cur_settlement_rec->size--;
        if (f.show != 0)
            sound_play(SOUND_LILEXPLO);
    } else {
        if (f.anation < 4 && nation_is_human(f.anation))
            g_cur_tribe_rec->flags |= 0x40;
        delete_village(f.village);
        f.destroyed = 1;
        if (f.show != 0)
            sound_play(SOUND_BOOM3);
        if ((f.village_mission & 0xf) == f.anation) {
            unit = create_unit(UNIT_MISSIONARIES, f.anation, f.x, f.y);
            if (unit >= 0 && (f.village_mission & 0x10))
                g_units[unit].spec = JOB_MISSIONARY;
        }
    }
}

/* opencol (issue #31): a ship beaten at sea dies with its passengers (ship_passengers), as
 * special_kill_stack would kill them; the other ships on its square, and theirs, did not fight.
 * The original killed the whole square (special_kill_stack) */
static void combat_beat_ship(Fight &f)
{
    static int16_t list[UNITS_MAX];
    int16_t n;
    int16_t k;
    int16_t j;

    n = ship_passengers(f.defender, list);
    list[n++] = f.defender;
    for (k = 0; k < n; k++)
        if (special_kill(list[k], f.u, f.show, f.x, f.y)) {
            for (j = k + 1; j < n; j++)
                if (list[j] > list[k])
                    list[j]--;
            if (f.u > list[k])
                f.u--;
        }
}

/* The attacker won: the defender dies (special_kill; the whole stack, special_kill_stack, at sea or
 * by a unit with no attack), or the settlement that had no soldiers is struck; the winner may be
 * promoted (try_to_improve), and braves take the horses or the muskets of the unit they beat. */
static void combat_attacker_wins(Fight &f, const CombatStrength &s)
{
    move_to_bottom(f.u);
    if (f.anation >= 4 && f.colony >= 0 && (g_cur_colony_rec->pop > 1 || f.made_defender == 0)) {
        f.raider_removed = 1;
        g_units[f.u].flags2 |= 0x10;
    }
    if (f.made_defender != 0 && f.colony >= 0 && f.anation < 4)
        f.colony_taken = 1;
    if (f.made_defender == 0) {
        if (f.show != 0) {
            if (f.a_is_ship != 0 || f.atype == UNIT_ARTILLERY)
                sound_play(SOUND_CANNON1);
            else if (f.sq_nation >= 0)
                sound_play(SOUND_BOOM2);
            else
                sound_play(SOUND_LILGUN);
        }
        if (g_unit_types[f.atype].attack != 0 && (f.atype < UNIT_SHIP_FIRST || f.atype > UNIT_SHIP_LAST)
            && (f.dtype < UNIT_SHIP_FIRST || f.dtype > UNIT_SHIP_LAST))
            special_kill(f.defender, f.u, f.show, f.x, f.y);
        else if (f.d_is_ship != 0)
            combat_beat_ship(f);
        else
            special_kill_stack(f.defender, f.u, f.show, f.x, f.y);
    } else if (f.colony >= 0) {
        combat_strike_colony(f);
    } else {
        combat_strike_village(f);
    }
    f.u = top_unit_in_square(-2, -2);
    f.u = bottom_unit(f.u);
    try_to_improve(f.u, s.attack, s.defence);
    if (f.anation >= 4 && f.dnation < 4 && f.made_defender == 0 && f.raider_removed == 0) {
        if ((f.dtype == UNIT_DRAGOONS || f.dtype == UNIT_SCOUTS)
            && (f.atype == UNIT_BRAVES || f.atype == UNIT_ARMED_BRAVES)) {
            f.took_horses = 1;
            g_units[f.u].type = g_units[f.u].type + 2;
            end_unit_turn(f.u);
            g_tribes[f.anation - 4].horse_herds++;
        } else if (f.dtype == UNIT_SOLDIERS && (f.atype == UNIT_MOUNTED_BRAVES || f.atype == UNIT_BRAVES)) {
            f.took_muskets = 1;
            g_units[f.u].type = g_units[f.u].type + 1;
        }
    }
    move_to_bottom(f.u);
}

/* The attacker's side after the fight: a beaten attacker dies with its stack (special_kill_stack;
 * the defender may be promoted first), a brave that won at a colony is removed, and the units left
 * go back to the attacker's square. */
static void combat_return_attackers(Fight &f, const CombatStrength &s)
{
    int16_t unit;

    if (f.won == 0 || f.raider_removed != 0) {
        if (f.won == 0)
            try_to_improve(f.defender, s.defence, s.attack);
        if (f.won == 0)
            special_kill_stack(f.u, f.defender, f.show, f.ux, f.uy);
        else
            kill_stack(f.u);
        unit = top_unit_in_square(-2, -2);
        if (unit >= 0)
            relocate_stacked_units(f.u, f.ux, f.uy);
        if (f.won != 0 && f.show != 0) {
            if (f.a_is_ship != 0)
                sound_play(SOUND_BLTH20);
            else
                sound_play(SOUND_BLTDIRT);
        }
    } else
        relocate_stacked_units(f.u, f.ux, f.uy);
}

/* The two squares redrawn; their rectangle is kept for the redraws that follow. */
static void combat_redraw(Fight &f)
{
    f.x0 = min(f.ux, f.x);
    f.y0 = min(f.uy, f.y);
    f.wl = (f.x + 2) - f.x0;
    f.hl = (f.y + 2) - f.y0;
    if (f.raider_removed == 0 && f.won != 0)
        DrawMapRegion(f.ux, f.uy, 1, 1, 1);
    if (f.won == 0)
        DrawMapRegion(f.x, f.y, 1, 1, 1);
    if (f.destroyed != 0)
        DrawMap(0);
    DrawMapRegion(f.x0, f.y0, f.wl, f.hl, 0);
    refresh_map(8);
}

/* The names the fight's messages share (the attacker's nation, the defender's, the nearest colony
 * or the wilderness), and the player's report of a European's attack on him (EUROPEWIN, EUROPELOSE). */
static void combat_report(Fight &f)
{
    popup_say(0, get_name(f.anation));
    popup_say(1, get_adjective(f.dnation));
    f.near_colony = find_close_colony(f.x, f.y, -1, -1);
    if (f.near_colony >= 0) {
        if (f.destroyed == 0)
            set_name_slot(3, g_cur_colony_rec->name);
    } else
        popup_say(3, g_misc_words[MISC_WILDERNESS]);
    if (f.anation < 4 && f.dnation < 4 && nation_is_human(f.dnation) && f.destroyed == 0
        && f.colony_taken == 0) {
        if (f.made_defender != 0)
            popup_say(2, job_name(f.victim_spec));
        else
            popup_say(2, g_unit_types[f.dtype].name);
        if (f.won != 0) {
            popup_say(4, g_misc_words[MISC_DEFEAT]);
            popm(LIT("EUROPEWIN"), DUDE_MILITARY);
        } else {
            if (f.dtype < UNIT_CONTINENTAL_CAVALRY)
                popup_say(4, g_misc_words[MISC_DEFEAT]);
            else
                popup_say(4, g_misc_words[MISC_DEFEATS]);
            force_mood(MOOD_MILITARY);
            popm(LIT("EUROPELOSE"), DUDE_MILITARY);
        }
    }
}

/* A captured colony changes hands: its nation's counts, a third of its bells lost, the land around
 * it; in the war, the Crown's taking one begins the war (GAMEFLAG_WAR_BEGUN, HOWTOWIN for the
 * player), and the Crown's units next to it take it for their home. */
static void combat_hand_over_colony(Fight &f)
{
    int16_t dire;
    int16_t nxb;
    int16_t nyb;
    int16_t unit;

    if (f.anation < 4 && nation_is_human(f.anation))
        force_mood(MOOD_MILITARY);
    else if (f.dnation < 4 && nation_is_human(f.dnation))
        force_mood(1);
    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
        if (g_game.mother_country_idx == f.anation)
            g_game.game_flags |= 0x40;
        if (g_game.player_nation == f.anation && (g_game.hint_flags & 1) == 0) {
            g_game.hint_flags |= 1;
            popm(LIT("HOWTOWIN"), DUDE_MILITARY);
        }
    }
    g_nation_colony_count[g_cur_colony_rec->nation]--;
    g_pop_by_nation[g_cur_colony_rec->nation] -= g_cur_colony_rec->pop;
    g_cur_colony_rec->nation = f.anation;
    g_nation_colony_count[g_cur_colony_rec->nation]++;
    g_pop_by_nation[g_cur_colony_rec->nation] += g_cur_colony_rec->pop;
    g_cur_colony_rec->bells = g_cur_colony_rec->bells * 2 / 3;
    for (dire = 0; dire < 8; dire++) {
        nxb = g_dir_dx[dire] + f.x;
        nyb = g_dir_dy[dire] + f.y;
        if (is_anything(nxb, nyb) < 0)
            owner_set(nxb, nyb, f.anation);
    }
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && g_game.mother_country_idx == f.anation) {
        for (dire = 0; dire < 8; dire++) {
            nxb = g_dir_dx[dire] + f.x;
            nyb = g_dir_dy[dire] + f.y;
            unit = top_unit_in_square(nxb, nyb);
            if (unit < 0)
                continue;
            if (unit_nation(unit) != (uint8_t)f.anation)
                continue;
            /* unit 0 is skipped: the original's test */
            while (unit > 0) {
                unit_home(unit) = g_cur_colony_idx;
                unit = next_unit(unit);
            }
        }
    }
}

/* The winner moves into the defender's square, the units left there beaten first
 * (special_kill_stack): a ship's victory at sea, or a colony taken (captured). */
static void combat_take_square(Fight &f, int16_t captured)
{
    int16_t unit;
    int16_t slide;

    stack_units(f.u);
    move_to_bottom(f.u);
    unit = top_unit_in_square(f.x, f.y);
    special_kill_stack(unit, f.u, f.show, f.x, f.y);
    f.u = top_unit_in_square(-2, -2);
    f.u = bottom_unit(f.u);
    if (f.show != 0) {
        if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
            force_mood(MOOD_INDEPENDENCE);
        slide = 192;
        if (unit_nation(f.u) != (uint8_t)g_game.view_nation)
            slide |= 0x20;
        slide_icon(f.u, slide, -1, f.ux, f.uy, f.x, f.y);
    }
    relocate_stacked_units(f.u, f.x, f.y);
    owner_set(f.x, f.y, f.anation);
    if (captured != 0)
        combat_hand_over_colony(f);
    if (f.show != 0)
        DrawMapRegion(f.x0, f.y0, f.wl, f.hl, 1);
}

/* A colony taken, when the fight is shown: outside the war the loser's treasury pays the winner
 * the colony's share of its people, the two nations' war and relations change, the message
 * (CAPTURED), and the player who took it sees the colony. */
static void combat_colony_captured(Fight &f)
{
    int16_t popsum;
    int16_t cij;
    int32_t gold;

    popup_say(0, get_name(f.anation));
    set_name_slot(2, g_cur_colony_rec->name);
    popsum = g_cur_colony_rec->pop;
    for (cij = 0; cij < g_game.colony_count; cij++) {
        if ((char)g_colonies[cij].nation == (char)f.dnation)
            popsum += g_colonies[cij].pop;
    }
    popsum = max(popsum, 1);
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0) {
        gold = (int32_t)g_cur_colony_rec->pop * g_nations[f.dnation].gold / popsum;
        g_nations[f.dnation].gold -= gold;
        g_nations[f.anation].gold += gold;
        set_text_arg_l(0, gold);
    }
    g_game.war_started[f.anation] = 0;
    g_game.war_started[f.dnation] = 0;
    if (g_nations[f.anation].rel[f.dnation] & 2)
        g_nations[f.anation].rel[f.dnation] &= ~2;
    else
        g_nations[f.dnation].rel[f.anation] |= 2;
    if ((f.dnation < 4 && nation_is_human(f.dnation)) || (f.anation < 4 && nation_is_human(f.anation))) {
        if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
            popm(LIT("CAPTURED3"), DUDE_MILITARY);
        else
            popm(LIT("CAPTURED"), DUDE_MILITARY);
    } else
        popm(LIT("CAPTURED2"), DUDE_TRADE);
    if (f.anation < 4 && nation_is_human(f.anation))
        colony_show(f.colony);
}

/* After a fight between Europeans: a burned colony's message (BURNED); a colony taken or a ship
 * beaten at sea, the winner moves in; a colony taken is reported. */
static void combat_europeans_aftermath(Fight &f)
{
    int16_t captured;
    int16_t ship_victory;

    captured = (f.colony_taken != 0 && f.destroyed == 0);
    ship_victory = (f.a_is_ship != 0 && f.d_is_ship != 0 && f.won != 0);
    if (ship_victory != 0 && is_unit(f.x, f.y) >= 0)
        ship_victory = 0; /* opencol: the ships that did not fight keep their square (issue #31) */
    if (f.destroyed != 0) {
        popup_say(0, get_name(f.anation));
        popup_say(1, get_name(f.dnation));
        if (f.dnation < 4 && nation_is_human(f.dnation)) {
            force_mood(1);
            woodcut(WOODCUT_COLONY_BURNING);
            popm(LIT("BURNED"), DUDE_MILITARY);
        } else if (f.anation < 4 && nation_is_human(f.anation)) {
            force_mood(MOOD_MILITARY);
            popm(LIT("BURNED2"), DUDE_MILITARY);
        } else
            popm(LIT("BURNED3"), DUDE_TRADE);
    }
    if (captured != 0 || ship_victory != 0)
        combat_take_square(f, captured);
    if (captured != 0 && f.show != 0)
        combat_colony_captured(f);
}

/* After a tribe's attack on a European: braves that lost next to a colony raid it (resolve_raid);
 * else their village's anger with the defender is spent, the player is told (INDIANBURNCOLONY,
 * INDIANWINCOLONY, INDIANWIN, INDIANLOSE), and the defender's nation angers the tribe by what it
 * lost. buff holds the INDIANWIN message's name. */
static void combat_native_attack_aftermath(Fight &f, char *buff)
{
    int16_t delta;

    set_tribe(f.anation - 4);
    if (f.near_colony >= 0 && g_nearest_dist == 0 && f.won == 0)
        resolve_raid(f.anation, f.near_colony, f.a_home, f.raid_forced, f.atype);
    else {
        delta = 0;
        g_settlements[f.a_home].anger[f.dnation] = 0;
        if (f.made_defender != 0) {
            popup_say(2, job_name(f.victim_spec));
            if (f.destroyed != 0) {
                if (f.dnation < 4 && nation_is_human(f.dnation)) {
                    sound_play(SOUND_FIRE1);
                    force_music(SOUND_MUSIC_INDIAN_VICTORY);
                    woodcut(WOODCUT_COLONY_BURNING);
                }
                if (f.dnation < 4 && nation_is_human(f.dnation))
                    popm(LIT("INDIANBURNCOLONY"), DUDE_MILITARY);
                else
                    popm(LIT("INDIANBURNCOLONY2"), DUDE_SCOUT);
                delta = -50;
            } else {
                if (f.dnation < 4 && nation_is_human(f.dnation)) {
                    force_music(SOUND_MUSIC_INDIAN_VICTORY);
                    popm(LIT("INDIANWINCOLONY"), DUDE_MILITARY);
                } else
                    popm(LIT("INDIANWINCOLONY2"), DUDE_SCOUT);
                delta = (f.dnation < 4 && nation_is_human(f.dnation) ? g_game.difficulty : 0) - 10;
            }
        } else {
            if (f.made_defender != 0)
                popup_say(2, job_name(f.victim_spec));
            else
                popup_say(2, g_unit_types[f.dtype].name);
            if (f.won != 0) {
                strcpy(buff, LIT("INDIANWIN0"));
                if (f.took_muskets != 0)
                    buff[9] = '1';
                if (f.took_horses != 0)
                    buff[9] = '2';
                if (f.took_muskets != 0 || f.took_horses != 0)
                    popup_say(4, get_adjective(f.anation));
                if (f.dnation < 4 && nation_is_human(f.dnation)) {
                    force_music(SOUND_MUSIC_INDIAN_VICTORY);
                    popm(buff, DUDE_MILITARY);
                }
                delta = (f.dnation < 4 && nation_is_human(f.dnation) ? g_game.difficulty >> 1 : 0) - 5;
            } else {
                if (f.dtype < UNIT_CONTINENTAL_CAVALRY)
                    popup_say(4, g_misc_words[MISC_DEFEAT]);
                else
                    popup_say(4, g_misc_words[MISC_DEFEATS]);
                if (f.dnation < 4 && nation_is_human(f.dnation)) {
                    force_mood(MOOD_MILITARY);
                    popm(LIT("INDIANLOSE"), DUDE_MILITARY);
                }
            }
        }
        if (delta != 0 && !(get_treaty(g_cur_tribe_nation, f.dnation) & 2))
            piss_off(g_cur_tribe, f.dnation, delta, 0);
    }
}

/* A village the attacker had a mission in, struck: its people may join him as converts
 * (INDIANSLAVES), likelier with a Jesuit, for Spain, with Juan de Sepulveda, less with Bartolome
 * de las Casas. Returns 1 when they do. */
static int16_t combat_take_converts(Fight &f)
{
    int16_t chance;
    int16_t converted;
    int16_t unit;

    converted = 0;
    if (f.made_defender != 0 && f.village_mission >= 0 && (f.village_mission & 0xf) == f.anation) {
        chance = 4;
        if (f.village_mission & 0x10)
            chance += 4;
        if (f.anation == NATION_SPAIN)
            chance += 4;
        if (has_father(f.anation, FATHER_JUAN_DE_SEPULVEDA))
            chance += 4;
        if (has_father(f.anation, FATHER_BARTOLOME_DE_LAS_CASAS))
            chance -= 4;
        converted = (rand_range(0, 12) < chance);
        if (converted != 0) {
            if (f.anation < 4 && nation_is_human(f.anation)) {
                popup_say(0, get_name(f.dnation));
                popup_say(1, get_adjective(f.anation));
                popm(LIT("INDIANSLAVES"), DUDE_MILITARY);
            }
            unit = create_unit(UNIT_COLONISTS, f.anation, f.ux, f.uy);
            if (unit >= 0) {
                g_units[unit].spec = JOB_CONVERT;
                if (f.show != 0 && f.destroyed == 0) {
                    DrawMapRegion(f.x0, f.y0, f.wl, f.hl, 0);
                    refresh_map(8);
                }
            }
        }
    }
    return converted;
}

/* A village destroyed: its treasure, by the tribe's level, more for a capital, with Hernan Cortes
 * and for Spain, comes as a treasure train (LOOT), or there is none (LOOT2). converted: converts
 * joined (combat_take_converts), so the map is refreshed. */
static void combat_loot_village(Fight &f, int16_t converted)
{
    int16_t cortes;
    int16_t spain;
    int16_t chance;
    int16_t gift;
    int16_t kind;
    int16_t unit;

    if (f.anation < 4 && nation_is_human(f.anation))
        force_mood(MOOD_MILITARY);
    villages_burned(&g_nations[f.anation])++;
    set_tribe(f.dnation - 4);
    cortes = has_father(f.anation, FATHER_HERNAN_CORTES);
    spain = (f.anation == NATION_SPAIN);
    gift = 0;
    switch (g_cur_tribe_rec->level) {
    case LEVEL_SEMI_NOMADIC:
        chance = spain != 0 ? 3 : 6;
        if (rand_range(0, chance) == 0 || f.is_capital != 0 || cortes != 0)
            gift = rand_range(2, 4);
        if (f.is_capital != 0)
            gift = gift * 2;
        if (cortes != 0)
            gift += gift >> 1;
        break;
    case LEVEL_AGRARIAN:
        /* the chance is computed and not used: the roll is 0 to 2 for everyone */
        chance = spain != 0 ? 1 : 2;
        if (rand_range(0, 2) == 0 || f.is_capital != 0 || cortes != 0)
            gift = rand_range(3, 8);
        if (f.is_capital != 0)
            gift = gift * 2;
        if (cortes != 0)
            gift += gift >> 1;
        break;
    case LEVEL_ADVANCED:
        gift = ((f.is_capital != 0 ? rand_range(4, 10) : rand_range(2, 6)) + (cortes != 0 ? 6 : 0)
                + (spain != 0 ? 3 : 0))
            * 10;
        break;
    case LEVEL_CIVILIZED:
        gift = rand_range(0, 4) + 2;
        gift = ((f.is_capital != 0 ? 25 : 16) + (cortes != 0 ? 10 : 0) + (spain != 0 ? 5 : 0)) * gift;
        break;
    }
    kind = f.is_capital != 0 ? 4 : g_cur_tribe_rec->level;
    popup_say(0, get_adjective(f.anation));
    popup_say(1, get_adjective(f.dnation));
    popup_say(2, g_level[kind].settlement);
    if (gift != 0) {
        unit = create_unit(UNIT_TREASURE_TRAIN, f.anation, f.x, f.y);
        if (unit >= 0) {
            g_units[unit].spec = gift;
            set_text_arg_l(0, (int16_t)(gift * 100));
            force_mood(2);
            popm(LIT("LOOT"), DUDE_MILITARY);
            free_galleon(f.anation);
        } else
            gift = 0;
    } else
        popm(LIT("LOOT2"), DUDE_MILITARY);
    if (f.show != 0) {
        DrawMapRegion(f.x0, f.y0, f.wl, f.hl, 0);
        if (gift != 0 || converted != 0)
            refresh_map(8);
    }
}

/* A tribe's capital destroyed: the tribe's anger with the attacker falls to 15 at most, its
 * villages' anger with him is gone, and the player is told (INDIANBOW). */
static void combat_capital_destroyed(Fight &f)
{
    int16_t delta;
    int16_t cij;

    delta = 15 - pissed(g_cur_tribe, f.anation);
    if (delta < 0)
        piss_off(g_cur_tribe, f.anation, delta, 0);
    for (cij = 0; cij < g_game.settlement_count; cij++) {
        if ((char)g_settlements[cij].owner == (char)g_cur_tribe)
            g_settlements[cij].anger[f.anation] = 0;
    }
    if (f.anation < 4 && nation_is_human(f.anation)) {
        popup_say(0, get_adjective(f.dnation));
        popup_say(1, get_adjective(f.anation));
        popi(LIT("INDIANBOW"), g_cur_tribe);
    }
}

/* A European beat a village: converts, its treasure when it was destroyed, a capital's surrender. */
static void combat_village_aftermath(Fight &f)
{
    int16_t converted;

    converted = combat_take_converts(f);
    if (f.destroyed != 0)
        combat_loot_village(f, converted);
    if (f.destroyed != 0 && f.is_capital != 0)
        combat_capital_destroyed(f);
}

/* Unit u attacks the square (x, y): the defender is found, or made for a settlement without one;
 * the two strengths are computed with every modifier (CombatStrength); for a computer player's
 * estimate (real 0) the odds are returned, attack * 8 / (defence + 1). Else the roll decides, and
 * the outcome is applied: the units killed or promoted, settlements struck, burned or taken,
 * treasure, converts, the tribes' anger, the messages; show: the fight is shown. */
int16_t combat_fight(int16_t u, int16_t x, int16_t y, int16_t show, int16_t real)
{
    DOS_LOCAL(int16_t, is_capital, );
    DOS_LOCAL(int16_t, colony_taken, );
    DOS_LOCAL(int16_t, colony, );
    DOS_LOCAL(int16_t, d_is_ship, );
    DOS_LOCAL(int16_t, sq_nation, );
    DOS_LOCAL(int16_t, anation, );
    DOS_LOCAL(int16_t, won, );
    DOS_LOCAL(int16_t, atype, );
    DOS_LOCAL(int16_t, dnation, );
    DOS_LOCAL(int16_t, made_defender, );
    DOS_LOCAL(int16_t, village_mission, );
    DOS_LOCAL(char, buff, [0x50]);
    DOS_LOCAL(int16_t, dtype, );
    DOS_LOCAL(int16_t, destroyed, );
    DOS_LOCAL(int16_t, raider_removed, );
    /* the locals above, in their order, then the parameters */
    Fight f = {
        is_capital,    colony_taken,    colony, d_is_ship, sq_nation,      anation, won, atype, dnation,
        made_defender, village_mission, dtype,  destroyed, raider_removed, u,       x,   y,     show,
        real,
    };
    CombatStrength s = {};
    int16_t fail;

    colony_taken = 0;
    destroyed = 0;
    made_defender = 0;
    colony = -1;
    village_mission = -1;
    raider_removed = 0;
    if (combat_start(f) == 0)
        return 0;
    if (f.defender < 0) {
        fail = combat_make_defender(f);
        if (fail != 0) {
            combat_vanish(x, y, show, fail);
            return 0;
        }
    }
    combat_base_strengths(f, s);
    combat_attack_modifiers(f, s);
    combat_defence_modifiers(f, s);
    combat_war_modifiers(f, s);
    if (real == 0) {
        if (made_defender != 0)
            blow_fake_unit();
        return (int16_t)(s.attack * 8) / ((int16_t)(s.defence + 1));
    }
    combat_handicaps(f, s);
    combat_roll(f, s);
    if (show != 0)
        combat_show_attack(f, s);
    if (combat_evades(f) != 0)
        return 0;
    if (made_defender != 0)
        blow_fake_unit();
    if (won != 0)
        combat_attacker_wins(f, s);
    combat_return_attackers(f, s);
    if (show != 0)
        combat_redraw(f);
    combat_report(f);
    if (anation < 4 && dnation < 4)
        combat_europeans_aftermath(f);
    if (anation >= 4 && dnation < 4)
        combat_native_attack_aftermath(f, buff);
    if (anation < 4 && dnation >= 4 && won != 0)
        combat_village_aftermath(f);
    return 0; /* reached only when real != 0, whose callers ignore the value (the original's AX) */
}

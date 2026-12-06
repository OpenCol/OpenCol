/* map/lost_city.cpp -- Lost City Rumours.
 *
 * From decomp/src/ovl18_61454. */
#include "port.h"
#include "map/map.h"
#include "combat/combat.h"
#include "europe/europe.h"
#include "lib/lib.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"

/* lost_city_exploration's end on every path: the human's map shows what the rumour changed. */
static void lost_city_redraw(int16_t human, int16_t redraw, int16_t mapchange, int16_t x, int16_t y)
{
    if (human && redraw) {
        DrawMapRegion(x - 3, y - 3, 7, 7, !mapchange);
        if (mapchange != 0)
            refresh_map(8);
    }
}

void lost_city_exploration(int16_t unit, int16_t x, int16_t y)
{
    DOS_LOCAL(int16_t, roll, );
    int16_t human;
    int16_t outcome;
    int16_t flag;
    int16_t mapchange;
    int16_t terrain;
    DOS_LOCAL(int16_t, redraw, );
    int16_t newu7;
    int16_t village;
    int16_t gold;
    int16_t i;
    int16_t rerollsj;
    DOS_LOCAL(char, buf, [20]);
    DOS_LOCAL(int16_t, answer, );
    int16_t kind;
    int16_t alarm;
    DOS_LOCAL(int16_t, scout, );
    int16_t treasure;
    DOS_LOCAL(int16_t, tribe, );
    DOS_LOCAL(int16_t, desoto, );

    redraw = 0;
    answer = 1;
    alarm = 0;
    gold = 0;
    desoto = 0;
    treasure = 0;
    mapchange = 0;
    rerollsj = 0;
    if (g_game.turn_nation == g_game.view_nation && g_game.turn_nation < 4
        && nation_is_human(g_game.turn_nation))
        human = 1;
    else
        human = 0;
    scout = g_units[unit].type == UNIT_SCOUTS;
    if (scout != 0 && g_units[unit].spec == JOB_SCOUT)
        scout++;
    if (has_father(g_game.turn_nation, FATHER_HERNANDO_DE_SOTO) && scout != 0) {
        desoto = 1;
        scout++;
    }
    g_rumours_seen++;
    random_activate(g_random_seed);
    /* the outcome: with de Soto, one he spares the explorer is rolled again */
    for (;;) {
        outcome = rand_range(1, 9);
        rerollsj = min((int16_t)(rerollsj + 1), 3);
        outcome = max(rerollsj, outcome);
        roll = rand_range(1, 100) + (scout * 10);
        terrain = terrain_at(x, y);
        if (outcome == RUMOUR_VANISHED && rand_range(1, scout + 1) != 1) {
            if (desoto != 0)
                continue;
            outcome = RUMOUR_NOTHING;
        }
        if (outcome == RUMOUR_HOLY_SHRINES && rand_range(1, scout + 1) != 1) {
            if (desoto != 0)
                continue;
            outcome = RUMOUR_NOTHING;
        }
        if (outcome == RUMOUR_FOUNTAIN_OF_YOUTH) {
            flag = terrain < 24 && (terrain & 7) >= 4;
            if ((flag == 0 || g_rumours_seen < 4) && desoto == 0) {
                if (roll <= 10)
                    outcome = RUMOUR_VANISHED;
                else
                    outcome = RUMOUR_NOTHING;
            }
            if (g_game.game_flags & 1)
                outcome = RUMOUR_CIBOLA;
        }
        if (outcome == RUMOUR_CIBOLA) {
            flag = terrain == TERRAIN_MOUNTAINS || terrain == TERRAIN_HILLS
                || (terrain < 24 && (terrain & 7) == 1);
            if (desoto != 0 && rand_range(0, 2) == 0)
                flag = 1;
            if (flag == 0 || g_rumours_seen < 1 || g_treasures_found >= 7) {
                if (roll <= 10)
                    outcome = RUMOUR_VANISHED;
                else if (roll < 25)
                    outcome = RUMOUR_HOLY_SHRINES;
                else
                    outcome = RUMOUR_NOTHING;
            } else {
                treasure = rand_range(1, 20) + ((scout + 2) * 10);
                unit = create_unit(UNIT_TREASURE_TRAIN, unit_nation(unit), g_units[unit].x, g_units[unit].y);
                if (unit < 0) {
                    lost_city_redraw(human, redraw, mapchange, x, y);
                    return;
                }
                g_units[unit].spec = treasure;
                redraw = mapchange = 1;
                g_treasures_found++;
                free_galleon(unit_nation(unit));
            }
        }
        if (outcome == RUMOUR_HOLY_SHRINES) {
            if (desoto != 0)
                continue;
            village = find_close_village(g_units[unit].x, g_units[unit].y, -1, -1);
            if (village <= 2) {
                tribe = g_cur_tribe;
                alarm = rand_range(1, 6) + (g_game.difficulty - scout + 1) * 5;
                popup_say(0, get_adjective(g_cur_tribe_nation));
                if ((get_treaty(g_game.turn_nation, g_cur_tribe_nation) & TREATY_CONTACT) == 0) {
                    tribe = -1;
                    outcome = RUMOUR_NOTHING;
                }
            } else
                outcome = RUMOUR_NOTHING;
        }
        if (outcome == RUMOUR_RUINS) {
            gold = ((rand_range(1, 8) + rand_range(1, 8)) + rand_range(1, 8)) * 10;
            if (scout != 0)
                gold = (int16_t)((scout + 2) * gold) >> 1;
        }
        if (outcome == RUMOUR_TRIBE_GIFT)
            gold = (((rand_range(1, 10) + rand_range(1, 10)) + rand_range(1, 10)) + rand_range(1, 10)) * 2;
        if (outcome == RUMOUR_SURVIVORS) {
            g_name_slots__char[0] = 0;
            popup_country(0, 0, g_game.turn_nation);
        }
        if (outcome == RUMOUR_VANISHED) {
            if (g_nation_population[g_game.turn_nation] <= 4
                && g_nation_colony_count[g_game.turn_nation] <= 2)
                outcome = RUMOUR_NOTHING;
            if (g_units[unit].type == UNIT_PIONEERS && g_nation_population[g_game.turn_nation] <= 8
                && rand_range(1, 2) == 1)
                outcome = RUMOUR_NOTHING;
            if (!(g_nation_text[g_game.turn_nation].once_flags & 0x40)) {
                g_nation_text[g_game.turn_nation].once_flags |= 0x40;
                outcome = RUMOUR_BURIAL_MOUNDS;
            }
        }
        if (outcome == RUMOUR_VANISHED && desoto != 0)
            outcome = RUMOUR_NOTHING;
        if (outcome == RUMOUR_NOTHING && desoto != 0)
            continue;
        break;
    }
    set_text_arg_l(0, (int32_t)gold);
    set_text_arg_l(1, (int32_t)((int16_t)(treasure * 100)));
    strcpy(buf, LIT("LOSTCITY"));
    say_number(buf, outcome);
    if (human) {
        if (outcome == RUMOUR_FOUNTAIN_OF_YOUTH) {
            force_music(55);
            woodcut(WOODCUT_THE_FOUNTAIN_OF_YOUTH);
        } else if (outcome == RUMOUR_CIBOLA) {
            force_music(SOUND_GOLDCITY);
        } else if (outcome == RUMOUR_BURIAL_MOUNDS) {
            force_music(SOUND_MUSIC_NATIVES);
        } else if (gold != 0) {
            set_mood(2);
            if (g_sound_music == 0)
                force_mood(2);
        }
    }
    if (human) {
        g_popup_dude = DUDE_SCOUT;
        answer = DECIDE(Ask(outcome == RUMOUR_BURIAL_MOUNDS ? Q_LOST_CITY_BURIAL : Q_MESSAGE)
                            .nation(g_game.turn_nation)
                            .unit(unit),
                        ask_text_resource(g_popup_game_txt, buf, 0));
    }
    if (alarm != 0 && tribe >= 0)
        piss_off(tribe, unit_nation(unit), alarm, 0);
    if (outcome == RUMOUR_BURIAL_MOUNDS && answer == 1) {
        tribe = -1;
        village = find_close_village(x, y, -1, -1);
        if (village >= 0 && rand_range(1, (g_nearest_dist + 5) << scout) <= 3)
            tribe = g_cur_settlement_rec->owner - 4;
        if ((get_treaty(g_game.turn_nation, g_cur_tribe_nation) & TREATY_CONTACT) == 0)
            tribe = -1;
        if (roll < 25) {
            kind = BURIAL_EMPTY;
            gold = 0;
        } else if (roll < 50 || (tribe < 0 && roll < 65)) {
            kind = BURIAL_TRINKETS;
            gold = ((rand_range(1, 8) + rand_range(1, 8)) + rand_range(1, 8)) * 10;
        } else {
            kind = BURIAL_TREASURE;
            treasure = (rand_range(1, 8) + ((scout + 5) * 2)) * 2;
            unit = create_unit(UNIT_TREASURE_TRAIN, unit_nation(unit), g_units[unit].x, g_units[unit].y);
            if (unit < 0) {
                lost_city_redraw(human, redraw, mapchange, x, y);
                return;
            }
            g_units[unit].spec = treasure;
            if (human && tribe < 0)
                force_music(SOUND_MUSIC_FIDDLERS_DANCE);
            free_galleon(unit_nation(unit));
            redraw = mapchange = 1;
        }
        set_text_arg_l(0, (int32_t)gold);
        set_text_arg_l(1, (int32_t)((int16_t)(treasure * 100)));
        strcpy(buf, LIT("BURIAL"));
        say_number(buf, kind);
        if (human)
            popm(buf, DUDE_SCOUT);
        if (tribe >= 0) {
            if (human)
                force_music(SOUND_MUSIC_INDIAN_VICTORY);
            popup_say(0, get_adjective(tribe + 4));
            if (human)
                popm(LIT("SCREWED"), DUDE_SCOUT);
            piss_off(tribe, g_game.turn_nation, 100, 0);
        }
    }
    switch (outcome) {
    case RUMOUR_FOUNTAIN_OF_YOUTH:
        set_europe(unit_nation(unit));
        for (i = 0; i < 8; i++)
            europe_recruit(1, 0);
        break;
    case RUMOUR_CIBOLA:
        break;
    case RUMOUR_VANISHED:
        if (human) {
            set_mood(1);
            if (g_sound_music == 0)
                force_mood(1);
        }
        delete_unit(unit);
        redraw = 1;
        break;
    case RUMOUR_SURVIVORS:
        newu7 = create_unit(UNIT_COLONISTS, unit_nation(unit), x, y);
        if (newu7 < 0) {
            lost_city_redraw(human, redraw, mapchange, x, y);
            return;
        }
        move_to_top(unit);
        break;
    }
    if (gold != 0)
        g_nations[g_game.turn_nation].gold += gold;
    lost_city_redraw(human, redraw, mapchange, x, y);
}

/* turn/turn.cpp -- a nation's new turn; the end of the game.
 *
 * From decomp/src/ovl03_2ef64. */
#include "port.h"
#include "turn/turn.h"
#include "ai/ai.h"
#include "colony/colony.h"
#include "data/data.h"
#include "europe/europe.h"
#include "map/map.h"
#include "politics/politics.h"
#include "screens/screens.h"
#include "sound/sound.h"
#include "start/start.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"
#include "turn_report.h" /* opencol: the colonies' messages on one page */

int16_t unit_rules(int16_t u)
{
    int16_t x;
    int16_t y;
    int16_t owner;
    int16_t ret;

    ret = 1;
    x = g_units[u].x;
    y = g_units[u].y;
    if (!on_map(x, y))
        return ret;
    if (g_units[u].type == UNIT_COLONISTS && g_units[u].spec == JOB_CONVERT && is_city(x, y) < 0
        && stack_check(u, 2) < 2) {
        g_units[u].counter++;
        if (g_units[u].counter > 8) {
            owner = unit_nation(u);
            if (owner < NATION_EUROPEAN_COUNT && nation_is_human(owner))
                force_map(x, y);
            delete_unit(u);
            ret = 0;
            if (owner < NATION_EUROPEAN_COUNT && nation_is_human(owner)) {
                DrawMapRegion(x, y, 1, 1, 1);
                popm(LIT("DEADCONVERTS"), DUDE_RELIGION);
            }
        }
    }
    return ret;
}

void new_turn_bookkeeping(void)
{
    port_checkpoint(2); /* where tests/oracle records the original (kind 2) */
    int16_t answer;
    int16_t u;
    int16_t nation;
    int16_t col;

    nation = g_game.turn_nation;
    bottom_box(g_nation_colour[nation]);
    g_show_europe = 0;
    g_europe_arrival_unit = -1;
    for (u = g_game.unit_count - 1; u >= 0; u--) {
        if (unit_nation(u) != (uint8_t)nation)
            continue;
        explore_square(u);
        if (!unit_rules(u))
            continue;
        if (!unit_is_ship(u))
            continue;
        if ((g_units[u].flags2 & 0x80) == 0 || g_units[u].type == UNIT_ARTILLERY)
            continue;
        g_units[u].counter++;
        if (on_map(g_units[u].x, g_units[u].y))
            g_units[u].counter++;
        if (unit_type_of(u).defence - g_units[u].counter <= 0) {
            g_units[u].flags2 &= 0x7f;
            if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
                popup_say(0, unit_type_of(u).name);
                if (on_map(g_units[u].x, g_units[u].y)) {
                    col = find_colony(g_units[u].x, g_units[u].y);
                    if (col >= 0)
                        set_name_slot(1, g_colonies[col].name);
                } else {
                    popup_say(1, g_nation_name_word[nation]);
                }
                sound_play(SOUND_HAMMERS);
                popm(LIT("REFIT"), DUDE_NAVAL);
                if (!on_map(g_units[u].x, g_units[u].y))
                    g_show_europe = 1;
            }
        }
    }
    collect_stats_1(nation);
    europe_new_turn(nation);
    process_off_board_ships();
    if (g_show_europe != 0)
        europe_show(nation, g_europe_arrival_unit);
    g_cur_nation_rec->bells_total = 0;
    turn_report_begin(nation_num(nation)); /* opencol: the Turn Report (turn_report.h) */
    for (col = g_game.colony_count - 1; col >= 0; col--)
        if (g_colonies[col].nation == (uint8_t)nation)
            new_turn_colony(col);
    turn_report_end();
    collect_stats(nation);
    rebel_check(nation);
    if ((g_colonies_blockaded != 0 || g_colonies_besieged > 3) && g_unit_tally[nation][UNIT_FRIGATE] == 0
        && (g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0 && (g_game.turn_counter & 7) == 0) {
        if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
            popup_say(0, g_difficulty_words[g_game.difficulty]);
            set_name_slot(1, g_nation_text[nation].leader);
            popup_say(2, get_adjective(nation));
            force_music(SOUND_MEETKING);
            answer = DECIDE(Ask(Q_KING_FRIGATE).nation(nation), show_text_dialog(LIT("KINGFRIGATE")));
        } else
            answer = 1;
        if (answer == 1) {
            u = create_unit(UNIT_FRIGATE, nation, nation - 24, nation - 24);
            if (u < 0)
                return;
            g_units[u].orders = ORDERS_NONE;
            g_units[u].dest_x = g_cur_nation_rec->start_x;
            g_units[u].dest_y = g_cur_nation_rec->start_y;
            g_units[u].counter = get_voyage_delay(u, g_cur_nation_rec->start_x, g_cur_nation_rec->start_y);
            g_units[u].flags2 |= 0x40;
            if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation))
                raise_taxes(LIT("KINGTAX"), 10);
        }
    }
}

/* end_of_game_check's events after the first defeat (no colony by 1600): the war of
 * independence won or lost, the warnings, other nations' independence and the end at retirement.
 * 0 when a loss ended the game and SCORED is not asked, else 1. */
static int16_t end_of_game_events(char *msg)
{
    int16_t goal;
    int16_t troops;
    int16_t pct;
    int16_t typej;
    int16_t ask_n;
    int16_t losing;
    int16_t other;
    int16_t support;
    int16_t col;
    int16_t king_power9;
    int16_t bestsize_v;
    int16_t n;
    int16_t u9;
    int16_t best;
    int16_t player_power_v;
    int16_t ports6;
    int16_t warningx;

    ask_n = 1;
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && !(g_game.game_flags & GAMEFLAG_REVOLUTION_WON)) {
        if (g_nation_colony_count[g_game.mother_country_idx] == 0
            || (g_game.game_flags & GAMEFLAG_TUTORIAL17_SHOWN)) {
            troops = 0;
            for (u9 = 0; u9 < g_game.unit_count; u9++) {
                if (unit_nation(u9) != (uint8_t)g_game.mother_country_idx)
                    continue;
                typej = g_units[u9].type;
                if (typej == UNIT_REGULARS || typej == UNIT_CAVALRY || typej == UNIT_ARTILLERY)
                    troops++;
            }
            if ((g_game.game_flags & GAMEFLAG_WAR_BEGUN ? 8 : 1) > troops
                || (g_game.game_flags & GAMEFLAG_TUTORIAL17_SHOWN)) {
                if ((int16_t)(((g_game.royal_forces[ROYAL_ARTILLERY] != 0)
                               + (g_game.royal_forces[ROYAL_CAVALRY] != 0))
                              + g_game.royal_forces[ROYAL_REGULARS])
                        < 4
                    || (g_game.game_flags & GAMEFLAG_TUTORIAL17_SHOWN)) {
                    set_name_slot(0, g_nation_text[g_game.player_nation].leader);
                    set_name_slot(1, g_nation_text[g_game.player_nation].country);
                    force_mood(MOOD_INDEPENDENCE);
                    show_text_dialog(LIT("WINNING"));
                    KingRoom(1, 2, LIT("KINGLOSE"));
                    g_game.game_flags |= GAMEFLAG_REVOLUTION_WON;
                    g_independence_won = 1;
                    return ask_n;
                }
            }
        }
        ports6 = 0;
        for (col = 0; col < g_game.colony_count; col++) {
            set_colony(col);
            if (g_cur_colony_rec->nation == (uint8_t)g_game.player_nation
                && (g_cur_colony_rec->status & 0x40))
                ports6++;
        }
        losing = 0;
        warningx = 0;
        if (ports6 < 3)
            warningx = 1;
        if (ports6 == 0)
            losing = 1;
        king_power9 = ABS(g_pop_by_nation[g_game.mother_country_idx]) + 1;
        player_power_v = ABS(g_pop_by_nation[g_game.player_nation]) + 1;
        pct = (int16_t)(king_power9 * 100) / ((int16_t)(king_power9 + player_power_v));
        if (pct >= 80)
            warningx = 3;
        if (pct >= 90)
            losing = 3;
        if (g_nation_colony_count[g_game.player_nation] < 3)
            warningx = 2;
        if (g_nation_colony_count[g_game.player_nation] == 0)
            losing = 2;
        if (losing != 0) {
            set_name_slot(0, g_nation_text[g_game.player_nation].country);
            set_name_slot(1, g_nation_text[g_game.player_nation].leader);
            popup_country(2, 0, g_game.intervention_nation);
            strcpy(msg, LIT("LOSING0"));
            msg[6] += (char)losing;
            show_text_dialog(msg);
            popup_say(0, g_nation_name[g_game.player_nation]);
            KingRoom(2, 1, LIT("KINGWIN"));
            pool_setup();
            if (!(g_game.game_flags & GAMEFLAG_SCORED))
                FinalScore();
            ask_n = g_game.game_in_progress = 0;
            return ask_n;
        } else if (warningx != 0) {
            strcpy(msg, LIT("WARN0"));
            msg[4] += (char)warningx;
            set_name_slot(0, g_nation_text[g_game.player_nation].country);
            set_text_arg_l(0, (int32_t)ports6);
            set_text_arg_l(1, (int32_t)g_nation_colony_count[g_game.player_nation]);
            set_text_arg_l(2, (int32_t)pct);
            popm(msg, DUDE_MILITARY);
        }
    }
    if (!(g_game.game_flags & GAMEFLAG_INDEPENDENCE)) {
        for (n = 0; n < 4; n++) {
            if (n < 4 && nation_is_human(n))
                continue;
            set_europe(n);
            if (g_cur_nation_rec->flags & 4)
                continue;
            goal = ((4 - g_game.difficulty) * 10) + 40;
            support = MIN((int16_t)(g_cur_nation_rec->support * g_nation_population[n]) / 100, 100);
            if (support >= goal) {
                popup_country(0, 0, n);
                set_name_slot(1, g_nation_text[n].country);
                set_name_slot(2, g_nation_text[n].leader);
                text_search(LIT_AT("NAMES", 0x0f4b), LIT("INDEPENDENT"), n);
                strcpy(g_nation_text[n].country, g_text_buf);
                set_name_slot(3, g_text_buf);
                show_text_dialog(LIT("OTHERGRANTED"));
                g_cur_nation_rec->flags |= 4;
                for (other = 0; other < 4; other++) {
                    if (n == other)
                        continue;
                    treaty_on(n, other, TREATY_PEACE);
                    treaty_off(n, other, 187);
                }
                continue;
            }
            if ((int16_t)(goal - 20) <= support && g_cur_nation_rec->shown < support) {
                popup_country(0, 0, n);
                set_text_arg_l(0, (int32_t)support);
                set_text_arg_l(1, (int32_t)g_nation_population[n]);
                set_text_arg_l(2, (int32_t)goal);
                popup_say(1, get_adjective(n));
                popm(LIT("OTHERMIGHT"), DUDE_TRADE);
                g_cur_nation_rec->shown = support;
            }
            if (g_cur_nation_rec->shown - 5 > support) {
                popup_country(0, 0, n);
                set_text_arg_l(0, (int32_t)support);
                set_text_arg_l(1, (int32_t)g_nation_population[n]);
                set_text_arg_l(2, (int32_t)goal);
                popup_say(1, get_adjective(n));
                popm(LIT("OTHERLESS"), DUDE_TRADE);
                g_cur_nation_rec->shown = support;
            }
        }
    }
    if (!(g_game.game_flags & GAMEFLAG_SCORED)) {
        if (g_game.season == 0) {
            if ((g_game.year == 1790 && !(g_game.game_flags & GAMEFLAG_INDEPENDENCE))
                || g_game.year == 1840) {
                popup_say(0, g_difficulty_words[g_game.difficulty]);
                set_name_slot(1, g_nation_text[g_game.player_nation].leader);
                strcpy(msg, LIT("SOONRETIRING"));
                if (g_game.year == 1790)
                    say_number(msg, 0);
                else
                    say_number(msg, 1);
                popm(msg, DUDE_MILITARY);
            }
        }
        if ((g_game.year == 1800 && !(g_game.game_flags & GAMEFLAG_INDEPENDENCE)) || g_game.year == 1850) {
            bestsize_v = 0;
            best = 0;
            for (col = 0; col < g_game.colony_count; col++) {
                set_colony(col);
                if (g_cur_colony_rec->nation == (uint8_t)g_game.player_nation
                    && g_cur_colony_rec->pop >= (int8_t)bestsize_v) {
                    bestsize_v = g_cur_colony_rec->pop;
                    best = col;
                }
            }
            popup_say(0, g_difficulty_words[g_game.difficulty]);
            set_name_slot(1, g_nation_text[g_game.player_nation].leader);
            set_name_slot(2, g_colonies[best].name);
            if (!(g_game.game_flags & GAMEFLAG_INDEPENDENCE))
                show_text_dialog(LIT("RETIRING"));
            else
                show_text_dialog(LIT("RETIRING2"));
            FinalScore();
            g_game.game_in_progress = 0;
        }
    }
    return ask_n;
}

void end_of_game_check(void)
{
    DOS_LOCAL(char, msg, [0x50]);
    int16_t ask_n;
    int16_t reply;
    int16_t col;

    ask_n = 1;
    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
        collect_stats(g_game.mother_country_idx);
    collect_stats(g_game.player_nation);
    g_nation_colony_count[g_game.player_nation] = 0;
    for (col = 0; col < g_game.colony_count; col++) {
        if (g_colonies[col].nation == (uint8_t)g_game.player_nation)
            g_nation_colony_count[g_game.player_nation]++;
    }
    if (g_game.year >= 1600 && g_nation_colony_count[g_game.player_nation] == 0
        && !(g_game.game_flags & GAMEFLAG_INDEPENDENCE)) {
        popup_say(0, g_difficulty_words[g_game.difficulty]);
        set_name_slot(1, g_nation_text[g_game.player_nation].leader);
        popk(LIT("LOSENOCOLONIES"));
        if (!(g_game.game_flags & GAMEFLAG_SCORED))
            FinalScore();
        ask_n = g_game.game_in_progress = 0;
    } else
        ask_n = end_of_game_events(msg);
    if (g_game.game_in_progress == 0) {
        if (ask_n != 0) {
            if (g_game.game_flags & GAMEFLAG_REVOLUTION_WON)
                g_game.reveal_all = 1;
            main_screen_redraw();
            reply = DECIDE(Ask(Q_KEEP_PLAYING).nation(g_game.player_nation),
                           show_text_dialog(LIT_AT("SCORED", 0x0f93)));
            if (reply == 2)
                g_game.game_in_progress = 1;
        }
        g_game.game_flags |= GAMEFLAG_SCORED;
    }
}

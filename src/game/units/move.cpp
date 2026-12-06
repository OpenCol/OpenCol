/* units/move.cpp -- moving a unit.
 *
 * From decomp/src/ovl07_3ecf0. */
#include "port.h"
#include "units/units.h"
#include "ai/ai.h"
#include "colony/colony.h"
#include "combat/combat.h"
#include "lib/lib.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "view/view.h"

/* move_unit's move, from the checks to the arrival: returns 1 when it completed, 0 when the unit
 * stopped short of it (it may then wait); player is the unit's nation. */
static int16_t move_unit_go(int16_t u, int16_t x, int16_t y, int16_t old_count, int16_t &player)
{
    int16_t def;
    int16_t colony;
    int16_t pending = -1;
    int16_t anim;
    int16_t colony2;
    int16_t stack_head;
    int16_t show_move;
    int16_t is_battle;
    int16_t follow_u;
    int16_t top_u;
    int16_t u2 = -1;
    int16_t orig_x;
    int16_t spotting;
    int16_t remaining;
    int16_t dest_terr;
    int16_t hidden;
    int16_t from_y;
    int16_t land_n;
    int16_t tn;
    int16_t unused_moves;
    int16_t anger;
    int16_t slide_flags;
    int16_t tribe_town;
    int16_t move_cost;
    int16_t mood;

    orig_x = g_units[u].x;
    from_y = g_units[u].y;
    dest_terr = terrain_at(x, y);
    move_cost = g_terrain_rows[dest_terr].movement * 3;
    if (road_at(orig_x, from_y) != 0 && road_at(x, y) != 0)
        move_cost = 1;
    if ((map_get(orig_x, from_y) & MAP0_RIVER) != 0 && (map_get(x, y) & MAP0_RIVER) != 0
        && (x == orig_x || y == from_y))
        move_cost = 1;
    player = unit_nation(u);
    tn = is_city(x, y);
    if (tn >= 0)
        move_cost = min(move_cost, 3);
    def = top_unit_in_square(x, y);
    if (def >= 0)
        tn = unit_nation(def);
    is_battle = (tn >= 0 && tn != player);
    if (player < NATION_EUROPEAN_COUNT && is_village(x, y) >= 0 && tribe_village(u, x, y) != 0)
        return 0;
    if (is_battle != 0 && player < NATION_EUROPEAN_COUNT && tn < NATION_EUROPEAN_COUNT) {
        colony2 = find_colony(x, y);
        if (colony2 >= 0) {
            if (foreign_city(u, colony2) != 0)
                return 0;
            if (old_count != g_game.unit_count)
                return 0;
        }
    }
    remaining = move_rate(u) - g_units[u].moves_used;
    if (is_battle != 0) {
        if (remaining < 3 && (player >= NATION_EUROPEAN_COUNT || !nation_is_human(player))) {
            end_unit_turn(u);
            return 0;
        }
        if (unit_type_of(u).attack == 0) {
            if (unit_is_ship(u))
                return 0;
            if (player < NATION_EUROPEAN_COUNT && nation_is_human(player))
                show_text_dialog(LIT("CANNOTATTACK"));
            return 0;
        }
        if (unit_is_ship(u)) {
            if (dest_terr != TERRAIN_OCEAN && dest_terr != TERRAIN_SEA_LANE) {
                end_unit_turn(u);
                return 0;
            }
        } else if (dest_terr == TERRAIN_OCEAN || dest_terr == TERRAIN_SEA_LANE) {
            end_unit_turn(u);
            return 0;
        }
        if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) != 0 && g_game.mother_country_idx == player
            && tn < NATION_EUROPEAN_COUNT && (tn >= NATION_EUROPEAN_COUNT || !nation_is_human(tn)))
            return 0;
        action_cursor_seen(ACTION_CURSOR_ATTACK); /* OpenCol: OPENCOL_CURSOR_SELFTEST only */
        if (tn >= NATION_EUROPEAN_COUNT) {
            set_tribe(tn - NATION_EUROPEAN_COUNT);
            if (pissed(g_cur_tribe, unit_nation(u)) < 75 && player < NATION_EUROPEAN_COUNT
                && nation_is_human(player) && (get_treaty(player, tn) & 4) == 0) {
                action_cursor_seen_question(); /* OpenCol: OPENCOL_CURSOR_SELFTEST only */
                popup_say(0, get_name(tn));
                if (DECIDE(Ask(Q_ATTACK_NATIVES).nation(player).party(tn).unit(u),
                           popm(LIT("WHACKINDIANS"), DUDE_MILITARY))
                    != 1)
                    return 0;
                treaty_on(player, tn, 4);
            }
            anger = g_game.difficulty + 5;
            tribe_town = find_village(x, y);
            if (tribe_town >= 0) {
                set_village(tribe_town);
                anger = anger * 2;
                g_cur_settlement_rec->anger[unit_nation(u)] += 256;
                if ((g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL) != 0)
                    anger = anger * 3;
            }
            piss_off(g_cur_tribe, unit_nation(u), anger, 0);
        } else if (player < NATION_EUROPEAN_COUNT && g_units[def].type == UNIT_PRIVATEER) {
            ;
        } else if (player < NATION_EUROPEAN_COUNT && g_units[u].type == UNIT_PRIVATEER) {
            g_nations[tn].rel[player] |= 0x80;
            if (rand_range(0, 100) < g_game.difficulty + 1) {
                if (g_military_power[tn] >= g_military_power[player])
                    g_nations[tn].rel[player] |= 8;
                else
                    g_nations[tn].rel[player] |= 2;
            }
        } else if (player < NATION_EUROPEAN_COUNT) {
            if (player < NATION_EUROPEAN_COUNT && nation_is_human(player)
                && (get_treaty(player, tn) & TREATY_PEACE) != 0) {
                action_cursor_seen_question(); /* OpenCol: OPENCOL_CURSOR_SELFTEST only */
                popup_say(0, get_name(tn));
                if (DECIDE(Ask(Q_BREAK_TREATY).nation(player).party(tn).unit(u),
                           popm(LIT_AT("HAVETREATY", 0x13ba), DUDE_MILITARY))
                    != 2)
                    return 0;
            }
            if (player < NATION_EUROPEAN_COUNT && (get_treaty(player, tn) & TREATY_PEACE) != 0
                && g_nations[player].timer[tn] > 0)
                return 0;
            if (tn < NATION_EUROPEAN_COUNT && nation_is_human(tn)
                && (get_treaty(tn, player) & TREATY_PEACE) != 0) {
                popup_say(0, get_name(player));
                force_mood(MOOD_MILITARY);
                ask_text_resource(g_popup_game_txt, LIT("SNEAK"), 0);
            }
            if ((get_treaty(player, tn) & TREATY_PEACE) != 0
                || (get_treaty(tn, player) & TREATY_PEACE) != 0) {
                if (player < NATION_EUROPEAN_COUNT && nation_is_human(player)) {
                    popup_say(0, get_name(tn));
                    popup_say(1, get_name(player));
                    force_mood(MOOD_MILITARY);
                    popm(LIT("CANCELPEACE"), DUDE_MILITARY);
                } else {
                    popup_say(0, get_adjective(player));
                    popup_say(1, get_adjective(tn));
                    popm(LIT("DECLAREWAR"), DUDE_TRADE);
                }
                if (player < NATION_EUROPEAN_COUNT && nation_is_human(player)
                    && (get_treaty(tn, player) & TREATY_PEACE) != 0)
                    g_nations[tn].rel[player] |= 2;
                treaty_off(player, tn, TREATY_PEACE);
            }
            g_nations[player].rel[tn] &= 0xfe;
        }
    }
    unused_moves = !g_units[u].moves_used;
    if (is_battle == 0) {
        g_units[u].moves_used = g_units[u].moves_used + move_cost;
        if (terrain_is_ocean(x, y) != terrain_is_ocean(orig_x, from_y) && is_colony(orig_x, from_y) < 0
            && is_colony(x, y) < 0)
            g_units[u].moves_used = move_rate(u);
    }
    if (remaining < move_cost && unused_moves == 0) {
        random_activate(g_random_seed);
        if (is_battle == 0 && rand_range(1, move_cost) > remaining) {
            return 1;
        }
    }
    if (player < NATION_EUROPEAN_COUNT) {
        tn = owner_of(x, y);
        mood = pissed(tn - NATION_EUROPEAN_COUNT, player);
        if (tn >= NATION_EUROPEAN_COUNT && mood < 75) {
            set_tribe(tn - NATION_EUROPEAN_COUNT);
        }
    }
    show_move = g_game.reveal_all;
    if (unit_nation(u) != (uint8_t)g_game.view_nation) {
        spotting = get_spotting(x, y, unit_nation(u));
        additional_spotting(u, spotting);
        if ((UNIT_SEEN_BY(g_game.view_nation) & g_units[u].flags) != 0
            || in_view(x, y, g_game.view_nation) != 0)
            show_move = 1;
    }
    anim = show_move;
    if (is_battle == 0) {
        if (unit_nation(u) >= NATION_EUROPEAN_COUNT) {
            if ((HI_BYTE(g_game.game_flags) & GAMEFLAG_HI_SHOW_INDIAN_MOVES) == 0)
                anim = 0;
        } else if ((HI_BYTE(g_game.game_flags) & GAMEFLAG_HI_SHOW_FOREIGN_MOVES) == 0)
            anim = 0;
    }
    if (unit_nation(u) == (uint8_t)g_game.view_nation) {
        show_move = 1;
        anim = 1;
    }
    if (is_battle != 0) {
        if ((player < NATION_EUROPEAN_COUNT && nation_is_human(player))
            || (tn < NATION_EUROPEAN_COUNT && nation_is_human(tn)))
            show_move = 1;
        combat_fight(u, x, y, show_move, 1);
        return 0;
    }
    if (show_move != 0)
        spot_stack(u, g_game.view_nation);
    stack_units(u);
    if (anim != 0) {
        slide_flags = 0xc0;
        if (unit_nation(u) != (uint8_t)g_game.view_nation)
            slide_flags |= 0x20;
        slide_icon(u, slide_flags, -1, orig_x, from_y, x, y);
    }
    stack_head = master_unit_in_stack(u);
    for (follow_u = next_unit(stack_head); follow_u >= 0; follow_u = next_unit(follow_u))
        g_units[follow_u].orders = ORDERS_SENTRY;
    top_u = top_unit_in_square(x, y);
    top_u = master_unit_in_stack(top_u);
    if (top_u >= 0 && terrain_is_ocean(x, y) != 0 && any_ship_in_stack(stack_head) == 0) {
        if (g_units[top_u].orders == ORDERS_SENTRY)
            g_units[top_u].orders = ORDERS_NONE;
        issue_stack_orders(stack_head, ORDERS_SENTRY);
        if (unit_is_active(top_u) != 0)
            unit_activate(top_u);
    }
    if (any_ship_in_stack(u) != 0 || g_units[u].type == UNIT_WAGON_TRAIN) {
        colony = find_colony(x, y);
        if (colony >= 0) {
            if (g_units[u].type == UNIT_WAGON_TRAIN && unit_nation(u) < NATION_EUROPEAN_COUNT
                && nation_is_human(unit_nation(u)))
                sound_play(SOUND_WGNSTOP);
            end_unit_turn(u);
            g_units[u].counter = 0;
            top_u = u;
            for (u = top_unit(u); u >= 0; u = next_unit(u)) {
                if (g_units[u].orders == ORDERS_SENTRY)
                    g_units[u].orders = ORDERS_NONE;
            }
            u = top_u;
            if (unit_nation(u) == (uint8_t)g_game.view_nation) {
                CancelMessage(1);
                AddToMessage(unit_type_of(u).name);
                if (g_units[u].type == UNIT_WAGON_TRAIN)
                    AddToMessage(g_misc_words[MISC_ARRIVES_IN]);
                else
                    AddToMessage(g_misc_words[MISC_DOCKS_AT]);
                AddStringToMessage(g_colonies[colony].name);
                ActivateAnyMessage(1, 120L);
            }
            if (unit_is_ship(u) && (g_game.game_flags & GAMEFLAG_TUTORIAL) != 0
                && unit_nation(u) == (uint8_t)g_game.player_nation
                && (HI_BYTE(g_game.hint_flags) & 0x80) == 0)
                pending = colony;
        }
    }
    hidden = lost_city_at(x, y);
    spotting = get_spotting(x, y, unit_nation(u));
    land_n = owner_of(x, y);
    unspot_stack(u);
    relocate_stacked_units(u, x, y);
    if (rule(RULE_PASSENGERS_STAY_ABOARD) && !unit_is_ship(u)) /* opencol: at sea it boards a ship */
        passenger_boarded(u);
    if (land_n >= 0)
        spot_stack(u, land_n);
    possibly_spot_stack(u);
    additional_spotting(u, spotting);
    if (terrain_is_ocean(orig_x, from_y) != 0 && terrain_is_ocean(x, y) == 0 && is_colony(x, y) < 0) {
        spotting = g_units[u].flags & 0xf0;
        u2 = top_unit_in_square(orig_x, from_y);
        if (u2 >= 0)
            additional_spotting(u2, spotting);
    }
    explore_square(u);
    if (show_move != 0)
        DrawMapRegion(x - 3, y - 3, 7, 7, 1);
    if (hidden != 0 && player < NATION_EUROPEAN_COUNT)
        lost_city_exploration(u, x, y);
    if (old_count != g_game.unit_count)
        return 0;
    if (zoc_4(x, y, player) != 0)
        treaty_encounters(u, x, y);
    if (g_units[u].type == UNIT_TREASURE_TRAIN && player < NATION_EUROPEAN_COUNT && nation_is_human(player)
        && is_colony(x, y) >= 0) {
        if (g_unit_tally[player][15] == 0 || (g_game.game_flags & GAMEFLAG_INDEPENDENCE) != 0
            || has_father(player, FATHER_HERNAN_CORTES) != 0) {
            colony2 = find_colony(x, y);
            if ((g_colonies[colony2].status & 0x40) != 0)
                free_galleon2(u, player);
        }
    }
    if (pending > 0)
        colony_show(pending);
    return 1;
}

void move_unit(int16_t u, int16_t x, int16_t y)
{
    int16_t old_count;
    int16_t player;
    int16_t complete;

    action_cursor_move_begin(unit_num(u), x, y); /* OpenCol: OPENCOL_CURSOR_SELFTEST only */
    old_count = g_game.unit_count;
    complete = move_unit_go(u, x, y, old_count, player);
    action_cursor_move_end();
    if (old_count != g_game.unit_count)
        return;
    if (complete == 0) {
        g_units[u].orders = ORDERS_NONE;
        if (player >= NATION_EUROPEAN_COUNT || !nation_is_human(player)) {
            g_units[u].counter++;
            if (g_units[u].counter >= 20) {
                g_units[u].counter = 0;
                end_unit_turn(u);
            }
        }
    }
}

void move_a_unit(int16_t u, int16_t dir)
{
    move_unit(u, g_units[u].x + g_dir_dx[dir], g_units[u].y + g_dir_dy[dir]);
}

/* colony/colony.cpp -- founding, growing and losing colonies; a colony's new turn.
 *
 * From decomp/src/ovl03_2cfd0. */
#include "port.h"
#include "colony/colony.h"
#include "combat/combat.h"
#include "data/data.h"
#include "europe/europe.h"
#include "lib/lib.h"
#include "map/map.h"
#include "politics/politics.h"
#include "sound/sound.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"
#include "turn_report.h" /* opencol: the colonies' messages on one page */
#include "crash.h"       /* opencol: a ship with no sea beside its colony stops the game */

char possible_popup(char *msg, int16_t ask, int16_t remember, int16_t x, int16_t y, int16_t mode,
                    int16_t sound)
{
    int16_t result = 0;
    DosPopup__v1 *pop = 0;
    int16_t ev;

    if (!g_cur_colony_is_players) {
        g_popup_dude = -1;
        return (char)result;
    }
    if (g_colony_window_open == 0 && !turn_report_collecting()) { /* opencol: the report moves no map */
        if (x == 0) {
            x = g_cur_colony_rec->x;
            y = g_cur_colony_rec->y;
        }
        possibly_center(x, y, x, y, 0);
    }
    set_name_slot(0, g_cur_colony_rec->name);
    g_popup_dude = mode;
    pop = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, msg, 0));
    if (pop == 0) {
        g_popup_dude = -1;
        return (char)result;
    }
    if (turn_report_collecting()) { /* opencol: kept for the Turn Report, unshown: Continue Turn */
        turn_report_add(msg, (DosPopup *)(pop), remember, x, y);
        g_popup_dude = -1;
        Popup_dtor(pop);
        return (char)result;
    }
    if (ask != 0 && g_colony_window_open == 0) {
        Popup_item((DosPopup *)(pop), strings(g_misc_words[MISC_CONTINUE_TURN]), 1);
        Popup_item((DosPopup *)(pop), strings(g_misc_words[MISC_ZOOM_TO_COLONY]), 2);
    }
    if (sound > 0)
        sound_play(sound);
    ev = Popup_exec((DosPopup *)(pop));
    if (ev == 2) {
        result = 1;
        if (remember >= 0)
            g_colony_mode = (char)remember;
    }
    g_popup_dude = -1;
    Popup_dtor(pop);
    return (char)result;
}

void produce_something(void)
{
    int16_t kind;
    DOS_LOCAL(int16_t, index, );
    int16_t make;

    kind = get_production_class(g_cur_colony_rec->item, &index);
    if (kind == 0)
        return;
    if (kind == 1) {
        if (has_building(index))
            return;
        if (index == BUILDING_WAREHOUSE_EXPANSIONS && g_cur_colony_rec->warehouses >= 2) {
            g_msg_seen |=
                possible_popup(LIT("NOMOREWAREHOUSE"), !g_msg_seen, CMODE_BUILDING, 0, 0, DUDE_COLONY, 0);
            return;
        }
        if (index == BUILDING_WAREHOUSE || index == BUILDING_WAREHOUSE_EXPANSIONS) {
            g_cur_colony_rec->warehouses++;
            if (index == BUILDING_WAREHOUSE_EXPANSIONS)
                g_cur_colony_rec->status |= COLONY_BUILD_DONE;
        } else if (index == BUILDING_CAPITOL || index == BUILDING_CAPITOL_EXPANSION)
            g_cur_colony_rec->capitols++;
        /* an expansion is counted, not set as a building of its own */
        if (index != BUILDING_WAREHOUSE_EXPANSIONS && index != BUILDING_CAPITOL_EXPANSION) {
            set_building(index, 1);
            g_cur_colony_rec->status |= COLONY_BUILD_DONE;
        }
    }
    if (kind == 2) {
        if (index == UNIT_WAGON_TRAIN
            && g_unit_tally[g_cur_colony_rec->nation][UNIT_WAGON_TRAIN]
                >= g_nation_colony_count[g_cur_colony_rec->nation]) {
            set_text_arg_l(0, (int32_t)g_nation_colony_count[g_cur_colony_rec->nation]);
            g_msg_seen |=
                possible_popup(LIT("NOMOREWAGONS"), !g_msg_seen, CMODE_BUILDING, 0, 0, DUDE_COLONY, 0);
            g_cur_colony_rec->status |= COLONY_BUILD_DONE;
            return;
        }
        make = index;
        create_unit(make, g_cur_colony_rec->nation, g_cur_colony_rec->x, g_cur_colony_rec->y);
        g_unit_tally[g_cur_colony_rec->nation][make]++;
        if (make == UNIT_ARTILLERY
            && (g_cur_colony_rec->nation >= NATION_EUROPEAN_COUNT
                || !nation_is_human(g_cur_colony_rec->nation)))
            g_nations[g_cur_colony_rec->nation].artillery_credit++;
    }
    g_cur_colony_rec->hammers = 0;
    set_name_slot(1, get_production_name(g_cur_colony_rec->item));
    if (g_cur_colony_is_players) {
        if (kind == 1
            && (index == BUILDING_PRINTING_PRESS || index == BUILDING_NEWSPAPER || index == BUILDING_ARMORY
                || index == BUILDING_MAGAZINE))
            new_mood(MOOD_INDEPENDENCE);
        else
            new_mood(2);
    }
    g_msg_seen |= possible_popup(LIT("BUILT"), !g_msg_seen, CMODE_BUILDING, 0, 0, DUDE_COLONY, 0);
    if (kind == 1 && index != BUILDING_WAREHOUSE_EXPANSIONS && index != BUILDING_CAPITOL_EXPANSION)
        g_new_building = index;
    if (g_open_flag)
        make_building_table();
}

void colony_depletion(void)
{
    int16_t x;
    int16_t i;
    int16_t mine;
    int16_t y;
    int16_t j;
    int16_t job;
    int16_t colonist;

    for (j = 0; j < 5; j++) {
        for (i = 0; i <= 5; i++) {
            colonist = get_field(i, j);
            if (colonist >= 0) {
                job = get_job(colonist);
                if (job == JOB_SILVER_MINER || job == JOB_ORE_MINER) {
                    x = g_cur_colony_rec->x + i - 2;
                    y = g_cur_colony_rec->y + j - 2;
                    mine = resource_at(x, y);
                    if (mine == RESOURCE_SILVER_DEPOSIT || mine == RESOURCE_MINERALS) {
                        feature_set(x, y, MAP1_DEPLETED, 1);
                        g_msg_seen |= possible_popup(LIT("DEPLETION"), !g_msg_seen, -1, x, y, DUDE_SCOUT, 0);
                    }
                }
            }
        }
    }
}

void colony_fortress(void)
{
    int16_t noticed;
    int16_t nx;
    int16_t snat;
    int16_t rampart;
    int16_t ny;
    int16_t x;
    int16_t artillery;
    int16_t attack;
    int16_t bearing;
    int16_t y;
    int16_t cnation;
    int16_t victim;
    int16_t fortname = 0;

    rampart = 0;
    artillery = 1;
    if (has_building(BUILDING_FORT)) {
        rampart++;
        fortname = g_buildings[BUILDING_FORT].name;
    }
    if (has_building(BUILDING_FORTRESS)) {
        rampart++;
        fortname = g_buildings[BUILDING_FORTRESS].name;
    }
    x = g_cur_colony_rec->x;
    y = g_cur_colony_rec->y;
    cnation = g_cur_colony_rec->nation;
    for (victim = top_unit_in_square(x, y); victim >= 0; victim = next_unit(victim))
        if (g_units[victim].type == UNIT_ARTILLERY)
            artillery++;
    attack = (rampart * artillery) * 4;
    if (attack == 0)
        return;
    for (bearing = 0; bearing < 8; bearing++) {
        nx = g_dir_dx[bearing] + x;
        ny = g_dir_dy[bearing] + y;
        if (terrain_is_ocean(nx, ny) == 0)
            continue;
        victim = top_unit_in_square(nx, ny);
        while (victim >= 0 && !unit_is_ship(victim))
            victim = next_unit(victim);
        if (victim < 0)
            continue;
        snat = unit_nation(victim);
        if (snat == cnation)
            continue;
        if ((get_treaty(cnation, snat) & TREATY_PEACE) && g_units[victim].type != UNIT_PRIVATEER)
            continue;
        popup_say(3, unit_type_of(victim).name);
        noticed =
            in_view(x, y, g_game.view_nation) || (g_units[victim].flags & UNIT_SEEN_BY(g_game.view_nation));
        victim = make_fake_unit(g_unit_types[UNIT_ARTILLERY].icon, x, y, cnation, attack);
        g_unit_types[UNIT_TEMPORARY].guns = attack;
        g_unit_types[UNIT_TEMPORARY].name = (uint8_t)fortname;
        g_unit_types[UNIT_TEMPORARY].moves = 8;
        g_units[victim].moves_used = 0;
        if (noticed) {
            possibly_center(x, y, x, y, 0);
            popup_say(0, fortname);
            set_name_slot(1, g_cur_colony_rec->name);
            popup_say(2, get_adjective(snat));
            popm(LIT("FORTFIRE"), DUDE_NAVAL);
        }
        combat_fight(victim, nx, ny, noticed, 1);
        blow_fake_unit();
    }
}

int16_t ai_sell(int16_t goods)
{
    int16_t r = 0;

    if (goods == GOODS_FOOD)
        return r;
    if (goods == GOODS_LUMBER)
        return r;
    if (goods == GOODS_HORSES)
        return r;
    if (goods == GOODS_TOOLS)
        return r;
    if (goods == GOODS_MUSKETS)
        return r;
    if (goods == GOODS_ORE) {
        if (has_building(BUILDING_ARMORY) != 0)
            return r;
        if (g_prod__i16[GOODS_TOOLS] != 0)
            return r;
        if (g_prod__i16[GOODS_MUSKETS] != 0)
            return r;
    }
    r = 1;
    return r;
}

void new_turn_colony(int16_t colony)
{
    int16_t extra;
    int16_t useful;
    int16_t what;
    int16_t novice;
    int16_t amount;
    int16_t dice;
    DOS_LOCAL(char, text, [0x50]);
    int16_t mastery;
    DOS_LOCAL(int16_t, needed, );
    int16_t enough;
    DOS_LOCAL(int16_t, lessons, );
    int16_t oldfood;
    int16_t hold;
    int16_t pick;
    int16_t earnings;
    int16_t wasted;
    int16_t rots;
    DOS_LOCAL(int16_t, index, );
    int16_t half;
    int16_t inform;
    DOS_LOCAL(int16_t, opened, [16]);
    int16_t over;
    int16_t rung;
    int16_t former;
    int16_t membership;
    DOS_LOCAL(int16_t, step, );
    int16_t starving;
    int16_t who;
    int16_t tithe;
    int16_t after_tax;
    DOS_LOCAL(int16_t, choices, [32]);
    int16_t need;
    int16_t crown;
    int16_t nib;
    DOS_LOCAL(int16_t, diplomas, [3]);
    int16_t starved;
    int16_t overage;
    int16_t schooltype;
    int16_t quota;
    int16_t delta;
    int16_t kind_of;
    DOS_LOCAL(int16_t, above, [16]);
    int16_t pupils;
    int16_t seat;
    int16_t spec;

    g_msg_seen = 0;
    set_colony(colony);
    who = g_cur_colony_rec->nation;
    set_europe(who);
    colony_fortress();
    colony_indian_table();
    compute_colony_parameters();
    rung = net_cargo_change(PROD_BELLS, 0);
    add_liberty(who, rung);
    hold = get_warehouse();
    oldfood = g_cur_colony_rec->stock[GOODS_FOOD];
    COLONY_CHANGED(g_cur_colony_rec) = 0;
    for (pupils = 0, lessons = 0, step = 0; step < GOODS_COUNT; step++) {
        opened[step] = g_cur_colony_rec->stock[step];
        delta = net_cargo_change(step, 0);
        if (who >= NATION_EUROPEAN_COUNT || !nation_is_human(who))
            delta = g_prod__i16[step] - g_consumption[step];
        if ((who >= NATION_EUROPEAN_COUNT || !nation_is_human(who)) && step == GOODS_FOOD)
            delta += g_game.difficulty >> 1;
        g_cur_colony_rec->stock[step] += delta;
        g_cur_colony_rec->stock[step] = max(g_cur_colony_rec->stock[step], 0);
        if (has_building(BUILDING_CUSTOM_HOUSE)) {
            if (!(g_cur_colony_rec->ai_flags & (COLONY_AI_BESIEGED | COLONY_AI_BLOCKADED))
                || who >= NATION_EUROPEAN_COUNT || !nation_is_human(who)) {
                useful =
                    (who < NATION_EUROPEAN_COUNT && nation_is_human(who)) ? custom_sell(step) : ai_sell(step);
                /* opencol: the rule option keeps a boycotted good in store (custom_held); its tick
                 * stays, so the selling starts again when the boycott ends. The original's rule sells
                 * it */
                if (rule(RULE_CUSTOM_HOUSE_OBEYS_BOYCOTTS) && useful != 0 && custom_held(step))
                    useful = 0;
                if (useful != 0 && g_cur_colony_rec->stock[step] >= 100) {
                    amount = g_cur_colony_rec->stock[step] - 50;
                    g_cur_colony_rec->stock[step] -= amount;
                    delta -= amount;
                    earnings = europe_bid_price(step) * amount;
                    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0) {
                        tithe = earnings * (int32_t)g_cur_nation_rec->tax / 100;
                        after_tax = earnings - tithe;
                    } else {
                        tithe = 0;
                        after_tax = earnings;
                    }
                    add_gold(g_cur_nation, (int32_t)after_tax);
                    traffic_to_europe(step, amount);
                    g_cur_nation_rec->royal_gold += tithe;
                    g_cur_nation_rec->net_take += after_tax;
                    if (who < NATION_EUROPEAN_COUNT && nation_is_human(who)) {
                        CancelMessage(1);
                        AddStringToMessage(g_cur_colony_rec->name);
                        AddToMessage(g_misc_words[MISC_SELLS]);
                        AddNumberToMessage(amount);
                        AddToMessage(g_goods_name_word[step]);
                        AddToMessage(g_misc_words[MISC_FOR]);
                        AddNumberToMessage(earnings);
                        BackspaceMessage();
                        AddStringToMessage(LIT_AT(".", 0x0d88));
                        if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0) {
                            AddNumberToMessage(g_cur_nation_rec->tax);
                            BackspaceMessage();
                            AddCMessageToMessage(CMSG_TAX);
                            AddNumberToMessage(tithe);
                            BackspaceMessage();
                            AddCMessageToMessage(CMSG_NET);
                            AddNumberToMessage(after_tax);
                        }
                        if (g_cur_colony_is_players)
                            viceroy_activate_message_2(1, 120L);
                    }
                }
            }
        }
        if (step != GOODS_FOOD) {
            above[step] = g_cur_colony_rec->stock[step] - hold;
            above[step] = minimax(above[step], 0, delta);
        } else
            above[step] = 0;
        if (g_prod__i16[step] != 0 && (delta > 0 || (delta == 0 && above[step] != 0)))
            g_cur_colony_rec->changed |= (int16_t)(1 << step);
    }
    former = colony_rebel();
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) != 0
        && g_cur_colony_rec->nation == ((uint8_t)g_game.mother_country_idx))
        rung = -(rung >> 1);
    else if (g_cur_colony_rec->pop > rung)
        rung -= former / 20;
    g_cur_colony_rec->bells_cap -= g_cur_colony_rec->bells_cap >> 6;
    g_cur_colony_rec->bells_cap = max(g_cur_colony_rec->bells_cap, 1L);
    g_cur_colony_rec->bells_cap += g_cur_colony_rec->pop * 2;
    g_cur_colony_rec->bells += rung - (g_cur_colony_rec->bells >> 6);
    g_cur_colony_rec->bells = max(g_cur_colony_rec->bells, 0L);
    g_cur_colony_rec->bells = min(g_cur_colony_rec->bells, g_cur_colony_rec->bells_cap);
    membership = colony_rebel();
    set_text_arg_l(0, (int32_t)membership);
    inform = (g_game.colony_options & COLOPT_NO_REBEL_MAJORITY) == 0;
    text[0] = 0;
    say_country(who, 0, text);
    set_name_slot(1, text);
    if (membership >= 50 && !(g_cur_colony_rec->status & COLONY_REBEL_MAJORITY)) {
        if (inform)
            g_msg_seen |= possible_popup(LIT("REBELMAJORITY"), !g_msg_seen, -1, 0, 0, DUDE_MILITARY, 0);
        g_cur_colony_rec->status |= COLONY_REBEL_MAJORITY;
    } else if (membership >= 100 && !(g_cur_colony_rec->status & COLONY_REBEL_UNANIMOUS)) {
        if (inform)
            g_msg_seen |= possible_popup(LIT("REBELUNANIMOUS"), !g_msg_seen, -1, 0, 0, DUDE_MILITARY, 0);
        g_cur_colony_rec->status |= COLONY_REBEL_UNANIMOUS;
    } else if (membership < 95 && (g_cur_colony_rec->status & COLONY_REBEL_UNANIMOUS)) {
        if (inform)
            g_msg_seen |= possible_popup(LIT("TORYMINORITY"), !g_msg_seen, -1, 0, 0, DUDE_MILITARY, 0);
        g_cur_colony_rec->status &= ~COLONY_REBEL_UNANIMOUS;
    } else if (membership < 50 && (g_cur_colony_rec->status & COLONY_REBEL_MAJORITY)) {
        if (inform)
            g_msg_seen |= possible_popup(LIT("TORYMAJORITY"), !g_msg_seen, -1, 0, 0, DUDE_MILITARY, 0);
        g_cur_colony_rec->status &= ~COLONY_REBEL_MAJORITY;
    } else if (former / 10 < membership / 10) {
        if ((g_game.colony_options & COLOPT_NO_SONS_OF_LIBERTY) == 0)
            g_msg_seen |= possible_popup(LIT("SONSUP"), !g_msg_seen, -1, 0, 0, DUDE_MILITARY, 0);
    } else if (((int16_t)(membership + 4)) / 10 < former / 10) {
        if ((g_game.colony_options & COLOPT_NO_SONS_OF_LIBERTY) == 0)
            g_msg_seen |= possible_popup(LIT("SONSDOWN"), !g_msg_seen, -1, 0, 0, DUDE_MILITARY, 0);
    }
    crown = (int16_t)(g_cur_colony_rec->pop * (100 - membership)) / 100;
    quota = 10 - g_game.difficulty;
    if (crown >= quota) {
        if (!(g_cur_colony_rec->status & COLONY_INEFFICIENT)
            && (g_game.colony_options & COLOPT_NO_BAD_GOVERNMENT) == 0) {
            set_text_arg_l(0, (int32_t)quota);
            g_msg_seen |= possible_popup(LIT("INEFFICIENT"), !g_msg_seen, -1, 0, 0, DUDE_COLONY, 0);
        }
        g_cur_colony_rec->status |= COLONY_INEFFICIENT;
    } else {
        if ((g_cur_colony_rec->status & COLONY_INEFFICIENT)
            && (g_game.colony_options & COLOPT_NO_BAD_GOVERNMENT) == 0)
            g_msg_seen |= possible_popup(LIT("EFFICIENT"), !g_msg_seen, -1, 0, 0, DUDE_COLONY, 0);
        g_cur_colony_rec->status &= ~COLONY_INEFFICIENT;
    }
    for (step = 0; step < GOODS_COUNT; step++) {
        if (step != GOODS_FOOD) {
            above[step] = min((int16_t)(g_cur_colony_rec->stock[step] - hold), above[step]);
            above[step] = max(above[step], 0);
        }
    }
    for (step = 0; g_cur_colony_rec->pop > step; step++) {
        nib = get_progress(step);
        seat = get_job(step);
        nib++;
        mastery = get_specialty(step);
        if (mastery == JOB_CRIMINAL || mastery == JOB_INDENTURED_SERVANT || mastery == JOB_COLONIST_ALT
            || mastery == JOB_COLONIST)
            choices[pupils++] = step;
        if (seat == JOB_TEACHER && lessons < 3) {
            if (mastery == JOB_COLONIST_ALT)
                mastery = JOB_INDENTURED_SERVANT;
            schooltype = g_spec_recs[mastery].school;
            if (schooltype < SCHOOL_NONE) {
                switch (schooltype) {
                case SCHOOL_SCHOOLHOUSE:
                    need = 4;
                    break;
                case SCHOOL_COLLEGE:
                    need = 6;
                    break;
                case SCHOOL_UNIVERSITY:
                default:
                    need = 8;
                    break;
                }
                if (need <= nib) {
                    diplomas[lessons++] = mastery;
                    nib = 0;
                }
            }
        }
        set_progress(step, nib);
    }
    for (step = 0; step < lessons; step++) {
        if (pupils == 0) {
            g_msg_seen |= possible_popup(LIT("TRAINFAIL"), !g_msg_seen, -1, 0, 0, DUDE_TRADE, 0x8025);
            break;
        }
        if (g_cur_colony_is_players != 0)
            set_mood(2);
        pick = rand_range(0, pupils - 1);
        novice = choices[pick];
        set_name_slot(0, g_cur_colony_rec->name);
        mastery = get_specialty(novice);
        if (mastery == JOB_CRIMINAL) {
            set_specialty(novice, JOB_INDENTURED_SERVANT);
            if ((g_game.colony_options & COLOPT_NO_TRAINED) == 0)
                g_msg_seen |= possible_popup(LIT("TRAINCRIMINAL"), !g_msg_seen, -1, 0, 0, DUDE_TRADE, 0x8025);
        } else if (mastery == JOB_INDENTURED_SERVANT) {
            set_specialty(novice, JOB_COLONIST_ALT);
            if ((g_game.colony_options & COLOPT_NO_TRAINED) == 0)
                g_msg_seen |=
                    possible_popup(LIT("TRAININDENTURED"), !g_msg_seen, -1, 0, 0, DUDE_TRADE, 0x8025);
        } else {
            set_specialty(novice, diplomas[step]);
            popup_say(1, g_spec_recs[diplomas[step]].name);
            if ((g_game.colony_options & COLOPT_NO_TRAINED) == 0)
                g_msg_seen |=
                    possible_popup(LIT("TRAINPROFESSION"), !g_msg_seen, -1, 0, 0, DUDE_TRADE, 0x8025);
        }
        for (novice = pick; (int16_t)(pupils - 1) > novice; novice++)
            choices[novice] = choices[novice + 1];
        pupils--;
    }
    for (step = 0; g_cur_colony_rec->pop > step; step++) {
        seat = get_job(step);
        spec = get_specialty(step);
        if (spec == JOB_CONVERT)
            continue;
        if (any_spec(spec))
            continue;
        if (seat < 1 || seat > 4)
            continue;
        if (g_specialty_tally[seat] != 0)
            continue;
        dice = 99;
        if (spec == JOB_INDENTURED_SERVANT)
            dice += 100;
        if (spec == JOB_CRIMINAL)
            dice += 200;
        if (rand_range(0, dice) != 0)
            continue;
        g_specialty_tally[seat]++;
        set_specialty(step, seat);
        popup_say(1, g_spec_recs[seat].name);
        if ((g_game.colony_options & COLOPT_NO_TRAINED) == 0)
            g_msg_seen |= possible_popup(LIT("TRAINPROFESSION"), !g_msg_seen, -1, 0, 0, DUDE_TRADE, 0x8025);
    }
    enough = food_box_size(0, 0);
    if (g_cur_colony_rec->stock[GOODS_FOOD] >= enough) {
        g_cur_colony_rec->stock[GOODS_FOOD] -= enough;
        create_unit(UNIT_COLONISTS, who, g_cur_colony_rec->x, g_cur_colony_rec->y);
        g_msg_seen |= possible_popup(LIT("NEWCOLONIST"), !g_msg_seen, -1, 0, 0, DUDE_RELIGION, 0);
    }
    if ((who >= NATION_EUROPEAN_COUNT || !nation_is_human(who)) && g_shortfall[GOODS_FOOD] < 3)
        g_shortfall[GOODS_FOOD] = 0;
    if (g_shortfall[GOODS_FOOD] != 0) {
        random_activate(g_random_seed);
        half = (g_game.season == 0);
        starving = 1;
        if (oldfood != 0)
            starving = 0;
        if (g_game.difficulty <= DIFFICULTY_EXPLORER) {
            if (g_game.year < 1520 || rand_range(0, 2 - g_game.difficulty) != 0)
                starving = 0;
        }
        if (starving == 0) {
            if (g_cur_colony_is_players != 0)
                new_mood(1);
            if (half != 0)
                g_msg_seen |= possible_popup(LIT("FOOD1"), !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
            else
                g_msg_seen |= possible_popup(LIT("FOOD2"), !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
        } else if (g_cur_colony_rec->pop == starving) {
            if (g_cur_colony_is_players != 0)
                force_mood(1);
            g_msg_seen |= possible_popup(LIT("VANISH"), 0, -1, 0, 0, DUDE_COLONY, 0);
        } else {
            if (g_cur_colony_is_players != 0)
                force_mood(1);
            if (half != 0)
                g_msg_seen |= possible_popup(LIT("STARVE1"), !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
            else
                g_msg_seen |= possible_popup(LIT("STARVE2"), !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
        }
        for (step = 0; step < starving; step++) {
            starved = rand_range(0, g_cur_colony_rec->pop - 1);
            delete_colonist(starved);
        }
        if (g_cur_colony_rec->pop == 0) {
            delete_colony(g_cur_colony_idx);
            g_new_building = -1;
            return;
        }
    } else if (g_deficit[GOODS_FOOD] != 0
               && g_cur_colony_rec->stock[GOODS_FOOD] < (int16_t)(g_deficit[GOODS_FOOD] * 4)
               && (g_game.colony_options & COLOPT_NO_FOOD_SHORTAGE) == 0) {
        if (g_cur_colony_is_players != 0)
            set_mood(1);
        set_text_arg_l(0, (int32_t)g_cur_colony_rec->stock[GOODS_FOOD]);
        g_msg_seen |= possible_popup(LIT("FOODLOW"), !g_msg_seen, -1, 0, 0, DUDE_COLONY, 0);
    }
    if ((g_game.colony_options & COLOPT_NO_MATERIALS_SHORTAGE) == 0) {
        if (g_shortfall[GOODS_LUMBER] != 0 && net_cargo_change(PROD_HAMMERS, 0) == 0)
            g_msg_seen |= possible_popup(LIT("LUMBER"), !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
        if (g_shortfall[GOODS_COTTON] != 0 && net_cargo_change(GOODS_CLOTH, 0) == 0)
            g_msg_seen |= possible_popup(LIT("COTTON"), !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
        if (g_shortfall[GOODS_TOBACCO] != 0 && net_cargo_change(GOODS_CIGARS, 0) == 0)
            g_msg_seen |= possible_popup(LIT("TOBACCO"), !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
        if (g_shortfall[GOODS_SUGAR] != 0 && net_cargo_change(GOODS_RUM, 0) == 0)
            g_msg_seen |= possible_popup(LIT("CANESUGAR"), !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
        if (g_shortfall[GOODS_FURS] != 0 && net_cargo_change(GOODS_COATS, 0) == 0)
            g_msg_seen |= possible_popup(LIT("FURS"), !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
        if (g_shortfall[GOODS_ORE] != 0
            && (int16_t)(net_cargo_change(GOODS_TOOLS, 0) - net_cargo_change(GOODS_MUSKETS, 0)) == 0)
            g_msg_seen |= possible_popup(LIT("ORE"), !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
        if (g_shortfall[GOODS_TOOLS] != 0 && net_cargo_change(GOODS_MUSKETS, 0) == 0)
            g_msg_seen |= possible_popup(LIT("TOOLS"), !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
    }
    g_cur_colony_rec->hammers += net_cargo_change(PROD_HAMMERS, 0);
    g_cur_colony_rec->hammers = max(g_cur_colony_rec->hammers, 0);
    if (get_production_cost(g_cur_colony_rec->item, &needed) <= g_cur_colony_rec->hammers
        && g_cur_colony_rec->item >= 0) {
        kind_of = get_production_class(g_cur_colony_rec->item, &index);
        if (kind_of == 1 && has_building(index)) {
            g_cur_colony_rec->status |= COLONY_BUILD_DONE;
            if (who < NATION_EUROPEAN_COUNT && nation_is_human(who)) {
                set_name_slot(1, get_production_name(g_cur_colony_rec->item));
                g_msg_seen |=
                    possible_popup(LIT("ALREADYHAVE"), !g_msg_seen, CMODE_BUILDING, 0, 0, DUDE_COLONY, 0);
            }
            /* hold stays the warehouse's size from the turn's start */
        } else {
            if (g_cur_colony_rec->stock[GOODS_TOOLS] < needed) {
                if (who < NATION_EUROPEAN_COUNT && nation_is_human(who)) {
                    if ((g_game.colony_options & COLOPT_NO_TOOLS_NEEDED) == 0) {
                        set_name_slot(1, get_production_name(g_cur_colony_rec->item));
                        set_text_arg_l(0, (int32_t)needed);
                        set_text_arg_l(1, (int32_t)g_cur_colony_rec->stock[GOODS_TOOLS]);
                        strcpy(text, LIT("NEEDTOOLS"));
                        if (g_cur_colony_rec->stock[GOODS_TOOLS] == 0)
                            strcat(text, LIT_AT("0", 0x0eab));
                        g_msg_seen |= possible_popup(text, !g_msg_seen, CMODE_BUILDING, 0, 0, DUDE_COLONY, 0);
                    }
                } else
                    g_cur_colony_rec->stock[GOODS_TOOLS] = needed;
            }
            if (g_cur_colony_rec->stock[GOODS_TOOLS] >= needed) {
                /* opencol: the hammers past the item's cost, at most this turn's, go to the next
                 * (hammers-and-bells-carry-over, rules.h); produce_something sets 0 once it built */
                int16_t left = 0;
                if (rule(RULE_HAMMERS_AND_BELLS_CARRY_OVER))
                    left = max(min((int16_t)(g_cur_colony_rec->hammers
                                             - get_production_cost(g_cur_colony_rec->item, &needed)),
                                   net_cargo_change(PROD_HAMMERS, 0)),
                               0);
                g_cur_colony_rec->stock[GOODS_TOOLS] -= needed;
                produce_something();
                if (g_cur_colony_rec->hammers == 0)
                    g_cur_colony_rec->hammers = left;
            }
            hold = get_warehouse();
        }
    } else
        hold = get_warehouse();
    g_nations[who].crosses += g_prod__i16[PROD_CROSSES];
    extra = (int16_t)(((job_count(JOB_LUMBERJACK) * 2) + ((int16_t)g_center_kind == 5)) * 5) >> 1;
    if (g_cur_colony_rec->stock[GOODS_LUMBER] > hold) {
        over = g_cur_colony_rec->stock[GOODS_LUMBER] - hold;
        extra -= min(over, above[GOODS_LUMBER]);
        extra = max(extra, 0);
    }
    rots = 0;
    for (step = 0; step < GOODS_COUNT; step++) {
        if (step == GOODS_FOOD)
            continue;
        over = g_cur_colony_rec->stock[step] - hold;
        if (over > 0) {
            if (g_cur_colony_rec->nation >= NATION_EUROPEAN_COUNT
                || !nation_is_human(g_cur_colony_rec->nation)) {
                overage = over;
                if (step == GOODS_MUSKETS) {
                    while (overage >= 50) {
                        overage -= 50;
                        g_nations[g_cur_colony_rec->nation].muskets++;
                    }
                }
                if (step == GOODS_HORSES) {
                    g_nations[g_cur_colony_rec->nation].horses += overage;
                    overage = 0;
                }
                traffic_to_europe(step, overage);
                earnings = g_goods_value[g_cur_colony_rec->nation][step] * overage;
                g_cur_nation_rec->trade_tons[step] += step;
                g_cur_nation_rec->trade_gold[step] += earnings;
                g_cur_nation_rec->gold += earnings;
            }
            if (above[step] >= over) {
                g_cur_colony_rec->stock[step] = hold;
            } else {
                over -= above[step];
                g_cur_colony_rec->stock[step] -= above[step];
                wasted = min(g_cur_colony_rec->stock[step], over);
                if (wasted < 2)
                    wasted = 0;
                if (wasted != 0) {
                    rots++;
                    what = step;
                }
                g_cur_colony_rec->stock[step] -= wasted;
            }
        }
    }
    if (rots != 0) {
        if (rots == 1) {
            g_text_args[0] = wasted;
            _fstrcpy(g_name_slots[1], strings(g_goods_name_word[what]));
            strcpy(text, LIT("SPOIL1"));
        } else
            strcpy(text, LIT("SPOIL2"));
        if (g_cur_colony_rec->warehouses >= 2)
            text[5] += 2;
        g_msg_seen |= possible_popup(text, !g_msg_seen, CMODE_GOODS, 0, 0, DUDE_COLONY, 0);
    }
    if (g_cur_colony_is_players != 0 && (g_game.colony_options & COLOPT_NO_NEW_CARGO) == 0) {
        for (step = 0; step < GOODS_COUNT; step++) {
            if (opened[step] / 100 < g_cur_colony_rec->stock[step] / 100 && step != GOODS_FOOD) {
                set_mood(2);
                popup_say(1, g_goods_name_word[step]);
                g_text_args[0] = hold;
                strcpy(text, LIT("CARGOREADY0"));
                if (g_cur_colony_rec->stock[step] == hold) {
                    text[10] = '1';
                    if (g_cur_colony_rec->warehouses >= 2)
                        text[10] = '2';
                }
                g_msg_seen |= possible_popup(text, !g_msg_seen, -1, 0, 0, DUDE_COLONY, 0);
                if (g_cur_colony_rec->nation < NATION_EUROPEAN_COUNT
                    && nation_is_human(g_cur_colony_rec->nation) && (g_game.game_flags & GAMEFLAG_TUTORIAL)
                    && (g_game.hint_flags & TUT_SHOWN_6) == 0
                    && (g_colonies[g_cur_colony_idx].status & 0x40)) {
                    set_text_arg_l(0, (int32_t)g_cur_colony_rec->stock[step]);
                    popup_say(0, g_goods_name_word[step]);
                    set_name_slot(1, g_cur_colony_rec->name);
                    popup_say(2, g_nation_name_word[g_cur_colony_rec->nation]);
                    popm(LIT("TUTORIAL6"), DUDE_NAVAL);
                    g_game.hint_flags |= TUT_SHOWN_6;
                }
            }
        }
    }
    while (g_depletion_rolls != 0) {
        if (rand_range(0, g_game.difficulty + 1) != 0) {
            g_cur_colony_rec->mine++;
            if (g_cur_colony_rec->mine >= 50) {
                g_cur_colony_rec->mine = g_cur_colony_rec->mine - 50;
                colony_depletion();
            }
        }
        g_depletion_rolls--;
    }
    if (g_msg_seen != 0)
        colony_show(g_cur_colony_idx);
    g_new_building = -1;
}

int16_t colony_add_unit(int16_t colony, int16_t u)
{
    int16_t colonist;
    int16_t result;

    set_colony(colony);
    colony_indian_table();
    compute_colony_parameters();
    colonist = guy_number_of_unit(u);
    result = try_to_set_job(colonist, JOB_FARMER);
    return result;
}

int16_t colony_add_unit_2(int16_t colony, int16_t u)
{
    int16_t colonist;
    /* never set: the original returns its stack slot, zeroed in the tests */
    int16_t result = 0;

    set_colony(colony);
    colony_indian_table();
    compute_colony_parameters();
    colonist = guy_number_of_unit(u);
    set_job(colonist, JOB_FARMER);
    return result;
}

void set_see(int16_t colony, int16_t nation)
{
    g_colonies[colony].hist_pop[nation] = g_colonies[colony].pop;
    g_colonies[colony].hist_bld[nation] = colony_building_level(colony, 0);
}

int16_t can_see(int16_t colony, int16_t nation)
{
    if (g_colonies[colony].nation == (uint8_t)nation || g_game.reveal_all != 0
        || g_colonies[colony].hist_pop[nation] != 0)
        return 1;
    return 0;
}

int16_t create_colony(int16_t nation, int16_t x, int16_t y, int16_t unit)
{
    int16_t k;
    int16_t coln;
    int16_t colonist;

    coln = -1;
    if (g_game.colony_count >= g_limits.colonies) {
        if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation))
            show_text_dialog(LIT("TOOMANYCOLONIES"));
        return coln;
    }
    g_nation_colony_count[nation]++;
    coln = g_game.colony_count;
    g_game.colony_count++;
    side_tables_created(SIDE_COLONIES, coln); /* opencol: OpenCol's own rows follow (tables.h) */
    set_colony(coln);
    *feature_loc(x, y) |= MAP1_SETTLEMENT;
    g_cur_colony_rec->nation = (uint8_t)nation;
    g_cur_colony_rec->x = (uint8_t)x;
    g_cur_colony_rec->y = (uint8_t)y;
    g_cur_colony_rec->ai_flags = 0;
    g_cur_colony_rec->status = 0;
    g_cur_colony_rec->ai_plan_flags = 0;
    g_cur_colony_rec->warehouses = 0;
    g_cur_colony_rec->capitols = 0;
    g_cur_colony_rec->mine = 0;
    COLONY_CHANGED(g_cur_colony_rec) = 0;
    g_cur_colony_rec->wanted_goods = 0xff;
    g_cur_colony_rec->pop = 0;
    g_cur_colony_rec->ai_idle_turns = 0;
    g_cur_colony_rec->want_defenders = 0;
    g_cur_colony_rec->turns_since_ship = 0;
    g_cur_colony_rec->bells_cap = 100;
    g_cur_colony_rec->bells = 0;
    g_cur_colony_rec->hammers = 0;
    g_cur_colony_rec->bonus_hammers = 0;
    memset(g_cur_colony_rec->flags2, 0, 2);
    custom_set(1, 1);
    custom_set(2, 1);
    custom_set(3, 1);
    custom_set(4, 1);
    custom_set(6, 1);
    custom_set(7, 1);
    custom_set(9, 1);
    custom_set(10, 1);
    custom_set(11, 1);
    custom_set(12, 1);
    memset(g_cur_colony_rec->flags, 0, 6);
    set_building(BUILDING_CARPENTERS_SHOP, 1);
    set_building(BUILDING_TOWN_HALL, 1);
    compute_colony_parameters();
    memset(g_cur_colony_rec->stock, 0, 32);
    memset(g_cur_colony_rec->slots, -1, 20);
    if (unit >= 0) {
        colonist = guy_number_of_unit(unit);
        if (colonist >= 0) {
            set_job(colonist, JOB_FARMER);
        } else {
            g_colonies[coln].pop = 1;
            set_job(0, JOB_FARMER);
            set_specialty(0, JOB_COLONIST_ALT);
        }
    }
    colony_indian_table();
    compute_colony_parameters();
    for (k = 0; k < 4; k++) {
        g_cur_colony_rec->hist_pop[k] = 1;
        g_cur_colony_rec->hist_bld[k] = 0;
        if (k >= 4 || (site_get(x, y) & ((int16_t)(0x10 << k))))
            g_cur_colony_rec->hist_pop[k] = 1;
    }
    if (water_access(x, y) && continent_at(g_ocean_x, g_ocean_y) == 1)
        g_colonies[coln].status |= 0x40;
    g_cur_colony_rec->item = 15;
    if (g_cur_colony_rec->status & 0x40)
        g_cur_colony_rec->item = 6;
    for (k = 0; k < 4; k++) {
        if (has_father(k, FATHER_FRANCISCO_DE_CORONADO))
            coronado_colony(g_cur_colony_idx, k);
    }
    return coln;
}

/* opencol: the ships in a colony that is going (abandoned, starved, disbanded) sail out to a square
 * of sea beside it, the first one that holds no other nation's units, each with the passengers
 * sentried aboard it, as when it leaves port. Called while the colony still stands, so a ship on a
 * trade route keeps its cargo. A colony with a ship in it always has sea beside it: none free stops
 * the game with a report */
static void ships_put_to_sea(int16_t x, int16_t y)
{
    int16_t u;
    int16_t next;
    int16_t d;
    int16_t sx = 0;
    int16_t sy = 0;
    int16_t top;

    for (u = top_unit_in_square(x, y); u >= 0; u = next) {
        next = next_unit(u);
        if (!unit_is_ship(u))
            continue;
        for (d = 0; d < 8; d++) {
            sx = x + g_dir_dx[d];
            sy = y + g_dir_dy[d];
            if (on_map(sx, sy) == 0 || terrain_is_ocean(sx, sy) == 0)
                continue;
            top = top_unit_in_square(sx, sy);
            if (top < 0 || unit_nation(top) == unit_nation(u))
                break;
        }
        if (d == 8)
            port_fatal("the colony at %d,%d is going and its ship %d (%d) has no free sea beside it", x, y, u,
                       g_units[u].type);
        stack_units(u);
        relocate_stacked_units(u, sx, sy);
        next = top_unit_in_square(x, y); /* the passengers it took are gone: from the top again */
    }
}

void delete_colony(int16_t c)
{
    int16_t num;
    int16_t dest;
    int16_t nation;
    int16_t gone;

    /* opencol: the colony's ships put to sea, always: a fix, not a rule option. The original leaves
     * them on the land, a 1994 bug: a land unit's attack there finds no defender (combat_vanish:
     * "Bad defense") and the square is cleared */
    ships_put_to_sea(g_colonies[c].x, g_colonies[c].y);
    nation = g_colonies[c].nation;
    g_nation_colony_count[nation]--;
    feature_set(g_colonies[c].x, g_colonies[c].y, MAP1_SETTLEMENT, 0);
    for (num = c; (int16_t)(g_game.colony_count - 1) > num; num++)
        g_colonies[num] = g_colonies[num + 1];
    side_tables_deleted(SIDE_COLONIES, c, g_game.colony_count); /* opencol (tables.h) */
    g_game.colony_count--;
    for (num = 0; g_game.trade_route_count > num; num++) {
        set_dest(num);
        for (dest = g_cur_route_rec->count - 1; dest >= 0; dest--) {
            set_route(dest);
            if (g_cur_route_stop->colony != 999) {
                if (g_cur_route_stop->colony == c)
                    kill_dest(dest);
                else if (g_cur_route_stop->colony > c)
                    g_cur_route_stop->colony--;
            }
        }
    }
    gone = c;
    for (c = g_game.unit_count - 1; c >= 0; c--) {
        if (unit_nation(c) < 4) {
            if (unit_home(c) == gone)
                unit_home(c) = -1;
            else if (unit_home(c) > gone)
                unit_home(c)--;
        }
    }
}

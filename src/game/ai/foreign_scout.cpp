/* ai/foreign_scout.cpp -- foreign scouts and their reports.
 *
 * From decomp/src/ovl15_5a20e. */
#include "port.h"
#include "ai/ai.h"
#include "colony/colony.h"
#include "data/data.h"
#include "lib/lib.h"
#include "politics/politics.h"
#include "ui/ui.h"
#include "units/units.h"
#include "view/view.h"

int16_t foreign_scout(int16_t u)
{
    int16_t rc;
    int16_t ans;
    int16_t unat;
    int16_t cn;
    int16_t taken;
    int16_t ox;
    int16_t oy;
    int16_t dir;
    int16_t chance;

    action_cursor_seen(ACTION_CURSOR_TALK); /* OpenCol: OPENCOL_CURSOR_SELFTEST only */
    rc = 0;
    unat = unit_nation(u);
    cn = g_cur_colony_rec->nation;
    if (unat < 4 && nation_is_human(unat)) {
        set_name_slot(0, g_cur_colony_rec->name);
        ans = DECIDE(Ask(Q_SCOUT_FOREIGN_COLONY).nation(unat).party(cn).unit(u).colony(g_cur_colony_idx),
                     popm(LIT("SCOUTCOLONY"), DUDE_SCOUT));
    } else {
        ans = 3;
    }
    if (ans != 3)
        rc = 1;
    if (ans >= 3)
        return rc;
    if (ans == 1) {
        if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
            popm(LIT("NOMAYORSDURINGREV"), DUDE_MILITARY);
            return rc;
        }
        ox = g_cur_colony_rec->x - g_units[u].x;
        oy = g_cur_colony_rec->y - g_units[u].y;
        dir = which_move(ox, oy);
        negotiate_europe(unat, cn, u, dir, 1);
    } else {
        chance = (building_level(BUILDING_STOCKADE) + 6) * 2;
        if ((int16_t)g_units[u].spec == JOB_SCOUT)
            chance = chance >> 1;
        if (g_game.turn_nation < NATION_EUROPEAN_COUNT && nation_is_human(g_game.turn_nation))
            chance += g_game.difficulty - 2;
        random_activate(g_random_seed);
        taken = rand_range(1, 36) <= chance;
        if (taken != 0) {
            set_name_slot(1, g_cur_colony_rec->name);
            set_text_arg_l(0, 100L);
            if (unat < 4 && nation_is_human(unat)) {
                popup_say(0, get_adjective(cn));
                popm(LIT("LOSTOURSCOUTS"), DUDE_SCOUT);
            } else if (cn < 4 && nation_is_human(cn)) {
                popup_say(0, get_adjective(unat));
                popm(LIT("LOSTTHEIRSCOUTS"), DUDE_SCOUT);
            }
            g_cur_colony_rec->stock[GOODS_HORSES] += 100;
            delete_unit(u);
            DrawMap(1);
        } else {
            g_scout_visit = 1;
            g_colony_mode = CMODE_UNITS;
            colony_show(g_cur_colony_idx);
            g_scout_visit = 0;
        }
    }
    return rc;
}

int16_t foreign_cargo(int16_t u)
{
    DOS_LOCAL(char, s, [0x50]);
    int16_t most;
    int16_t nat;
    int16_t amount;
    DosPopup__v1 *popup;
    int16_t stock;
    int16_t sel;
    int16_t profit;
    int16_t g;
    int16_t hold;
    int16_t value;
    int16_t tax;
    int16_t cargo_type;
    int16_t charge;
    int16_t res;
    int16_t who;
    int16_t best;
    int16_t offer;

    res = 1;
    who = unit_nation(u);
    nat = g_cur_colony_rec->nation;
    if (who >= NATION_EUROPEAN_COUNT || !nation_is_human(who))
        return res;
    if ((get_treaty(who, nat) & TREATY_PEACE) == 0) {
        show_text_dialog(LIT("TRADEATWAR"));
        return res;
    }
    if (has_father(who, FATHER_JAN_DE_WITT) == 0) {
        great(0, LIT_AT("LEADER2", 0x1aab), nat);
        text_dialog_sel(LIT("TRADEMERCANTILISM"), nat);
        return res;
    }
    if (g_units[u].cargo_count == 0) {
        text_dialog_sel(LIT("TRADENOCARGO"), nat);
        return res;
    }
    hold = 0;
    if (g_units[u].cargo_count > 1) {
        popup = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT_AT("TRADEWHICH", 0x1ad2), 0));
        if (popup == 0)
            return res;
        for (g = 0; g_units[u].cargo_count > g; g++) {
            cargo_type = get_cargo(u, g);
            itoa(amount = get_cargo_amount(u, g), s, 10);
            space_string(s);
            say_string(s, g_goods_name_word[cargo_type]);
            Popup_item((DosPopup *)(popup), s, g + 1);
        }
        Popup_item((DosPopup *)(popup), strings(g_misc_words[MISC_NOTHING]), 99);
        sel = DECIDE(Ask(Q_FOREIGN_TRADE_HOLD).nation(who).party(nat).unit(u).colony(g_cur_colony_idx),
                     Popup_exec((DosPopup *)(popup)));
        Popup_dtor(popup);
        if (sel == 0 || sel == 99)
            return res;
        hold = sel - 1;
    }
    cargo_type = get_cargo(u, hold);
    amount = get_cargo_amount(u, hold);
    value = g_goods_value[nat][cargo_type] * amount;
    tax = (int16_t)(g_nations[nat].tax * value) / 100;
    profit = value - tax;
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0 && (get_treaty(who, nat) & 2))
        profit = profit >> 1;
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0 || g_game.intervention_nation != nat)
        profit -= (int16_t)(rand_range(10, (g_game.difficulty + 1) * 12) * profit) / 100;
    else
        profit -= (int16_t)((g_game.difficulty + 5) * profit) / 100;
    profit = max(1, profit);
    best = -1;
    offer = -1;
    most = 0;
    for (g = 0; g < 16; g++) {
        if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0
            && (g == GOODS_MUSKETS || g == GOODS_TOOLS || g == GOODS_FOOD || g == GOODS_LUMBER))
            continue;
        if (g == cargo_type)
            continue;
        stock = min(100, g_cur_colony_rec->stock[g]);
        if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
            if (cargo_type == GOODS_MUSKETS || cargo_type == GOODS_HORSES) {
                if (g_game.intervention_nation == nat)
                    stock = 100;
                else
                    stock = max(stock, 50);
            }
        }
        charge = g_goods_value[nat][g] * stock;
        while (charge > value) {
            stock--;
            charge -= g_goods_value[nat][g];
        }
        if (stock <= 0)
            continue;
        if (charge > best) {
            best = charge;
            most = stock;
            offer = g;
        }
    }
    if (best < 0) {
        popup_say(0, g_goods_name_word[cargo_type]);
        set_text_arg_l(0, (int32_t)amount);
        text_dialog_sel(LIT("TRADENOWANT"), nat);
        return res;
    }
    popup_say(1, g_goods_name_word[cargo_type]);
    set_text_arg_l(1, (int32_t)amount);
    popup_say(0, g_goods_name_word[offer]);
    set_text_arg_l(0, (int32_t)most);
    set_text_arg_l(2, (int32_t)profit);
    sel = DECIDE(Ask(Q_FOREIGN_TRADE)
                     .nation(who)
                     .party(nat)
                     .unit(u)
                     .colony(g_cur_colony_idx)
                     .goods(cargo_type)
                     .amount(profit),
                 text_dialog_sel(LIT("TRADEWITH"), nat));
    if (sel > 2)
        return res;
    if (sel == 1) {
        /* opencol: the goods taken in barter are stowed like any other load, topping up a hold
         * that already carries them before taking the emptied one. The
         * original wrote them over the traded hold, leaving two part-full holds of one goods
         * that no other way of loading makes. A hold freed this way could already be had by
         * unloading and loading again in the player's own colony. */
        unload_cargo(u, hold);
        stow_cargo(u, offer, most);
    } else {
        unload_cargo(u, hold);
        g_nations[who].gold += profit;
    }
    g_cur_colony_rec->stock[cargo_type] += amount;
    return res;
}

int16_t foreign_city(int16_t u, int16_t colony)
{
    int16_t before;
    int16_t rc = 0;

    before = g_game.unit_count;
    set_colony(colony);
    if (g_units[u].type == UNIT_SCOUTS)
        rc = foreign_scout(u);
    else if (unit_type_of(u).holds != 0)
        rc = foreign_cargo(u);
    if (g_game.unit_count != before)
        return rc;
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && rc == 0
        && (g_cur_colony_rec->nation >= NATION_EUROPEAN_COUNT || !nation_is_human(g_cur_colony_rec->nation))
        && g_cur_colony_rec->nation != ((uint8_t)g_game.mother_country_idx) && unit_nation(u) < 4
        && nation_is_human(unit_nation(u))) {
        show_text_dialog(LIT("NOWARSDURINGREV"));
        rc = 1;
    }
    if (rc != 0)
        end_unit_turn(u);
    return rc;
}

/* ai/diplomacy.cpp -- treaties, negotiations and first meetings.
 *
 * From decomp/src/ovl15_56a10. */
#include "port.h"
#include "ai/ai.h"
#include "colony/colony.h"
#include "data/data.h"
#include "europe/europe.h"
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

int16_t siege_check_2(int16_t *best_out, int16_t *own_out, int16_t *total_out, int16_t nation)
{
    int16_t id;
    int16_t i;
    int16_t power;
    int16_t leader;
    int16_t tally;
    int16_t hin;
    int16_t sx;
    int16_t sy;
    int16_t n;
    int16_t own;
    int16_t off;

    id = top_unit_in_square(g_cur_colony_rec->x, g_cur_colony_rec->y);
    if (id >= 0)
        own = stack_check(id, 10);
    else
        own = 0;
    leader = -1;
    power = 0;
    off = 0;
    hin = 0;
    for (i = 0; i < 8; i++) {
        sx = g_cur_colony_rec->x + g_dir_dx[i];
        sy = g_cur_colony_rec->y + g_dir_dy[i];
        id = top_unit_in_square(sx, sy);
        if (id >= 0) {
            n = unit_nation(id);
            tally = stack_check(id, 10);
            if (n != nation)
                continue;
            else {
                off += stack_check(id, 11) >> 3;
                power += tally;
                if (tally >= hin) {
                    hin = tally;
                    leader = n;
                }
            }
        }
    }
    if (best_out != 0)
        *best_out = leader;
    if (own_out != 0)
        *own_out = own;
    if (total_out != 0)
        *total_out = power;
    return off;
}

void set_ranks(void)
{
    int16_t n;
    DOS_LOCAL(int16_t, val, [4]);
    int16_t sum;
    int16_t id;

    for (n = 0; n < NATION_EUROPEAN_COUNT; n++) {
        g_rank_ids[n] = (uint8_t)n;
        sum = (int16_t)(g_nations[n].gold / 100) + g_nation_colony_count[n] * 2 + g_nation_population[n]
            + g_military_power[n];
        val[n] = sum;
    }
    sort_16x16(4, (char *)(g_rank_ids), (uint16_t *)(val));
    for (n = 0; n < NATION_EUROPEAN_COUNT; n++) {
        id = g_rank_ids[n];
        g_rank[id] = (uint8_t)n;
    }
}

int16_t indian_make_peace(int16_t nation, int16_t tribe)
{
    int16_t r = treaty_on(nation, tribe, TREATY_PEACE);

    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        popup_say(0, get_name(tribe));
        popup_say(1, get_name(nation));
        popi(LIT("INDIANPEACE"), tribe - 4);
        if (pissed(nation - 4, tribe) < TRIBE_ATTITUDE_MEDIUM) {
            popup_say(0, get_adjective(tribe));
            popi(LIT("INDIANCOME"), tribe - 4);
        }
    }
    return r;
}

/* negotiate_tribe's helpers. nation is the European one, tribe_nation the tribe's nation index
 * (4 to 11); g_cur_tribe is the tribe's own (set_tribe(tribe_nation - 4)). */

/* The first meeting: the tribe and nation make contact (treaty bit 0x20), its anger is cut to
 * 20 at most, and, after the human player's welcome (INDIANWELCOME, with the tribe's music and
 * woodcut), it makes peace, unless the human shuns it (reply 2: INDIANSHUN, angered to the
 * full). A computer player always makes peace. */
static void tribe_first_meeting(int16_t nation, int16_t tribe_nation, int16_t unit, int16_t &relation,
                                int16_t &mood)
{
    int16_t tune;
    int16_t ans;

    relation = treaty_on(nation, tribe_nation, TREATY_CONTACT);
    g_cur_tribe_rec->anger[nation] = min(g_cur_tribe_rec->anger[nation], 20);
    mood = pissed(g_cur_tribe, nation);
    popup_say(0, get_adjective(tribe_nation));
    popup_say(1, g_level[g_cur_tribe_rec->level].settlements);
    set_text_arg_l(0, (int32_t)g_tribe_settlement_count[g_cur_tribe]);
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        tune = MOOD_NATIVES;
        if (g_cur_tribe == TRIBE_INCAS)
            tune = MOOD_PIZARRO_AT_CUZCO;
        if (g_cur_tribe == TRIBE_AZTECS)
            tune = MOOD_TENOCHTITLAN;
        if (g_game.turn_counter >= 20 || g_sound_music == 0 || g_cur_tribe < 2)
            force_mood(tune);
        else
            set_mood(tune);
        force_map(g_units[unit].x, g_units[unit].y);
        switch (g_cur_tribe) {
        case TRIBE_INCAS:
            woodcut(WOODCUT_THE_INCA_NATION);
            break;
        case TRIBE_AZTECS:
            woodcut(WOODCUT_THE_AZTEC_EMPIRE);
            break;
        default:
            woodcut(WOODCUT_MEETING_THE_NATIVES);
            break;
        }
        ans = DECIDE(Ask(Q_NATIVES_WELCOME).nation(nation).party(tribe_nation).unit(unit),
                     popi(LIT("INDIANWELCOME"), g_cur_tribe));
    } else
        ans = 1;
    if (ans != 2)
        relation = indian_make_peace(nation, tribe_nation);
    else {
        piss_off(g_cur_tribe, nation, 100, 0);
        popup_say(0, get_name(tribe_nation));
        popi(LIT("INDIANSHUN"), g_cur_tribe);
    }
    g_cur_tribe_rec->mood[nation] = 2;
}

/* Who meets whom: unit (who, at first) faces direction dir; nothing happens for a unit with
 * flags2 bit 8 or one in a village. A native unit meets the colony col or the wagon train train
 * it faces and stays the unit. A European unit meets nothing, unless the unit it faces is a
 * wagon train: then train becomes the European unit, the direction turns back and unit becomes
 * the one it faces. ux, uy and tx, ty are then unit's square and the one it faces. Returns 0
 * when there is no meeting, or unit has no village. */
static int16_t tribe_find_parties(int16_t who, int16_t &unit, int16_t dir, int16_t &train, int16_t &col,
                                  int16_t &ux, int16_t &uy, int16_t &tx, int16_t &ty)
{
    int16_t unation;

    ux = g_units[unit].x;
    uy = g_units[unit].y;
    tx = g_dir_dx[dir] + ux;
    ty = g_dir_dy[dir] + uy;
    if ((g_units[unit].flags2 & 8) != 0)
        return 0;
    if (is_village(ux, uy) >= 0)
        return 0;
    unation = unit_nation(unit);
    unit = top_unit_in_square(tx, ty);
    if (unation < NATION_EUROPEAN_COUNT) {
        if (g_units[unit].type == UNIT_WAGON_TRAIN) {
            train = who;
            dir = dir ^ 4;
            if (unit < 0)
                return 0;
        } else
            return 0;
    } else {
        if (unit >= 0 && g_units[unit].type == UNIT_WAGON_TRAIN)
            train = unit;
        col = find_colony(tx, ty);
        unit = who;
    }
    ux = g_units[unit].x;
    uy = g_units[unit].y;
    tx = g_dir_dx[dir] + ux;
    ty = g_dir_dy[dir] + uy;
    if ((int16_t)unit_home(unit) < 0)
        return 0;
    return 1;
}

/* The tribe's mood (mood, from pissed) and its village's grudge against nation: a hostile
 * tribe (75 and over) does nothing; a mad village (a grudge of 128 and over, or a tribe that
 * made a demand last time, mood[] 1) may do nothing, by the size of its grudge. Else the dice
 * decide whether it is generous; it gives gifts (gifts2) when generous, not mad, and calm
 * (under 50; else it only remembers the meeting as friendly, mood[] 2). Sets unit's village.
 * Returns 0 when nothing happens. */
static int16_t tribe_weigh_moods(int16_t nation, int16_t unit, int16_t mood, int16_t &hostile,
                                 int16_t &generous, int16_t &gifts2)
{
    int16_t grudge;
    int16_t mad;
    int16_t die;

    set_village((int16_t)unit_home(unit));
    grudge = g_cur_settlement_rec->anger[nation];
    mad = (grudge >= 128);
    hostile = (mood >= 75);
    if (g_cur_tribe_rec->mood[nation] == 1)
        mad = 1;
    if (hostile != 0)
        return 0;
    if (mad != 0) {
        die = rand_range(1, 128);
        if ((int16_t)(grudge - 128) > die)
            return 0;
    }
    die = rand_range(1, 328);
    generous = (max((int16_t)(mood - 25), 0) * 4 + grudge <= die);
    gifts2 = generous;
    if (mad != 0 || hostile != 0)
        gifts2 = 0;
    if (gifts2 != 0 && mood >= 50) {
        gifts2 = 0;
        g_cur_tribe_rec->mood[nation] = 2;
    }
    return 1;
}

/* At a human colony, the native unit is shown stepping toward it, and sometimes the tribe's
 * music plays. */
static void tribe_show_approach(int16_t nation, int16_t who, int16_t col, int16_t ux, int16_t uy, int16_t tx,
                                int16_t ty)
{
    int16_t tune;

    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation) && col >= 0) {
        set_center(tx, ty, 0);
        slide_icon(who, 192, -1, ux, uy, tx, ty);
        DrawMapRegion(tx, ty, 2, 2, 1);
        if (rand_range(0, 8) == 0) {
            tune = MOOD_NATIVES;
            if (g_cur_tribe == TRIBE_INCAS)
                tune = MOOD_PIZARRO_AT_CUZCO;
            if (g_cur_tribe == TRIBE_AZTECS)
                tune = MOOD_TENOCHTITLAN;
            set_mood(tune);
        }
    }
}

/* A hungry tribe (it buys more food than it sells, indian_supply_and_demand) asks a colony with
 * 75 food or more for half of it (INDIANBEGFOOD; a computer player gives, except Spain).
 * Given (reply 2), the village forgets its grudge, the tribe calms by 5 or more (10 at a
 * capital) and it gives gifts (begged), or by the difficulty's dice stays without; refused,
 * the grudge grows by half and the tribe angers, and a generous one gives nothing. Returns 0
 * when the meeting ends there. */
static int16_t tribe_beg_food(int16_t nation, int16_t tribe_nation, int16_t unit, int16_t col,
                              int16_t hostile, int16_t generous, int16_t &gifts2, int16_t &begged,
                              int16_t &ret)
{
    int16_t surplus;
    int16_t gives;
    int16_t ans;
    int16_t deltax;

    surplus = g_native_buy[GOODS_FOOD] - g_native_sell[GOODS_FOOD];
    if (surplus > 0 && hostile == 0 && col >= 0) {
        set_colony(col);
        if (g_cur_colony_rec->stock[GOODS_FOOD] >= 75) {
            gives = g_cur_colony_rec->stock[GOODS_FOOD] >> 1;
            if (rand_range(1, 100) <= surplus) {
                ret = 1;
                popup_say(0, get_adjective(tribe_nation));
                set_name_slot(1, g_cur_colony_rec->name);
                set_text_arg_l(0, (int32_t)gives);
                set_text_arg_l(1, (int32_t)g_cur_colony_rec->stock[GOODS_FOOD]);
                if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
                    force_map(g_units[unit].x, g_units[unit].y);
                    ans = DECIDE(Ask(Q_NATIVES_BEG_FOOD)
                                     .nation(nation)
                                     .party(tribe_nation)
                                     .unit(unit)
                                     .colony(col)
                                     .goods(GOODS_FOOD)
                                     .amount(gives),
                                 popi(LIT("INDIANBEGFOOD"), g_cur_tribe));
                } else
                    ans = (nation == NATION_SPAIN) ? 1 : 2;
                if (ans == 2) {
                    g_cur_colony_rec->stock[GOODS_FOOD] -= gives;
                    g_cur_settlement_rec->anger[nation] = 0;
                    deltax = -5;
                    if ((g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL) != 0)
                        deltax = deltax * 2;
                    while ((int16_t)(pissed(g_cur_tribe, nation) + deltax) > 70)
                        deltax -= 5;
                    piss_off(g_cur_tribe, nation, deltax, 0);
                    begged = 1;
                    if (gifts2 == 0 && rand_range(0, g_game.difficulty) != 0)
                        return 0;
                    gifts2 = 1;
                    g_cur_tribe_rec->mood[nation] = 2;
                } else {
                    g_cur_settlement_rec->anger[nation] += g_cur_settlement_rec->anger[nation] >> 1;
                    deltax = ((g_game.difficulty + 1) >> 1) + 1;
                    if ((g_cur_settlement_rec->flags & SETTLEMENT_CAPITAL) != 0)
                        deltax = deltax * 2;
                    if (generous != 0)
                        deltax = deltax >> 1;
                    piss_off(g_cur_tribe, tribe_nation, deltax, 0);
                    if (g_cur_tribe_rec->mood[nation] == 2)
                        g_cur_tribe_rec->mood[nation] = 0;
                    if (gifts2 != 0)
                        return 0;
                }
            }
        }
    }
    return 1;
}

/* The tribe's gifts to the colony col (none without one): converts, when nation's mission is in
 * the village (by the tribe's level, double with a Jesuit mission; INDIANSCONVERT); else food
 * up to 75 to a colony with 25 or less, when the tribe has food to sell and did not beg it
 * (INDIANGIVEFOOD); else 5 or more of one of the three goods it has most of (by the dice; not
 * food, nor silver from a tribe below advanced), up to what the colony's warehouse holds
 * (INDIANGIVESTUFF). order is negotiate_tribe's DOS_LOCAL, sorted by sort_16x16. */
static void tribe_give_gifts(int16_t nation, int16_t tribe_nation, int16_t unit, int16_t col, int16_t begged,
                             char *order, int16_t &ret)
{
    int16_t room;
    int16_t chance;
    int16_t gives;
    int16_t n;
    int16_t die;
    int16_t valid;
    int16_t goods;
    int16_t qty;

    if (col < 0)
        return;
    g_cur_tribe_rec->mood[nation] = 2;
    set_colony(col);
    room = get_warehouse();
    g_cur_settlement_rec->anger[nation] = 0;
    popup_say(0, get_adjective(tribe_nation));
    if ((g_cur_settlement_rec->mission & 0xf) == nation) {
        chance = g_cur_tribe_rec->level + 2;
        if ((g_cur_settlement_rec->mission & 0x10) != 0)
            chance = chance * 2;
        if (rand_range(0, 15) < chance) {
            if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
                set_name_slot(0, g_cur_colony_rec->name);
                popi(LIT("INDIANSCONVERT"), g_cur_tribe);
            }
            unit = create_unit(UNIT_COLONISTS, g_cur_colony_rec->nation, g_cur_colony_rec->x,
                               g_cur_colony_rec->y);
            if (unit < 0)
                return;
            g_units[unit].spec = JOB_CONVERT;
            ret = 1;
            return;
        }
    }
    if (g_native_sell[GOODS_FOOD] > g_native_buy[GOODS_FOOD] && begged == 0
        && g_cur_colony_rec->stock[GOODS_FOOD] <= 25) {
        gives = 75 - g_cur_colony_rec->stock[GOODS_FOOD];
        set_text_arg_l(0, (int32_t)gives);
        g_cur_colony_rec->stock[GOODS_FOOD] += gives;
        if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
            force_map(g_units[unit].x, g_units[unit].y);
            popi(LIT("INDIANGIVEFOOD"), g_cur_tribe);
        }
        ret = 1;
        return;
    }
    g_native_sell[GOODS_FOOD] = 0;
    for (n = 0; n < 16; n++) {
        order[n] = (char)n;
        if (g_cur_colony_rec->stock[n] > (int16_t)(room - 10))
            g_native_sell[n] = 1;
    }
    sort_16x16(16, order, (uint16_t *)(g_native_sell));
    die = rand_range(1, 3);
    do {
        valid = 1;
        goods = order[16 - die];
        if (goods == GOODS_SILVER && g_cur_tribe_rec->level < LEVEL_ADVANCED)
            valid = 0;
        if (goods == GOODS_FOOD)
            valid = 0;
        if (valid == 0)
            die++;
    } while (valid == 0);
    qty = g_native_sell[16 - die] + 5;
    qty = min(qty, 100 / (g_goods_value[g_cur_colony_rec->nation][goods] + 1));
    qty = min(qty, 100);
    qty = max(qty, 5);
    qty = min(qty, (int16_t)(room - g_cur_colony_rec->stock[goods]));
    qty = max(2, qty);
    set_name_slot(1, g_cur_colony_rec->name);
    set_text_arg_l(0, (int32_t)qty);
    popup_say(2, g_goods_name_word[goods]);
    g_cur_colony_rec->stock[goods] += qty;
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        force_map(g_units[unit].x, g_units[unit].y);
        popi(LIT("INDIANGIVESTUFF"), g_cur_tribe);
    }
    ret = 1;
}

/* A tribe with nothing to ask (friendly, mood[] 2, or with no colony or train to ask of) only
 * comments (INDIANCOMMENT), and the village forgets its grudge. */
static void tribe_comment(int16_t nation, int16_t tribe_nation)
{
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        popup_say(0, get_adjective(tribe_nation));
        popup_say(1, get_name(nation));
        popi(LIT("INDIANCOMMENT"), g_cur_tribe);
    }
    g_cur_settlement_rec->anger[nation] = 0;
}

/* The tribe demands of the colony col the goods it values most (up to 100; horses and muskets
 * dearer, muskets by the dice; halved by the dice; INDIANCITY). A computer player gives
 * (reply 2) unless they are muskets or the colony is defended. Given, the village forgets its
 * grudge, the tribe calms by the goods' worth, and muskets or horses arm or mount the unit (or
 * go to the tribe's stores); refused, the village's grudge grows by 128. Either way the tribe
 * remembers it asked (mood[] 1). Returns 0, asking nothing, when the colony has nothing of
 * value. */
static int16_t tribe_demand_goods(int16_t nation, int16_t tribe_nation, int16_t unit, int16_t col, int16_t tx,
                                  int16_t ty)
{
    int16_t goods;
    int16_t best;
    int16_t n;
    int16_t have;
    int16_t price;
    int16_t val;
    int16_t qty;
    int16_t tune;
    int16_t ans;
    int16_t deltax;

    set_colony(col);
    goods = -1;
    best = 0;
    for (n = 0; n < 16; n++) {
        have = min(g_cur_colony_rec->stock[n], 100);
        price = g_goods_value[nation][n];
        if (n == GOODS_HORSES)
            price += 10 - g_cur_tribe_rec->horse_herds;
        if (n == GOODS_MUSKETS)
            price += (int16_t)(rand_range(1, 4) + (g_game.difficulty + (4 - g_cur_tribe_rec->level)));
        val = price * have;
        if (val > best) {
            best = val;
            goods = n;
            qty = have;
        }
    }
    if (goods < 0)
        return 0;
    g_cur_tribe_rec->mood[nation] = 1;
    if (rand_range(0, g_game.difficulty + 1) == 0)
        qty = qty >> 1;
    popup_say(0, get_adjective(nation));
    popup_say(1, get_adjective(tribe_nation));
    popup_say(2, g_goods_name_word[goods]);
    set_name_slot(3, g_cur_colony_rec->name);
    set_text_arg_l(0, (int32_t)qty);
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        tune = MOOD_NATIVES;
        if (g_cur_tribe == TRIBE_INCAS)
            tune = MOOD_PIZARRO_AT_CUZCO;
        if (g_cur_tribe == TRIBE_AZTECS)
            tune = MOOD_TENOCHTITLAN;
        force_mood(tune);
        force_map(g_units[unit].x, g_units[unit].y);
        ans = DECIDE(Ask(Q_NATIVES_DEMAND_GOODS)
                         .nation(nation)
                         .party(tribe_nation)
                         .unit(unit)
                         .colony(col)
                         .goods(goods)
                         .amount(qty),
                     popi(LIT("INDIANCITY"), g_cur_tribe));
    } else {
        ans = 2;
        if (goods == GOODS_MUSKETS)
            ans = 1;
        if (stack_check(top_unit_in_square(tx, ty), 10) != 0)
            ans = 1;
    }
    if (ans == 2) {
        g_cur_settlement_rec->anger[nation] = 0;
        deltax = -((int16_t)(best * 4) / 100);
        while ((int16_t)(pissed(g_cur_tribe, nation) + deltax) > 70)
            deltax -= 5;
        piss_off(g_cur_tribe, nation, deltax, 0);
        g_cur_colony_rec->stock[goods] -= qty;
        if (goods == GOODS_MUSKETS) {
            if (is_armed(unit) == 0)
                g_units[unit].type++;
            else
                g_cur_tribe_rec->muskets++;
        }
        if (goods == GOODS_HORSES) {
            if (is_horse(unit) == 0)
                g_units[unit].type = g_units[unit].type + 2;
            else
                g_cur_tribe_rec->horses += 50;
            g_cur_tribe_rec->horse_herds++;
        }
    } else
        g_cur_settlement_rec->anger[nation] += 128;
    return 1;
}

/* The tribe demands the first cargo of the wagon train train (INDIANWAGONS; a computer player
 * gives, reply 1). Given, the village forgets its grudge and the tribe calms by the cargo's
 * worth; refused, the grudge grows by 128. The tribe remembers it asked (mood[] 1). */
static void tribe_demand_cargo(int16_t nation, int16_t tribe_nation, int16_t unit, int16_t who, int16_t train,
                               int16_t ux, int16_t uy, int16_t tx, int16_t ty)
{
    int16_t goods;
    int16_t qty;
    int16_t tune;
    int16_t ans;
    int16_t deltax;

    g_cur_tribe_rec->mood[nation] = 1;
    goods = get_cargo(train, 0);
    qty = get_cargo_amount(train, 0);
    popup_say(0, get_adjective(nation));
    popup_say(1, get_adjective(tribe_nation));
    popup_say(2, g_goods_name_word[goods]);
    set_text_arg_l(0, (int32_t)qty);
    if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation)) {
        tune = MOOD_NATIVES;
        if (g_cur_tribe == TRIBE_INCAS)
            tune = MOOD_PIZARRO_AT_CUZCO;
        if (g_cur_tribe == TRIBE_AZTECS)
            tune = MOOD_TENOCHTITLAN;
        force_mood(tune);
        set_center(tx, ty, 0);
        slide_icon(who, 192, -1, ux, uy, tx, ty);
        DrawMapRegion(tx, ty, 2, 2, 1);
        force_map(g_units[unit].x, g_units[unit].y);
        ans = DECIDE(Ask(Q_NATIVES_DEMAND_CARGO)
                         .nation(nation)
                         .party(tribe_nation)
                         .unit(train)
                         .goods(goods)
                         .amount(qty),
                     popi(LIT("INDIANWAGONS"), g_cur_tribe));
    } else
        ans = 1;
    if (ans == 1) {
        g_cur_settlement_rec->anger[nation] = 0;
        deltax = -((int16_t)((g_goods_value[nation][goods] * qty) * 4) / 100);
        piss_off(g_cur_tribe, nation, deltax, 0);
        unload_cargo(train, 0);
    } else
        g_cur_settlement_rec->anger[nation] += 128;
}

/* negotiate_tribe's end on every path: when something happened, a native unit's turn ends. */
static int16_t negotiate_tribe_done(int16_t who, int16_t ret)
{
    if (ret != 0 && unit_nation(who) >= 4)
        end_unit_turn(who);
    return ret;
}

/* A unit of nation meets one of tribe_nation (or its village's people meet a colony or a wagon
 * train): at the first meeting they make contact and peace; then the tribe may beg for food,
 * give gifts, or demand goods of a colony or a wagon train, by its mood and its village's
 * grudge. Returns 1 when something happened; the native unit's turn then ends. */
int16_t negotiate_tribe(int16_t nation, int16_t tribe_nation, int16_t unit, int16_t dir)
{
    int16_t ret;
    DOS_LOCAL(int16_t, mood, );
    int16_t ux;
    DOS_LOCAL(int16_t, col, );
    int16_t generous;
    DOS_LOCAL(int16_t, train, );
    int16_t gifts2;
    int16_t who;
    DOS_LOCAL(int16_t, hostile, );
    int16_t ty;
    int16_t tx;
    DOS_LOCAL(int16_t, begged, );
    int16_t relation;
    int16_t uy;
    DOS_LOCAL(char, order, [16]);

    train = -1;
    col = -1;
    ret = 0;
    gifts2 = 0;
    begged = 0;
    who = unit;
    set_tribe(tribe_nation - 4);
    mood = pissed(g_cur_tribe, nation);
    relation = get_treaty(nation, tribe_nation);
    if ((relation & 0x20) == 0) {
        tribe_first_meeting(nation, tribe_nation, unit, relation, mood);
        ret = 1;
        return negotiate_tribe_done(who, ret);
    }
    if (tribe_find_parties(who, unit, dir, train, col, ux, uy, tx, ty) == 0)
        return negotiate_tribe_done(who, ret);
    if (tribe_weigh_moods(nation, unit, mood, hostile, generous, gifts2) == 0)
        return negotiate_tribe_done(who, ret);
    tribe_show_approach(nation, who, col, ux, uy, tx, ty);
    indian_supply_and_demand();
    if (tribe_beg_food(nation, tribe_nation, unit, col, hostile, generous, gifts2, begged, ret) == 0)
        return negotiate_tribe_done(who, ret);
    if (gifts2 != 0) {
        tribe_give_gifts(nation, tribe_nation, unit, col, begged, order, ret);
        return negotiate_tribe_done(who, ret);
    }
    /* The tribe's demand: of the colony, else (when it has nothing of value) of the wagon train. */
    for (;;) {
        if (g_cur_tribe_rec->mood[nation] == 2 || (col < 0 && train < 0)) {
            tribe_comment(nation, tribe_nation);
            return negotiate_tribe_done(who, ret);
        }
        if (col < 0)
            break;
        if (tribe_demand_goods(nation, tribe_nation, unit, col, tx, ty) != 0) {
            ret = 1;
            return negotiate_tribe_done(who, ret);
        }
        col = -1;
    }
    if (train >= 0) {
        tribe_demand_cargo(nation, tribe_nation, unit, who, train, ux, uy, tx, ty);
        ret = 1;
    }
    return negotiate_tribe_done(who, ret);
}

void great(int16_t slot, char *name, int16_t n)
{
    char *str;
    int16_t i;
    DOS_LOCAL(char, tmp, [0x50]);

    str = tmp;
    strcpy(tmp, LIT("GREAT"));
    strcat(tmp, name);
    if (!text_open(g_popup_game_txt, tmp)) {
        for (i = 0; i <= n; i++)
            str = text_get();
    }
    set_name_slot(slot, str);
    text_close();
}

void meek(int16_t slot, int16_t flag)
{
    char *str;
    int16_t i;
    int16_t count;
    DOS_LOCAL(char, tmp, [0x50]);

    str = tmp;
    if (!text_open(g_popup_game_txt, LIT("MEEKNESS"))) {
        count = flag ? 1 : 2;
        for (i = 0; i < count; i++)
            str = text_get();
    }
    set_name_slot(slot, str);
    text_close();
}

int16_t is_enemy(int16_t nation, int16_t other)
{
    int16_t who;
    int16_t got;
    int16_t want;
    int16_t any;
    int16_t n;
    int16_t k;

    if ((uint8_t)g_game.player_nation == g_rank_ids[3])
        return 0;
    if (g_game.turn_counter < 40)
        return 0;
    if (g_pop_by_nation[nation] < 8 && g_pop_by_nation[other] < 8)
        return 0;
    who = g_game.player_nation;
    if (g_nations[nation].flags & 4)
        return 0;
    if (g_nations[other].flags & 4)
        return 0;
    if (TREATY_AT_WAR(get_treaty(nation, who))
        && (g_military_power[who] > g_military_power[nation]
            || g_nation_population[who] > g_nation_population[nation]))
        return 0;
    if (TREATY_AT_WAR(get_treaty(other, who))
        && (g_military_power[who] > g_military_power[other]
            || g_nation_population[who] > g_nation_population[nation]))
        return 0;
    n = 0;
    for (k = 0; k < 4; k++) {
        if (k == nation)
            continue;
        if (k == other)
            continue;
        if (TREATY_AT_WAR(get_treaty(nation, k)))
            n++;
    }
    if (!TREATY_AT_WAR(get_treaty(nation, other)))
        n++;
    n -= g_leader_traits[nation][0];
    got = any = 0;
    want = 1;
    for (k = 1; k < 15; k++) {
        if (g_region_colony_count[nation][k] != 0
            && ((int16_t)(g_region_unit_count[nation][k] >> 1) + (uint8_t)(g_region_attack[nation][k] >> 1))
                < g_region_attack[other][k])
            return 0;
        if (g_region_attack[nation][k] != 0 && g_region_unit_count[other][k] != 0) {
            got += g_region_attack[nation][k];
            want += ((int16_t)(g_region_unit_count[other][k] + g_region_attack[other][k])) >> 1;
            any += (int16_t)mem_near_of(
                g_region_colony_count[nation].projected()); /* the 1994 bug: the row's address, not a count */
        }
    }
    if ((int16_t)(got * 4) / want >= (int16_t)(n + 4) || any == 0)
        return 1;
    return 0;
}

void unfortify(int16_t nation, int16_t owner)
{
    DOS_LOCAL(int16_t, is, );
    int16_t found;
    int16_t ux;
    int16_t n;
    int16_t nx;
    int16_t ny;
    int16_t uy;

    for (n = 0; g_game.unit_count > n; n++) {
        if (unit_nation(n) != (uint8_t)owner)
            continue;
        if (unit_is_ship(n))
            continue;
        if (unit_type_of(n).attack <= 1)
            continue;
        ux = g_units[n].x;
        uy = g_units[n].y;
        found = 0;
        if (on_map(ux, uy) == 0)
            continue;
        for (is = 0; found == 0 && is < 8; is++) {
            nx = g_dir_dx[is] + ux;
            ny = g_dir_dy[is] + uy;
            if (is_colony(nx, ny) == nation)
                found = 1;
        }
        if (found != 0) {
            if (g_units[n].orders == ORDERS_FORTIFY || g_units[n].orders == ORDERS_FORTIFIED)
                g_units[n].orders = ORDERS_NONE;
        }
    }
}

void negotiate_ai(int16_t nation, int16_t other)
{
    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
        return;
    if (((int16_t)((nation + other) + g_game.turn_counter)) % 3 != 0
        && (get_treaty(nation, other) & TREATY_CONTACT))
        return;
    if ((get_treaty(nation, other) & 2) || (get_treaty(other, nation) & 2))
        return;
    popup_say(0, get_adjective(nation));
    popup_say(1, get_adjective(other));
    if (is_enemy(nation, other) == 0 && is_enemy(other, nation) == 0) {
        if (!(get_treaty(nation, other) & TREATY_PEACE)) {
            popm(LIT("SIGNTREATY"), DUDE_TRADE);
            treaty_on(nation, other, TREATY_PEACE);
            unfortify(nation, other);
            unfortify(other, nation);
            g_nations[nation].timer[other] = 1;
            g_nations[other].timer[nation] = 1;
        }
    } else {
        if ((get_treaty(nation, other) & TREATY_PEACE) || !(get_treaty(nation, other) & TREATY_CONTACT)) {
            if (get_treaty(nation, other) & TREATY_PEACE)
                popm(LIT("CANCELTREATY"), DUDE_TRADE);
            else
                popm(LIT_AT("DECLAREWAR", 0x18a5), DUDE_TRADE);
            g_nations[nation].timer[other] = 0;
            g_nations[other].timer[nation] = 0;
            treaty_off(nation, other, TREATY_PEACE);
        }
    }
}

/* negotiate_europe's helpers. nation is the human player, their_nation the European power
 * whose envoy speaks; the reply numbers are the dialog's choices, from 1. */

/* Whether the human player and their_nation talk at all: always at their first meeting (the
 * woodcut), and once 16 turns have passed since their last talk or since the Crown declared
 * war on their_nation (whose treaty bit 0x10 that ends); otherwise only when flag asks for it.
 * Never in the War of Independence. stale is that 0x10 bit, as it stands after this. */
static int16_t europe_talk_opens(int16_t nation, int16_t their_nation, int16_t flag, int16_t &stale)
{
    int16_t talk;

    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
        return 0;
    talk = flag;
    if (!(get_treaty(nation, their_nation) & TREATY_CONTACT)) {
        talk = 1;
        woodcut(WOODCUT_MEETING_FELLOW_EUROPEANS);
    }
    if ((int16_t)(g_game.war_started[their_nation] + 16) <= g_game.turn_counter) {
        talk = 1;
        treaty_off(nation, their_nation, TREATY_KING_WAR);
    }
    stale = get_treaty(nation, their_nation) & TREATY_KING_WAR;
    return talk;
}

/* their_nation's anthem announces its envoy. */
static void europe_anthem(int16_t their_nation)
{
    switch (their_nation) {
    case 0:
        sound_play(SOUND_ANTHEM_ENGLAND);
        break;
    case 1:
        sound_play(SOUND_ANTHEM_FRANCE);
        break;
    case 2:
        sound_play(SOUND_ANTHEM_SPAIN);
        break;
    case 3:
        sound_play(SOUND_ANTHEM_NETHERLANDS);
        break;
    }
}

/* The regions of the land: where the human's strength outweighs their_nation's units in a
 * region their_nation has colonies in, their_nation owes a debt (owed, doubled again at the
 * easiest level); elsewhere armies that meet make it hostile, and its strength against the
 * human's in the regions they share makes its claim. */
static void europe_weigh_regions(int16_t nation, int16_t their_nation, int16_t &owed, int16_t &hostiles,
                                 int16_t &claim)
{
    int16_t reg;
    int16_t sum;

    for (reg = 1; reg < 15; reg++) {
        if (g_region_colony_count[their_nation][reg]
                > (uint8_t)(g_nation_colony_count[their_nation] > 1 ? 1 : 0)
            && g_nation_region_strength[nation][reg] > g_region_unit_count[their_nation][reg]) {
            owed += (g_nation_region_strength[nation][reg]
                     / ((int16_t)(g_region_unit_count[their_nation][reg] + 1)))
                << (g_game.difficulty != DIFFICULTY_DISCOVERER ? 1 : 2);
        } else {
            if (g_nation_region_strength[nation][reg] != 0
                && g_nation_region_strength[their_nation][reg] != 0)
                hostiles = 1;
            if (g_nation_region_strength[their_nation][reg] != 0 && g_region_population[nation][reg] > 4)
                hostiles = 1;
            if (g_region_colony_count[nation][reg] != 0) {
                if (g_region_colony_count[their_nation][reg] > 1)
                    claim +=
                        g_nation_region_strength[their_nation][reg] - g_nation_region_strength[nation][reg];
                else
                    claim += g_nation_region_strength[their_nation][reg];
            } else {
                sum = g_nation_region_strength[their_nation][reg] - g_nation_region_strength[nation][reg];
                claim += sum >> (g_region_colony_count[their_nation][reg] != 0 ? 1 : 2);
            }
        }
    }
}

/* The sieges: their_nation's troops around each colony of either nation (siege_check_2, which
 * writes owner, cdef_b and ccx, the caller's DOS_LOCALs). Their strength adds to its claim and
 * to hisx, what it asks to withdraw them (double outside its own regions; f458n: there are
 * some); at an undefended colony, or with more than one unit's power, it turns hostile and its
 * debt shrinks. The human's troops would add to mycol and lessen the claim, but siege_check_2
 * counts their_nation's stacks alone: owner is never nation, and mycol stays 0. */
static void europe_weigh_colonies(int16_t nation, int16_t their_nation, int16_t &owner, int16_t &cdef_b,
                                  int16_t &ccx, int16_t &owed, int16_t &hostiles, int16_t &claim,
                                  int16_t &mycol, int16_t &hisx, int16_t &f458n)
{
    int16_t col;
    int16_t cdef_valuen;
    int16_t regions;

    mycol = 0;
    hisx = 0;
    f458n = 0;
    for (col = 0; g_game.colony_count > col; col++) {
        set_colony(col);
        if ((char)g_cur_colony_rec->nation != (char)nation
            && (char)g_cur_colony_rec->nation != (char)their_nation)
            continue;
        cdef_valuen = siege_check_2(&owner, &cdef_b, &ccx, their_nation);
        if (owner == their_nation) {
            claim += (int16_t)(cdef_valuen * 2);
            if (cdef_b == 0 || ccx > 1) {
                if (owed != 0)
                    owed--;
                hostiles = 1;
            }
            regions = land_region_at(g_cur_colony_rec->x, g_cur_colony_rec->y);
            if (g_region_colony_count[their_nation][regions] == 0)
                cdef_valuen = cdef_valuen * 2;
            hisx += cdef_valuen;
            f458n = 1;
        }
        if (owner == nation) {
            mycol += cdef_valuen;
            claim -= (int16_t)(ccx * 2);
        }
    }
}

/* their_nation's stance, and the gold it claims (in 50s): hostile when the human leads the
 * ranks late in the game (top) or is weak in a war, or when the Crown's war on it is recent
 * (stale); peaceful when it owes a debt, with Franklin, and early in the game. A claim of up to
 * twice the treasury is cut to the treasury. manly: it speaks as an enemy. last_turnn is the
 * turn of their last talk, below 0 before the first. Returns war: their_nation is at war with
 * the human. */
static int16_t europe_weigh_claim(int16_t nation, int16_t their_nation, int16_t stale, int16_t last_turnn,
                                  int16_t &top, int16_t &hostiles, int16_t &owed, int16_t &manly,
                                  int16_t &claim)
{
    int16_t war;

    if ((uint8_t)nation == g_rank_ids[3] && g_game.turn_counter >= 80 && g_nation_colony_count[nation] > 3
        && g_nation_colony_count[their_nation] > 1)
        top = 1;
    war = g_nations[their_nation].rel[nation] & 2;
    if (top != 0
        || (war != 0 && g_nation_strength[nation] < (uint8_t)(g_nation_strength[their_nation] * 3))) {
        hostiles = 1;
        owed = 0;
        claim = minimax(claim, g_game.difficulty * 200 + 100, 9900);
    }
    if (stale != 0)
        hostiles = 1;
    if (owed != 0) {
        hostiles = 0;
        manly = 0;
    }
    if (has_father(nation, FATHER_BENJAMIN_FRANKLIN)) {
        hostiles = top = 0;
        if (last_turnn < 0)
            last_turnn = 0;
    }
    if (war == 0 && 100 - g_game.difficulty * 10 > g_game.turn_counter) {
        hostiles = top = 0;
        if (last_turnn < 0)
            last_turnn = 0;
    }
    claim = (int16_t)((g_game.difficulty * 10 + 80) * claim) / 100;
    if (war != 0)
        claim = claim * 2;
    else if (last_turnn < 0)
        claim = claim >> 2;
    else {
        if (g_game.turn_counter < 50)
            claim = claim >> 1;
        else if (g_game.turn_counter < 100)
            claim = claim - (claim >> 2);
        if (g_nation_colony_count[nation] <= 2 && g_nation_population[nation] < 8)
            claim = claim >> 1;
    }
    claim = minimax((int16_t)((g_game.difficulty + 1) * claim) >> 3, 0, 400) * 50;
    if (stale != 0)
        claim += (int16_t)((g_game.difficulty * 500) + 500);
    if (claim > g_cur_nation_rec->gold && claim < g_cur_nation_rec->gold * 2
        && g_cur_nation_rec->gold >= 300L)
        claim = (int16_t)(g_cur_nation_rec->gold / 50) * 50;
    if (has_father(nation, FATHER_BENJAMIN_FRANKLIN))
        claim = claim >> 1;
    if (claim == 0 || g_nation_strength[nation] > (uint8_t)(g_nation_strength[their_nation] * 3))
        hostiles = 0;
    if (hostiles != 0)
        manly = 1;
    return war;
}

/* The goods their_nation could demand: when its unit u meets a human colony (in direction
 * dir), the kind of goods in that colony, worth half the claim or more (more at the harder
 * levels), of which the most valuable load would fit in its own nearest colony dst_colonyx.
 * best_goodss stays -1 when there is none; wamt is the amount, src the human colony. */
static void europe_find_wanted_goods(int16_t u, int16_t dir, int16_t their_nation, int16_t claim,
                                     int16_t &dst_colonyx, int16_t &best_goodss, int16_t &wamt, int16_t &src)
{
    int16_t tox;
    int16_t ty;
    int16_t col;
    int16_t spaces;
    int16_t best_values;
    int16_t limit;
    int16_t sum;
    int16_t k;
    int16_t qty;
    int16_t vals;

    if (unit_nation(u) == (uint8_t)their_nation) {
        dst_colonyx = find_close_colony(g_units[u].x, g_units[u].y, their_nation, -1);
        tox = g_units[u].x + g_dir_dx[dir];
        ty = g_units[u].y + g_dir_dy[dir];
        col = find_colony(tox, ty);
        if (col >= 0 && dst_colonyx >= 0) {
            set_colony(dst_colonyx);
            spaces = get_warehouse();
            src = col;
            set_colony(col);
            best_values = 0;
            limit = claim >> 1;
            sum = claim / 10;
            limit += (int16_t)((g_game.difficulty - 2) * sum);
            for (k = 0; k < 16; k++) {
                qty = g_cur_colony_rec->stock[k];
                qty = min((int16_t)(spaces - g_colonies[dst_colonyx].stock[k]), qty);
                vals = g_goods_value[their_nation][k] * qty;
                if (vals < limit)
                    continue;
                if (vals >= best_values) {
                    best_values = vals;
                    best_goodss = k;
                    wamt = qty;
                }
            }
        }
    }
}

/* Who stands against their_nation: the tribes angry enough to fight it (or that the human
 * fights), and the other Europeans it has met without a treaty, each counted by its strength;
 * less its leader's boldness, and one if it is stronger than the human. When they outweigh it
 * (by more than one without a treaty with the human) and the human does not lead the ranks, it
 * drops its hostility and, at a coin's toss, its claim. who becomes the last of them the human
 * is at peace with: the friend of its enemies the envoy will complain of. k is the caller's:
 * the count leaves it at 4, the index europe_demand_goods takes the goods by. */
static void europe_weigh_enemies(int16_t nation, int16_t their_nation, int16_t war, int16_t top, int16_t &who,
                                 int16_t &k, int16_t &hostiles, int16_t &claim)
{
    int16_t score;

    score = 0;
    if (war != 0)
        score = -2;
    who = -1;
    for (k = 0; k < 8; k++) {
        set_tribe(k);
        if (g_cur_tribe_rec->flags & 0x80)
            continue;
        if (pissed(k, their_nation) >= TRIBE_ATTITUDE_WAR || (get_treaty(nation, k + 4) & 2)) {
            if ((int16_t)g_military_power[their_nation] < g_tribe_strength[k])
                score++;
            score++;
            if (pissed(k, nation) < TRIBE_ATTITUDE_WAR && !(get_treaty(nation, k + 4) & 2))
                who = k + 4;
        }
    }
    for (k = 0; k < 4; k++) {
        if (k == nation)
            continue;
        if (k == their_nation)
            continue;
        if (k == g_game.mother_country_idx)
            continue;
        if (TREATY_AT_WAR(get_treaty(their_nation, k))) {
            if ((int16_t)g_military_power[k] * 4 > (int16_t)g_military_power[their_nation])
                score++;
            if ((uint16_t)g_military_power[k] > (uint16_t)g_military_power[their_nation])
                score++;
            if (get_treaty(nation, k) & TREATY_PEACE)
                who = k;
        }
    }
    score -= g_leader_traits[their_nation][0];
    if ((uint16_t)g_military_power[their_nation] > (uint16_t)g_military_power[nation])
        score--;
    if (top == 0) {
        if (((get_treaty(nation, their_nation) & TREATY_PEACE) ? 0 : 1) < score) {
            hostiles = 0;
            if (rand_range(0, 1) != 0)
                claim = 0;
        }
    }
}

/* The envoy's greeting, in the tone it takes (MEEK or MANLY, kept in tone for later): a first
 * meeting by ship (AHOY) or by land (FIRST), or the tone itself; HELLOUSA from the rebels. */
static void europe_greet(int16_t nation, int16_t their_nation, int16_t u, int16_t manly, int16_t usa2,
                         char *tone, char *text)
{
    if (manly == 0)
        strcpy(tone, LIT("MEEK"));
    else
        strcpy(tone, LIT("MANLY"));
    text[0] = 0;
    say_string(text, g_difficulty_words[g_game.difficulty]);
    space_string(text);
    strcat(text, g_nation_text[nation].leader);
    set_name_slot(0, text);
    set_name_slot(1, g_nation_text[their_nation].country);
    great(2, LIT("KINGS"), their_nation);
    great(3, LIT("DEEDS"), their_nation);
    strcpy(text, LIT("HELLO"));
    if (!(get_treaty(nation, their_nation) & TREATY_CONTACT)) {
        if (unit_is_ship(u))
            strcat(text, LIT("AHOY"));
        else
            strcat(text, LIT("FIRST"));
    } else
        strcat(text, tone);
    if (usa2 != 0)
        strcpy(text, LIT("HELLOUSA"));
    text_dialog_sel(text, their_nation);
}

/* The envoy complains of the human's peace with who, its enemy (APOSTATES for a European,
 * HEATHEN for a tribe). Breaking with who (reply 2) ends the hostility and, at a coin's toss,
 * the claim: the human declares war on a European, or angers the tribe to the full. */
static void europe_complain_of_ally(int16_t nation, int16_t their_nation, int16_t who, int16_t stale,
                                    int16_t manly, int16_t usa2, char *text, int16_t &hostiles,
                                    int16_t &claim)
{
    int16_t anss;

    if (who >= 0 && stale == 0 && (get_treaty(nation, who) & TREATY_CONTACT)) {
        popup_say(0, get_adjective(who));
        if (who < NATION_EUROPEAN_COUNT) {
            strcpy(text, LIT("APOSTATES"));
            meek(1, manly == 0 ? 1 : 0);
            if (usa2 != 0)
                strcat(text, g_str_usa);
        } else {
            strcpy(text, LIT("HEATHEN"));
            popup_say(1, get_adjective(who));
            if (usa2 != 0) {
                strcat(text, g_str_usa);
                set_name_slot(0, g_nation_text[their_nation].country);
            } else
                popup_say(0, get_name(who));
        }
        anss = DECIDE(Ask(Q_ENVOY_TURN_ON_FRIEND).nation(nation).party(their_nation),
                      text_dialog_sel(text, their_nation));
        if (anss == 2) {
            hostiles = 0;
            if (rand_range(0, 1) != 0)
                claim = 0;
            if (who < NATION_EUROPEAN_COUNT) {
                treaty_off(nation, who, TREATY_PEACE);
                g_nations[who].rel[nation] |= 2;
            } else
                piss_off(who - 4, nation, 100, 0);
        }
    }
}

/* The envoy complains of piracy (their_nation's treaty bit 0x80) when the human has
 * privateers. Recalling them (reply 2) sends every privateer to Europe, ends the complaint,
 * divides the claim by the count of them at sea plus one and, by chance, ends the hostility. */
static void europe_complain_of_piracy(int16_t nation, int16_t their_nation, int16_t stale, int16_t manly,
                                      int16_t usa2, char *text, int16_t &hostiles, int16_t &claim)
{
    int16_t anss;
    int16_t u;
    int16_t nshipsv;

    if ((get_treaty(their_nation, nation) & TREATY_PIRACY) && stale == 0
        && g_unit_tally[nation][UNIT_PRIVATEER] != 0) {
        great(0, LIT("LEADER"), their_nation);
        popup_say(1, get_adjective(nation));
        set_name_slot(2, g_nation_text[their_nation].country);
        meek(3, manly);
        strcpy(text, LIT("PIRACY"));
        if (usa2 != 0) {
            strcat(text, g_str_usa);
            set_name_slot(0, g_nation_text[their_nation].country);
        }
        anss = DECIDE(Ask(Q_ENVOY_RECALL_PRIVATEERS).nation(nation).party(their_nation),
                      text_dialog_sel(text, their_nation));
        if (anss == 2) {
            nshipsv = 0;
            for (u = 0; g_game.unit_count > u; u++) {
                if (unit_nation(u) != (uint8_t)nation)
                    continue;
                if (g_units[u].type != UNIT_PRIVATEER)
                    continue;
                if (g_units[u].x != (uint8_t)(nation - 20))
                    nshipsv++;
                stack_ship(u);
                relocate_stacked_units(u, nation - 20, nation - 20);
                g_units[u].dest_x = g_nations[nation].start_x;
                g_units[u].dest_y = g_nations[nation].start_y;
            }
            g_nations[their_nation].rel[nation] &= 0x7f;
            if (nshipsv != 0 && rand_range(0, nshipsv) != 0)
                hostiles = 0;
            claim = claim / ((int16_t)(nshipsv + 1));
        }
    }
}

/* The envoy complains of the human's troops at its colonies (mycol against a quarter of its
 * population, or by chance when there are many; as mycol stays 0, only while that population is
 * under 4). Pulling them back (reply 2) ends the hostility, lowers the claim by 100 for each,
 * and sends every fighting land unit next to one of its colonies to Europe (pulledv).
 * adj_dirn is the caller's DOS_LOCAL. */
static void europe_complain_of_sieges(int16_t nation, int16_t their_nation, int16_t stale, int16_t mycol,
                                      int16_t manly, int16_t usa2, char *text, int16_t &hostiles,
                                      int16_t &claim, int16_t &pulledv, int16_t &adj_dirn)
{
    int16_t anss;
    int16_t u;
    int16_t uxn;
    int16_t y02;
    int16_t spot;
    int16_t x2v;
    int16_t nyn;

    if (stale == 0) {
        if (g_pop_by_nation[their_nation] >> 2 <= mycol || (mycol > 12 && rand_range(0, 4) == 0)) {
            great(0, LIT_AT("LEADER", 0x1901), their_nation);
            popup_say(1, get_adjective(nation));
            popup_say(2, get_adjective(their_nation));
            meek(3, manly);
            strcpy(text, LIT("SIEGES"));
            if (usa2 != 0) {
                strcat(text, g_str_usa);
                set_name_slot(0, g_nation_text[their_nation].country);
            }
            anss = DECIDE(Ask(Q_ENVOY_WITHDRAW_TROOPS).nation(nation).party(their_nation),
                          text_dialog_sel(text, their_nation));
            if (anss == 2) {
                hostiles = 0;
                claim -= (int16_t)(mycol * 100);
                claim = max(claim, 0);
                pulledv = 1;
                for (u = 0; g_game.unit_count > u; u++) {
                    if (unit_nation(u) != (uint8_t)nation)
                        continue;
                    if (unit_is_ship(u))
                        continue;
                    if (unit_type_of(u).attack <= 1)
                        continue;
                    uxn = g_units[u].x;
                    y02 = g_units[u].y;
                    spot = 0;
                    if (on_map(uxn, y02) == 0)
                        continue;
                    for (adj_dirn = 0; spot == 0 && adj_dirn < 8; adj_dirn++) {
                        x2v = g_dir_dx[adj_dirn] + uxn;
                        nyn = g_dir_dy[adj_dirn] + y02;
                        if (is_colony(x2v, nyn) == their_nation)
                            spot = 1;
                    }
                    if (spot != 0) {
                        relocate_unit(u, nation - 20, nation - 20);
                        g_units[u].dest_x = g_nations[nation].start_x;
                        g_units[u].dest_y = g_nations[nation].start_y;
                    }
                }
            }
        }
    }
}

/* A hostile envoy demands the claim as tribute, when the treasury holds more. Paying (reply 2)
 * ends the hostility; either way the claim becomes 999, the mark that it was asked. */
static void europe_demand_tribute(int16_t nation, int16_t their_nation, int16_t manly, int16_t usa2,
                                  char *text, int16_t &hostiles, int16_t &claim)
{
    int16_t anss;

    if (claim != 0 && manly == 1 && claim < g_cur_nation_rec->gold) {
        great(0, LIT_AT("LEADER", 0x190f), their_nation);
        popup_say(1, get_adjective(nation));
        set_name_slot(2, g_nation_text[their_nation].country);
        set_text_arg_l(0, (int32_t)claim);
        strcpy(text, LIT("TRIBUTE"));
        if (usa2 != 0) {
            strcat(text, g_str_usa);
            set_name_slot(0, g_nation_text[their_nation].country);
        }
        anss = DECIDE(Ask(Q_ENVOY_TRIBUTE).nation(nation).party(their_nation).amount(claim),
                      text_dialog_sel(text, their_nation));
        if (anss == 2) {
            g_cur_nation_rec->gold -= claim;
            g_nations[their_nation].gold += claim;
            hostiles = 0;
        }
        claim = 999;
    }
}

/* A hostile envoy that asked no tribute demands the goods europe_find_wanted_goods chose.
 * Handing them over (reply 2) ends the hostility. The amount moves from colony src to
 * dst_colonyx as goods k, which europe_weigh_enemies left at 4 (furs), not as best_goodss,
 * the goods the envoy named: so the original does. */
static void europe_demand_goods(int16_t their_nation, int16_t manly, int16_t claim, int16_t best_goodss,
                                int16_t wamt, int16_t src, int16_t dst_colonyx, int16_t k, int16_t usa2,
                                char *text, int16_t &hostiles)
{
    int16_t anss;

    if (manly != 0 && claim != 999 && best_goodss >= 0) {
        great(0, LIT("LEADER2"), their_nation);
        set_text_arg_l(0, (int32_t)wamt);
        popup_say(1, g_goods_name_word[best_goodss]);
        popup_say(2, get_adjective(their_nation));
        strcpy(text, LIT("WANTSTUFF"));
        if (usa2 != 0) {
            strcat(text, g_str_usa);
            set_name_slot(0, g_nation_text[their_nation].country);
        }
        anss = DECIDE(Ask(Q_ENVOY_DEMAND_GOODS)
                          .nation(g_colonies[src].nation)
                          .party(their_nation)
                          .colony(src)
                          .goods(best_goodss)
                          .amount(wamt),
                      text_dialog_sel(text, their_nation));
        if (anss == 2) {
            g_colonies[src].stock[k] -= wamt;
            g_colonies[dst_colonyx].stock[k] += wamt;
            hostiles = 0;
        }
    }
}

/* An envoy still hostile after the demands: it breaks the treaty over a claim above 100
 * (PROVOKE), declares war over a refused tribute (WARMANLY), or wants the human gone (RID). */
static void europe_threaten(int16_t nation, int16_t their_nation, int16_t hostiles, int16_t claim,
                            int16_t usa2, char *text)
{
    if (hostiles != 0 && (get_treaty(nation, their_nation) & TREATY_PEACE) && claim > 100) {
        text_dialog_sel(LIT("PROVOKE"), their_nation);
        treaty_off(nation, their_nation, TREATY_PEACE);
    } else if (hostiles != 0 && claim == 999) {
        great(0, LIT_AT("LEADER2", 0x1955), their_nation);
        set_name_slot(1, g_nation_text[their_nation].country);
        force_mood(MOOD_MILITARY);
        text_dialog_sel(LIT("WARMANLY"), their_nation);
        treaty_off(nation, their_nation, TREATY_PEACE);
    } else if (hostiles != 0) {
        great(0, LIT_AT("LEADER2", 0x1955), their_nation);
        set_name_slot(1, g_nation_text[their_nation].country);
        strcpy(text, LIT("RID"));
        if (usa2 != 0)
            strcat(text, g_str_usa);
        text_dialog_sel(text, their_nation);
    }
}

/* A peaceful envoy without a treaty offers one (WORTHY; the rebels' is accepted unasked).
 * Signed, war_started goes 16 turns ahead (no talk is due for 32) and the talk goes on as
 * PEACE. Refused out of war, the envoy may offer gold from its debt for it (GIVECASH); still
 * refused, it declares war in its tone. With a treaty already, the talk goes on as OLDPEACE.
 * Returns old: it did. */
static int16_t europe_offer_treaty(int16_t nation, int16_t their_nation, int16_t hostiles, int16_t war,
                                   int16_t owed, int16_t usa2, int16_t &manly, char *tone, char *text)
{
    int16_t old;
    int16_t anss;
    int16_t sum;

    old = 0;
    if (hostiles == 0 && !(get_treaty(nation, their_nation) & TREATY_PEACE)) {
        great(0, LIT_AT("LEADER2", 0x1955), their_nation);
        popup_say(1, get_adjective(nation));
        popup_say(2, get_adjective(their_nation));
        if (usa2 != 0)
            anss = 1;
        else
            anss = DECIDE(Ask(Q_ENVOY_PEACE).nation(nation).party(their_nation),
                          text_dialog_sel(LIT("WORTHY"), their_nation));
        if (anss == 1) {
            treaty_on(nation, their_nation, TREATY_PEACE);
            g_game.war_started[their_nation] = g_game.turn_counter + 16;
            strcpy(text, LIT("PEACE"));
        } else {
            if (war == 0) {
                sum = minimax((owed * 2) - 4, 0, (int16_t)(g_nations[their_nation].gold / 100)) * 100;
                if (sum != 0) {
                    manly = 0;
                    strcpy(tone, LIT_AT("MEEK", 0x196a));
                    set_text_arg_l(0, (int32_t)sum);
                    anss = DECIDE(Ask(Q_ENVOY_PEACE_FOR_MONEY).nation(nation).party(their_nation).amount(sum),
                                  text_dialog_sel(LIT("GIVECASH"), their_nation));
                    if (anss == 1) {
                        treaty_on(nation, their_nation, TREATY_PEACE);
                        g_nations[their_nation].gold -= sum;
                        g_cur_nation_rec->gold += sum;
                    }
                }
            }
            if (!(get_treaty(nation, their_nation) & TREATY_PEACE)) {
                strcpy(text, LIT_AT("WAR", 0x1978));
                strcat(text, tone);
                great(0, LIT_AT("LEADER2", 0x1955), their_nation);
                set_name_slot(1, g_nation_text[their_nation].country);
                force_mood(MOOD_MILITARY);
                text_dialog_sel(text, their_nation);
            }
        }
    } else if (hostiles == 0) {
        strcpy(text, LIT("OLDPEACE"));
        old = 1;
    }
    return old;
}

/* At peace, the envoy asks what the human wants of it (PEACE or OLDPEACE in its tone, PEACEUSA
 * from the rebels). Returns the reply: 2 to ask for a withdrawal, 3 for gifts, 4 for
 * mercenaries. */
static int16_t europe_peace_dialog(int16_t nation, int16_t their_nation, int16_t old, int16_t usa2,
                                   char *tone, char *text)
{
    popup_say(0, get_adjective(nation));
    popup_say(1, get_adjective(their_nation));
    strcat(text, tone);
    if (old != 0) {
        popup_say(2, g_difficulty_words[g_game.difficulty]);
        set_name_slot(3, g_nation_text[nation].leader);
    }
    if (usa2 != 0) {
        strcpy(text, LIT("PEACEUSA"));
        set_name_slot(0, g_nation_text[their_nation].country);
        popup_say(1, get_name(nation));
    }
    return DECIDE(Ask(Q_ENVOY_REQUEST).nation(nation).party(their_nation),
                  text_dialog_sel(text, their_nation));
}

/* The human asks their_nation to withdraw its troops from the human's colonies. With none there
 * it says so; owing a debt (and not merely keeping the peace, f40cn) it withdraws; otherwise it
 * names a price (hisx, more in war or when hostile, less for troops the human pulled back,
 * at least 100), which the human pays (reply 1) or answers with a threat (reply 2), which works
 * by the nations' strengths or ends the treaty. Returns whether it withdraws. */
static int16_t europe_ask_withdrawal(int16_t nation, int16_t their_nation, int16_t f458n, int16_t owed,
                                     int16_t f40cn, int16_t hisx, int16_t war, int16_t was, int16_t pulledv,
                                     int16_t mycol, int16_t usa2, char *tone, char *text)
{
    int16_t spot;
    int16_t pricex;
    int16_t reply;
    int16_t f45e1;

    spot = 0;
    if (f458n == 0)
        text_dialog_sel(LIT("NOTHINGWITHDRAW"), their_nation);
    else if (owed != 0 && f40cn == 0) {
        text_dialog_sel(LIT("WITHDRAW"), their_nation);
        spot = 1;
    } else {
        pricex = (g_game.difficulty * 25 + 50) * hisx;
        if (war != 0)
            pricex = pricex * 2;
        if (was != 0)
            pricex += pricex >> 1;
        if (pulledv != 0)
            pricex -= (int16_t)(mycol * 50);
        if (has_father(nation, FATHER_BENJAMIN_FRANKLIN))
            pricex >>= 1;
        pricex = max(pricex, 100);
        popup_say(0, get_adjective(their_nation));
        if (pricex > g_cur_nation_rec->gold || f40cn != 0)
            text_dialog_sel(LIT("NOTWITHDRAW"), their_nation);
        else {
            set_text_arg_l(0, (int32_t)pricex);
            reply = DECIDE(Ask(Q_ENVOY_WITHDRAWAL_PRICE).nation(nation).party(their_nation).amount(pricex),
                           text_dialog_sel(LIT("MAYBEWITHDRAW"), their_nation));
            if (reply == 1) {
                g_cur_nation_rec->gold -= pricex;
                g_nations[their_nation].gold += pricex;
                spot = 1;
            }
            if (reply == 2) {
                f45e1 = g_nation_strength[nation] + g_nation_strength[their_nation];
                if (war != 0)
                    f45e1 = f45e1 * 2;
                if (rand_range(0, f45e1) <= g_nation_strength[nation]) {
                    text_dialog_sel(LIT("WITHDRAW"), their_nation);
                    spot = 1;
                } else {
                    strcpy(text, LIT_AT("WAR", 0x19d2));
                    if (usa2 != 0)
                        strcpy(tone, LIT_AT("MANLY", 0x19d6));
                    strcat(text, tone);
                    great(0, LIT_AT("LEADER2", 0x197c), their_nation);
                    set_name_slot(1, g_nation_text[their_nation].country);
                    force_mood(MOOD_MILITARY);
                    text_dialog_sel(text, their_nation);
                    treaty_off(nation, their_nation, TREATY_PEACE);
                }
            }
        }
    }
    return spot;
}

/* their_nation withdraws: every land unit of it next to a human colony goes to Europe.
 * adj_dirn is negotiate_europe's DOS_LOCAL. */
static void europe_withdraw_units(int16_t nation, int16_t their_nation, int16_t &adj_dirn)
{
    int16_t u;
    int16_t uxn;
    int16_t y02;
    int16_t spot;
    int16_t x2v;
    int16_t nyn;

    g_units_expelled = 1;
    for (u = 0; g_game.unit_count > u; u++) {
        if (unit_nation(u) != (uint8_t)their_nation)
            continue;
        if (unit_is_ship(u))
            continue;
        uxn = g_units[u].x;
        y02 = g_units[u].y;
        spot = 0;
        if (on_map(uxn, y02) == 0)
            continue;
        for (adj_dirn = 0; spot == 0 && adj_dirn < 8; adj_dirn++) {
            x2v = g_dir_dx[adj_dirn] + uxn;
            nyn = g_dir_dy[adj_dirn] + y02;
            if (is_colony(x2v, nyn) == nation)
                spot = 1;
        }
        if (spot != 0) {
            relocate_unit(u, their_nation - 20, their_nation - 20);
            g_units[u].dest_x = g_nations[their_nation].start_x;
            g_units[u].dest_y = g_nations[their_nation].start_y;
        }
    }
}

/* The human asks their_nation for gifts: it pays its debt in 100s (with Franklin, sometimes
 * one more), else a hostile envoy takes offence and ends the treaty, else it hears THREATS. */
static void europe_ask_gifts(int16_t nation, int16_t their_nation, int16_t &owed, int16_t was)
{
    int16_t sum;

    if (has_father(nation, FATHER_BENJAMIN_FRANKLIN) && rand_range(0, 2) == 0)
        owed++;
    sum = minimax(owed, 0, (int16_t)(g_nations[their_nation].gold / 100)) * 100;
    if (sum > 0) {
        set_text_arg_l(0, (int32_t)sum);
        text_dialog_sel(LIT("GIFTS"), their_nation);
        g_nations[their_nation].gold -= sum;
        g_cur_nation_rec->gold += sum;
    } else if (was != 0) {
        force_mood(MOOD_MILITARY);
        treaty_off(nation, their_nation, TREATY_PEACE);
        text_dialog_sel(LIT_AT("PROVOKE", 0x19ea), their_nation);
    } else
        text_dialog_sel(LIT("THREATS"), their_nation);
}

/* The human hires their_nation's troops against a nation or tribe the human has met (MILITARY):
 * the envoy names a price by the target's strength and the human's treasury, and on the human's
 * yes (reply 1) and the gold, declares war on it (MERCENARY). A tribe is k or who here, its
 * nation's index: set_tribe takes it as the tribe's (k - 4 would be), so the flag and the
 * strength read are another tribe's, past the eighth the next globals': so the original does.
 * Returns 0 when the menu could not open or had no one in it: the original then leaves without
 * negotiate_europe's last mark. */
static int16_t europe_ask_mercenaries(int16_t nation, int16_t their_nation)
{
    DosPopup__v1 *pv;
    int16_t sum;
    int16_t k;
    int16_t anss;
    int16_t who;

    pv = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, LIT("MILITARY"), 0));
    if (pv == 0)
        return 0;
    sum = 0;
    for (k = 0; k < 12; k++) {
        if (k >= 4) {
            set_tribe(k);
            if (g_cur_tribe_rec->flags & 0x80)
                continue;
            if (!(get_treaty(nation, k) & TREATY_CONTACT))
                continue;
        } else {
            if (k == nation)
                continue;
            if (k == their_nation)
                continue;
            if (!(get_treaty(nation, k) & TREATY_CONTACT))
                continue;
        }
        Popup_item((DosPopup *)(pv), strings(get_name(k)), k + 1);
        sum = 1;
    }
    if (sum == 0) {
        Popup_dtor(pv);
        return 0;
    }
    anss =
        DECIDE(Ask(Q_ENVOY_ALLIANCE_TARGET).nation(nation).party(their_nation), Popup_exec((DosPopup *)(pv)));
    Popup_dtor(pv);
    pv = 0;
    if (anss > 0) {
        who = anss - 1;
        popup_say(0, get_name(who));
        if (!(get_treaty(their_nation, who) & TREATY_CONTACT)) {
            text_dialog_sel(LIT_AT("NOCONTACT", 0x1a03), their_nation);
            return 1;
        }
        if (!(get_treaty(their_nation, who) & TREATY_PEACE)) {
            text_dialog_sel(LIT_AT("ALREADYSMITE", 0x1a0d), their_nation);
            return 1;
        }
        if (who >= NATION_EUROPEAN_COUNT) {
            set_tribe(who);
            sum = minimax((int16_t)((int32_t)g_tribe_strength[g_cur_tribe] * (g_nations[nation].gold / 50) * 3
                                    / 50),
                          10, 200)
                * 50;
            if (has_father(nation, FATHER_BENJAMIN_FRANKLIN))
                sum = sum >> 1;
            popup_say(0, get_adjective(who));
            set_text_arg_l(0, (int32_t)sum);
            anss = DECIDE(Ask(Q_ENVOY_ALLIANCE_PRICE).nation(nation).party(their_nation).amount(sum),
                          text_dialog_sel(LIT("SMITEINDIANS"), their_nation));
        } else {
            sum = minimax((int16_t)((int32_t)(uint16_t)(g_military_power[who] + g_nation_strength[who])
                                    * (g_nations[nation].gold / 50) / 50),
                          10, 200)
                * 50;
            if (has_father(nation, FATHER_BENJAMIN_FRANKLIN))
                sum = sum >> 1;
            popup_say(0, get_adjective(who));
            set_text_arg_l(0, (int32_t)sum);
            anss = DECIDE(Ask(Q_ENVOY_ALLIANCE_PRICE).nation(nation).party(their_nation).amount(sum),
                          text_dialog_sel(LIT("SMITEEUROPE"), their_nation));
        }
        if (anss == 1) {
            if (sum > g_cur_nation_rec->gold)
                text_dialog_sel(LIT_AT("UNFORTUNATE", 0x1a33), their_nation);
            else {
                treaty_off(their_nation, who, TREATY_PEACE);
                if (who < NATION_EUROPEAN_COUNT)
                    g_nations[who].rel[their_nation] |= 2;
                else
                    treaty_on(their_nation, who, 2);
                popup_say(0, get_name(their_nation));
                popup_say(1, get_name(who));
                force_mood(MOOD_MILITARY);
                text_dialog_sel(LIT("MERCENARY"), their_nation);
                g_cur_nation_rec->gold -= sum;
                g_nations[their_nation].gold += sum;
            }
        }
    }
    return 1;
}

/* While a treaty holds, their_nation keeps it for (4 - difficulty) * 2 + 4 turns before it may
 * attack (timer; half as long with Franklin). */
static void europe_set_treaty_timer(int16_t nation, int16_t their_nation)
{
    int16_t sum;

    if (get_treaty(nation, their_nation) & TREATY_PEACE) {
        sum = ((4 - g_game.difficulty) * 2) + 4;
        if (has_father(nation, FATHER_BENJAMIN_FRANKLIN))
            sum >>= 1;
        g_nations[their_nation].timer[nation] = sum;
    }
}

/* A European power meets nation: between computer players, negotiate_ai decides; with the
 * human player, their_nation's envoy weighs the balance of the land, complains, demands,
 * threatens or offers a treaty, and at peace hears what the human asks of it. Returns 1 when
 * they talked. */
int16_t negotiate_europe(int16_t nation, int16_t their_nation, int16_t u, int16_t dir, int16_t flag)
{
    DOS_LOCAL(int16_t, f40cn, );
    int16_t war;
    DOS_LOCAL(int16_t, manly, );
    int16_t f458n;
    int16_t pulledv;
    DOS_LOCAL(int16_t, hostiles, );
    int16_t last_turnn;
    int16_t k;
    int16_t who;
    DOS_LOCAL(int16_t, cdef_b, );
    DOS_LOCAL(int16_t, ccx, );
    int16_t wamt = 0;
    int16_t src = 0;
    DOS_LOCAL(char, tone, [0x14]);
    DOS_LOCAL(int16_t, stale, );
    int16_t usa2;
    int16_t old;
    DOS_LOCAL(int16_t, owed, );
    int16_t was;
    int16_t mycol;
    DOS_LOCAL(int16_t, best_goodss, );
    DOS_LOCAL(char, text, [0x50]);
    DOS_LOCAL(int16_t, owner, );
    int16_t hisx;
    int16_t top;
    DOS_LOCAL(int16_t, adj_dirn, );
    int16_t ret;
    int16_t anss;
    DOS_LOCAL(int16_t, claim, );
    DOS_LOCAL(int16_t, dst_colonyx, );

    best_goodss = -1;
    ret = 0;
    owed = 0;
    claim = 0;
    hostiles = 0;
    top = 0;
    manly = 0;
    f40cn = 0;
    pulledv = 0;
    usa2 = 0;
    set_ranks();
    if (nation >= NATION_EUROPEAN_COUNT || !nation_is_human(nation)) {
        negotiate_ai(nation, their_nation);
        ret = 1;
        europe_set_treaty_timer(nation, their_nation);
        return ret;
    }
    if (europe_talk_opens(nation, their_nation, flag, stale) == 0) {
        europe_set_treaty_timer(nation, their_nation);
        return ret;
    }
    europe_anthem(their_nation);
    if (g_nations[their_nation].flags & 4)
        usa2 = 1;
    set_europe(nation);
    ret = 1;
    last_turnn = g_game.war_started[their_nation];
    g_game.war_started[their_nation] = g_game.turn_counter;

    /* The balance between them: hostiles, the gold claimed, the debt owed. */
    europe_weigh_regions(nation, their_nation, owed, hostiles, claim);
    europe_weigh_colonies(nation, their_nation, owner, cdef_b, ccx, owed, hostiles, claim, mycol, hisx,
                          f458n);
    war = europe_weigh_claim(nation, their_nation, stale, last_turnn, top, hostiles, owed, manly, claim);
    was = hostiles;
    europe_find_wanted_goods(u, dir, their_nation, claim, dst_colonyx, best_goodss, wamt, src);
    europe_weigh_enemies(nation, their_nation, war, top, who, k, hostiles, claim);

    /* At peace with a debt to the human, an envoy not sent for stays away. A hostile one that
     * keeps the treaty for now (f40cn: it holds only until its timer runs out) speaks meekly. */
    if (flag == 0 && hostiles == 0 && owed != 0 && (get_treaty(nation, their_nation) & TREATY_PEACE)) {
        europe_set_treaty_timer(nation, their_nation);
        return ret;
    }
    if (hostiles != 0 && (get_treaty(nation, their_nation) & TREATY_PEACE)
        && (war != 0 || (uint16_t)g_military_power[nation] > (uint16_t)g_military_power[their_nation])) {
        f40cn = 1;
        hostiles = 0;
        manly = 0;
    }

    /* The audience. */
    europe_greet(nation, their_nation, u, manly, usa2, tone, text);
    europe_complain_of_ally(nation, their_nation, who, stale, manly, usa2, text, hostiles, claim);
    europe_complain_of_piracy(nation, their_nation, stale, manly, usa2, text, hostiles, claim);
    europe_complain_of_sieges(nation, their_nation, stale, mycol, manly, usa2, text, hostiles, claim, pulledv,
                              adj_dirn);
    europe_demand_tribute(nation, their_nation, manly, usa2, text, hostiles, claim);
    europe_demand_goods(their_nation, manly, claim, best_goodss, wamt, src, dst_colonyx, k, usa2, text,
                        hostiles);
    europe_threaten(nation, their_nation, hostiles, claim, usa2, text);
    old = europe_offer_treaty(nation, their_nation, hostiles, war, owed, usa2, manly, tone, text);
    if (get_treaty(nation, their_nation) & TREATY_PEACE) {
        unfortify(nation, their_nation);
        unfortify(their_nation, nation);
    }
    if (hostiles == 0 && (get_treaty(nation, their_nation) & TREATY_PEACE)) {
        anss = europe_peace_dialog(nation, their_nation, old, usa2, tone, text);
        if (anss == 2
            && europe_ask_withdrawal(nation, their_nation, f458n, owed, f40cn, hisx, war, was, pulledv, mycol,
                                     usa2, tone, text))
            europe_withdraw_units(nation, their_nation, adj_dirn);
        if (anss == 3)
            europe_ask_gifts(nation, their_nation, owed, was);
        if (anss == 4 && europe_ask_mercenaries(nation, their_nation) == 0) {
            europe_set_treaty_timer(nation, their_nation);
            return ret;
        }
    }
    if (f40cn != 0)
        g_nations[their_nation].rel[nation] |= 8;
    europe_set_treaty_timer(nation, their_nation);
    return ret;
}

int16_t blockade_speed(int16_t u)
{
    int16_t r = move_rate(u) + 3;

    if (g_units[u].type == UNIT_PRIVATEER)
        r = r * 2;
    if (g_units[u].type == UNIT_GALLEON)
        r = r + 3;
    r -= g_units[u].cargo_count * 4;
    return max(r, 1);
}

void treaty_encounters(int16_t unit, int16_t x, int16_t y)
{
    DOS_LOCAL(int16_t, other, );
    DOS_LOCAL(int16_t, nations, );
    int16_t d;
    DOS_LOCAL(int16_t, top, );
    int16_t ind;
    DOS_LOCAL(int16_t, seen, [12]);
    DOS_LOCAL(int16_t, bx, );
    int16_t colonys;
    int16_t has_owner;
    DOS_LOCAL(int16_t, city, );
    int16_t saved;
    int16_t in;
    int16_t ratings;
    int16_t pen;
    int16_t reach;
    DOS_LOCAL(int16_t, a, );
    int16_t sum;
    int16_t die;
    int16_t y2;
    int16_t tan;
    int16_t tb;
    char herd;
    int16_t speed;
    int16_t nxs;
    DOS_LOCAL(int16_t, sea, );

    for (in = 0; in < 12; in++)
        seen[in] = 0;
    top = unit;
    nations = unit_nation(top);
    ratings = move_rate(top);
    sea = terrain_is_ocean(x, y);
    has_owner = is_colony(x, y) >= 0;
    for (d = 0; d < 8; d++) {
        nxs = g_dir_dx[d] + x;
        y2 = g_dir_dy[d] + y;
        city = is_city(nxs, y2);
        top = top_unit_in_square(nxs, y2);
        if (top >= 0)
            other = unit_nation(top);
        else
            other = city;
        a = nations;
        bx = other;
        if (bx >= 0 && a != bx) {
            if (unit_is_ship(unit) && sea != 0 && terrain_is_ocean(nxs, y2) != 0 && top >= 0
                && ((get_treaty(a, bx) & TREATY_PEACE) == 0 || g_units[unit].type == UNIT_PRIVATEER)) {
                saved = top;
                for (; top >= 0 && g_units[unit].moves_used < (uint8_t)ratings; top = next_unit(top)) {
                    if (!unit_is_ship(top))
                        continue;
                    {
                        pen = 0;
                        if (g_units[top].type == UNIT_PRIVATEER)
                            pen = 4;
                        if (g_units[top].type == UNIT_FRIGATE)
                            pen = 6;
                        if (g_units[top].type == UNIT_MAN_O_WAR)
                            pen = 8;
                        if (pen != 0) {
                            speed = blockade_speed(unit);
                            reach = blockade_speed(top) + 2;
                            sum = speed + reach;
                            die = rand_range(1, sum);
                            if (die < speed)
                                pen = 0;
                            else if (die == speed)
                                pen = pen >> 1;
                            if (pen == 0) {
                                if ((a < NATION_EUROPEAN_COUNT && nation_is_human(a))
                                    || (bx < NATION_EUROPEAN_COUNT && nation_is_human(bx))) {
                                    popup_say(0, unit_type_of(unit).name);
                                    popup_say(1, get_adjective(bx));
                                    popup_say(2, get_adjective(a));
                                    popup_say(3, unit_type_of(top).name);
                                    popm(LIT("SHIPRUN"), DUDE_NAVAL);
                                }
                            }
                        }
                        if (pen != 0) {
                            g_units[unit].moves_used += pen;
                            popup_say(0, unit_type_of(unit).name);
                            popup_say(1, get_adjective(other));
                            popup_say(2, unit_type_of(top).name);
                            if (a < NATION_EUROPEAN_COUNT && nation_is_human(a))
                                popm(LIT("SHIPSLOW"), DUDE_NAVAL);
                        }
                    }
                }
                top = saved;
            }
            city = city >= 0;
            if (unit_is_ship(unit) && city != 0 && g_units[unit].moves_used < (uint8_t)ratings
                && ((get_treaty(a, bx) & TREATY_PEACE) == 0 || g_units[unit].type == UNIT_PRIVATEER)) {
                colonys = find_colony(nxs, y2);
                if (colonys >= 0) {
                    set_colony(colonys);
                    pen = -1;
                    if (has_building(BUILDING_FORTRESS)) {
                        g_units[unit].moves_used += 50;
                        pen = g_buildings[BUILDING_FORTRESS].name;
                    } else if (has_building(BUILDING_FORT)) {
                        g_units[unit].moves_used += 2;
                        pen = g_buildings[BUILDING_FORT].name;
                    }
                    if (pen >= 0) {
                        popup_say(0, unit_type_of(unit).name);
                        popup_say(1, get_adjective(other));
                        popup_say(2, pen);
                        if (a < NATION_EUROPEAN_COUNT && nation_is_human(a))
                            popm(LIT("SHIPSLOW"), DUDE_NAVAL);
                    }
                }
            }
            if (has_owner != 0 || city != 0 || terrain_is_ocean(nxs, y2) == sea) {
                if (top >= 0) {
                    saved = top;
                    for (; top >= 0; top = next_unit(top)) {
                        if (g_units[top].orders == ORDERS_SENTRY) {
                            if (unit_is_ship(top) || terrain_is_ocean(g_units[top].x, g_units[top].y) == 0)
                                g_units[top].orders = ORDERS_NONE;
                        }
                    }
                    top = saved;
                }
            }
        }
        if (sea != 0)
            continue;
        if (terrain_is_ocean(nxs, y2) != 0)
            continue;
        if (other >= 0 && nations != other && seen[other] == 0) {
            if (top >= 0)
                g_units[top].last_dir = d;
            if (nations >= NATION_EUROPEAN_COUNT && other >= NATION_EUROPEAN_COUNT) {
                tan = nations - 4;
                tb = other - 4;
                herd = max(g_tribes[tan].horse_herds, g_tribes[tb].horse_herds);
                g_tribes[tan].horse_herds = herd;
                g_tribes[tb].horse_herds = herd;
                seen[other] = 1;
            } else {
                if (nations < NATION_EUROPEAN_COUNT && nation_is_human(nations)) {
                    /* the original sets a flag here that nothing reads */
                } else if (other < NATION_EUROPEAN_COUNT && nation_is_human(other)) {
                    swap(&a, &bx);
                } else if (nations >= NATION_EUROPEAN_COUNT && other < NATION_EUROPEAN_COUNT)
                    swap(&a, &bx);
                ind = bx >= NATION_EUROPEAN_COUNT;
                if (ind != 0)
                    seen[other] = negotiate_tribe(a, bx, unit, d);
                else if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0)
                    seen[other] = negotiate_europe(a, bx, unit, d, 0);
                if (seen[other] != 0)
                    treaty_on(nations, other, TREATY_CONTACT);
            }
        }
    }
}

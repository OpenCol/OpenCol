/* ui/human_input.cpp -- the player's turn: keys, the mouse on the map, the menus' commands, the orders.
 *
 * From decomp/src/ovl01_20efe. */
#include "port.h"
#include "ui/ui.h"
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
#include "start/start.h"
#include "units/units.h"
#include "view/view.h"
#include "village_notes.h" /* opencol: the Village Adviser */
#include "turn_report.h"   /* opencol: the Turn Report */
#include "world_view.h"    /* opencol: the world view */

void land_ho(void)
{
    woodcut(WOODCUT_DISCOVERY_OF_THE_NEW_WORLD);
    g_popup_dude = DUDE_NAVAL;
    DECIDE(Ask(Q_NEW_WORLD_NAME).nation(g_game.turn_nation),
           popup_ask(g_popup_game_txt, LIT("LANDHO"), g_nation_text[g_game.turn_nation].country, 23));
    strcpy(g_nation_text[g_game.turn_nation].country, g_popup_input);
    if (g_game.game_flags & GAMEFLAG_TUTORIAL)
        popm(LIT("TUTORIAL2"), DUDE_NAVAL);
}

void check_tut(void)
{
    int16_t forestsj, nyi, coast, flag, nxj, okh, other, deco, colony, ik, region, x, food, y;
    int16_t terrain, spec, ui, col, best, nationf, adj;

    ui = g_game.selected_unit;
    if (g_units[ui].orders != ORDERS_NONE || ui < 0)
        return;
    if (ui >= g_game.unit_count)
        return;
    nationf = unit_nation(ui);
    if (nationf != g_game.player_nation)
        return;
    x = g_units[ui].x;
    y = g_units[ui].y;
    if (!on_map(x, y))
        return;
    if (g_game.turn_counter == 0 && g_game.difficulty == DIFFICULTY_DISCOVERER
        && !(g_game.hint_flags & TUT_SHOWN_1)) {
        popup_say(0, unit_type_of(ui).name);
        popm(LIT("TUTORIAL1"), DUDE_NAVAL);
        g_game.hint_flags |= TUT_SHOWN_1;
        return;
    }
    if (!(g_game.hint_flags & TUT_SHOWN_11) && g_game.turn_counter < 20 && unit_is_ship(ui)
        && g_units[ui].cargo_count == 0 && g_units[ui].link < 0 && g_units[ui].link2 < 0) {
        popup_say(0, unit_type_of(ui).name);
        popup_say(1, g_nation_name_word[nationf]);
        popm(LIT("TUTORIAL11"), DUDE_NAVAL);
        g_game.hint_flags |= TUT_SHOWN_11;
        return;
    }
    if (!(g_game.tutorial_flags & 1) && g_game.turn_counter < 20 && g_units[ui].type == UNIT_PIONEERS
        && g_nation_colony_count[nationf] == 0 && !terrain_is_ocean(x, y)) {
        popm(LIT("TUTORIAL13"), DUDE_SCOUT);
        g_game.tutorial_flags |= 1;
        return;
    }
    if (!(g_game.tutorial_flags & 2) && g_game.turn_counter < 20 && !terrain_is_ocean(x, y)
        && g_units[ui].type == UNIT_SOLDIERS) {
        popm(LIT("TUTORIAL14"), DUDE_MILITARY);
        g_game.tutorial_flags |= 2;
        return;
    }
    if (g_game.turn_counter < 40 && !(g_game.tutorial_flags & 8) && g_units[ui].type == UNIT_COLONISTS) {
        col = find_colony(x, y);
        if (col >= 0) {
            set_name_slot(0, g_colonies[col].name);
            popm(LIT("TUTORIAL15"), DUDE_COLONY);
            g_game.tutorial_flags |= 8;
            return;
        }
    }
    if (!(g_game.hint_flags & TUT_SHOWN_3) && g_nation_colony_count[nationf] == 0
        && g_units[ui].type == UNIT_PIONEERS) {
        flag = 1;
        terrain = terrain_at(x, y);
        if (terrain == TERRAIN_OCEAN || terrain == TERRAIN_SEA_LANE || terrain == TERRAIN_MOUNTAINS
            || terrain == TERRAIN_HILLS)
            flag = 0;
        colony = find_close_colony(g_units[ui].x, g_units[ui].y, -1, -1);
        if (colony >= 0 && g_nearest_dist == 1)
            flag = 0;
        coast = water_access(g_units[ui].x, g_units[ui].y);
        if (coast != 0)
            coast = continent_at(g_ocean_x, g_ocean_y) == 1;
        if (coast == 0)
            flag = 0;
        if (flag != 0) {
            best = -1;
            food = 0;
            for (ik = 0; ik < 9; ik++) {
                nxj = g_dir_dx[ik] + x;
                nyi = g_dir_dy[ik] + y;
                terrain = terrain_at(nxj, nyi);
                if (g_terrain_rows[terrain].yield[0] != 0)
                    food++;
                deco = resource_at(nxj, nyi);
                if (deco != -1) {
                    switch (deco) {
                    case RESOURCE_WHEAT:
                        if (best < 0)
                            best = GOODS_FOOD;
                        break;
                    case RESOURCE_PRIME_COTTON:
                        best = GOODS_COTTON;
                        break;
                    case RESOURCE_PRIME_TOBACCO:
                        best = GOODS_TOBACCO;
                        break;
                    case RESOURCE_PRIME_SUGAR:
                        best = GOODS_SUGAR;
                        break;
                    case RESOURCE_BEAVER:
                    case RESOURCE_GAME:
                        best = GOODS_FURS;
                        break;
                    case RESOURCE_PRIME_TIMBER:
                        if (best < 0)
                            best = GOODS_LUMBER;
                        break;
                    case RESOURCE_SILVER_DEPOSIT:
                        best = GOODS_SILVER;
                        break;
                    case RESOURCE_MINERALS:
                    case RESOURCE_ORE_DEPOSIT:
                        best = GOODS_ORE;
                        break;
                    }
                }
            }
            region = land_region_at(x, y);
            if (region > 0 && g_region_size[region] < 7)
                food++;
            if (best >= 0 && food >= 5) {
                popup_say(0, g_goods_name_word[best]);
                popm(LIT("TUTORIAL3"), DUDE_SCOUT);
                g_game.hint_flags |= TUT_SHOWN_3;
                return;
            }
        }
    }
    if (!(g_game.hint_flags & TUT_SHOWN_8) && g_units[ui].type == UNIT_COLONISTS
        && (g_units[ui].spec == JOB_COLONIST_ALT || g_units[ui].spec == JOB_INDENTURED_SERVANT)) {
        flag = 0;
        for (ik = 0; ik < 8; ik++) {
            other = ik + 4;
            if (get_treaty(nationf, other) & TREATY_CONTACT)
                flag = 1;
        }
        if (flag != 0) {
            spec = g_units[ui].spec;
            if (spec == JOB_COLONIST_ALT)
                spec = JOB_COLONIST;
            popup_say(0, g_spec_recs[spec].name);
            popm(LIT("TUTORIAL8"), DUDE_COLONY);
            g_game.hint_flags |= TUT_SHOWN_8;
            return;
        }
    }
    if (!(g_game.hint_flags & TUT_SHOWN_9) && g_units[ui].type == UNIT_PIONEERS) {
        colony = find_close_colony(x, y, -1, -1);
        if (colony >= 0 && g_nearest_dist == 1 && g_cur_colony_rec->nation == (uint8_t)nationf
            && !road_at(x, y)) {
            terrain = terrain_at(x, y);
            if ((terrain >= TERRAIN_FOREST_FIRST && terrain < TERRAIN_FOREST_2_FIRST)
                || (terrain >= TERRAIN_FOREST_2_FIRST && terrain < TERRAIN_ARCTIC)
                || terrain == TERRAIN_MOUNTAINS || terrain == TERRAIN_HILLS) {
                popm(LIT("TUTORIAL9"), DUDE_SCOUT);
                g_game.hint_flags |= TUT_SHOWN_9;
                return;
            }
        }
    }
    if (!(g_game.hint_flags & TUT_SHOWN_10) && g_units[ui].type == UNIT_PIONEERS) {
        colony = find_close_colony(x, y, -1, -1);
        if (colony >= 0 && g_nearest_dist == 1 && g_cur_colony_rec->nation == (uint8_t)nationf
            && !(feature_get(x, y) & MAP1_PLOWED)) {
            terrain = terrain_at(x, y);
            okh = (terrain >= TERRAIN_FOREST_FIRST && terrain < TERRAIN_FOREST_2_FIRST)
                || (terrain >= TERRAIN_FOREST_2_FIRST && terrain < TERRAIN_ARCTIC);
            forestsj = 0;
            if ((terrain & 7) < 2 || (terrain & 7) > 5)
                okh = 0;
            if (g_game.turn_counter < 16)
                okh = 0;
            for (ik = 0; ik < 8; ik++) {
                nxj = g_cur_colony_rec->x + g_dir_dx[ik];
                nyi = g_cur_colony_rec->y + g_dir_dy[ik];
                adj = terrain_at(nxj, nyi);
                if (adj >= TERRAIN_PLAINS && adj <= TERRAIN_SAVANNAH)
                    okh = 0;
                if ((adj >= TERRAIN_FOREST_FIRST && adj < TERRAIN_FOREST_2_FIRST)
                    || (adj >= TERRAIN_FOREST_2_FIRST && adj < TERRAIN_ARCTIC))
                    forestsj++;
            }
            if (forestsj < 2)
                okh = 0;
            if (okh != 0 || (terrain >= TERRAIN_PLAINS && terrain <= TERRAIN_SAVANNAH)) {
                popm(LIT("TUTORIAL10"), DUDE_SCOUT);
                g_game.hint_flags |= TUT_SHOWN_10;
                return;
            }
        }
    }
    if (!(g_game.tutorial_flags & 0x80) && g_units[ui].type == UNIT_COLONISTS
        && g_units[ui].spec == JOB_CONVERT) {
        popm(LIT("TUTORIAL19"), DUDE_RELIGION);
        g_game.tutorial_flags |= 0x80;
    }
}

void site_routine(void)
{
    int16_t x, y;

    for (x = g_view_x0; x <= g_view_x1; x++)
        for (y = g_view_y0; y <= g_view_y1; y++)
            map_number(x, y, site_get(x, y) & 0xf, 15);
    wait_for_key();
    DrawMap(1);
}

void strategy_routine(void)
{
    DOS_LOCAL(char, buf, [80]);
    int16_t who;
    int16_t n;

    who = g_game.view_nation;
    for (n = 0; n < 64; n++)
        if (g_plans[who][n].kind != -1)
            map_number(map_coord(g_plans[who][n].x), map_coord(g_plans[who][n].y), g_plans[who][n].priority,
                       g_plans[who][n].kind + 1);
    wait_for_key();
    DrawMap(1);
    for (n = 1; n < 15; n++) {
        buf[0] = 0;
        say_number(buf, n);
        period_string(buf);
        open_string(buf);
        say_number(buf, g_region_size[n]);
        close_string(buf);
        space_string(buf);
        say_number(buf, g_region_state[who][n]);
        space_string(buf);
        say_binary(buf, g_region_flags[n]);
        draw_string(buf, 5, (n * 7) + 10, 15);
    }
    screen_update(0, 0, 0, 0, SCREEN_W, SCREEN_H);
    wait_for_key();
    DrawMap(1);
}

void test_routine(void)
{
    g_game.game_flags &= ~0xb;
    set_text_arg_l(0, g_game.unit_count);
    set_text_arg_l(1, g_game.colony_count);
    ask_text_resource(LIT("DEBUG"), LIT("TEST"), 0);
}

void GameBrains_SetViewMode(void)
{
    g_game.view_mode = VIEWMODE_VIEW;
    if (g_game.selected_unit >= 0)
        DrawMapRegion(g_units[g_game.selected_unit].x, g_units[g_game.selected_unit].y, 1, 1, 1);
    menu_enable_all((Menu *)(g_menu));
    menu_show_all((Menu *)(g_menu));
    menu_item_disable((Menu *)(g_menu), CMD_WAIT, 1);
    menu_item_disable((Menu *)(g_menu), CMD_NO_ORDERS, 1);
    menu_item_disable((Menu *)(g_menu), CMD_FORTIFY, 1);
    menu_item_disable((Menu *)(g_menu), CMD_SENTRY, 1);
    menu_item_disable((Menu *)(g_menu), CMD_BUILD_COLONY, 1);
    menu_item_hide((Menu *)(g_menu), CMD_OVERBOARD, 1);
    menu_item_hide((Menu *)(g_menu), CMD_FORTIFY_SHIP, 1);
    menu_item_hide((Menu *)(g_menu), CMD_BUILD_COLONY, 1);
    menu_item_hide((Menu *)(g_menu), CMD_JOIN_COLONY, 1);
    menu_item_hide((Menu *)(g_menu), CMD_CLEAR_FOREST, 1);
    menu_item_hide((Menu *)(g_menu), CMD_PLOW, 1);
    menu_item_hide((Menu *)(g_menu), CMD_ROAD, 1);
    menu_item_hide((Menu *)(g_menu), CMD_PLANT_FOREST, 1); /* opencol (units/planting.cpp) */
    menu_item_hide((Menu *)(g_menu), CMD_LOAD_CARGO, 1);
    menu_item_hide((Menu *)(g_menu), CMD_UNLOAD_CARGO, 1);
    menu_item_hide((Menu *)(g_menu), CMD_PILLAGE, 1);
    menu_item_hide((Menu *)(g_menu), CMD_RETURN_TO_EUROPE, 1);
    menu_item_hide((Menu *)(g_menu), CMD_GO_TO_PORT, 1);
    menu_item_hide((Menu *)(g_menu), CMD_GO_TO_PLACE, 1);
    menu_item_hide((Menu *)(g_menu), CMD_TRADE_ROUTE, 1);
    menu_item_hide((Menu *)(g_menu), CMD_SEPARATOR_GOTO, 1);
    menu_item_hide((Menu *)(g_menu), CMD_SEPARATOR_NO_ORDERS, 1);
}

void check_for_colonist(int16_t u, int16_t *is_colonist, int16_t *is_pioneer)
{
    if (job_of_unit(u) >= 0)
        *is_colonist = 1;
    if (g_units[u].type == UNIT_PIONEERS)
        *is_pioneer = 1;
}

void MainWin_CheckMenuItems(void)
{
    DOS_LOCAL(int16_t, is_t2, );
    DOS_LOCAL(uint8_t, t, );
    int16_t x;
    DOS_LOCAL(int16_t, is_col, );
    int16_t y;
    int16_t cur;

    cur = g_game.selected_unit;
    if (g_game.view_mode == VIEWMODE_UNIT) {
        menu_enable_all((Menu *)(g_menu));
        menu_show_all((Menu *)(g_menu));
        x = g_units[cur].x;
        y = g_units[cur].y;
        t = terrain_at(x, y);
        is_col = 0;
        is_t2 = 0;
        if (job_of_unit(cur) >= 0)
            check_for_colonist(cur, &is_col, &is_t2);
        menu_item_hide((Menu *)(g_menu), CMD_PILLAGE, 1);
        if (is_col == 0) {
            menu_item_hide((Menu *)(g_menu), CMD_BUILD_COLONY, 1);
            menu_item_hide((Menu *)(g_menu), CMD_JOIN_COLONY, 1);
        } else if (find_colony(x, y) >= 0) {
            menu_item_hide((Menu *)(g_menu), CMD_BUILD_COLONY, 1);
        } else {
            menu_item_hide((Menu *)(g_menu), CMD_JOIN_COLONY, 1);
            if (g_units[cur].spec == JOB_CONVERT)
                menu_item_disable((Menu *)(g_menu), CMD_BUILD_COLONY, 1);
        }
        if (is_t2 == 0) {
            menu_item_disable((Menu *)(g_menu), CMD_CLEAR_FOREST, 1);
            menu_item_disable((Menu *)(g_menu), CMD_PLOW, 1);
            menu_item_disable((Menu *)(g_menu), CMD_ROAD, 1);
        }
        if ((t >= TERRAIN_FOREST_FIRST && t < TERRAIN_FOREST_2_FIRST)
            || (t >= TERRAIN_FOREST_2_FIRST && t < TERRAIN_ARCTIC))
            menu_item_hide((Menu *)(g_menu), CMD_PLOW, 1);
        else
            menu_item_hide((Menu *)(g_menu), CMD_CLEAR_FOREST, 1);
        if (t == TERRAIN_MOUNTAINS || t == TERRAIN_HILLS) {
            menu_item_hide((Menu *)(g_menu), CMD_PLOW, 1);
            menu_item_hide((Menu *)(g_menu), CMD_CLEAR_FOREST, 1);
        }
        /* opencol: Plant Forest, shown only with the rule option pioneers-plant-forest on open land,
         * for a pioneer on land not plowed (units/planting.cpp) */
        if (!rule(RULE_PIONEERS_PLANT_FOREST) || !plant_forest_land(x, y))
            menu_item_hide((Menu *)(g_menu), CMD_PLANT_FOREST, 1);
        else if (is_t2 == 0 || (feature_get(x, y) & MAP1_PLOWED))
            menu_item_disable((Menu *)(g_menu), CMD_PLANT_FOREST, 1);
        if (unit_is_ship(g_game.selected_unit)) {
            if (t != TERRAIN_SEA_LANE)
                menu_item_disable((Menu *)(g_menu), CMD_RETURN_TO_EUROPE, 1);
            menu_item_hide((Menu *)(g_menu), CMD_GO_TO_PLACE, 1);
            menu_item_hide((Menu *)(g_menu), CMD_FORTIFY, 1);
        } else {
            menu_item_hide((Menu *)(g_menu), CMD_RETURN_TO_EUROPE, 1);
            menu_item_hide((Menu *)(g_menu), CMD_GO_TO_PORT, 1);
            menu_item_hide((Menu *)(g_menu), CMD_FORTIFY_SHIP, 1);
        }
        if (unit_type_of(g_game.selected_unit).holds != 0) {
            if (is_colony(x, y) < 0) {
                menu_item_disable((Menu *)(g_menu), CMD_LOAD_CARGO, 1);
                menu_item_disable((Menu *)(g_menu), CMD_UNLOAD_CARGO, 1);
            }
            if (g_units[g_game.selected_unit].cargo_count == 0)
                menu_item_disable((Menu *)(g_menu), CMD_OVERBOARD, 1);
        } else {
            menu_item_hide((Menu *)(g_menu), CMD_LOAD_CARGO, 1);
            menu_item_hide((Menu *)(g_menu), CMD_UNLOAD_CARGO, 1);
            menu_item_hide((Menu *)(g_menu), CMD_TRADE_ROUTE, 1);
            menu_item_hide((Menu *)(g_menu), CMD_OVERBOARD, 1);
        }
    }
}

int16_t GameBrains_EndUnitTurn(int16_t force)
{
    int16_t held;
    int16_t scroll;

    held = 0;
    scroll = g_game.view_mode != VIEWMODE_UNIT;
    if (g_game.selected_unit >= 0) {
        g_unit_blinking = 0;
        explore_square(g_game.selected_unit);
        DrawMapRegion(g_units[g_game.selected_unit].x, g_units[g_game.selected_unit].y, 1, 1, 1);
        g_unit_blinking = 1;
    }
    if (unit_special_active(g_game.selected_unit) == 0 || force != 0) {
        unit_activate(get_next_active_unit(g_game.selected_unit));
        switch (g_units[g_game.selected_unit].orders) {
        case 5:
        case 6:
        case 8:
        case 9:
            scroll = 0;
            held = 1;
            break;
        default:
            scroll = 1;
            break;
        }
    }
    if (g_game.selected_unit >= 0) {
        g_game.view_mode = VIEWMODE_UNIT;
        g_game.end_of_turn_pending = 0;
        if (held == 0) {
            if (on_map(g_units[g_game.selected_unit].x, g_units[g_game.selected_unit].y) != 0) {
                set_cursor_pos(g_units[g_game.selected_unit].x, g_units[g_game.selected_unit].y);
                if (scroll != 0)
                    possibly_center(g_cursor_x, g_cursor_y, g_cursor_x, g_cursor_y, 0);
            }
        }
        MainWin_CheckMenuItems();
    } else {
        g_game.end_of_turn_pending = 1;
        GameBrains_SetViewMode();
        if (g_player_took_control != 0 && !(g_game.game_flags & GAMEFLAG_END_OF_TURN))
            g_game.human_turn_active = 0;
        scroll = 0;
    }
    if (g_game.selected_unit >= 0 && (g_game.game_flags & GAMEFLAG_TUTORIAL))
        check_tut();
    return held;
}

void set_zoom(int16_t z)
{
    z = max(z, 0);
    z = min(z, 3);
    g_zoom = z;
    ComputeViewParameters();
    if (possibly_center(g_cursor_x, g_cursor_y, g_cursor_x, g_cursor_y, 0) == 0)
        DrawMap(1);
}

void orders_wait(void)
{
    GameBrains_EndUnitTurn(1);
}

void orders_hold(void)
{
    end_unit_turn(g_game.selected_unit);
}

void clear_selected_orders(void)
{
    g_units[g_game.selected_unit].orders = ORDERS_NONE;
}

void orders_overboard(void)
{
    DOS_LOCAL(char, s, [80]);
    int16_t amount;
    void *popup;
    int16_t pick;
    int16_t i;
    int16_t goods;
    int16_t who;

    who = g_game.selected_unit;
    if (g_units[who].cargo_count == 0) {
        g_popup_dude = -1;
        return;
    }
    g_popup_dude = DUDE_NAVAL;
    popup = text_dialog_plain(g_popup_game_txt, LIT("OVERBOARD"), 0);
    if (popup == 0) {
        g_popup_dude = -1;
        return;
    }
    Popup_item((DosPopup *)(popup), strings(g_misc_words[MISC_NOTHING]), 99);
    for (i = 0; i < g_units[who].cargo_count; i++) {
        goods = get_cargo(who, i);
        s[0] = 0;
        amount = get_cargo_amount(who, i);
        say_number(s, amount);
        space_string(s);
        say_string(s, g_goods_name_word[goods]);
        Popup_item((DosPopup *)(popup), s, i + 1);
    }
    pick = DECIDE(Ask(Q_DUMP_CARGO).nation(unit_nation(who)).unit(who), Popup_exec((DosPopup *)(popup)));
    if (pick > 0 && pick != 99) {
        pick--;
        unload_cargo(who, pick);
    }
    g_popup_dude = -1;
}

void orders_sentry(void)
{
    g_units[g_game.selected_unit].orders = ORDERS_SENTRY;
}

void orders_fortify(void)
{
    int16_t nx;
    int16_t ny;
    int16_t i;
    int16_t ux;
    int16_t who;
    int16_t n;
    int16_t uy;
    int16_t rival;
    int16_t mynation;

    who = g_game.selected_unit;
    mynation = unit_nation(who);
    ux = g_units[who].x;
    uy = g_units[who].y;
    rival = n = -1;
    if (!unit_is_ship(who)) {
        for (i = 0; i < 8; i++) {
            nx = g_dir_dx[i] + ux;
            ny = g_dir_dy[i] + uy;
            if (!on_map(nx, ny))
                continue;
            if (terrain_is_ocean(nx, ny))
                continue;
            n = is_colony(nx, ny);
            if (n < 0 || n == mynation)
                continue;
            if ((get_treaty(mynation, n) & TREATY_PEACE) == 0)
                continue;
            rival = n;
            break;
        }
    }
    if (rival >= 0) { /* a colony next to the unit, of a nation it has a treaty with */
        popup_say(0, get_name(rival));
        if (DECIDE(Ask(Q_BREAK_TREATY).nation(mynation).party(rival).unit(who),
                   popm(LIT("HAVETREATY"), DUDE_MILITARY))
            != 2)
            return;
        g_nations[rival].rel[mynation] |= 2;
        treaty_off(mynation, rival, TREATY_PEACE);
    }
    sound_play(SOUND_COCKGUN);
    g_units[who].orders = ORDERS_FORTIFY;
    g_units[who].counter = 0;
    end_unit_turn(who);
}

/* orders_clear on a forest a tribe claims: a tribe at peace with the player asks to be paid for it.
 * 0 when the orders end there (the player keeps the unit, or the dialog does not open), 1 to clear */
static int16_t clear_claimed_forest(int16_t uz, int16_t x, int16_t y, int16_t region, int16_t ter)
{
    int16_t bribe;
    void *popup = 0;
    int16_t radius;
    int16_t vil;
    int16_t r;

    if (is_colony(x, y) >= 0)
        return 1;
    vil = find_close_village(x, y, -1, region);
    if (vil < 0)
        return 1;
    radius = tribe_radius(g_cur_tribe);
    if (g_nearest_dist <= radius) {
        if (get_treaty(g_cur_tribe_nation, g_game.turn_nation) & TREATY_PEACE) {
            if (!(feature_get(x, y) & MAP1_CLAIM_SETTLED)) {
                if ((ter >= TERRAIN_FOREST_FIRST && ter < TERRAIN_FOREST_2_FIRST)
                    || (ter >= TERRAIN_FOREST_2_FIRST && ter < TERRAIN_ARCTIC)) {
                    popup_say(0, get_adjective(g_cur_tribe_nation));
                    bribe = village_bribe(g_cur_settlement, g_game.turn_nation, x, y);
                    if (bribe <= 0)
                        return 1;
                    set_text_arg_l(1, bribe);
                    popup = text_dialog_plain(g_popup_game_txt, LIT("INDIANFOREST"), 0);
                    if (popup == 0)
                        return 0;
                    if (check_gold(g_game.turn_nation) < bribe)
                        Popup_grey((DosPopup *)(popup), 2, 1);
                    g_popup_tribe = g_cur_tribe;
                    r = DECIDE(Ask(Q_CLEAR_CLAIMED_FOREST)
                                   .nation(g_game.turn_nation)
                                   .party(g_cur_tribe_nation)
                                   .unit(uz)
                                   .amount(bribe),
                               Popup_exec((DosPopup *)(popup)));
                    Popup_dtor(popup);
                    if (r == 1) {
                        g_units[uz].orders = ORDERS_NONE;
                        end_unit_turn(uz);
                        return 0;
                    }
                    if (r == 2) {
                        feature_set(x, y, MAP1_CLAIM_SETTLED, 1);
                        g_cur_tribe_rec->count++;
                        subtract_gold(g_game.turn_nation, bribe);
                        popi(LIT("INDIANBRIBE"), g_cur_tribe);
                    }
                }
            }
        }
    }
    return 1;
}

void orders_clear(void)
{
    int16_t region;
    int16_t x;
    int16_t y;
    int16_t ter;
    int16_t uz;

    uz = g_game.selected_unit;
    x = g_units[uz].x;
    y = g_units[uz].y;
    region = land_region_at(x, y);
    ter = terrain_at(x, y);
    if (feature_get(x, y) & MAP1_PLOWED) {
        popm(LIT("NOPLOW"), DUDE_SCOUT);
        return;
    }
    if (clear_claimed_forest(uz, x, y, region, ter) == 0)
        return;
    if (rule(RULE_PIONEERS_PLANT_FOREST)) /* opencol: the plow order, not planting (units/planting.cpp) */
        unit_planting_set(uz, 0);
    g_units[uz].orders = ORDERS_PLOW;
    perform_orders_clear(uz);
}

/* orders_road on land a tribe claims: a tribe at peace with the player asks to be paid for it.
 * 0 when the orders end there (the player keeps the unit, or the dialog does not open), 1 to build */
static int16_t road_through_claim(int16_t uz, int16_t x, int16_t y, int16_t region)
{
    int16_t bribe;
    void *popup = 0;
    int16_t radius;
    int16_t vil;
    int16_t r;

    if (is_colony(x, y) >= 0)
        return 1;
    vil = find_close_village(x, y, -1, region);
    if (vil < 0)
        return 1;
    radius = tribe_radius(g_cur_tribe);
    if (g_nearest_dist <= radius) {
        if (get_treaty(g_cur_tribe_nation, g_game.turn_nation) & TREATY_PEACE) {
            if (!(feature_get(x, y) & MAP1_CLAIM_SETTLED)) {
                popup_say(0, get_adjective(g_cur_tribe_nation));
                bribe = village_bribe(vil, g_game.turn_nation, x, y);
                if (bribe <= 0)
                    return 1;
                set_text_arg_l(1, bribe);
                popup = text_dialog_plain(g_popup_game_txt, LIT("INDIANROAD"), 0);
                if (popup == 0)
                    return 0;
                if (check_gold(g_game.turn_nation) < bribe)
                    Popup_grey((DosPopup *)(popup), 2, 1);
                g_popup_tribe = g_cur_tribe;
                r = DECIDE(Ask(Q_ROAD_ON_CLAIM)
                               .nation(g_game.turn_nation)
                               .party(g_cur_tribe_nation)
                               .unit(uz)
                               .amount(bribe),
                           Popup_exec((DosPopup *)(popup)));
                Popup_dtor(popup);
                if (r == 1) {
                    g_units[uz].orders = ORDERS_NONE;
                    end_unit_turn(uz);
                    return 0;
                }
                if (r == 2) {
                    g_cur_tribe_rec->count++;
                    subtract_gold(g_game.turn_nation, bribe);
                    feature_set(x, y, MAP1_CLAIM_SETTLED, 1);
                    popi(LIT_AT("INDIANBRIBE", 0x096f), g_cur_tribe);
                }
            }
        }
    }
    return 1;
}

void orders_road(void)
{
    int16_t region;
    int16_t x;
    int16_t y;
    int16_t uz;

    uz = g_game.selected_unit;
    x = g_units[uz].x;
    y = g_units[uz].y;
    region = land_region_at(x, y);
    if (road_at(x, y)) {
        popm(LIT("NOROAD"), DUDE_SCOUT);
        return;
    }
    if (road_through_claim(uz, x, y, region) == 0)
        return;
    g_units[uz].orders = ORDERS_BUILD_ROAD;
    perform_orders_road(uz);
}

void orders_europe(void)
{
    /* opencol: the original's test was the Declaration's flag alone; with the rule option
     * europe-after-independence Europe opens again once the war is won (politics/independence.cpp) */
    if (independence_bars_europe(unit_nation(g_game.selected_unit))) {
        show_text_dialog(LIT("EUROPENOTLEAVE"));
        return;
    }
    send_unit_to_europe();
    tell_unit_to_europe(g_game.selected_unit);
}

void orders_build(void)
{
    int16_t nearest;
    int16_t port;
    int16_t sy;
    int16_t tx;
    int16_t woods;
    int16_t unit_id;
    int16_t step;
    int16_t usable;
    int16_t uz;
    int16_t cl;
    DOS_LOCAL(int16_t, ground, );

    uz = g_game.selected_unit;
    cl = find_colony(g_units[uz].x, g_units[uz].y);
    unit_id = uz;
    /* opencol: the original's test was the Declaration's flag alone; with the rule option
     * colonies-after-independence the ban ends when the war is won (politics/independence.cpp) */
    if (independence_bars_colonies()) {
        popm(LIT("NOCOLONIESEITHER"), DUDE_MILITARY);
        return;
    }
    if ((g_game.colony_count < g_limits.colonies
         && g_nation_colony_count[unit_nation(uz)] < g_limits.colonies_per_nation)
        || cl >= 0) {
        if (cl < 0) {
            if (terrain_is_ocean(g_units[uz].x, g_units[uz].y)) {
                popm(LIT("SEACOLONY"), DUDE_NAVAL);
                return;
            }
            nearest = find_close_colony(g_units[uz].x, g_units[uz].y, -1, -1);
            if (nearest >= 0 && g_nearest_dist == 1) {
                set_name_slot(0, g_cur_colony_rec->name);
                popm(LIT("TOONEAR"), DUDE_COLONY);
                return;
            }
            if (terrain_at(g_units[uz].x, g_units[uz].y) == TERRAIN_MOUNTAINS) {
                popm(LIT("TOOMOUNTAIN"), DUDE_SCOUT);
                return;
            }
            usable = 0;
            woods = 0;
            for (step = 0; step < 9; step++) {
                tx = g_units[uz].x + g_dir_dx[step];
                sy = g_units[uz].y + g_dir_dy[step];
                uz = top_unit_in_square(tx, sy);
                while (uz >= 0) {
                    if (g_units[uz].orders == ORDERS_BUILD_COLONY) {
                        popm(LIT("TOONEARBUILD"), DUDE_SCOUT);
                        return;
                    }
                    uz = next_unit(uz);
                }
                uz = g_game.selected_unit;
                ground = terrain_at(tx, sy);
                if (ground != TERRAIN_OCEAN && ground != TERRAIN_SEA_LANE && ground != TERRAIN_DESERT
                    && ground != TERRAIN_ARCTIC && is_village(tx, sy) < 0)
                    usable++;
                if (resource_at(tx, sy) != -1)
                    usable++;
                if ((ground >= TERRAIN_BOREAL_FOREST && ground < TERRAIN_BOREAL_FOREST_2)
                    || (ground >= TERRAIN_BOREAL_FOREST_2 && ground < TERRAIN_ARCTIC))
                    woods = 1;
            }
            port = water_access(g_units[uz].x, g_units[uz].y);
            if (port != 0)
                port = continent_at(g_ocean_x, g_ocean_y) == 1 ? 1 : 0;
            if (port == 0) {
                if (DECIDE(Ask(Q_BUILD_COLONY_ANYWAY).nation(g_game.turn_nation).unit(uz),
                           popm(LIT("NOPORT"), DUDE_SCOUT))
                    != 2)
                    return;
            }
            if (g_game.difficulty < DIFFICULTY_CONQUISTADOR) {
                if (usable < 4) {
                    if (DECIDE(Ask(Q_BUILD_COLONY_ANYWAY).nation(g_game.turn_nation).unit(uz),
                               popm(LIT("TUTNOSPACES"), DUDE_SCOUT))
                        != 2)
                        return;
                }
                if (woods == 0) {
                    if (DECIDE(Ask(Q_BUILD_COLONY_ANYWAY).nation(g_game.turn_nation).unit(uz),
                               popm(LIT("TUTNOLUMBER"), DUDE_SCOUT))
                        != 2)
                        return;
                }
            }
            g_units[uz].orders = ORDERS_BUILD_COLONY;
            perform_orders_build(uz);
        } else if (g_colonies[cl].nation == ((uint8_t)g_game.turn_nation)) {
            if (colony_add_unit(cl, unit_id) == 0) {
                unit_id = -1;
                DrawMap(1);
            }
        }
    } else {
        show_text_dialog(LIT("TOOMANYCOLONIES"));
    }
}

void orders_load(void)
{
    DOS_LOCAL(char, spare, [56]);
    (void)spare; /* unused: its slot on the DOS stack places the ones after it */
    int16_t ux;
    int16_t who;
    int16_t col;
    int16_t uy;

    who = g_game.selected_unit;
    ux = g_units[who].x;
    uy = g_units[who].y;
    col = find_colony(ux, uy);
    if (col < 0)
        return;
    set_colony(col);
    if (perform_orders_load(who) != 0)
        return;
    status_redraw(1, 0);
}

void orders_unload(void)
{
    DOS_LOCAL(char, spare, [30]);
    (void)spare; /* unused: its slot on the DOS stack places the ones after it */
    int16_t ux;
    int16_t who;
    int16_t col;
    int16_t uy;

    who = g_game.selected_unit;
    ux = g_units[who].x;
    uy = g_units[who].y;
    col = find_colony(ux, uy);
    if (col < 0)
        return;
    set_colony(col);
    if (perform_orders_unload(who, 0) != 0)
        return;
    status_redraw(1, 0);
}

void orders_disband(void)
{
    int16_t who;
    int16_t n;
    int16_t o;

    o = owner_of(g_cursor_x, g_cursor_y);
    if (!(g_game.game_flags & GAMEFLAG_CHEAT_MENU) && g_game.view_nation != o)
        return;
    who = top_unit_in_square(g_cursor_x, g_cursor_y);
    if (g_game.view_mode == VIEWMODE_UNIT)
        who = g_game.selected_unit;
    if (who >= 0) {
        if (unit_is_ship(who)) {
            stack_ship(who);
            n = stack_check(who, 2);
            relocate_stacked_units(who, g_cursor_x, g_cursor_y);
            if (n > 1) {
                popm(LIT("DISBANDSHIP"), DUDE_NAVAL);
                return;
            }
        }
        popup_say(0, unit_type_of(who).name);
        if (DECIDE(Ask(Q_DISBAND).nation(g_game.view_nation).unit(who), show_text_dialog(LIT("SUREDISBAND")))
            != 1)
            return;
        delete_unit(who);
        DrawMap(1);
        if (g_game.selected_unit >= who) {
            if (g_game.selected_unit > who)
                g_game.selected_unit--;
            if (g_game.selected_unit >= g_game.unit_count)
                unit_activate(0);
            if (g_game.unit_count < 1)
                GameBrains_SetViewMode();
            else if (g_game.view_mode == VIEWMODE_UNIT)
                set_center(g_units[g_game.selected_unit].x, g_units[g_game.selected_unit].y, 1);
        }
    } else {
        if (!(g_game.game_flags & GAMEFLAG_CHEAT_MENU))
            return;
        n = find_colony(g_cursor_x, g_cursor_y);
        if (n >= 0) {
            set_name_slot(0, g_colonies[n].name);
            if (DECIDE(Ask(Q_DISBAND).nation(g_game.view_nation).colony(n),
                       show_text_dialog(LIT("SUREDISBAND")))
                != 1)
                return;
            delete_colony(n);
            DrawMap(1);
        } else {
            n = find_village(g_cursor_x, g_cursor_y);
            if (n >= 0) {
                delete_village(n);
                DrawMap(1);
            }
        }
    }
}

/* orders_activate's choice: unit it becomes the active unit, the one active before redrawn
 * without its blink */
static void activate_chosen_unit(int16_t it)
{
    path_preview_woken(unit_num(it)); /* opencol: its goto, shown until it moves (path_preview.cpp) */
    if (g_game.selected_unit >= 0) {
        g_unit_blinking = 0;
        DrawMapRegion(g_units[g_game.selected_unit].x, g_units[g_game.selected_unit].y, 1, 1, 1);
        g_unit_blinking = 1;
    }
    unit_activate(it);
    if (g_game.selected_unit >= 0)
        g_units[g_game.selected_unit].orders = ORDERS_NONE;
    GameBrains_EndUnitTurn(0);
}

int16_t orders_activate(int16_t x, int16_t y)
{
    DOS_LOCAL(char, s, [80]);
    int16_t u;
    int16_t text;
    DOS_LOCAL(int16_t, cnt, );
    PopupHdr *box;
    int16_t choice;
    int16_t id;
    int16_t it;

    cnt = 0;
    box = 0;
    u = top_unit_in_square(x, y);
    if (u < 0)
        return 1;
    if (unit_nation(u) != (uint8_t)g_game.turn_nation)
        return 1;
    sort_stack_by_class(u, 0);
    u = top_unit(u);
    if (g_units[u].link2 < 0) {
        if (unit_is_active(u) != 0 || g_units[u].orders != ORDERS_NONE) {
            path_preview_woken(unit_num(u)); /* opencol: its goto, shown until it moves (path_preview.cpp) */
            g_units[u].orders = ORDERS_NONE;
            it = u;
            activate_chosen_unit(it);
            return 0;
        }
    }
    box = (PopupHdr *)(popup_create(2048, g_popup_font));
    if (box == 0)
        return 1;
    box->row_gap = 0;
    box->flags |= box->f4a = 2;
    box->flags |= 0x80;
    it = u;
    id = 1;
    do {
        _fstrcpy(s, strings(g_nation_adjective[unit_nation(it)]));
        space_string(s);
        _fstrcat(s, strings(unit_type_of(it).name));
        if (job_of_unit(it) >= 0) {
            strcat(s, LIT(" ("));
            text = (char)job_of_unit(it) != g_units[it].spec
                ? (g_units[it].spec == JOB_COLONIST_ALT ? g_misc_words[MISC_NONE]
                                                        : g_spec_recs[g_units[it].spec].name)
                : g_misc_words[MISC_EXPERT];
            _fstrcat(s, strings(text));
            strcat(s, LIT_AT(")", 0x0a1c));
        }
        Popup_sprite((DosPopup *)(box), g_icons, it, s, id++);
        it = next_unit(it);
        cnt++;
    } while (it >= 0 && cnt < 10);
    popup_attach((DosPopup *)(box), g_icons, 19);
    choice = Popup_exec((DosPopup *)(box));
    if (choice < 1) {
        Popup_dtor(box);
        return 1;
    }
    it = u;
    while (choice > 1) {
        it = next_unit(it);
        choice--;
    }
    activate_chosen_unit(it);
    Popup_dtor(box);
    return 0;
}

void orders_port(void)
{
    int16_t colony;
    int16_t u;

    u = g_game.selected_unit;
    colony = ask_port(u, -1, 1, 0);
    if (colony == 999) {
        if (independence_bars_europe(unit_nation(u))) /* opencol: the flag alone in the original */
            show_text_dialog(LIT("EUROPENOTLEAVE"));
        else
            set_course_for_europe(u);
    } else if (colony >= 0) {
        set_colony(colony);
        g_units[u].orders = ORDERS_GOTO;
        g_units[u].dest_x = g_cur_colony_rec->x;
        g_units[u].dest_y = g_cur_colony_rec->y;
    }
}

void orders_route(void)
{
    int16_t d;
    int16_t rt;
    int16_t who;

    if (g_game.trade_route_count == 0) {
        popm(LIT("TRADENONE"), DUDE_NAVAL);
    } else {
        who = g_game.selected_unit;
        rt = route_get(unit_is_ship(who) ? 2 : 1, get_unit_route(who), LIT("TRADESELECT"));
        if (rt < 0)
            return;
        if (get_unit_route(who) != rt) {
            set_unit_route(who, rt);
            set_unit_dest(who, 0);
        }
        d = get_unit_dest(who);
        set_dest(rt);
        d = dest_get(d);
        if (d < 0)
            return;
        set_unit_dest(who, d);
        g_units[who].orders = ORDERS_TRADE_ROUTE;
        perform_orders_route(who, 1);
    }
}

void map_frames(void)
{
    int16_t key;
    int16_t i;

    world_view_hidden_begin(); /* opencol: start the world view's dissolve afresh (world_view.h) */
    for (i = 0; i <= 3; i++) {
        g_map_frame = i;
        world_view_hidden_frame(i); /* opencol: the world view's own dissolve (world_view.h) */
        map_draw_view(g_game.reveal_all ? -1 : g_game.view_nation);
        UpdateTerrain();
        show_map_dissolve();
    }
    g_map_frame = 0;
    key = wait_for_key();
    if ((_ctype + 1)[key] & 2)
        key -= 0x20;
    if (key == 'H') {
        for (i = 2; i >= 0; i--) {
            g_map_frame = i;
            world_view_hidden_frame(i);
            map_draw_view(g_game.reveal_all ? -1 : g_game.view_nation);
            UpdateTerrain();
            show_map_dissolve();
        }
    }
    DrawMap(1);
    world_view_hidden_done(key == 'H'); /* opencol: the world view's frames are done (world_view.h) */
}

void memory_check(void)
{
    g_text_args[0] = far_mem_free();
    g_text_args[1] = *(int32_t *)((char *)g_menu + 0x4a);
    g_text_args[2] = _memmax();
    g_text_args[3] = stack_used();
    g_text_args[4] = _psp;
    ask_text_resource(LIT_AT("DEBUG", 0x0a4a), LIT("MEMORY"), 0);
}

void find_city(void)
{
    DOS_LOCAL(int16_t, c, );
    int16_t found;

    found = -1;
    if (popup_ask(g_popup_game_txt, LIT("FINDCITY"), LIT_AT("", 0x0a50), 23) == 0) {
        for (c = 0; found < 0 && c < g_game.colony_count; c++) {
            set_colony(c);
            if (stricmp(g_popup_input, g_cur_colony_rec->name) == 0) {
                if (g_game.view_nation >= 4
                    || (site_get(g_cur_colony_rec->x, g_cur_colony_rec->y)
                        & ((int16_t)(0x10 << g_game.view_nation)))
                    || g_game.reveal_all != 0)
                    found = c;
            }
        }
        if (found >= 0) {
            GameBrains_SetViewMode();
            set_center(g_cur_colony_rec->x, g_cur_colony_rec->y, 0);
        } else {
            set_name_slot(0, g_popup_input);
            show_text_dialog(LIT("NOCITY"));
        }
    }
}

void game_menu_options(void)
{
    check_mask_reset();
    set_flag_bit(1, g_game.game_flags & GAMEFLAG_SHOW_INDIAN_MOVES);
    set_flag_bit(2, g_game.game_flags & GAMEFLAG_SHOW_FOREIGN_MOVES);
    set_flag_bit(3, g_game.game_flags & GAMEFLAG_FAST_PIECE_SLIDE);
    set_flag_bit(4, g_game.game_flags & GAMEFLAG_END_OF_TURN);
    set_flag_bit(5, g_game.game_flags & GAMEFLAG_AUTOSAVE);
    set_flag_bit(6, g_game.game_flags & GAMEFLAG_COMBAT_ANALYSIS);
    set_flag_bit(7, !(g_game.game_flags & GAMEFLAG_NO_WATER_CYCLING));
    set_flag_bit(8, g_game.game_flags & GAMEFLAG_TUTORIAL);
    show_text_dialog(LIT("GAMEOPTIONS"));
    g_game.game_flags &= ~0xd000;
    g_game.game_flags &= ~0xf00;
    g_game.game_flags &= ~0x80;
    if (test_check_mask(1))
        g_game.game_flags |= GAMEFLAG_SHOW_INDIAN_MOVES;
    if (test_check_mask(2))
        g_game.game_flags |= GAMEFLAG_SHOW_FOREIGN_MOVES;
    if (test_check_mask(3))
        g_game.game_flags |= GAMEFLAG_FAST_PIECE_SLIDE;
    if (test_check_mask(4))
        g_game.game_flags |= GAMEFLAG_END_OF_TURN;
    if (test_check_mask(5))
        g_game.game_flags |= GAMEFLAG_AUTOSAVE;
    if (test_check_mask(6))
        g_game.game_flags |= GAMEFLAG_COMBAT_ANALYSIS;
    if (!test_check_mask(7))
        g_game.game_flags |= GAMEFLAG_NO_WATER_CYCLING;
    if (test_check_mask(8))
        g_game.game_flags |= GAMEFLAG_TUTORIAL;
    g_water_cycling = !(g_game.game_flags & GAMEFLAG_NO_WATER_CYCLING);
    if (g_water_cycling == 0)
        set_palette((uint8_t *)((void *)mem_far(0xa000fc00)));
}

void game_colony_options(void)
{
    check_mask_reset();
    set_flag_bit(1, !(g_game.colony_options & COLOPT_NO_BUILDING_LABELS));
    set_flag_bit(2, !(g_game.colony_options & COLOPT_NO_TERRAIN_LABELS));
    set_flag_bit(3, !(g_game.colony_options & COLOPT_NO_TRAINED));
    set_flag_bit(4, !(g_game.colony_options & COLOPT_NO_FOOD_SHORTAGE));
    set_flag_bit(5, !(g_game.colony_options & COLOPT_NO_MATERIALS_SHORTAGE));
    set_flag_bit(6, !(g_game.colony_options & COLOPT_NO_TOOLS_NEEDED));
    set_flag_bit(7, !(g_game.colony_options & COLOPT_NO_BAD_GOVERNMENT));
    set_flag_bit(8, !(g_game.colony_options & COLOPT_NO_NEW_CARGO));
    set_flag_bit(9, !(g_game.colony_options & COLOPT_NO_SONS_OF_LIBERTY));
    set_flag_bit(10, !(g_game.colony_options & COLOPT_NO_REBEL_MAJORITY));
    show_text_dialog(LIT("COLONYOPTIONS"));
    g_game.colony_options &= ~0x103;
    g_game.colony_options &= ~0xe0;
    g_game.colony_options &= ~0x21c;
    if (!test_check_mask(1))
        g_game.colony_options |= COLOPT_NO_BUILDING_LABELS;
    if (!test_check_mask(2))
        g_game.colony_options |= COLOPT_NO_TERRAIN_LABELS;
    if (!test_check_mask(3))
        g_game.colony_options |= COLOPT_NO_TRAINED;
    if (!test_check_mask(4))
        g_game.colony_options |= COLOPT_NO_FOOD_SHORTAGE;
    if (!test_check_mask(5))
        g_game.colony_options |= COLOPT_NO_MATERIALS_SHORTAGE;
    if (!test_check_mask(6))
        g_game.colony_options |= COLOPT_NO_TOOLS_NEEDED;
    if (!test_check_mask(7))
        g_game.colony_options |= COLOPT_NO_BAD_GOVERNMENT;
    if (!test_check_mask(8))
        g_game.colony_options |= COLOPT_NO_NEW_CARGO;
    if (!test_check_mask(9))
        g_game.colony_options |= COLOPT_NO_SONS_OF_LIBERTY;
    if (!test_check_mask(10))
        g_game.colony_options |= COLOPT_NO_REBEL_MAJORITY;
}

void game_menu_sound(void)
{
    check_mask_reset();
    set_flag_bit(1, g_sound_music);
    set_flag_bit(2, g_sound_event_music);
    set_flag_bit(3, g_sound_effects);
    show_text_dialog(LIT("SOUNDOPTIONS"));
    g_sound_music = test_check_mask(1);
    g_sound_event_music = test_check_mask(2);
    g_sound_effects = test_check_mask(3);
    g_game.hint_flags &= ~0xe;
    if (g_sound_music != 0)
        g_game.hint_flags |= 2;
    if (g_sound_event_music != 0)
        g_game.hint_flags |= 4;
    if (g_sound_effects != 0)
        g_game.hint_flags |= 8;
    if (g_sound_event_music == 0 || g_sound_music == 0 || g_sound_effects == 0)
        sound_control(1);
}

void game_menu_music(void)
{
    int16_t pick;
    void *box;
    int16_t tune;

    pick = 0;
    tune = 0;
    box = 0;
    switch (g_cur_track) {
    case SOUND_MUSIC_BIRD_SONG:
        pick = 1;
        break;
    case SOUND_MUSIC_SMOKY_TUNE:
        pick = 2;
        break;
    case SOUND_MUSIC_CORNWALL:
        pick = 3;
        break;
    case SOUND_MUSIC_SHADY_GROVE:
        pick = 4;
        break;
    case SOUND_MUSIC_FIDDLERS_DANCE:
        pick = 5;
        break;
    case SOUND_MUSIC_JINE_THE_CAVALRY:
        pick = 6;
        break;
    case SOUND_MUSIC_JOE_CLARK:
        pick = 7;
        break;
    case SOUND_MUSIC_LITTLE_FIDDLE:
        pick = 8;
        break;
    case SOUND_MUSIC_HORNPIPE:
        pick = 9;
        break;
    case SOUND_MUSIC_BONNY_MORN:
        pick = 10;
        break;
    case SOUND_MUSIC_HOLE_IN_THE_WALL:
        pick = 11;
        break;
    case SOUND_MUSIC_NIGHTINGALE:
        pick = 12;
        break;
    case 40:
    case SOUND_MUSIC_LOVE_FOREVER:
    case SOUND_MUSIC_YORK_FUSILIERS:
    case SOUND_MUSIC_WASHINGTON_ARTILLERY_MARCH:
    case SOUND_MUSIC_ROAD_TO_BOSTON:
    case SOUND_MUSIC_INDEPENDENCE_WAY:
        pick = 13;
        break;
    case SOUND_MUSIC_THE_REVEILLE:
    case SOUND_MUSIC_SUCCESSFUL_CAMPAIGN:
    case SOUND_MUSIC_MORELLIS_LESSON:
    case SOUND_MUSIC_TO_ARMS:
        pick = 14;
        break;
    case SOUND_MUSIC_INDIAN_VICTORY:
    case SOUND_MUSIC_NATIVES:
    case SOUND_MUSIC_TENOCHTITLAN:
    case SOUND_MUSIC_PIZARRO_AT_CUZCO:
        pick = 15;
        break;
    }
    box = text_dialog_plain(g_popup_game_txt, LIT("PICKMUSIC"), pick);
    if (box == 0)
        return;
    if (pick != 0)
        Popup_hilite((DosPopup *)(box), pick, 1);
    pick = Popup_exec((DosPopup *)(box));
    Popup_dtor(box);
    box = 0;
    if (pick <= 0)
        return;
    switch (pick) {
    case 1:
        tune = SOUND_MUSIC_BIRD_SONG;
        break;
    case 2:
        tune = SOUND_MUSIC_SMOKY_TUNE;
        break;
    case 3:
        tune = SOUND_MUSIC_CORNWALL;
        break;
    case 4:
        tune = SOUND_MUSIC_SHADY_GROVE;
        break;
    case 5:
        tune = SOUND_MUSIC_FIDDLERS_DANCE;
        break;
    case 6:
        tune = SOUND_MUSIC_JINE_THE_CAVALRY;
        break;
    case 7:
        tune = SOUND_MUSIC_JOE_CLARK;
        break;
    case 8:
        tune = SOUND_MUSIC_LITTLE_FIDDLE;
        break;
    case 9:
        tune = SOUND_MUSIC_HORNPIPE;
        break;
    case 10:
        tune = SOUND_MUSIC_BONNY_MORN;
        break;
    case 11:
        tune = SOUND_MUSIC_HOLE_IN_THE_WALL;
        break;
    case 12:
        tune = SOUND_MUSIC_NIGHTINGALE;
        break;
    case 13:
        pick = show_text_dialog(LIT("PICKINDEPENDENCE"));
        if (pick != 0)
            tune = pick + 40;
        break;
    case 14:
        pick = show_text_dialog(LIT("PICKMILITARY"));
        if (pick != 0)
            tune = pick + 45;
        break;
    case 15:
        pick = show_text_dialog(LIT("PICKINDIAN"));
        if (pick > 2)
            pick++;
        if (pick != 0)
            tune = pick + 49;
        break;
    }
    if (tune != 0) {
        g_cur_track = tune;
        sound_play(tune);
    }
}

void game_menu_debug(void)
{
    int16_t i;

    check_mask_reset();
    for (i = 0; i < 7; i++)
        set_flag_bit(i + 1, (1 << i) & g_debug_flags);
    ask_text_resource(LIT("DEBUG"), LIT("OPTIONS"), 0);
    g_debug_flags = 0;
    for (i = 0; i < 7; i++)
        g_debug_flags |= (test_check_mask(i + 1) ? 1 : 0) << i;
}

/* opencol: Exit to Main Menu (the GAME menu's item, and Esc): the game ends as Exit Game ends it,
 * and the program starts again (port_restart_request). What is not saved is lost, so the question
 * offers a save first; a save not made (Esc in its list, or an error) keeps the game going */
static void exit_to_main_menu(void)
{
    static const char *const answers[] = {"Exit without saving", "Save the game, then exit", "Keep playing"};
    int r = settings_choose("Exit to the main menu?", answers, 3, 3);
    if (r == 1 || (r == 2 && save_game_dialog())) {
        port_restart_request();
        g_game.game_in_progress = 0;
    }
}

void menu_command(int16_t cmd)
{
    int16_t r;
    int16_t ans;
    void *popup;
    int16_t type;
    int16_t i;
    int16_t j;
    int16_t unit;
    int16_t vil;
    int16_t nation;
    int16_t choice; /* a debug menu's answer, where the original reused `nation` */
    int16_t ter;
    int16_t count;
    int16_t who;

    popup = 0;
    switch (cmd) {
    case CMD_GAME_OPTIONS:
        game_menu_options();
        break;
    case CMD_SETTINGS: /* opencol: Settings (main_menu.cpp, settings.cpp) */
        settings_menu(1);
        break;
    case CMD_COLONY_REPORT_OPTIONS:
        game_colony_options();
        break;
    case CMD_SOUND_OPTIONS:
        game_menu_sound();
        break;
    case CMD_PICK_MUSIC:
        game_menu_music();
        break;
    case CMD_SAVE_GAME:
        save_game_dialog();
        break;
    case CMD_LOAD_GAME:
        r = load_game_dialog();
        switch (r) {
        case 2:
            g_game.game_in_progress = 0;
            break;
        case 0:
            main_screen_redraw();
            break;
        default:
            break;
        }
        break;
    case CMD_DECLARE_INDEPENDENCE:
        liberty_declared();
        break;
    case CMD_RETIRE:
        if (ask_text_resource(g_popup_game_txt, LIT("RETIRE"), 0) == 1) {
            if (!(g_game.game_flags & GAMEFLAG_SCORED))
                FinalScore();
            g_game.game_in_progress = 0;
        }
        break;
    case CMD_EXIT_TO_DOS:
        if (settings_offered()) { /* opencol: Exit Game (main_menu.cpp) */
            if (settings_ask("Exit the game?", false))
                g_game.game_in_progress = 0;
        } else if (ask_text_resource(g_popup_game_txt, LIT("DOS"), 0) == 1)
            g_game.game_in_progress = 0;
        break;
    case CMD_EXIT_TO_MAIN_MENU: /* opencol: Exit to Main Menu (exit_to_main_menu) */
        exit_to_main_menu();
        break;
    case CMD_VILLAGE_REPORT: /* opencol: the Village Adviser (village_advisor.cpp): the map on the village chosen */
        vil = village_advisor(nation_num(g_game.view_nation)).v;
        if (vil >= 0) {
            GameBrains_SetViewMode();
            set_cursor_pos(g_settlements[vil].x, g_settlements[vil].y);
            set_center(g_cursor_x, g_cursor_y, 1);
        }
        main_screen_redraw();
        break;
    case CMD_TURN_REPORT: /* opencol: the Turn Report (turn_report.cpp): this turn's colony messages again */
        turn_report_page(nation_num(g_game.view_nation));
        main_screen_redraw();
        break;
    case CMD_RETURN_TO_EDITOR: /* opencol: Return to Map Editor -- as Exit to Main Menu, into the editor with the map */
        if (settings_ask("Return to the Map Editor?", true)) {
            port_return_to_editor_request();
            g_game.game_in_progress = 0;
        }
        break;
    case CMD_MOVE_PIECES:
        if (g_game.view_mode == VIEWMODE_UNIT) {
            set_center(g_cursor_x, g_cursor_y, 1);
            break;
        }
        GameBrains_EndUnitTurn(0);
        break;
    case CMD_VIEW_PIECES:
        GameBrains_SetViewMode();
        break;
    case CMD_EUROPEAN_STATUS:
        if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && g_game.reveal_all == 0) {
            show_text_dialog(LIT("EUROPENOTAVAIL"));
        } else if (g_game.reveal_all != 0) {
            g_popup_dude = DUDE_RELIGION;
            ans = ask_text_resource(LIT_AT("DEBUG", 0x0ac3), LIT("SETEUROPE"), g_game.view_nation + 1);
            if (ans > 0)
                europe_show(ans - 1, -1);
        } else if (g_game.view_override >= 0) {
            europe_show(g_game.view_override, -1);
        } else {
            europe_show(g_game.turn_nation, -1);
        }
        break;
    case CMD_FIND_COLONY:
        find_city();
        break;
    case CMD_ZOOM_IN:
        set_zoom(g_zoom - 1);
        break;
    case CMD_ZOOM_OUT:
        set_zoom(g_zoom + 1);
        break;
    case CMD_ZOOM_120:
    case CMD_ZOOM_60:
    case CMD_ZOOM_30:
    case CMD_ZOOM_15:
        set_zoom(41 - cmd);
        break;
    case CMD_HIDDEN_TERRAIN:
        map_frames();
        break;
    case CMD_CENTER_VIEW:
        set_center(g_cursor_x, g_cursor_y, 1);
        break;
    case CMD_ACTIVATE:
        orders_activate(g_cursor_x, g_cursor_y);
        break;
    case CMD_FORTIFY:
    case CMD_FORTIFY_SHIP:
        orders_fortify();
        break;
    case CMD_SENTRY:
        orders_sentry();
        break;
    case CMD_LOAD_CARGO:
        orders_load();
        break;
    case CMD_UNLOAD_CARGO:
        orders_unload();
        break;
    case CMD_WAIT:
        orders_wait();
        break;
    case CMD_NO_ORDERS:
        orders_hold();
        break;
    case CMD_OVERBOARD:
        orders_overboard();
        break;
    case CMD_DISBAND:
        orders_disband();
        break;
    case CMD_BUILD_COLONY:
    case CMD_JOIN_COLONY:
        orders_build();
        break;
    case CMD_CLEAR_FOREST:
    case CMD_PLOW:
        orders_clear();
        break;
    case CMD_ROAD:
        orders_road();
        break;
    case CMD_PLANT_FOREST: /* opencol: the rule option pioneers-plant-forest (units/planting.cpp) */
        orders_plant();
        break;
    case CMD_RETURN_TO_EUROPE:
        orders_europe();
        break;
    case CMD_GO_TO_PORT:
    case CMD_GO_TO_PLACE:
        orders_port();
        break;
    case CMD_TRADE_ROUTE:
        orders_route();
        break;
    case CMD_TERRAIN_INFO:
        if (g_game.view_nation >= 4
            || (site_get(g_cursor_x, g_cursor_y) & ((int16_t)(0x10 << g_game.view_nation)))
            || g_game.reveal_all != 0) {
            ter = terrain_at(g_cursor_x, g_cursor_y);
            pedia_terrain(ter);
            main_screen_redraw();
            break;
        }
        break;
    case CMD_RELIGIOUS_REPORT:
    case CMD_CONGRESS_REPORT:
    case CMD_LABOR_REPORT:
    case CMD_ECONOMIC_REPORT:
    case CMD_COLONY_REPORT:
    case CMD_NAVAL_REPORT:
    case CMD_FOREIGN_REPORT:
    case CMD_INDIAN_REPORT:
    case CMD_SCORE_REPORT:
        who = g_game.view_nation;
        if (g_game.reveal_all != 0) {
            g_popup_dude = DUDE_COLONY;
            ans = ask_text_resource(LIT_AT("DEBUG", 0x0ac3), LIT("SETREPORT"), who + 1);
            who = ans - 1;
        }
        if (who < 0)
            break;
        if (cmd == CMD_INDIAN_REPORT)
            reports_indian(who);
        if (cmd == CMD_RELIGIOUS_REPORT)
            reports_religious(who);
        if (cmd == CMD_CONGRESS_REPORT)
            reports_continental(who);
        if (cmd == CMD_LABOR_REPORT)
            reports_labor(who);
        if (cmd == CMD_ECONOMIC_REPORT)
            reports_econ(who);
        if (cmd == CMD_COLONY_REPORT)
            colony_military_report(who);
        if (cmd == CMD_NAVAL_REPORT)
            reports_ship(who);
        if (cmd == CMD_FOREIGN_REPORT)
            reports_foreign(who);
        if (cmd == CMD_SCORE_REPORT) {
            if (g_game.game_flags & GAMEFLAG_CHEAT_MENU)
                FinalScore();
            else
                score_report(1);
        }
        main_screen_redraw();
        break;
    case CMD_CREATE_ROUTE:
        route_create();
        break;
    case CMD_EDIT_ROUTE:
        route_edit(-1);
        break;
    case CMD_DELETE_ROUTE:
        route_delete();
        break;
    case CMD_PEDIA_CARGO:
    case CMD_PEDIA_UNITS:
    case CMD_PEDIA_TERRAIN:
    case CMD_PEDIA_SKILLS:
    case CMD_PEDIA_BUILDINGS:
    case CMD_PEDIA_FATHERS:
    case 118:
    case 119:
        pedia_menu(cmd - CMD_PEDIA_CARGO);
        main_screen_redraw();
        break;
    case CMD_ADVANCE_REVOLUTION:
        if (g_game.rebel_sentiment < 75 || (g_game.tutorial_flags & 0x8000)) {
            g_game.rebel_sentiment = 75;
            if (g_game.mother_country_idx < 0)
                conquest();
        } else if (!(g_game.game_flags & GAMEFLAG_INDEPENDENCE)) {
            revolution();
        } else if (!(g_game.game_flags & GAMEFLAG_INTERVENTION)) {
            intervention();
        } else {
            g_game.game_flags |= 0x20;
            ask_text_resource(LIT_AT("DEBUG", 0x0ac3), LIT("FORCED"), 0);
        }
        break;
    case CMD_CREATE_UNIT:
        if (g_game.unit_count >= g_limits.units)
            break;
        nation = g_game.turn_nation;
        unit = -1;
        do {
            g_popup_dude = DUDE_MILITARY;
            if (g_game.game_flags & GAMEFLAG_INDEPENDENCE)
                ans = ask_text_resource(LIT_AT("DEBUG", 0x0ac3), LIT("CREATE2"), 0);
            else
                ans = ask_text_resource(LIT_AT("DEBUG", 0x0ac3), LIT("CREATE"), 0);
            switch (ans) {
            case 1:
                unit = create_unit(UNIT_COLONISTS, nation, g_cursor_x, g_cursor_y);
                break;
            case 2:
                unit = create_unit(UNIT_PIONEERS, nation, g_cursor_x, g_cursor_y);
                break;
            case 3:
                unit = create_unit(UNIT_SOLDIERS, nation, g_cursor_x, g_cursor_y);
                break;
            case 4:
                unit = create_unit(UNIT_MISSIONARIES, nation, g_cursor_x, g_cursor_y);
                break;
            case 5:
                unit = create_unit(UNIT_SCOUTS, nation, g_cursor_x, g_cursor_y);
                break;
            case 6:
                unit = create_unit(UNIT_ARTILLERY, nation, g_cursor_x, g_cursor_y);
                break;
            case 7:
                unit = create_unit(UNIT_WAGON_TRAIN, nation, g_cursor_x, g_cursor_y);
                unit_home(unit) = find_close_colony(g_cursor_x, g_cursor_y, nation, -1);
                break;
            case 8:
                unit = create_unit(UNIT_TREASURE_TRAIN, nation, g_cursor_x, g_cursor_y);
                g_units[unit].spec = 1;
                break;
            case 9:
                g_popup_dude = DUDE_NAVAL;
                ans = ask_text_resource(LIT_AT("DEBUG", 0x0ac3), LIT("CSHIP"), 0);
                if (ans > 0)
                    unit = create_unit(ans + 12, nation, g_cursor_x, g_cursor_y);
                break;
            case 10:
            case 11:
            case 12:
            case 13:
                if (!(g_game.game_flags & GAMEFLAG_INDEPENDENCE)) {
                    vil = find_close_village(g_cursor_x, g_cursor_y, -1, -1);
                    if (vil >= 0)
                        unit = create_unit(ans + 9, g_cur_tribe_nation, g_cursor_x, g_cursor_y);
                } else {
                    nation = ans < 12 ? g_game.player_nation : g_game.mother_country_idx;
                    if (ans == 10)
                        type = UNIT_CONTINENTAL_ARMY;
                    if (ans == 11)
                        type = UNIT_CONTINENTAL_CAVALRY;
                    if (ans == 12)
                        type = UNIT_REGULARS;
                    if (ans == 13)
                        type = UNIT_CAVALRY;
                    unit = create_unit(type, nation, g_cursor_x, g_cursor_y);
                }
                break;
            case 14:
                g_popup_dude = DUDE_TRADE;
                if (!(g_game.game_flags & GAMEFLAG_INDEPENDENCE)) {
                    nation = ask_text_resource(LIT_AT("DEBUG", 0x0ac3), LIT("FOREIGN"), 0) - 1;
                    if (nation < 0)
                        nation = g_game.turn_nation;
                } else {
                    choice = ask_text_resource(LIT_AT("DEBUG", 0x0ac3), LIT("FOREIGN2"), 0) - 1;
                    if (choice != 1) /* the second answer is the King */
                        nation = g_game.player_nation;
                    else
                        nation = g_game.mother_country_idx;
                }
                break;
            }
        } while (ans == 14);
        if (unit >= 0)
            g_units[unit].flags |= 0xf0;
        DrawMap(1);
        break;
    case CMD_DEBUG_FLAGS:
        game_menu_debug();
        break;
    case CMD_KILL_INDIANS:
        count = 0;
        for (j = 0; j < 8; j++)
            if (g_tribes[j].flags & 0x80)
                count++;
        if (count < 8) {
            popup = popup_create(2048, g_popup_font);
            if (popup != 0) {
                for (j = 0; j < 8; j++)
                    if (!(g_tribes[j].flags & 0x80))
                        Popup_item((DosPopup *)(popup), strings(get_name(j + 4)), j + 1);
                ans = Popup_exec((DosPopup *)(popup));
                Popup_dtor(popup);
                if (ans > 0)
                    kill_tribe(ans - 1);
            }
        }
        DrawMap(1);
        break;
    case CMD_REVEAL_MAP:
        if (g_game.reveal_all != 0 || g_game.view_override >= 0)
            choice = 6;
        else
            choice = 5;
        g_popup_dude = DUDE_SCOUT;
        ans = ask_text_resource(LIT_AT("DEBUG", 0x0ac3), LIT("SETVIEW"), choice);
        g_game.reveal_all = ans == 5;
        g_game.view_override = ans < 5 ? (int16_t)(ans - 1) : -1;
        if (g_game.reveal_all != 0)
            g_game.game_flags &= 0x7fff;
        if (g_game.view_override >= 0)
            g_game.view_nation = g_game.view_override;
        DrawMap(1);
        break;
    case CMD_SET_HUMAN:
        g_popup_dude = DUDE_SCOUT;
        ans = ask_text_resource(LIT_AT("DEBUG", 0x0ac3), LIT("SETHUMAN"), 0);
        if (ans != 0)
            ans--;
        else
            break;
        for (i = 0; i < 4; i++)
            g_nation_text[i].control = CONTROL_AI;
        if (ans < 4) {
            g_nation_text[ans].control = CONTROL_HUMAN;
            g_game.view_nation = g_game.turn_nation = g_game.player_nation = ans;
            DrawMap(1);
            break;
        }
        if (ask_text_resource(LIT_AT("DEBUG", 0x0ac3), LIT("SETAUTO"), 0) == 1)
            g_autoplay = 1;
        break;
    case CMD_SOUND_TEST:
        if (popup_ask_number(LIT_AT("DEBUG", 0x0ac3), LIT("SOUND"), 1) == 0)
            sound_play(g_popup_number);
        break;
    case CMD_MEMORY_CHECK:
        memory_check();
        break;
    case CMD_SHOW_STRATEGY:
        strategy_routine();
        break;
    case CMD_SHOW_SITES:
        site_routine();
        break;
    case CMD_TEST_ROUTINE:
        test_routine();
        break;
    }
    MainWin_CheckMenuItems();
}

int16_t map_key(void)
{
    int16_t d;
    int16_t seq;
    int16_t ok;

    ok = 1;
    d = -1;
    seq = 0;
    switch (g_key) {
    case 0x111:
    case 0x117:
    case 0x125:
    case 0x131:
        if (g_game.game_flags & GAMEFLAG_CHEAT_MENU) {
            menu_hide_item((Menu *)(g_menu), MENU_CHEAT, g_game.game_flags & GAMEFLAG_CHEAT_MENU);
            menu_bar_redraw(1);
            g_game.game_flags ^= GAMEFLAG_CHEAT_MENU;
        } else if (g_cheat_step == 0) {
            if (g_key == 0x111) {
                g_cheat_step++;
                seq = 1;
            }
        } else if (g_cheat_step == 1) {
            if (g_key == 0x117) {
                g_cheat_step++;
                seq = 1;
            }
        } else if (g_key == 0x131) {
            menu_hide_item((Menu *)(g_menu), MENU_CHEAT, g_game.game_flags & GAMEFLAG_CHEAT_MENU);
            menu_bar_redraw(1);
            g_game.game_flags ^= GAMEFLAG_CHEAT_MENU;
        }
        break;
    case 0x11:
    case 0x18:
    case 0x1b:
    case 0x110:
    case 0x12d:
        if (settings_offered() && port_editor_map()) { /* opencol: a game from the editor: back to it */
            if (settings_ask("Return to the Map Editor?", true)) {
                port_return_to_editor_request();
                g_game.game_in_progress = 0;
            }
        } else if (settings_offered() && g_key == 0x1b) /* opencol: Esc is Exit to Main Menu */
            exit_to_main_menu();
        else if (settings_offered()) {
            /* opencol: Exit Game, as the GAME menu's (Yes first chosen, as here) */
            if (settings_ask("Exit the game?", true))
                g_game.game_in_progress = 0;
        } else if (show_text_dialog(LIT("DOSYES")) == 1)
            g_game.game_in_progress = 0;
        break;
    case 0x38:
        g_map_center_y--;
        set_center(g_map_center_x, g_map_center_y = max(g_map_center_y, 0), 1);
        break;
    case 0x32:
        g_map_center_y++;
        set_center(g_map_center_x, g_map_center_y = min(g_map_center_y, (int16_t)(g_map_size.h - 1)), 1);
        break;
    case 0x34:
        g_map_center_x--;
        set_center(g_map_center_x = max(g_map_center_x, 0), g_map_center_y, 1);
        break;
    case 0x36:
        g_map_center_x++;
        set_center(g_map_center_x = min(g_map_center_x, (int16_t)(g_map_size.w - 1)), g_map_center_y, 1);
        break;
    case 0x39:
        g_map_center_y -= g_scroll_step;
        set_center(g_map_center_x, g_map_center_y = max(g_map_center_y, 0), 1);
        break;
    case 0x33:
        g_map_center_y += g_scroll_step;
        set_center(g_map_center_x, g_map_center_y = min(g_map_center_y, (int16_t)(g_map_size.h - 1)), 1);
        break;
    case 0x37:
        g_map_center_x -= g_scroll_step;
        set_center(g_map_center_x = max(g_map_center_x, 0), g_map_center_y, 1);
        break;
    case 0x31:
        g_map_center_x += g_scroll_step;
        set_center(g_map_center_x = min(g_map_center_x, (int16_t)(g_map_size.w - 1)), g_map_center_y, 1);
        break;
    case 0x148:
        d = 0;
        break;
    case 0x150:
        d = 4;
        break;
    case 0x14b:
        d = 6;
        break;
    case 0x14d:
        d = 2;
        break;
    case 0x149:
        d = 1;
        break;
    case 0x151:
        d = 3;
        break;
    case 0x147:
        d = 7;
        break;
    case 0x14f:
        d = 5;
        break;
    default:
        ok = 0;
        break;
    }
    if (seq == 0)
        g_cheat_step = 0;
    if (d >= 0) {
        if (g_game.view_mode == VIEWMODE_UNIT)
            execute_move_unit(g_dir_dx[d], g_dir_dy[d]);
        else
            move_cursor(d);
        ok = 1;
    }
    MainWin_CheckMenuItems();
    return ok;
}

int16_t unit_mode_key(void)
{
    int16_t c;
    int16_t done;

    done = 1;
    switch (g_key) {
    case 0xd:
        c = find_colony(g_cursor_x, g_cursor_y);
        if (c >= 0 && (g_colonies[c].nation == (uint8_t)g_game.view_nation || g_game.reveal_all != 0))
            colony_show(c);
        break;
    default:
        done = 0;
        break;
    }
    return done;
}

int16_t view_mode_key(void)
{
    int16_t c;
    int16_t done;

    done = 1;
    switch (g_key) {
    case 0x20:
        if (g_game.end_of_turn_pending != 0) {
            g_game.human_turn_active = 0;
        } else {
            GameBrains_EndUnitTurn(0);
            if (g_game.view_mode == VIEWMODE_VIEW)
                g_game.human_turn_active = 0;
        }
        break;
    case 0xd:
        c = find_colony(g_cursor_x, g_cursor_y);
        if (c >= 0 && (g_colonies[c].nation == (uint8_t)g_game.view_nation || g_game.reveal_all != 0))
            colony_show(c);
        else if (g_game.end_of_turn_pending != 0)
            g_game.human_turn_active = 0;
        break;
    default:
        done = 0;
        break;
    }
    return done;
}

int16_t mouse_area(void)
{
    int16_t area;

    area = 0;
    if (g_mouse_x >= 0 && g_mouse_y >= 8 && g_mouse_x < g_view_pw && g_mouse_y < (int16_t)(g_view_ph + 8))
        area = 1;
    if (g_mouse_x >= LAYOUT_R(252) && g_mouse_y >= 9 && g_mouse_x < LAYOUT_R(308) && g_mouse_y < 48)
        area = 2;
    if (mouse_in_rect(LAYOUT_R(241), 50, 79, LAYOUT_B(150)))
        area = 3;
    return area;
}

void cursor_reset(int16_t n)
{
    drag_stop(n, g_cursor_sprite);
}

void cursor_arrow(void)
{
    cursor_reset(1);
}

int16_t map_mouse(void)
{
    int16_t ddx;
    DOS_LOCAL(int32_t, now, );
    int16_t mapx;
    int16_t my;
    int16_t sx;
    int16_t u2f;
    int16_t sy;
    int16_t ty;
    int16_t ui;
    int16_t col;
    int16_t my8;
    int16_t result;

    result = 0;
    if (g_area_now != g_area_down)
        return result;
    now = get_ticks();
    if (g_mouse_pressed) {
        g_map_drag = 0;
        g_press_ticks = now;
        cursor_arrow();
    }
    if (!g_mouse_held) {
        MainWin_CheckMenuItems();
        return result;
    }
    if (g_game.view_mode == VIEWMODE_UNIT && g_mouse_right && !g_map_drag)
        GameBrains_SetViewMode();
    if (g_game.view_mode == VIEWMODE_UNIT && now - g_press_ticks > 20) {
        g_map_drag = 1;
        cursor_reset(2);
    }
    my8 = g_mouse_y - 8;
    sx = g_mouse_x / (16 >> g_zoom);
    sy = my8 / (16 >> g_zoom);
    mapx = sx - g_map_scr_x + g_view_x0;
    ty = sy - g_map_scr_y + g_view_y0;
    if (g_game.view_mode == VIEWMODE_VIEW) {
        if ((sy = mapx) != g_cursor_x || ty != g_cursor_y) {
            if (g_cursor_visible)
                cursor_toggle();
            set_cursor_pos(mapx, ty);
            cursor_toggle();
            status_redraw(1, 0);
        }
    }
    if (g_mouse_clicked && g_map_drag) {
        result = 1;
        ui = g_game.selected_unit;
        ddx = mapx - g_units[ui].x;
        my = ty - g_units[ui].y;
        cursor_arrow();
        if ((ddx > 0 ? ddx : (int16_t)(~ddx + 1)) <= 1 && (my > 0 ? my : (int16_t)(~my + 1)) <= 1
            && (ddx != 0 || my != 0)) {
            execute_move_unit(ddx > 0 ? 1 : ddx < 0 ? -1 : 0, my > 0 ? 1 : my < 0 ? -1 : 0);
        } else {
            g_units[ui].orders = ORDERS_GOTO;
            g_units[ui].dest_x = mapx;
            g_units[ui].dest_y = ty;
        }
    }
    if (!g_mouse_clicked || g_map_drag) {
        MainWin_CheckMenuItems();
        return result;
    }
    if ((g_game.view_mode == VIEWMODE_UNIT) == g_cursor_visible)
        cursor_toggle();
    if (!g_mouse_right) {
        col = find_colony(mapx, ty);
        if (col >= 0 && (g_colonies[col].nation == (uint8_t)g_game.view_nation || g_game.reveal_all != 0)) {
            colony_show(col);
            result = 1;
        } else {
            u2f = top_unit_in_square(mapx, ty);
            if (u2f >= 0 && unit_nation(u2f) == (uint8_t)g_game.view_nation) {
                orders_activate(mapx, ty);
                result = 1;
            }
        }
    }
    if (result == 0)
        set_center(mapx, ty, 1);
    MainWin_CheckMenuItems();
    return result;
}

void mini_mouse(void)
{
    int16_t x;
    int16_t y;
    int16_t tx;
    int16_t ty;

    if (g_mouse_clicked) {
        tx = g_mouse_x - LAYOUT_R(252);
        ty = g_mouse_y - 9;
        y = ty + g_mini_y;
        x = minimax(tx + g_mini_x, 1, g_map_size.w - 2);
        y = minimax(y, 1, g_map_size.h - 2);
        if (x != g_map_center_x || y != g_map_center_y)
            set_center(x, y, 1);
    }
}

int16_t status_click(void)
{
    int16_t r;

    r = 0;
    if (g_area_now == g_area_down && g_mouse_clicked) {
        r = 1;
        if (g_cursor_visible)
            cursor_toggle();
        if (g_game.end_of_turn_pending)
            g_game.human_turn_active = 0;
        else if (g_game.view_mode == VIEWMODE_VIEW)
            GameBrains_EndUnitTurn(0);
        else
            GameBrains_SetViewMode();
    }
    if (r)
        cursor_toggle();
    return r;
}

int16_t mouse_dispatch(void)
{
    int16_t r;

    r = 0;
    g_area_now = mouse_area();
    if (g_mouse_pressed)
        g_area_down = g_area_now;
    if (g_mouse_held) {
        switch (g_area_down) {
        case 1:
            r = map_mouse();
            break;
        case 2:
            mini_mouse();
            break;
        case 3:
            r = status_click();
            break;
        }
    }
    return r;
}

void human_input(void)
{
    int16_t ready;
    int16_t done;
    DOS_LOCAL(int16_t, shift, );
    int16_t shift0;

    done = 0;
    if (g_game.view_mode == VIEWMODE_UNIT)
        g_player_took_control = 1;
    g_blink_due = get_ticks() + 20;
    g_cursor_visible = !g_game.view_mode;
    cursor_toggle();
    input_reset();
    shift0 = *(char *)mem_far(0x00400017) & 8;
    do {
        wide_resize_point(); /* the wide view: a new width here, the map shown (canvas.h) */
        check_music();
        g_now = get_ticks();
        poll_input(0);
        ready = key_ready();
        if (ready || menu_poll((Menu *)(g_menu), 0)) {
            if (g_cursor_visible)
                g_blink_due = g_now;
            else
                g_blink_due = g_now + 20;
        }
        if (g_blink_due <= g_now) {
            cursor_toggle();
            g_blink_due = g_now + 20;
        }
        shift = *(char *)mem_far(0x00400017) & 8;
        if (ready) {
            g_key = key_get();
            g_alt_menu = g_key_handled = 0;
            if (g_key == 0x64)
                g_key_handled = 1;
            if (g_key_handled == 0 && g_key < 0xff && ((_ctype + 1)[g_key] & 2))
                g_key -= 0x20;
            if (g_key_handled == 0 && saves_map_key(g_key)) /* opencol: Ctrl+S, Ctrl+L (saves.cpp) */
                g_key_handled = 1;
            if (g_key_handled == 0 && village_advisor_key(g_key)) { /* opencol: Shift+F9 (village_notes.h) */
                menu_command(CMD_VILLAGE_REPORT);
                g_key_handled = 1;
            }
            if (g_key_handled == 0 && turn_report_key(g_key)) { /* opencol: Shift+F10 (turn_report.h) */
                menu_command(CMD_TURN_REPORT);
                g_key_handled = 1;
            }
            if (g_key_handled == 0)
                g_key_handled = menu_key((Menu *)(g_menu), g_key);
            if (g_key_handled == 0)
                g_key_handled = menu_hotkey((Menu *)(g_menu), g_key);
            if (g_key_handled == 0 && plant_forest_key(g_key)) { /* opencol: N, Plant Forest (planting.cpp) */
                menu_command(CMD_PLANT_FOREST);
                g_key_handled = 1;
            }
            if (g_key_handled == 0)
                g_key_handled = map_key();
            if (g_key_handled == 0) {
                if (g_game.view_mode == VIEWMODE_UNIT)
                    g_key_handled = unit_mode_key();
                else
                    g_key_handled = view_mode_key();
            }
            g_blink_due = get_ticks() + 20;
            done = 1;
        }
        if (ready == 0 && *(int16_t *)g_menu == 0) {
            menu_poll((Menu *)(g_menu), 1);
            if (*(int16_t *)g_menu == 0) {
                done |= mouse_dispatch();
                map_pan_point();      /* opencol: the edge scroll, the middle button's drag (map_pan.cpp) */
                path_preview_point(); /* opencol: the go-to route shown (path_preview.cpp) */
                world_view_point();   /* opencol: the world view (world_view.h) */
            }
        }
        if (*(int16_t *)g_menu != 0) {
            done = 1;
            menu_command(*(int16_t *)g_menu);
        }
        sync_frame(0, g_game.game_in_progress);
        if ((g_mouse_clicked || !g_mouse_held) && g_map_drag) {
            g_map_drag = 0;
            cursor_arrow();
        }
        if (g_game.game_in_progress) {
            if (message_shown() || (g_mouse_in_bar && g_mouse_y < 7)) {
                CancelMessage(0);
                menu_bar_redraw(1);
            }
        }
        if (g_game.game_in_progress) {
            if (g_alt_menu && !shift && !done) {
                if (shift0) {
                    shift0 = 0;
                    g_alt_menu = shift;
                } else {
                    done = 1;
                    menu_open(((Menu *)(g_menu))->subs); /* the first menu (Menu+0x38, a far pointer) */
                }
            } else {
                if (shift0 && shift)
                    shift0 = 1;
                else
                    shift0 = 0;
                if (shift && !ready)
                    g_alt_menu = 1;
                else
                    g_alt_menu = 0;
            }
        }
    } while (done == 0);
    g_alt_menu = 0;
    if (g_game.game_in_progress) {
        if (g_map_drag) {
            g_map_drag = 0;
            cursor_arrow();
        }
        check_music();
    }
}

void process_active_unit(void)
{
    switch (g_units[g_game.selected_unit].orders) {
    case ORDERS_PLOW:
        perform_orders_clear(g_game.selected_unit);
        break;
    case ORDERS_BUILD_ROAD:
        perform_orders_road(g_game.selected_unit);
        break;
    case ORDERS_GOTO:
        perform_orders_move_to(g_game.selected_unit);
        break;
    case ORDERS_BUILD_COLONY:
        perform_orders_build(g_game.selected_unit);
        break;
    case ORDERS_TRADE_ROUTE:
        perform_orders_route(g_game.selected_unit, 0);
        break;
    case ORDERS_FORTIFY:
        perform_orders_fortify(g_game.selected_unit);
        break;
    default:
        human_input();
        break;
    }
}

void human_turn(void)
{
    if (port_skip_human_turn()) /* the turn of the hand-over: the computer plays it */
        return;
    int16_t held;
    int32_t start;

    g_game.human_turn_active = 1;
    DrawMap(1);
    g_game.selected_unit = -1;
    g_player_took_control = 0;
    GameBrains_EndUnitTurn(0);
    key_flush();
    do {
        held = 0;
        if (g_game.view_mode == VIEWMODE_UNIT && unit_special_active(g_game.selected_unit) == 0) {
            start = get_ticks();
            held = GameBrains_EndUnitTurn(0);
            if (held == 0) {
                while (get_ticks() < start + 30)
                    ;
                key_flush();
                if (g_game.game_flags & GAMEFLAG_TUTORIAL)
                    check_tut();
            }
        }
        if (g_game.human_turn_active) {
            if (held == 0)
                status_redraw(1, 0);
            if (g_game.view_mode == VIEWMODE_UNIT)
                process_active_unit();
            else
                human_input();
        }
    } while (g_game.game_in_progress && g_game.human_turn_active && !g_autoplay);
}

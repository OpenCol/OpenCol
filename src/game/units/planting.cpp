/* units/planting.cpp -- a pioneer plants forest: the rule option pioneers-plant-forest (rules.h,
 * issue #58). OpenCol's own: the original has no such order. Its functions are declared in
 * units.h.
 *
 * The original's pioneer clears a forest (perform_orders_clear: the map's terrain byte less 8,
 * open land) and nothing turns it back. With the option on, a human's pioneer on open land
 * (tundra to swamp) that is not plowed, and not a colony's or a village's square, may be told to
 * plant forest (Orders > Plant Forest, or N). It works as clearing does, under the same orders
 * byte (ORDERS_PLOW, so the unit's letter, its status and every caller that carries out the
 * orders stay the original's), marked as planting in the side table PLANTING:
 *   - each turn ends the unit's turn and counts on its counter; it is done after the turns
 *     clearing the forest it becomes takes (that forest's work_turns + 2, halved for a Hardy
 *     Pioneer), as the proposal asks;
 *   - done: the terrain byte plus 8 (the forest of its land, the river kept), 20 tools used as for
 *     any pioneer's work (use_tools), no lumber and no tribe's anger. The road stays (another map
 *     plane);
 *   - land plowed meanwhile, or no longer open, ends the orders as the original's plow ends on
 *     land it cannot work.
 * The mark is set only by the human's order and cleared when the orders end or the human gives
 * the plow order (orders_clear), so the computer players' pioneers, which never plant, clear and
 * plow as in the original. Every function here does nothing with the option at 0, and the game
 * asks rule() before calling them. */
#include <vector> /* (side_tables.h: before port.h's names) */
#include "port.h"
#include "side_tables.h"
#include "units/units.h"
#include "map/map.h"
#include "ui/ui.h"
#include "view/view.h"

static bool on(void)
{
    return rule(RULE_PIONEERS_PLANT_FOREST) != 0;
}

/* a row: 1 when the unit's ORDERS_PLOW plants forest. REQUIRED, and saved only in a game with the
 * option on (a Classic game writes no REQUIRED chunk) */
static SideTable s_planting("PLANTING", 1, SIDE_CHANGES_GAME, SIDE_UNITS, sizeof(uint8_t));
namespace { /* (each file's own Kept: draw_check.cpp has another) */
const struct Kept {
    Kept() { s_planting.kept = on; }
} s_kept;
} // namespace

static uint8_t &row(int16_t u)
{
    return side_row<uint8_t>(&s_planting, u);
}

int16_t unit_planting(int16_t u)
{
    return on() && u >= 0 && u < g_game.unit_count && row(u) ? 1 : 0;
}

void unit_planting_set(int16_t u, int16_t planting)
{
    if (u >= 0 && u < g_game.unit_count)
        row(u) = planting ? 1 : 0;
}

/* the open land a forest can be planted on: tundra to swamp (terrain_at gives hills and
 * mountains numbers past the forests) */
static bool open_land(int16_t terrain)
{
    return terrain >= TERRAIN_TUNDRA && terrain <= TERRAIN_SWAMP;
}

int16_t plant_forest_land(int16_t x, int16_t y)
{
    if (!open_land(terrain_at(x, y)))
        return 0;
    if (feature_get(x, y) & MAP1_SETTLEMENT)
        return 0;
    return 1;
}

/* the map shown to whoever watches this nation's turn, as perform_orders_clear asks it */
static bool watched(void)
{
    return g_game.turn_nation == g_game.view_nation
        || (g_game.reveal_all != 0
            && (g_game.game_flags & (g_game.turn_nation >= NATION_EUROPEAN_COUNT ? 32768 : 16384)));
}

void perform_orders_plant(int16_t u)
{
    int16_t x = g_units[u].x, y = g_units[u].y;
    int16_t terrain = terrain_at(x, y);
    if (!plant_forest_land(x, y) || (feature_get(x, y) & MAP1_PLOWED)) {
        g_units[u].orders = ORDERS_NONE;
        unit_planting_set(u, 0);
        return;
    }
    end_unit_turn(u);
    g_units[u].counter++;
    /* the turns clearing the forest it becomes takes (perform_orders_clear) */
    int16_t time = g_terrain_rows[terrain + 8].work_turns + 2;
    if (g_units[u].spec == JOB_PIONEER)
        time = time >> 1;
    if (g_units[u].counter < (uint8_t)time)
        return;
    g_units[u].counter = 0;
    g_units[u].orders = ORDERS_NONE;
    unit_planting_set(u, 0);
    if (watched())
        possibly_center(x, y, x, y, 1);
    uint8_t *mp = map_loc(x, y);
    *mp = (uint8_t)(*mp + 8); /* the forest of its land: clearing's - 8 undone, the river kept */
    use_tools(u);
    if (watched())
        DrawMapRegion(x - 1, y - 1, 3, 3, 1);
}

void orders_plant(void)
{
    int16_t uz = g_game.selected_unit;
    if (!on() || uz < 0 || g_units[uz].type != UNIT_PIONEERS)
        return;
    int16_t x = g_units[uz].x, y = g_units[uz].y;
    if (!plant_forest_land(x, y))
        return;
    if (feature_get(x, y) & MAP1_PLOWED) { /* the original's own words for plowed land */
        popm(LIT("NOPLOW"), DUDE_SCOUT);
        return;
    }
    g_units[uz].orders = ORDERS_PLOW;
    unit_planting_set(uz, 1);
    perform_orders_plant(uz);
}

int plant_forest_key(int16_t key)
{
    return on() && (key == 'N' || key == 'n') && g_game.view_mode == VIEWMODE_UNIT
        && g_game.selected_unit >= 0;
}

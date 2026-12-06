/* units/passengers.cpp -- the ship each land unit sails on: the rule option passengers-stay-aboard
 * (rules.h, issue #8). OpenCol's own: the original has no such record. Its functions are
 * declared in units.h.
 *
 * The original's unit has no field for a carrier: a unit "aboard" is one on a ship's square, and a
 * ship leaving takes whoever the square holds while its holds have room (stack_ship), another
 * ship's passengers too. With the option on, each land unit at sea has its ship, kept in the side
 * table CARRIER (the ship's id, side_tables.h, so it outlives every deletion that shifts the
 * units), and stack_ship takes its own passengers first, then those of no ship:
 *   - boarding at sea (move_unit_go): the first of the nation's ships on the square, in its stack's
 *     order, with room; none (the original's choice when a ship leaves) when none has;
 *   - boarding in port (a colony, Europe's docks): no ship until the first to leave takes it;
 *   - a ship leaving (stack_ship, then relocate_stacked_units to another square): the units it
 *     took are its own, those it left behind no longer; into a colony, none (they land there);
 *   - Europe: its own passengers wait on the docks with it, and sail with it. "Board ship" or
 *     "wait on docks" chosen again makes a unit one of no ship.
 * Every function here does nothing with the option at 0, and the game's code calls them only then:
 * the classic game is the original's; ship_passengers, for a beaten ship (combat.cpp, issue #31),
 * answers by the original's rule with this option at 0. */
#include <algorithm>
#include <vector> /* (side_tables.h: before port.h's names) */
#include "port.h"
#include "side_tables.h"
#include "units/units.h"
#include "map/map.h"

static bool on(void)
{
    return rule(RULE_PASSENGERS_STAY_ABOARD) != 0;
}

static bool s_not_saved; /* the load being read gave no table: work it out (passengers_loaded) */

static void carrier_fresh(SideTable *)
{
    s_not_saved = true;
}

/* a row: the id of the unit's ship (entity_id), 0 for none. REQUIRED, and saved only in a game with
 * the option on (a Classic game writes no REQUIRED chunk) */
static SideTable s_carrier("CARRIER", 1, SIDE_CHANGES_GAME, SIDE_UNITS, sizeof(uint32_t), 0, nullptr,
                           carrier_fresh);
namespace { /* (each file's own Kept: draw_check.cpp has another, and their constructors met at link) */
const struct Kept {
    Kept() { s_carrier.kept = on; }
} s_kept;
} // namespace

/* what stack_ship gathered last: its ship (by id: a fight can delete it before the stack lands)
 * and the square it left */
static uint32_t s_gathered;
static uint8_t s_from_x, s_from_y;

static uint32_t &row(int16_t u)
{
    return side_row<uint32_t>(&s_carrier, u);
}

/* the ship recorded for land unit u, or -1: none, or a ship no longer in the game */
int16_t passenger_ship(int16_t u)
{
    if (u < 0 || u >= g_game.unit_count || !row(u))
        return -1;
    int16_t s = entity_index(SIDE_UNITS, row(u));
    return s >= 0 && unit_is_ship(s) ? s : -1;
}

/* u's ship recorded: ship, or -1 for none */
void passenger_set(int16_t u, int16_t ship)
{
    if (u >= 0 && u < g_game.unit_count)
        row(u) = ship >= 0 ? entity_id(SIDE_UNITS, ship) : 0;
}

/* ship's holds left: its holds, less those its goods take and its own passengers on its square */
int16_t passenger_room(int16_t ship)
{
    int16_t room = unit_type_of(ship).holds - g_units[ship].cargo_count;
    for (int16_t u = top_unit(ship); u >= 0; u = next_unit(u))
        if (u != ship && passenger_ship(u) == ship)
            room -= unit_type_of(u).size;
    return room;
}

/* stack_ship takes candidate u for ship on its square x, y, in its pass: 0 its own passengers,
 * 1 the units of no ship there (another ship's, on the same square, are never its) */
int16_t passenger_of_pass(int16_t u, int16_t ship, int16_t x, int16_t y, int16_t pass)
{
    int16_t s = passenger_ship(u);
    if (pass == 0)
        return s == ship;
    if (s == ship)
        return 0; /* its own, left in the first pass */
    return s < 0 || g_units[s].x != (uint8_t)x || g_units[s].y != (uint8_t)y;
}

/* stack_ship gathered ship's stack (at -2) from the square x, y: the next relocate_stacked_units
 * of that stack to another square makes its passengers the ship's (passengers_moving) */
void passengers_gathered(int16_t ship, int16_t x, int16_t y)
{
    s_gathered = entity_id(SIDE_UNITS, ship);
    s_from_x = (uint8_t)x;
    s_from_y = (uint8_t)y;
}

/* relocate_stacked_units is about to move u's stack to x, y */
void passengers_moving(int16_t u, int16_t x, int16_t y)
{
    if (!s_gathered || u < 0)
        return;
    int16_t ship = entity_index(SIDE_UNITS, s_gathered);
    if (ship < 0) { /* the ship is gone (sunk): its passengers with it, or of no ship */
        s_gathered = 0;
        return;
    }
    const uint8_t moving = (uint8_t)-2;
    if (g_units[ship].x != moving || g_units[u].x != moving || top_unit(u) != top_unit(ship))
        return; /* another stack */
    uint32_t id = s_gathered;
    s_gathered = 0;
    if ((uint8_t)x == s_from_x && (uint8_t)y == s_from_y)
        return; /* put back where it was: a move asked about (move_is_legal), not made */
    bool docks = on_map(x, y) && is_colony(x, y) >= 0; /* into a colony: they land */
    for (int16_t v = 0; v < g_game.unit_count; v++)
        if (g_units[v].x == moving && top_unit(v) == top_unit(ship)) {
            if (!unit_is_ship(v))
                row(v) = docks ? 0 : id;
        } else if (row(v) == id)
            row(v) = 0; /* left behind (a unit not sentried in port, no room): no longer its */
}

/* land unit u moved by itself onto its square (move_unit_go): at sea it boards the first ship
 * with room; anywhere else it is one of no ship */
void passenger_boarded(int16_t u)
{
    row(u) = 0;
    int16_t x = g_units[u].x, y = g_units[u].y;
    if (!on_map(x, y) || !terrain_is_ocean(x, y))
        return;
    for (int16_t s = top_unit(u); s >= 0; s = next_unit(s))
        if (unit_is_ship(s) && unit_nation(s) == unit_nation(u) && g_units[s].orders != ORDERS_TRADE_ROUTE
            && passenger_room(s) >= unit_type_of(u).size) {
            passenger_set(u, s);
            return;
        }
    /* no ship with room, or only one on a trade route: the original's choice when a ship leaves */
}

/* the crossings' squares (europe/README.md): nation n's n-32, n-28, n-24 (to the New World) and
 * n-16, n-12 (to Europe); n-20, the docks, is a port */
static bool crossing(int16_t u)
{
    uint8_t x = g_units[u].x, n = unit_nation(u);
    if (x != g_units[u].y || n >= NATION_EUROPEAN_COUNT)
        return false;
    for (int k : {32, 28, 24, 16, 12})
        if (x == (uint8_t)(n - k))
            return true;
    return false;
}

/* stack_ship's order (sort_stack_by_class): the treasure first, then the largest */
static int boarding_order(int16_t u)
{
    return g_units[u].type == UNIT_TREASURE_TRAIN ? 0 : 7 - unit_type_of(u).size;
}

/* the land units aboard ship on its square, moving nothing: with this option its own, then those
 * of no ship; at 0 those the original's stack_ship would take, whoever they sailed with. Each in
 * stack_ship's order while the ship's holds have room (a ship on a trade route only its own).
 * list gets them; returns how many (a ship beaten at sea: those who sink with it) */
int16_t ship_passengers(int16_t ship, int16_t *list)
{
    int16_t x = g_units[ship].x, y = g_units[ship].y;
    int16_t room = unit_type_of(ship).holds - g_units[ship].cargo_count;
    std::vector<int16_t> land;
    for (int16_t u = top_unit(ship); u >= 0; u = next_unit(u))
        if (!unit_is_ship(u) && unit_type_of(u).holds == 0 && unit_nation(u) == unit_nation(ship))
            land.push_back(u);
    std::stable_sort(land.begin(), land.end(),
                     [](int16_t a, int16_t b) { return boarding_order(a) < boarding_order(b); });
    bool route = g_units[ship].orders == ORDERS_TRADE_ROUTE;
    std::vector<bool> taken(land.size());
    int16_t n = 0;
    for (int16_t pass = on() ? 0 : 1; pass < (route ? 1 : 2); pass++)
        for (size_t k = 0; k < land.size(); k++) {
            int16_t u = land[k];
            if (taken[k] || (on() && !passenger_of_pass(u, ship, x, y, pass)))
                continue;
            if (unit_type_of(u).size <= room) {
                room -= unit_type_of(u).size;
                taken[k] = true;
                list[n++] = u;
            }
        }
    return n;
}

/* the ships at sea, and in the crossings to and from Europe, take the units on their squares as
 * the original's stack_ship would, each ship in the stack's order: a game loaded without the
 * table (a saved game from before it) */
void passengers_work_out(void)
{
    for (int16_t u = 0; u < g_game.unit_count; u++)
        row(u) = 0;
    for (int16_t top = 0; top < g_game.unit_count; top++) {
        if (g_units[top].link >= 0)
            continue; /* not the top of its stack */
        int16_t x = g_units[top].x, y = g_units[top].y;
        if (!crossing(top) && !(on_map(x, y) && terrain_is_ocean(x, y)))
            continue;
        std::vector<int16_t> ships, land;
        for (int16_t u = top; u >= 0; u = next_unit(u))
            if (unit_is_ship(u))
                ships.push_back(u);
            else if (unit_type_of(u).holds == 0)
                land.push_back(u);
        /* a ship on a trade route takes only what the others leave (find_orphan_cargo_units) */
        std::stable_partition(ships.begin(), ships.end(),
                              [](int16_t s) { return g_units[s].orders != ORDERS_TRADE_ROUTE; });
        std::stable_sort(land.begin(), land.end(),
                         [](int16_t a, int16_t b) { return boarding_order(a) < boarding_order(b); });
        for (int16_t s : ships) {
            int16_t room = unit_type_of(s).holds - g_units[s].cargo_count;
            for (int16_t u : land)
                if (!row(u) && unit_type_of(u).size <= room) {
                    room -= unit_type_of(u).size;
                    passenger_set(u, s);
                }
        }
    }
}

/* a load begins, and has read every record (tables.cpp) */
void passengers_loading(void)
{
    s_not_saved = false;
    s_gathered = 0;
}

void passengers_loaded(void)
{
    if (s_not_saved && on())
        passengers_work_out();
}

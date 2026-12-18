/* game_limits.cpp -- the game's limits (game_limits.h) and each table's room. */
#define MSC_IMPL
#include "port.h"
#include "debug_env.h"
#include "rules.h"

const Limits g_limits_original = {300, 292, 200, 48, 38, 84, 12, 58, 72, 12000L};
Limits g_limits = g_limits_original;
/* units, the computer's (8 kept for the humans, as the original), a nation's; colonies, a nation's.
 * The rest is the original's: only the units and the colonies follow the option */
constexpr int16_t RAISED_UNITS = 2000, RAISED_UNITS_PER_NATION = 1000, RAISED_COLONIES = 100,
                  RAISED_COLONIES_PER_NATION = 50;
const Limits g_limits_raised = {RAISED_UNITS,
                                (int16_t)(RAISED_UNITS - 8),
                                RAISED_UNITS_PER_NATION,
                                RAISED_COLONIES,
                                RAISED_COLONIES_PER_NATION,
                                84,
                                12,
                                58,
                                72,
                                12000L};

/* what each table can hold: a native table's room (dgroup.h), else the original's length */
enum {
    ROOM_UNITS = UnitTable::MAX - 1,            /* one place left for a fake unit, as the original's 301st */
    ROOM_UNITS_PER_NATION = UnitTable::MAX - 1, /* a native count (Count, dgroup.h): 16 bits */
    /* below 996: the original's menus and route stops take 997-1001 for their own (the pages,
     * Europe as 999), and a colony's number in them is its index + 1 */
    ROOM_COLONIES = 995,
    ROOM_SETTLEMENTS = SettlementTable::MAX,
    /* a unit keeps its route in 4 bits of its spec and the rest in its native fields (tables.h) */
    ROOM_ROUTES = RouteTable::MAX
};

extern "C" int port_set_limits(int16_t units, int16_t units_per_nation, int16_t colonies, int16_t settlements,
                               int16_t routes)
{
    if (units < 8 || units > ROOM_UNITS || units_per_nation > ROOM_UNITS_PER_NATION
        || colonies > ROOM_COLONIES || settlements > ROOM_SETTLEMENTS || routes > ROOM_ROUTES)
        return 0;
    g_limits.units = units;
    g_limits.units_computer = (int16_t)(units - (g_limits_original.units - g_limits_original.units_computer));
    g_limits.units_per_nation = units_per_nation;
    g_limits.colonies = colonies;
    g_limits.settlements = settlements;
    g_limits.routes = routes;
    return 1;
}

extern "C" void port_open_maps(void)
{
    g_limits.map_cells = MAP_CELLS_ROOM;
}

static_assert((int)ROUTES_PLAYER <= (int)ROOM_ROUTES, "the player's trade routes fit the routes' table");

extern "C" void port_open_routes(void)
{
    if (!debug_env(ENV_OPENCOL_RECORD))
        g_limits.routes = ROUTES_PLAYER;
}

extern "C" int port_set_map(int16_t w, int16_t h)
{
    if (w < MAP_SIDE_MIN || h < MAP_SIDE_MIN || w > MAP_SIDE_ROOM || h > MAP_SIDE_ROOM
        || (int32_t)w * h > MAP_CELLS_ROOM)
        return 0;
    g_limits.map_w = w;
    g_limits.map_h = h;
    g_limits.map_cells =
        (int32_t)w * h > g_limits_original.map_cells ? (int32_t)w * h : g_limits_original.map_cells;
    return 1;
}

static_assert(RAISED_UNITS <= (int)ROOM_UNITS && RAISED_UNITS_PER_NATION <= (int)ROOM_UNITS_PER_NATION
                  && RAISED_COLONIES <= (int)ROOM_COLONIES,
              "the raised limits fit their tables");

/* the units' and colonies' limits of a set into g_limits */
static void take_limits(const Limits &l)
{
    g_limits.units = l.units;
    g_limits.units_computer = l.units_computer;
    g_limits.units_per_nation = l.units_per_nation;
    g_limits.colonies = l.colonies;
    g_limits.colonies_per_nation = l.colonies_per_nation;
}

void limits_follow_rules(void)
{
    static bool raised; /* g_limits holds the raised ones: the option's, taken back at 0 */
    if (rule(RULE_RAISED_LIMITS)) {
        take_limits(g_limits_raised);
        raised = true;
    } else if (raised) {
        take_limits(g_limits_original);
        raised = false;
    }
}

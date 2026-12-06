/* api.h -- the game's state for new code: typed handles over the 1994 tables (docs/memory-plan.md).
 *
 * A feature (src/features/, CONTRIBUTING.md "Writing a feature") reaches the game through this
 * header and nothing else of the original's memory: no far or near pointer, no DOS_LOCAL, no
 * literal in the data segment, no 1994 global by its g_ name (tools/api_check.py refuses them).
 *
 *     #include "api.h"
 *
 *     for (oc::UnitRef u : oc::units())             (0 .. the unit count - 1)
 *         if (u.owner() == nation && u.attack() > 0)    (nation: an oc::NationRef)
 *             ...
 *     oc::ColonyRef c = oc::colony(i);              (by index; oc::colony_by_id(id) by id)
 *     int food = c.stock(GOODS_FOOD);
 *     Notes &notes = c.side<Notes>();               (a side table's row, OC_SIDE_TABLE below)
 *     int year = oc::game().year();
 *
 * A handle holds an index and nothing else: it is good until the game next creates or deletes
 * an entry of its table (the entries after it shift down, as the original's did). An id
 * (`id()`, `*_by_id()`, side_tables.h's entity ids) names the same unit, colony or settlement
 * for the whole game, saves included.
 *
 * The methods read the record by its fields' names. What names another entry comes back as its
 * handle (a colony's nation, a unit's owner, its home, its route), so the compiler refuses one kind
 * where another is asked; the rest are plain ints and bools, never a 1994 width, and text comes
 * back as std::string. A nation is two handles: NationRef, a European one (0-3), and OwnerRef, the
 * game's 0-11 that owns a unit (a European nation or a tribe's, tribe + 4), which widens from
 * either and narrows by asking (nation(), tribe(): invalid when it is the other). Each is inline over the table's name (g_units[i] and so
 * on), the expression the 1994 code writes, through the plain accessors where one exists
 * (unit_nation, unit_type_of, nation_is_human, road_at): reading through it adds no state, no
 * branch of the game's and no rand() draw, so the Classic game runs as it did. A handle does not
 * care where its table lives (the 1 MB, a split table, a native one): it reads through the name.
 *
 * Writes go through what keeps the port's indexes (a unit's square: unit_set_xy, the square
 * index); a field no index depends on is written plainly. `rec()` is the 1994 record itself, by
 * its fields' names (src/include/records.h), for what no method offers yet: add the method when
 * a second feature needs it.
 *
 * The display (oc::display()) is read-only: the map view's squares, the mouse, the screen's size.
 *
 * Include api.h before any other header of the port: it gives its file the host's C library (the
 * game's files see Microsoft C's: rand(), printf() and the FILEs live in the original's memory,
 * msc.h), and a standard header included after it is the host's too. */
#ifndef PORT_API_H
#define PORT_API_H
#if defined(PORT_MSC_H) && !defined(MSC_IMPL)
#error "api.h comes before the port's headers: a feature's C library is the host's"
#endif
#ifndef MSC_IMPL
#define MSC_IMPL /* msc.h: the C library's names stay the host's in this file */
#endif
#include <stdint.h>
#include <string.h>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "port.h"
#include "side_tables.h"
#include "crash.h"
#include "data/data.h"
#include "colony/colony.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "units/units.h"

namespace oc {

/* text the game keeps, as a string of its own: a record's fixed field (n bytes at most, up to its
 * NUL), or a word of the game's text by its number */
inline std::string field_text(const char *s, size_t n)
{
    const void *end = memchr(s, 0, n);
    return std::string(s, end ? (size_t)((const char *)end - s) : n);
}
inline std::string word(int n)
{
    return std::string(::strings((int16_t)n));
}

/* ---- side tables: OpenCol's own rows beside the game's (side_tables.h) */

/* the SideTable a row type names; OC_SIDE_TABLE defines it */
template <class Row> struct Side {
    static SideTable &table();
};
/* a row type's `static void made(Row &row, int index)`, when it has one, is called when the game
 * adds the entry (its row zeroed first; the game fills the entry's record after it) */
template <class Row, class = void> struct SideMade {
    static constexpr void (*fn)(SideTable *, int16_t) = nullptr;
};
template <class Row> struct SideMade<Row, decltype(Row::made(std::declval<Row &>(), 0))> {
    static void call(SideTable *t, int16_t i) { Row::made(side_row<Row>(t, i), i); }
    static constexpr void (*fn)(SideTable *, int16_t) = call;
};
/* the row of Row's table at index i of a handle of kind `kind` */
template <class Row> inline Row &side_at(int kind, int16_t i)
{
    SideTable &t = Side<Row>::table();
    if (t.kind != kind)
        port_fatal("side table %s read through a handle of another kind (%d, not %d)", t.name, kind, t.kind);
    return side_row<Row>(&t, i);
}

/* ---- iteration: for (oc::UnitRef u : oc::units()) */

template <class Ref> struct Range {
    int n; /* the count when the range was made */
    struct It {
        int i;
        Ref operator*() const { return Ref(i); }
        It &operator++()
        {
            ++i;
            return *this;
        }
        bool operator!=(const It &o) const { return i != o.i; }
    };
    It begin() const { return It{0}; }
    It end() const { return It{n}; }
    int size() const { return n; }
};

struct ColonyRef;
struct SettlementRef;
struct TribeRef;
struct RouteRef;
struct NationRef;
struct OwnerRef;

/* ---- a unit (g_units) */
struct UnitRef {
    int16_t i;
    explicit UnitRef(int index) : i((int16_t)index) {}
    friend bool operator==(UnitRef a, UnitRef b) { return a.i == b.i; }
    friend bool operator!=(UnitRef a, UnitRef b) { return a.i != b.i; }
    int index() const { return i; }
    /* an entry of the table now (a handle of -1 is "none") */
    bool valid() const { return i >= 0 && i < g_game.unit_count; }
    uint32_t id() const { return entity_id(SIDE_UNITS, i); }
    Unit &rec() const { return g_units[i]; }
    template <class Row> Row &side() const { return side_at<Row>(SIDE_UNITS, i); }

    int x() const { return g_units[i].x; }
    int y() const { return g_units[i].y; }
    /* on a square of the map, not in Europe or on a voyage (x of UNIT_OFF_MAP_X and up) */
    bool on_map() const { return g_units[i].x < UNIT_OFF_MAP_X; }
    int type() const { return g_units[i].type; }
    /* the nation that owns it: a European one, or a tribe's */
    OwnerRef owner() const;
    bool is_ship() const { return unit_is_ship(i); }
    /* its nation spotted by `nation` */
    bool seen_by(NationRef nation) const;
    int orders() const { return g_units[i].orders; }
    int dest_x() const { return g_units[i].dest_x; }
    int dest_y() const { return g_units[i].dest_y; }
    int moves_used() const { return g_units[i].moves_used; }
    /* its moves a turn, in thirds, Magellan's 3 for a ship counted (move_rate) */
    int move_rate() const { return ::move_rate(i); }
    /* its type's numbers (g_unit_types: GAME.TXT's) */
    int attack() const { return unit_type_of(i).attack; }
    int defence() const { return unit_type_of(i).defence; }
    int holds() const { return unit_type_of(i).holds; }
    std::string type_name() const { return word(unit_type_of(i).name); }
    /* the goods in its holds: how many slots are used, a slot's goods (GOODS_*) and amount */
    int cargo_count() const { return g_units[i].cargo_count; }
    int cargo(int slot) const { return ::get_cargo(i, (int16_t)slot); }
    int cargo_amount(int slot) const { return ::get_cargo_amount(i, (int16_t)slot); }
    /* its spec byte: a colonist's specialty (JOB_*), a treasure's gold / 100, a route's low bits */
    int spec() const { return g_units[i].spec; }
    /* what it belongs to (unit_home, widened): a European unit's colony, a brave's village;
     * invalid for none, and for the other kind */
    ColonyRef home_colony() const;
    SettlementRef home_village() const;
    /* the trade route it follows: meant only while its orders are ORDERS_TRADE_ROUTE */
    RouteRef route() const;
    /* the unit under it in its square's stack, -1 at the bottom */
    UnitRef next_in_stack() const { return UnitRef(::next_unit(i)); }

    /* its square, x and y written as the game writes them, and the square index told; the
     * stack's links stay the caller's (the game's relocate_unit moves a unit with them) */
    void set_xy(int nx, int ny) const { unit_set_xy(i, (uint8_t)nx, (uint8_t)ny); }
    void set_orders(int o) const { g_units[i].orders = (uint8_t)o; }
    void set_destination(int dx, int dy) const
    {
        g_units[i].dest_x = (uint8_t)dx;
        g_units[i].dest_y = (uint8_t)dy;
    }
};

/* ---- a colony (g_colonies) */
struct ColonyRef {
    int16_t i;
    explicit ColonyRef(int index) : i((int16_t)index) {}
    friend bool operator==(ColonyRef a, ColonyRef b) { return a.i == b.i; }
    friend bool operator!=(ColonyRef a, ColonyRef b) { return a.i != b.i; }
    int index() const { return i; }
    bool valid() const { return i >= 0 && i < g_game.colony_count; }
    uint32_t id() const { return entity_id(SIDE_COLONIES, i); }
    Colony &rec() const { return g_colonies[i]; }
    template <class Row> Row &side() const { return side_at<Row>(SIDE_COLONIES, i); }

    int x() const { return g_colonies[i].x; }
    int y() const { return g_colonies[i].y; }
    std::string name() const { return field_text(g_colonies[i].name, sizeof g_colonies[i].name); }
    NationRef nation() const;
    /* its colonists at work: how many, and colonist k's job (JOB_*) and specialty */
    int population() const { return g_colonies[i].pop; }
    int colonist_job(int k) const { return g_colonies[i].jobs[k]; }
    int colonist_specialty(int k) const { return g_colonies[i].spec[k]; }
    /* goods in its storehouse (GOODS_*) */
    int stock(int goods) const { return g_colonies[i].stock[goods]; }
    int hammers() const { return g_colonies[i].hammers; }
    /* what it builds: an item of the build list (the game's get_production_class says whether a
     * building or a unit), -1 for nothing */
    int production() const { return g_colonies[i].item; }
    /* it has building `bit` (BUILDING_*: a level's own bit) */
    bool has_building(int bit) const { return ::colony_has_building(i, (int16_t)bit) != 0; }
    long bells() const { return g_colonies[i].bells; }

    void set_stock(int goods, int amount) const { g_colonies[i].stock[goods] = (int16_t)amount; }
};

/* ---- a native settlement, a village (g_settlements) */
struct SettlementRef {
    int16_t i;
    explicit SettlementRef(int index) : i((int16_t)index) {}
    friend bool operator==(SettlementRef a, SettlementRef b) { return a.i == b.i; }
    friend bool operator!=(SettlementRef a, SettlementRef b) { return a.i != b.i; }
    int index() const { return i; }
    bool valid() const { return i >= 0 && i < g_game.settlement_count; }
    uint32_t id() const { return entity_id(SIDE_SETTLEMENTS, i); }
    Settlement &rec() const { return g_settlements[i]; }
    template <class Row> Row &side() const { return side_at<Row>(SIDE_SETTLEMENTS, i); }

    int x() const { return g_settlements[i].x; }
    int y() const { return g_settlements[i].y; }
    /* its tribe */
    TribeRef tribe() const;
    bool is_capital() const { return (g_settlements[i].flags & SETTLEMENT_CAPITAL) != 0; }
    /* it taught a colonist its skill; its chief spoke with a scout */
    bool taught() const { return (g_settlements[i].flags & SETTLEMENT_TAUGHT) != 0; }
    bool chief_spoke() const { return (g_settlements[i].flags & SETTLEMENT_CHIEF_SPOKE) != 0; }
    /* the nation whose mission is here, invalid for none; an expert's (MISSION_EXPERT) */
    NationRef mission_nation() const;
    bool expert_mission() const
    {
        return g_settlements[i].mission >= 0 && (g_settlements[i].mission & MISSION_EXPERT) != 0;
    }
    /* its anger at nation n */
    int anger(NationRef n) const;
};

/* ---- a tribe (g_tribes), 0-7; its nation is tribe + 4 */
struct TribeRef {
    int16_t i;
    explicit TribeRef(int index) : i((int16_t)index) {}
    friend bool operator==(TribeRef a, TribeRef b) { return a.i == b.i; }
    friend bool operator!=(TribeRef a, TribeRef b) { return a.i != b.i; }
    int index() const { return i; }
    bool valid() const { return i >= 0 && i < 8; }
    Tribe &rec() const { return g_tribes[i]; }

    /* the nation it is as an owner (tribe + 4) */
    OwnerRef owner() const;
    std::string name() const { return word(g_tribe[i].name); }
    std::string adjective() const { return word(g_tribe[i].adjective); }
    /* its level: 0 nomadic .. 3 cities (the settlements' kind) */
    int level() const { return g_tribes[i].level; }
    /* toward nation n */
    int anger(NationRef n) const;
    int mood(NationRef n) const;
    int muskets() const { return g_tribes[i].muskets; }
    int horses() const { return g_tribes[i].horses; }
};

/* ---- a European nation (g_nations, g_nation_text), 0-3 */
struct NationRef {
    int16_t i;
    explicit NationRef(int index) : i((int16_t)index) {}
    friend bool operator==(NationRef a, NationRef b) { return a.i == b.i; }
    friend bool operator!=(NationRef a, NationRef b) { return a.i != b.i; }
    int index() const { return i; }
    bool valid() const { return i >= 0 && i < NATION_EUROPEAN_COUNT; }
    Nation &rec() const { return g_nations[i]; }
    NationText &text_rec() const { return g_nation_text[i]; }

    bool is_human() const { return nation_is_human(i); }
    long gold() const { return g_nations[i].gold; }
    int tax() const { return g_nations[i].tax; }
    int crosses() const { return g_nations[i].crosses; }
    int bells() const { return g_nations[i].bells; }
    /* goods (GOODS_*) under the Crown's boycott */
    bool boycotted(int goods) const { return (g_nations[i].boycott & (1 << goods)) != 0; }
    /* the founding father (FATHER_*) has joined its congress */
    bool has_father(int father) const { return ::has_father(i, (int16_t)father) != 0; }
    /* its treaty flags toward `other`: a European nation, or a tribe's */
    int relation(OwnerRef other) const;
    std::string leader() const { return field_text(g_nation_text[i].leader, sizeof g_nation_text[i].leader); }
    std::string country() const
    {
        return field_text(g_nation_text[i].country, sizeof g_nation_text[i].country);
    }
    /* its name and adjective as the game says them now (Rebels and Tories after independence) */
    std::string name() const { return word(::get_name(i)); }
    std::string adjective() const { return word(::get_adjective(i)); }
};

/* ---- the nation that owns a unit or takes a turn, the game's 0-11: a European nation (0-3) or a
 * tribe's (tribe + 4). It widens from either; nation() and tribe() narrow it, invalid when it is
 * the other. Compared with a NationRef or a TribeRef, it is the same nation. */
struct OwnerRef {
    int16_t i;
    explicit OwnerRef(int index) : i((int16_t)index) {}
    OwnerRef(NationRef n) : i(n.i) {}
    OwnerRef(TribeRef t) : i((int16_t)(t.i + NATION_EUROPEAN_COUNT)) {}
    friend bool operator==(OwnerRef a, OwnerRef b) { return a.i == b.i; }
    friend bool operator!=(OwnerRef a, OwnerRef b) { return a.i != b.i; }
    int index() const { return i; }
    bool valid() const { return i >= 0 && i < NATION_EUROPEAN_COUNT + 8; }
    bool is_european() const { return i >= 0 && i < NATION_EUROPEAN_COUNT; }
    NationRef nation() const { return NationRef(is_european() ? i : -1); }
    TribeRef tribe() const { return TribeRef(valid() && !is_european() ? i - NATION_EUROPEAN_COUNT : -1); }
};

/* ---- a trade route (g_routes) */
struct RouteRef {
    int16_t i;
    explicit RouteRef(int index) : i((int16_t)index) {}
    friend bool operator==(RouteRef a, RouteRef b) { return a.i == b.i; }
    friend bool operator!=(RouteRef a, RouteRef b) { return a.i != b.i; }
    int index() const { return i; }
    bool valid() const { return i >= 0 && i < g_game.trade_route_count; }
    RouteRec &rec() const { return g_routes[i]; }

    std::string name() const { return field_text(g_routes[i].name, sizeof g_routes[i].name); }
    bool sea() const { return g_routes[i].sea != 0; }
    int stop_count() const { return g_routes[i].count; }
    /* stop k's colony */
    ColonyRef stop_colony(int k) const;
};

/* ---- the game record (g_game) */
struct GameView {
    GameState &rec() const { return g_game; }
    int year() const { return g_game.year; }
    /* 0 spring, 1 autumn (from 1600) */
    int season() const { return g_game.season; }
    int turn() const { return g_game.turn_counter; }
    /* whose turn it is: a European nation, or a tribe's while the natives move */
    OwnerRef turn_nation() const { return OwnerRef(g_game.turn_nation); }
    NationRef player_nation() const { return NationRef(g_game.player_nation); }
    NationRef view_nation() const { return NationRef(g_game.view_nation); }
    int difficulty() const { return g_game.difficulty; }
    bool independence_declared() const { return (g_game.game_flags & GAMEFLAG_INDEPENDENCE) != 0; }
    int unit_count() const { return g_game.unit_count; }
    int colony_count() const { return g_game.colony_count; }
    int settlement_count() const { return g_game.settlement_count; }
    int route_count() const { return g_game.trade_route_count; }
    int selected_unit() const { return g_game.selected_unit; }
    int map_width() const { return g_map_size.w; }
    int map_height() const { return g_map_size.h; }
};

/* ---- the display, read-only */
struct Display {
    /* the map view: its top-left square, its size in squares, the square at its centre, a
     * square's size in pixels and the zoom (0 the closest) */
    int view_left() const { return g_view_x0; }
    int view_top() const { return g_view_y0; }
    int view_columns() const { return g_view_cols; }
    int view_rows() const { return g_view_rows; }
    int centre_x() const { return g_map_center_x; }
    int centre_y() const { return g_map_center_y; }
    int tile_size() const { return g_tile_w; }
    int zoom() const { return g_zoom; }
    /* the mouse as the game last read it (its pixel on the screen, its buttons' bits) */
    int mouse_x() const { return g_mouse_x; }
    int mouse_y() const { return g_mouse_y; }
    int mouse_buttons() const { return g_mouse_buttons; }
    /* the screen in pixels: 320 x 200, or the wide view's canvas (canvas.h) */
    int screen_width() const { return ::screen_w(); }
    int screen_height() const { return ::screen_h(); }
};

/* ---- the tables, by index and by id, and whole */
inline UnitRef unit(int i)
{
    return UnitRef(i);
}
inline ColonyRef colony(int i)
{
    return ColonyRef(i);
}
inline SettlementRef settlement(int i)
{
    return SettlementRef(i);
}
inline TribeRef tribe(int i)
{
    return TribeRef(i);
}
inline NationRef nation(int i)
{
    return NationRef(i);
}
inline RouteRef route(int i)
{
    return RouteRef(i);
}
/* the entry with that id now; an invalid handle (-1) when it is gone */
inline UnitRef unit_by_id(uint32_t id)
{
    return UnitRef(entity_index(SIDE_UNITS, id));
}
inline ColonyRef colony_by_id(uint32_t id)
{
    return ColonyRef(entity_index(SIDE_COLONIES, id));
}
inline SettlementRef settlement_by_id(uint32_t id)
{
    return SettlementRef(entity_index(SIDE_SETTLEMENTS, id));
}
inline Range<UnitRef> units()
{
    return Range<UnitRef>{g_game.unit_count};
}
inline Range<ColonyRef> colonies()
{
    return Range<ColonyRef>{g_game.colony_count};
}
inline Range<SettlementRef> settlements()
{
    return Range<SettlementRef>{g_game.settlement_count};
}
inline Range<TribeRef> tribes()
{
    return Range<TribeRef>{8};
}
inline Range<NationRef> nations()
{
    return Range<NationRef>{NATION_EUROPEAN_COUNT};
}
inline Range<RouteRef> routes()
{
    return Range<RouteRef>{g_game.trade_route_count};
}
inline GameView game()
{
    return GameView{};
}
inline Display display()
{
    return Display{};
}

/* ---- the handles' relations, each needing the other kinds whole */

inline OwnerRef UnitRef::owner() const
{
    return OwnerRef(unit_nation(i));
}
inline bool UnitRef::seen_by(NationRef nation) const
{
    return (g_units[i].flags & UNIT_SEEN_BY(nation.i)) != 0;
}
inline ColonyRef UnitRef::home_colony() const
{
    return ColonyRef(owner().is_european() ? (int)unit_home(i) : -1);
}
inline SettlementRef UnitRef::home_village() const
{
    return SettlementRef(owner().is_european() ? -1 : (int)unit_home(i));
}
inline RouteRef UnitRef::route() const
{
    return RouteRef(::get_unit_route(i));
}
inline NationRef ColonyRef::nation() const
{
    return NationRef(g_colonies[i].nation);
}
inline TribeRef SettlementRef::tribe() const
{
    return TribeRef(g_settlements[i].owner - NATION_EUROPEAN_COUNT);
}
inline NationRef SettlementRef::mission_nation() const
{
    return NationRef(g_settlements[i].mission < 0 ? -1 : g_settlements[i].mission & MISSION_NATION_MASK);
}
inline int SettlementRef::anger(NationRef n) const
{
    return g_settlements[i].anger[n.i];
}
inline OwnerRef TribeRef::owner() const
{
    return OwnerRef(*this);
}
inline int TribeRef::anger(NationRef n) const
{
    return g_tribes[i].anger[n.i];
}
inline int TribeRef::mood(NationRef n) const
{
    return g_tribes[i].mood[n.i];
}
inline int NationRef::relation(OwnerRef other) const
{
    return ::get_treaty(i, other.i);
}
inline ColonyRef RouteRef::stop_colony(int k) const
{
    return ColonyRef(g_routes[i].stops[k].colony);
}

/* ---- a square of the map */
struct Square {
    int16_t x, y;
    Square(int sx, int sy) : x((int16_t)sx), y((int16_t)sy) {}
    /* inside the map's border (on_map) */
    bool on_map() const { return ::on_map(x, y) != 0; }
    /* its terrain (TERRAIN_*: ocean off the map) */
    int terrain() const { return ::terrain_at(x, y); }
    /* ocean or a sea lane, as the game reads its map byte (terrain_is_ocean); off the map too */
    bool is_ocean() const { return !on_map() || ::terrain_is_ocean(x, y) != 0; }
    /* a road, or a colony or village, which is one (road_at) */
    bool road() const { return on_map() && road_at(x, y) != 0; }
    /* nation n has explored it */
    bool explored_by(NationRef n) const { return on_map() && (::site_get(x, y) & MAP3_NATION_BIT(n.i)) != 0; }
    /* the colony on it, the village on it, the unit on top of its stack: invalid (-1) for none */
    ColonyRef colony() const
    {
        if (on_map() && ::is_colony(x, y) >= 0)
            for (ColonyRef c : colonies())
                if (c.x() == x && c.y() == y)
                    return c;
        return ColonyRef(-1);
    }
    SettlementRef settlement() const { return SettlementRef(on_map() ? ::find_village(x, y) : -1); }
    UnitRef top_unit() const { return UnitRef(::top_unit(unit_first_at(x, y))); }
};
inline Square square(int x, int y)
{
    return Square(x, y);
}

} // namespace oc

/* A side table whose rows are Row, one per unit, colony or settlement (SIDE_UNITS,
 * SIDE_COLONIES, SIDE_SETTLEMENTS), saved in the game as a STAT chunk named NAME (8 characters
 * at most) at its version; flags SIDE_CHANGES_GAME when the rows change how the game plays
 * (side_tables.h). Row is plain bytes, zeroed for a new entry; its `static void made(Row &, int)`,
 * when it has one, fills a new entry's row. Written once, at the top level of the feature's file;
 * handle.side<Row>() is the row at that handle's index, kept there by the game's hooks. */
#define OC_SIDE_TABLE(Row, NAME, version, kind, flags)                                                       \
    static_assert(std::is_trivially_copyable<Row>::value, "a side table's row is plain bytes");              \
    static SideTable oc_side_table_##Row(NAME, version, flags, kind, sizeof(Row), 0, oc::SideMade<Row>::fn); \
    template <> SideTable &oc::Side<Row>::table()                                                            \
    {                                                                                                        \
        return oc_side_table_##Row;                                                                          \
    }

/* the game's names for Microsoft C's macros (port.h): a feature's max and min are std's */
#undef max
#undef min
#endif

/* tables.h -- what the port keeps beside the original's tables (docs/limits-plan.md): each
 * unit's native fields, and the OpenCol part of a saved game that holds them. */
#ifndef PORT_TABLES_H
#define PORT_TABLES_H
#include <stddef.h>
#include <stdint.h>
#include "msc.h"

/* A unit's fields the 1994 record has no room for: a side table's row (side_tables.h, "UNITEXT"),
 * beside the unit at the same index, moving with it as every side table's rows do (a new unit's
 * zeroed, a deleted unit's rows above shifted down). Its rows are this array, so that the game
 * reaches them as one; a saved game keeps them as a record of their own (the .SVX's UEXT chunk),
 * as before they were a side table, and a game loaded without it has them zeroed. Every field is
 * 0 for the original's game. */
struct UnitExt {
    uint8_t route_hi; /* the route's bits past the 4 the unit's spec holds (get_unit_route) */
    uint8_t home_hi;  /* the high byte of its home (unit_home) */
};
extern UnitExt g_unit_ext[];

/* a unit's home, the colony or the village it belongs to (-1: none): the record's signed byte,
 * which names the original's 48 colonies and 84 villages, widened (Wide, dgroup.h) */
static inline Wide<int8_t> unit_home(long u)
{
    uint8_t in = (unsigned long)u < UNITS_MAX;
    /* a unit past the table's room (never: create_unit stops below it) writes the sink, so that no
     * compiler sees a write past the rows; unit -1 is the original's, the terrain rows' bytes */
    int8_t &lo = u < UNITS_MAX ? g_units[u].home : *(int8_t *)&g_wide_sink;
    return Wide<int8_t>{lo, in ? &g_unit_ext[u].home_hi : &g_wide_sink, in};
}

/* A map coordinate the original kept in a signed byte (a computer's plan, g_plans, g_strategies):
 * it read it signed, so the off-map markers (Europe, the voyages: UNIT_OFF_MAP_X and up) are
 * negative there; a square past 127, which only a bigger map has, reads unsigned
 * (docs/map-size-plan.md). The same as the original's for every square of its maps. */
static inline int16_t map_coord(int8_t v)
{
    if (v >= 0 || (uint8_t)v >= UNIT_OFF_MAP_X)
        return v; /* the original's reading */
    classic_check("a plan's coordinate past 127");
    return (uint8_t)v;
}

extern uint8_t g_villages_burned_hi[NATIONS_CLASSIC];
/* the villages a European nation burned, a byte in its record (counted to 84 in the original's
 * game), widened (Wide, dgroup.h) */
static inline Wide<uint8_t> villages_burned(Nation *n)
{
    long i = n - &g_nations[0];
    uint8_t in = (unsigned long)i < NATIONS_CLASSIC;
    return Wide<uint8_t>{n->villages_burned, in ? &g_villages_burned_hi[i] : &g_wide_sink, in};
}

extern "C" {
/* Which unit stands first, the lowest index, on a square (top_unit_in_square's question, which
 * the original answered by a scan of every unit: at a raised limit's thousands of units, most of
 * a turn). An index keyed by the square's x and y bytes, Europe's and the voyages' markers too,
 * kept as units move (unit_set_xy, where the game writes a unit's x and y) and built again after
 * a deletion's shift, a load or a test's own writes (units_moved). OPENCOL_INDEX_CHECK
 * compares every answer with the original's scan. -1 when no unit is there. */
int16_t unit_first_at(int16_t x, int16_t y);
/* a unit's x and y written, as the original wrote them, and the index told */
void unit_set_xy(int16_t u, uint8_t x, uint8_t y);
/* the units' places changed by other means (a deletion's shift, a load, a test): built again */
void units_moved(void);
/* The game's state in the port's own memory, hashed (64-bit FNV-1a): the units past the
 * original's 301 and the native tables' rows past the original's entries (their first entries
 * are their projection's, in the memory the tests compare), the units' native fields, the native counts' high bytes, a bigger map's
 * blocks and its planes. The memory the tests compare holds the rest: tests/golden/raised.py
 * hashes both. */
uint64_t port_native_state(void);
/* the same memory kept and given back (a pure draw's, draw_check.h): port_native_size bytes, laid
 * out as the hash reads them; port_native_give_back is nonzero when the units past the original's
 * table changed (the square index is then built again, units_moved) */
size_t port_native_size(void);
void port_native_keep(uint8_t *kept);
int port_native_give_back(const uint8_t *kept);
/* the tables a side table follows (side_tables.h); SIDE_GAME: its own fixed rows */
enum SideKind { SIDE_UNITS, SIDE_COLONIES, SIDE_SETTLEMENTS, SIDE_GAME, SIDE_KINDS };
/* OpenCol's side tables (side_tables.h) follow the original's tables: a row made at index i (its
 * table's end), a row deleted (the rows after it shift down; count_before: the table's count
 * before), every table cleared and given its defaults for a new game. kind: SideKind. */
void side_tables_created(int16_t kind, int16_t i);
void side_tables_deleted(int16_t kind, int16_t i, int16_t count_before);
void side_tables_new_game(void);
/* OPENCOL_TABLE_CHECK: every side table's length is its table's count (at the checkpoints) */
void side_tables_check(void);

/* The OpenCol part of the saved game's stream: after the original's records, "OPENCOL\0", its
 * version and its records (type, length, bytes). It is written when the game holds something
 * the original's records cannot: every game today, since the side tables (the ids, the random
 * streams) are always registered, so only a build without them writes the original's file
 * alone. It goes only into the stream an .SVX is cut from (svx.h): each record becomes a chunk
 * of its own there. Nonzero when written, or when there was nothing to write. */
int16_t opencol_part_write(MSC_FILE *fp);
/* every field reset, then the part read when the stream has one and comes from an .SVX (parse:
 * svx_streaming); a .SAV holds only the original's records */
void opencol_part_read(MSC_FILE *fp, int parse);
}
#endif

/* tables.cpp -- the moved tables' rows (NativeTable, docs/memory-plan.md), the units' native fields,
 * the native counts' values and a bigger map's blocks (docs/limits-plan.md). Past the original's
 * lengths zero until a rule raises a limit and the game writes them. */
#define MSC_IMPL
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <vector>
#include "port.h"
#include "debug_env.h"
#include "crash.h"
#include "map_layers.h"
#include "side_tables.h"
#include "village_notes.h"
#include "units/units.h" /* passengers_loading, passengers_loaded */

/* the terrain rows and the units, all of them, in one block as in the data segment: the units a
 * native table (NativeTable, dgroup.h), the original's 301 and the 29 terrain rows projected there
 * (projection.h) */
TerrainAndUnits g_terrain_and_units;

/* the units' native fields: a side table's rows (side_tables.h), kept here so that unit_home and
 * get_unit_route reach them as an array; saved as their own record (UEXT), not a STAT chunk */
UnitExt g_unit_ext[UNITS_MAX];
static SideTable s_unit_ext("UNITEXT", 1, SIDE_OWN_RECORD, SIDE_UNITS, sizeof(UnitExt), 0, nullptr, nullptr,
                            0, g_unit_ext);
uint8_t g_wide_sink;
/* a bigger map's blocks (BlockGrid, dgroup.h) */
uint8_t g_coarse_grid_land_native[BLOCKS_NATIVE], g_coarse_grid_sea_native[BLOCKS_NATIVE],
    g_grid_depth_native[BLOCKS_NATIVE];
int8_t g_sketch_native[BLOCKS_NATIVE];
uint8_t g_block_queue_x[BLOCK_QUEUE_NATIVE], g_block_queue_y[BLOCK_QUEUE_NATIVE];
/* the counts the original kept in bytes, native (Count, dgroup.h): their values, the truth; the
 * data segment holds their low bytes, written with every write of a value (projection.h) */
#define COUNT_VALUES(name, Lo, n) int16_t name##_native[n];
PROJECTED_COUNTS(COUNT_VALUES)
#undef COUNT_VALUES
/* the high byte of a nation's villages burned (villages_burned, tables.h); 0 in the original's game */
uint8_t g_villages_burned_hi[NATIONS_CLASSIC];
/* the counts whose bytes the original's saved game holds, and so the OpenCol part holds their high
 * bytes (record 2, the .SVX's WIDE chunk): each by a number that stays its own, as before the counts
 * were native; a count's high byte is its value's (CountArray::hi) */
template <class A> static uint8_t hi_of(long i)
{
    return A{}.hi(i);
}
template <class A> static void set_hi_of(long i, uint8_t h)
{
    A{}.set_hi(i, h);
}
static uint8_t burned_hi(long i)
{
    return g_villages_burned_hi[i];
}
static void set_burned_hi(long i, uint8_t h)
{
    g_villages_burned_hi[i] = h;
}
#define SAVED_HI(id, name) {id, decltype(name)::LEN, hi_of<decltype(name)>, set_hi_of<decltype(name)>}
static const struct {
    uint16_t id;
    uint16_t size;
    uint8_t (*hi)(long i);
    void (*set_hi)(long i, uint8_t h);
} s_saved_hi[] = {
    SAVED_HI(1, g_nation_unit_count),
    SAVED_HI(2, g_nation_armed_ships),
    SAVED_HI(3, g_region_unit_count),
    SAVED_HI(4, g_nation_free_colonists),
    SAVED_HI(5, g_unit_tally),
    SAVED_HI(6, g_nation_colony_count),
    SAVED_HI(7, g_region_colony_count),
    SAVED_HI(8, g_region_settlements),
    SAVED_HI(9, g_tribe_settlement_count),
    SAVED_HI(10, g_nation_ship_count),
    {11, 4, burned_hi, set_burned_hi},
};
#undef SAVED_HI
/* the tribes and the colonies, all of them, in one block as in the data segment: native tables,
 * the original's 8 tribes and 48 colonies projected there; the near pointer to the current colony
 * keeps the 1994 offset for those and F000h + n past them (NearRecRef, dgroup.h) */
TribesAndColonies g_tribes_and_colonies;
/* the game record, the nations' texts, the order letters and the settlements, all of them, in one
 * block as in the data segment: the settlements a native table (NativeTable, dgroup.h), each part
 * projected into the data segment (projection.h) */
GameAndSettlements g_game_and_settlements;
/* the trade routes, all of them: a native table, the original's 12 projected into the far data
 * segment; the far pointers to the current route and stop reach a route past them by their own
 * tag (FarRecRef, dgroup.h) */
RouteRec g_route_rows[ROUTES_MAX];
/* the nations: native, projected to their place in the data segment (dgroup.h); the near pointer
 * to the current nation keeps its row's 1994 offset */
Nation g_nation_rows[NATIONS_CLASSIC];

/* the square index (tables.h): per square, the units on it, ascending; each unit's square */
static std::vector<int16_t> s_at[256 * 256];
static uint16_t s_key[UNITS_MAX];
static std::vector<uint16_t> s_used; /* the squares holding a list, to clear */
static int16_t s_indexed = -1;       /* the units the index holds; -1: to build */
static const bool s_index_check = debug_env_on(ENV_OPENCOL_INDEX_CHECK);

static unsigned square_key(uint8_t x, uint8_t y)
{
    return (unsigned)y << 8 | x;
}

static void index_add(int16_t u, unsigned k)
{
    std::vector<int16_t> &v = s_at[k];
    if (v.empty())
        s_used.push_back((uint16_t)k);
    v.insert(std::lower_bound(v.begin(), v.end(), u), u);
    s_key[u] = (uint16_t)k;
}

static void index_build(void)
{
    for (uint16_t k : s_used)
        s_at[k].clear();
    s_used.clear();
    for (int16_t i = 0; i < g_game.unit_count; i++)
        index_add(i, square_key(g_units[i].x, g_units[i].y));
    s_indexed = g_game.unit_count;
}

extern "C" void units_moved(void)
{
    s_indexed = -1;
}

extern "C" void unit_set_xy(int16_t u, uint8_t x, uint8_t y)
{
    g_units[u].x = x; /* the original's two writes */
    g_units[u].y = y;
    if (s_indexed >= 0 && u == s_indexed
        && g_game.unit_count == s_indexed + 1) { /* a new unit's first place */
        index_add(u, square_key(x, y));
        s_indexed++;
        return;
    }
    if (s_indexed < 0 || u >= s_indexed || s_indexed != g_game.unit_count) {
        s_indexed = -1; /* a unit the index does not hold yet (a new one): built again */
        return;
    }
    std::vector<int16_t> &from = s_at[s_key[u]];
    auto at = std::lower_bound(from.begin(), from.end(), u);
    if (at == from.end() || *at != u) { /* not where the index has it: memory came in by its bytes */
        s_indexed = -1;
        return;
    }
    from.erase(at);
    index_add(u, square_key(x, y));
}

extern "C" int16_t unit_first_at(int16_t x, int16_t y)
{
    if (s_indexed != g_game.unit_count)
        index_build();
    const std::vector<int16_t> &v = s_at[square_key((uint8_t)x, (uint8_t)y)];
    int16_t u = v.empty() ? (int16_t)-1 : v.front();
    if (s_index_check) { /* the original's scan */
        int16_t w = -1;
        for (int16_t i = 0; w < 0 && g_game.unit_count > i; i++)
            if (g_units[i].x == (uint8_t)x && g_units[i].y == (uint8_t)y)
                w = i;
        if (w != u) {
            port_fatal("index check: the first unit at %d, %d is %d, the index says %d (a unit moved "
                       "without unit_set_xy)",
                       x, y, w, u);
        }
    }
    return u;
}

/* ---------------------------------------------------------------- the OpenCol part of a save */

static const char MAGIC[8] = {'O', 'P', 'E', 'N', 'C', 'O', 'L', 0};
enum {
    PART_VERSION = 1,
    RECORD_UNITS_EXT = 1,
    RECORD_COUNTS_HI = 2,
    RECORD_RESOURCES = 3,
    RECORD_RUMOURS = 4,
    RECORD_SIDE_TABLE = 5,   /* one per side table (side_tables.h): an .SVX's STAT chunk */
    RECORD_RULES = 6,        /* the game's rule options (rules.h): an .SVX's RULE chunk */
    RECORD_VILLAGE_NOTES = 7 /* what each nation was told at the villages (village_notes.h): VNOT */
};

static bool units_ext_used(void)
{
    for (int16_t i = 0; i < g_game.unit_count; i++)
        if (memcmp(&g_unit_ext[i], &(const UnitExt &)UnitExt(), sizeof(UnitExt)) != 0)
            return true;
    return false;
}

static bool hi_used(uint8_t (*hi)(long), uint16_t size)
{
    for (uint16_t i = 0; i < size; i++)
        if (hi(i))
            return true;
    return false;
}

/* the saved counts with a high byte set: their number, and the bytes of their entries */
static uint16_t counts_hi_used(uint32_t *len)
{
    uint16_t n = 0;
    *len = 2;
    for (const auto &c : s_saved_hi)
        if (hi_used(c.hi, c.size)) {
            n++;
            *len += 4 + c.size;
        }
    return n;
}

static bool record(MSC_FILE *fp, uint16_t type, uint32_t len)
{
    return msc_fwrite(&type, 2, 1, fp) == 1 && msc_fwrite(&len, 4, 1, fp) == 1;
}

/* a side table this save writes: not one saved as a record of its own (the units' fields), nor one
 * the game has no use for (SideTable.kept) */
static bool saved(const SideTable *t)
{
    return !(t->flags & SIDE_OWN_RECORD) && (!t->kept || t->kept());
}

extern "C" int16_t opencol_part_write(MSC_FILE *fp)
{
    uint32_t hi_len, plane_len[LAYERS];
    bool ext = units_ext_used(), hi = counts_hi_used(&hi_len) != 0;
    const uint8_t *plane[LAYERS]; /* records 3 and 4: the map's own resources and rumours (map_layers.h) */
    int planes = 0;
    for (int l = 0; l < LAYERS; l++)
        planes += (plane[l] = map_layer_plane(l, &plane_len[l])) != nullptr;
    int registered, tables = 0;
    SideTable **table = side_tables(&registered);
    for (int t = 0; t < registered; t++)
        tables += saved(table[t]);
    uint8_t rules[4096];
    uint32_t rules_len = rules_record(rules, sizeof rules); /* 0: the original's rules, no record */
    uint32_t notes = village_notes_size(); /* record 7: what each nation was told at the villages */
    if (!ext && !hi && !planes && !tables && !rules_len && !notes)
        return 1; /* the original's game: the original's file */
    if (ext || hi)
        classic_check("a raised limit's records in the OpenCol part of a saved game");
    uint16_t head[2] = {PART_VERSION,
                        (uint16_t)(ext + hi + planes + tables + (rules_len != 0) + (notes != 0))};
    if (msc_fwrite(MAGIC, 8, 1, fp) != 1 || msc_fwrite(head, 2, 2, fp) != 2)
        return 0;
    if (ext) {
        uint16_t count = (uint16_t)g_game.unit_count, size = sizeof(UnitExt);
        if (!record(fp, RECORD_UNITS_EXT, 4 + (uint32_t)count * size) || msc_fwrite(&count, 2, 1, fp) != 1
            || msc_fwrite(&size, 2, 1, fp) != 1
            || (count && msc_fwrite(g_unit_ext, size, count, fp) != count))
            return 0;
    }
    if (hi) { /* record 2: (number, size, high bytes) per count */
        uint16_t n = counts_hi_used(&hi_len);
        if (!record(fp, RECORD_COUNTS_HI, hi_len) || msc_fwrite(&n, 2, 1, fp) != 1)
            return 0;
        for (const auto &c : s_saved_hi) {
            if (!hi_used(c.hi, c.size))
                continue;
            uint8_t hi[256];
            for (uint16_t i = 0; i < c.size; i++)
                hi[i] = c.hi(i);
            if (msc_fwrite(&c.id, 2, 1, fp) != 1 || msc_fwrite(&c.size, 2, 1, fp) != 1
                || msc_fwrite(hi, c.size, 1, fp) != 1)
                return 0;
        }
    }
    for (int l = 0; l < LAYERS; l++)
        if (plane[l]
            && (!record(fp, l == LAYER_RESOURCES ? RECORD_RESOURCES : RECORD_RUMOURS, plane_len[l])
                || msc_fwrite(plane[l], 1, (uint16_t)plane_len[l], fp) != plane_len[l]))
            return 0;
    for (int t = 0; t < registered; t++) /* each side table: OpenCol's own rows and state */
        if (saved(table[t])
            && (!record(fp, RECORD_SIDE_TABLE, side_table_record_size(table[t]))
                || !side_table_write(fp, table[t])))
            return 0;
    if (rules_len
        && (!record(fp, RECORD_RULES, rules_len)
            || msc_fwrite(rules, 1, (uint16_t)rules_len, fp) != rules_len))
        return 0;
    if (notes) {
        std::vector<uint8_t> bytes(notes);
        village_notes_put(bytes.data());
        if (!record(fp, RECORD_VILLAGE_NOTES, notes)
            || msc_fwrite(bytes.data(), 1, (uint16_t)notes, fp) != notes)
            return 0;
    }
    return 1;
}

extern "C" void opencol_part_read(MSC_FILE *fp, int parse)
{
    struct Tables { /* the side tables the save does not give get their defaults, however it ends; the
                     * rules the original's, unless the save has its own */
        Tables()
        {
            side_tables_loading();
            rules_loading();
            passengers_loading();
        }
        ~Tables()
        {
            side_tables_loaded();
            rules_loaded();
            passengers_loaded(); /* (after both: it reads the ids and the rules) */
        }
    } tables;
    for (const auto &c : s_saved_hi) /* the values' low bytes kept: the original's records' */
        for (uint16_t i = 0; i < c.size; i++)
            c.set_hi(i, 0);
    map_layers_clear(); /* a saved game's own, below, or none */
    village_notes_clear();
    if (!parse)
        return;
    char magic[8];
    uint16_t head[2];
    if (msc_fread(magic, 8, 1, fp) != 1 || memcmp(magic, MAGIC, 8) != 0 || msc_fread(head, 2, 2, fp) != 2)
        return; /* an original's save */
    for (uint16_t r = 0; r < head[1]; r++) {
        uint16_t type;
        uint32_t len;
        if (msc_fread(&type, 2, 1, fp) != 1 || msc_fread(&len, 4, 1, fp) != 1)
            return;
        if (type == RECORD_UNITS_EXT) {
            uint16_t count, size;
            if (msc_fread(&count, 2, 1, fp) != 1 || msc_fread(&size, 2, 1, fp) != 1)
                return;
            memset(g_unit_ext, 0, sizeof g_unit_ext);
            for (uint16_t i = 0; i < count; i++) { /* a field this build does not know is skipped */
                uint8_t row[64] = {0};
                if (size > sizeof row || msc_fread(row, size, 1, fp) != 1)
                    return;
                if (i < UNITS_MAX)
                    memcpy(&g_unit_ext[i], row, size < sizeof(UnitExt) ? size : sizeof(UnitExt));
            }
            side_table_given(&s_unit_ext, (int16_t)(count < UNITS_MAX ? count : (uint16_t)UNITS_MAX));
        } else if (type == RECORD_COUNTS_HI) {
            uint16_t n;
            if (msc_fread(&n, 2, 1, fp) != 1)
                return;
            for (uint16_t k = 0; k < n; k++) {
                uint16_t id, size;
                if (msc_fread(&id, 2, 1, fp) != 1 || msc_fread(&size, 2, 1, fp) != 1)
                    return;
                void (*to)(long, uint8_t) = nullptr;
                for (const auto &c : s_saved_hi)
                    if (c.id == id && c.size == size)
                        to = c.set_hi;
                for (uint16_t b = 0; b < size; b++) { /* a count this build does not know: skipped */
                    uint8_t v;
                    if (msc_fread(&v, 1, 1, fp) != 1)
                        return;
                    if (to)
                        to(b, v);
                }
            }
        } else if (type == RECORD_SIDE_TABLE) {
            if (!side_table_read(fp, len))
                return;
        } else if (type == RECORD_RULES && len <= 0xffff) {
            std::vector<uint8_t> rules(len);
            if (len && msc_fread(rules.data(), 1, (uint16_t)len, fp) != len)
                return;
            rules_load_record(rules.data(), len);
        } else if ((type == RECORD_RESOURCES || type == RECORD_RUMOURS) && len <= 0xffff) {
            std::vector<uint8_t> plane(len);
            if (len && msc_fread(plane.data(), 1, (uint16_t)len, fp) != len)
                return;
            map_layer_set_plane(type == RECORD_RESOURCES ? LAYER_RESOURCES : LAYER_RUMOURS, plane.data(),
                                len);
        } else if (type == RECORD_VILLAGE_NOTES && len <= 0xffff) {
            std::vector<uint8_t> bytes(len);
            if (len && msc_fread(bytes.data(), 1, (uint16_t)len, fp) != len)
                return;
            village_notes_load(bytes.data(), len);
        } else { /* a record this build does not know: skipped */
            for (uint32_t k = 0; k < len; k++) {
                char c;
                if (msc_fread(&c, 1, 1, fp) != 1)
                    return;
            }
        }
    }
}

/* ---------------------------------------------------------------- the native state, hashed */

static uint64_t fnv(uint64_t h, const void *p, size_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    for (size_t i = 0; i < n; i++)
        h = (h ^ b[i]) * 1099511628211ULL;
    return h;
}
/* the units past the original's 301: the bytes the split table kept apart (g_units_more) */
typedef Unit UnitsPast[UNITS_MAX - UNITS_CLASSIC];
static UnitsPast &units_past()
{
    return *(UnitsPast *)(unit_rows() + UNITS_CLASSIC);
}
/* the settlements past the original's 84: the bytes the split table kept apart, hashed where they
 * were (the native tables' original entries are projection.cpp's to keep, and the 1 MB's) */
static Settlement (&settlements_past()) [SETTLEMENTS_MAX - SETTLEMENTS_CLASSIC] {
    return *(Settlement(*)[SETTLEMENTS_MAX - SETTLEMENTS_CLASSIC])(settlement_rows() + SETTLEMENTS_CLASSIC);
}
/* the routes past the original's 12: the bytes the split table kept apart (g_routes_more) */
static RouteRec (&routes_past()) [ROUTES_MAX - ROUTES_CLASSIC] {
    return *(RouteRec(*)[ROUTES_MAX - ROUTES_CLASSIC])(g_route_rows + ROUTES_CLASSIC);
}
/* the colonies past the original's 48: the bytes the split table kept apart (g_colonies_more) */
static Colony (&colonies_past()) [COLONIES_MAX - COLONIES_CLASSIC] {
    return *(Colony(*)[COLONIES_MAX - COLONIES_CLASSIC])(colony_rows() + COLONIES_CLASSIC);
}
/* the port's own memory that holds the game's state: hashed (port_native_state), kept and given
 * back (port_native_keep, a pure draw's, draw_check.h) */
// clang-format off
#define NATIVE_STATE_ROWS(X)                                                                          \
    X(units_past()) X(routes_past()) X(colonies_past()) X(settlements_past()) X(g_unit_ext)         \
    X(g_coarse_grid_land_native) X(g_coarse_grid_sea_native) X(g_grid_depth_native)                   \
    X(g_sketch_native)
#define NATIVE_STATE(X) NATIVE_STATE_ROWS(X) X(g_villages_burned_hi)
// clang-format on

/* the native counts (their values are projection.cpp's to keep, as the moved tables' original
 * entries are), hashed by their high bytes: the arrays of high bytes beside the counts' bytes
 * before step 6, in their order, so that the raised games' hashes (tests/golden/raised.py) hold */
static const struct {
    int16_t *values;
    uint16_t n;
    bool is_signed;
} s_counts_hashed[] = {
#define COUNT_HASHED(name, Lo, n) {name##_native, n, (Lo) - 1 < 0},
    PROJECTED_COUNTS(COUNT_HASHED)
#undef COUNT_HASHED
};

extern "C" uint64_t port_native_state(void)
{
    uint64_t h = 1469598103934665603ULL;
#define FNV(x) h = fnv(h, &(x), sizeof(x));
    NATIVE_STATE_ROWS(FNV)
    for (const auto &c : s_counts_hashed) {
        if (c.values == g_x_hi_native) /* the villages burned came here, before the generator's bounds */
            FNV(g_villages_burned_hi)
        for (uint16_t i = 0; i < c.n; i++) {
            uint8_t hi = c.is_signed ? count_hi<int8_t>(c.values[i]) : count_hi<uint8_t>(c.values[i]);
            h = fnv(h, &hi, 1);
        }
    }
#undef FNV
    return mem_native_hash(h); /* the native regions' bytes: a bigger map's planes */
}

extern "C" size_t port_native_size(void)
{
    size_t n = 0;
#define SIZE(x) n += sizeof(x);
    NATIVE_STATE(SIZE)
#undef SIZE
    return n + mem_native_size();
}

extern "C" void port_native_keep(uint8_t *kept)
{
#define KEEP(x)                                                                                              \
    memcpy(kept, &(x), sizeof(x));                                                                           \
    kept += sizeof(x);
    NATIVE_STATE(KEEP)
#undef KEEP
    mem_native_keep(kept);
}

extern "C" int port_native_give_back(const uint8_t *kept)
{
    int units = memcmp(kept, &units_past(), sizeof units_past()) != 0;
#define GIVE(x)                                                                                              \
    memcpy(&(x), kept, sizeof(x));                                                                           \
    kept += sizeof(x);
    NATIVE_STATE(GIVE)
#undef GIVE
    mem_native_give_back(kept);
    return units;
}
#undef NATIVE_STATE
#undef NATIVE_STATE_ROWS

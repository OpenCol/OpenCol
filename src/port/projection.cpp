/* projection.cpp -- the tables moved out of the original's memory and their projection into it
 * (projection.h, docs/memory-plan.md). */
#define MSC_IMPL
#include <string.h>
#include <vector>
#include "port.h"
#include "projection.h"
#include "debug_env.h"
#include "crash.h"
#include "dos.h"

extern "C" {
uint32_t g_projected_lo, g_projected_span;
uint32_t g_planes_lo, g_planes_span;
}
PlaneView g_plane_views[4];

namespace {
/* a moved table: its rows (the truth), the size of the original's entries, and the place of their
 * projection in the 1 MB */
struct Projection {
    const char *name;
    uint8_t *rows;
    uint32_t bytes; /* the original's entries: their count times the row's size */
    uint16_t row;
    uint8_t *(*place)();          /* the projection's first byte in g_mem, for the data segment set now */
    uint32_t lin;                 /* the same, as a linear address (projection_rebase) */
    std::vector<uint8_t> written; /* what the 1 MB held there after the last sync point */
    /* told when the rows change by other means than the game's (the units: their square index) */
    void (*changed)();
};

uint8_t *settlements_place()
{
    return (uint8_t *)settlements_projection();
}

uint8_t *routes_place()
{
    return (uint8_t *)routes_projection();
}

uint8_t *colonies_place()
{
    return (uint8_t *)colonies_projection();
}

uint8_t *tribes_place()
{
    return (uint8_t *)tribes_projection();
}

uint8_t *units_place()
{
    return (uint8_t *)units_projection();
}

uint8_t *terrain_place()
{
    return (uint8_t *)terrain_projection();
}

uint8_t *game_place()
{
    return (uint8_t *)game_projection();
}

uint8_t *nation_text_place()
{
    return (uint8_t *)nation_text_projection();
}

uint8_t *nations_place()
{
    return (uint8_t *)nations_projection();
}

uint8_t *order_letters_place()
{
    return (uint8_t *)order_letter_projection();
}

Projection s_tables[] = {
    {"settlements", (uint8_t *)g_game_and_settlements.settlements, SETTLEMENTS_CLASSIC * sizeof(Settlement),
     sizeof(Settlement), settlements_place, 0, std::vector<uint8_t>(SETTLEMENTS_CLASSIC * sizeof(Settlement)),
     nullptr},
    {"routes", (uint8_t *)g_route_rows, ROUTES_CLASSIC * sizeof(RouteRec), sizeof(RouteRec), routes_place, 0,
     std::vector<uint8_t>(ROUTES_CLASSIC * sizeof(RouteRec)), nullptr},
    {"colonies", (uint8_t *)g_tribes_and_colonies.colonies, COLONIES_CLASSIC * sizeof(Colony), sizeof(Colony),
     colonies_place, 0, std::vector<uint8_t>(COLONIES_CLASSIC * sizeof(Colony)), nullptr},
    {"tribes", (uint8_t *)g_tribes_and_colonies.tribes, TRIBES_CLASSIC * sizeof(Tribe), sizeof(Tribe),
     tribes_place, 0, std::vector<uint8_t>(TRIBES_CLASSIC * sizeof(Tribe)), nullptr},
    {"units", (uint8_t *)g_terrain_and_units.units, UNITS_CLASSIC * sizeof(Unit), sizeof(Unit), units_place,
     0, std::vector<uint8_t>(UNITS_CLASSIC * sizeof(Unit)), units_moved},
    {"terrain rows", (uint8_t *)g_terrain_and_units.terrain, TERRAIN_ROWS * sizeof(TerrainRec),
     sizeof(TerrainRec), terrain_place, 0, std::vector<uint8_t>(TERRAIN_ROWS * sizeof(TerrainRec)), nullptr},
    /* the fixed records (step 7), last: the address map looks them up least often */
    {"game record", (uint8_t *)&g_game_and_settlements.game, sizeof(GameState), sizeof(GameState), game_place,
     0, std::vector<uint8_t>(sizeof(GameState)), nullptr},
    {"nation texts", (uint8_t *)g_game_and_settlements.texts, NATIONS_CLASSIC * sizeof(NationText),
     sizeof(NationText), nation_text_place, 0, std::vector<uint8_t>(NATIONS_CLASSIC * sizeof(NationText)),
     nullptr},
    {"nations", (uint8_t *)g_nation_rows, NATIONS_CLASSIC * sizeof(Nation), sizeof(Nation), nations_place, 0,
     std::vector<uint8_t>(NATIONS_CLASSIC * sizeof(Nation)), nullptr},
    {"order letters", (uint8_t *)g_game_and_settlements.order_letter, ORDER_LETTERS, ORDER_LETTERS,
     order_letters_place, 0, std::vector<uint8_t>(ORDER_LETTERS), nullptr},
};

/* a count the original kept in a byte (Count, dgroup.h): its values (the truth) and their byte
 * projection, each value's low 8 bits at the original's place in the data segment, written with
 * every write of the value */
struct CountProjection {
    const char *name;
    int16_t *values;
    uint16_t n;
    bool is_signed;      /* the original read the byte signed */
    uint8_t *(*place)(); /* the projection's first byte in g_mem, for the data segment set now */
    uint32_t lin;        /* the same, as a linear address (projection_rebase) */
    uint8_t hi(int i) const { return is_signed ? count_hi<int8_t>(values[i]) : count_hi<uint8_t>(values[i]); }
    /* the original's byte b come into the projection by bytes: the value's low 8 bits, its high byte
     * kept (as the high byte beside the byte was before step 6) */
    void take(int i, uint8_t b)
    {
        values[i] = is_signed ? count_join<int8_t>(b, hi(i)) : count_join<uint8_t>(b, hi(i));
    }
    /* the first entry whose projection is not its value's low byte, or n */
    int first_written(void) const
    {
        const uint8_t *now = place();
        int i = 0;
        while (i < n && now[i] == (uint8_t)values[i])
            i++;
        return i;
    }
};

#define COUNT(name, Lo, n)                                                                                   \
    {#name, name##_native, n, (Lo) - 1 < 0, []() { return (uint8_t *)name##_projected(); }, 0},
CountProjection s_counts[] = {PROJECTED_COUNTS(COUNT)};
#undef COUNT

/* the counts' bytes that are not their values' low bytes, taken into the values: written there by
 * address (a test, the original's code in tests/unit, the 1994 code past a neighbour's end, which
 * the corpus never does). Every sync point does this for the counts, writing or reading: their
 * projection is written with every write of a value, so a byte that differs is the newer. */
void counts_take(void)
{
    for (CountProjection &c : s_counts) {
        const uint8_t *now = c.place();
        for (int i = c.first_written(); i < c.n; i++)
            if (now[i] != (uint8_t)c.values[i])
                c.take(i, now[i]);
    }
}

/* the trap's poison: a byte no field of the projected records holds in the original's game at
 * every place (a square's x of E5h is off the map, an owner or a colony's nation of E5h no
 * nation, a route's count of E5h no route's: it has 4 stops at most; a unit's type of E5h no
 * type, its links E5E5h no unit; a terrain row's name E5E5h no text, its cost 229 moves; the game
 * record's counts E5E5h, more than any table holds, its nations E5h none; a nation's tax -27, a
 * text's control E5h no player's; an order letter E5h none the game shows) */
enum { POISON = 0xe5 };
const bool s_trap = debug_env_on(ENV_OPENCOL_PROJECTION_TRAP);
bool s_poisoned; /* the projections hold the poison now */

void planes_check_intact(const char *when);

void check_intact(const char *when)
{
    planes_check_intact(when);
    for (CountProjection &c : s_counts) { /* not poisoned: the 1994 code reads them by address */
        int i = c.first_written();
        if (i < c.n)
            port_fatal(
                "projection trap: the count %s's projection (DS:%04x, entry %d) was written by address %s: "
                "the original's memory is no count's truth there",
                c.name, (unsigned)(c.place() + i - g_dgroup), i, when);
    }
    for (Projection &t : s_tables) {
        const uint8_t *now = t.place();
        if (!memcmp(now, t.written.data(), t.bytes))
            continue;
        uint32_t b = 0;
        while (now[b] == t.written[b])
            b++;
        uint32_t at = mem_far_of(t.place() + b); /* the 1994 address: DS's, or the far data segment's */
        size_t len = strlen(t.name);
        port_fatal("projection trap: the %s%s projection (%04x:%04x, entry %u, byte %u) was written by "
                   "address %s: the original's memory is no table's truth there",
                   t.name, t.name[len - 1] == 's' ? "'" : "'s", (unsigned)(at >> 16), (unsigned)(at & 0xffff),
                   (unsigned)(b / t.row), (unsigned)(b % t.row), when);
    }
}

/* The map's planes (step 8): the four DOS blocks of a map the original's memory holds, the
 * projection of four native planes. Each native plane is a region of 64 KB (mem_region_projected),
 * so that seg_byte reaches it by its tag (mem_planes_redirect) and a far pointer's offset, which
 * wraps inside 64 KB, stays inside it; the rows past the plane's bytes are never the truth of
 * anything (the address map sends an offset past them to the 1 MB). */
enum { PLANE_ROOM = 0x10000 };
uint8_t s_plane_rows[4][PLANE_ROOM];
struct PlaneProjection {
    bool active;
    uint16_t seg[4];                 /* each block's segment: the plane's far pointer is seg:0 */
    uint32_t lin[4];                 /* the same, linear */
    uint32_t bytes;                  /* each plane's bytes (g_map_bytes when the projection began) */
    int region[4];                   /* the native planes' regions */
    std::vector<uint8_t> written[4]; /* what the 1 MB held there after the last sync point */
    bool poisoned;
} s_planes;

/* the planes as g_plane0..3 and g_map_bytes describe them: true, with their segments and bytes,
 * when they are four DOS blocks the game allocated, each at its offset 0 and holding a plane, none
 * overlapping another (a bigger map's regions, the editor's planes, none yet, or the unit checks'
 * planes laid by hand: false) */
bool planes_described(uint16_t seg[4], uint32_t *bytes)
{
    uint32_t b = (uint32_t)g_map_bytes__i32;
    if (b == 0 || b > 0xfff0)
        return false;
    for (int p = 0; p < 4; p++) {
        far_ptr<uint8_t> &fp = plane_ptr(p);
        if (fp.off != 0 || dos_owned_block_bytes(fp.seg) < b)
            return false;
        seg[p] = fp.seg;
        for (int q = 0; q < p; q++) {
            uint32_t a = (uint32_t)seg[q] << 4, c = (uint32_t)seg[p] << 4;
            if (a < c + b && c < a + b)
                return false;
        }
    }
    *bytes = b;
    return true;
}

void planes_window(void)
{
    if (!s_planes.active) {
        g_planes_lo = 0;
        g_planes_span = 0;
        return;
    }
    uint32_t lo = 0xffffffffu, hi = 0;
    for (int p = 0; p < 4; p++) {
        lo = s_planes.lin[p] < lo ? s_planes.lin[p] : lo;
        hi = s_planes.lin[p] + s_planes.bytes > hi ? s_planes.lin[p] + s_planes.bytes : hi;
    }
    g_planes_lo = lo;
    g_planes_span = hi - lo;
}

void planes_poison(void)
{
    if (!s_planes.active)
        return;
    for (int p = 0; p < 4; p++) {
        memset(g_mem + s_planes.lin[p], POISON, s_planes.bytes);
        memset(s_planes.written[p].data(), POISON, s_planes.bytes);
    }
    s_planes.poisoned = true;
}

/* the projection begun on the blocks at seg: their bytes, the 1 MB's until now, read into the
 * native planes */
void planes_begin(const uint16_t seg[4], uint32_t bytes)
{
    s_planes.bytes = bytes;
    for (int p = 0; p < 4; p++) {
        s_planes.seg[p] = seg[p];
        s_planes.lin[p] = (uint32_t)seg[p] << 4;
        memcpy(s_plane_rows[p], g_mem + s_planes.lin[p], bytes);
        memset(s_plane_rows[p] + bytes, 0, PLANE_ROOM - bytes);
        s_planes.written[p].assign(g_mem + s_planes.lin[p], g_mem + s_planes.lin[p] + bytes);
        s_planes.region[p] = mem_region_projected(s_plane_rows[p], PLANE_ROOM);
    }
    s_planes.active = true;
    s_planes.poisoned = false;
    planes_window();
    planes_views_reset();
    if (s_trap && s_poisoned) /* between two sync points, as the tables' projections are */
        planes_poison();
}

/* the projection ended: the native planes written to their blocks (back = true), which are the
 * 1 MB's again, or left (back = false: the 1 MB was loaded anew, port_load) */
void planes_end(bool back)
{
    if (!s_planes.active)
        return;
    for (int p = 0; p < 4; p++) {
        if (back)
            memcpy(g_mem + s_planes.lin[p], s_plane_rows[p], s_planes.bytes);
        mem_region_drop(s_plane_rows[p]);
    }
    s_planes.active = false;
    s_planes.poisoned = false;
    planes_window();
    planes_views_reset();
}

void planes_write(void)
{
    if (!s_planes.active)
        return;
    for (int p = 0; p < 4; p++) {
        memcpy(g_mem + s_planes.lin[p], s_plane_rows[p], s_planes.bytes);
        memcpy(s_planes.written[p].data(), s_plane_rows[p], s_planes.bytes);
    }
    s_planes.poisoned = false;
}

void planes_take_changes(void)
{
    if (!s_planes.active || s_planes.poisoned) /* the poison is no one's write */
        return;
    for (int p = 0; p < 4; p++) {
        const uint8_t *now = g_mem + s_planes.lin[p];
        uint8_t *was = s_planes.written[p].data();
        if (!memcmp(now, was, s_planes.bytes))
            continue;
        for (uint32_t b = 0; b < s_planes.bytes; b++)
            if (now[b] != was[b])
                s_plane_rows[p][b] = was[b] = now[b];
    }
}

void planes_check_intact(const char *when)
{
    if (!s_planes.active)
        return;
    for (int p = 0; p < 4; p++) {
        const uint8_t *now = g_mem + s_planes.lin[p];
        const uint8_t *was = s_planes.written[p].data();
        if (!memcmp(now, was, s_planes.bytes))
            continue;
        uint32_t b = 0;
        while (now[b] == was[b])
            b++;
        port_fatal(
            "projection trap: map plane %d's projection (%04x:%04x, square %u) was written by address %s: "
            "the original's memory is no plane's truth there",
            p, (unsigned)s_planes.seg[p], (unsigned)b, (unsigned)b, when);
    }
}

void poison(void)
{
    for (Projection &t : s_tables) {
        memset(t.place(), POISON, t.bytes);
        memset(t.written.data(), POISON, t.bytes);
    }
    planes_poison();
    s_poisoned = true;
}
} // namespace

void planes_rebase(void)
{
    uint16_t seg[4];
    uint32_t bytes;
    if (!planes_described(seg, &bytes))
        return;
    if (s_planes.active && bytes == s_planes.bytes && !memcmp(seg, s_planes.seg, sizeof seg))
        return;
    planes_end(true);
    planes_begin(seg, bytes);
}

void planes_views_reset(void)
{
    for (PlaneView &v : g_plane_views)
        v.key = 0xffffffffu; /* FFFF:FFFF, a canvas's tag: never a plane's */
}

bool projection_plane_address_of(const void *p, uint32_t *lin)
{
    if (!s_planes.active)
        return false;
    const uint8_t *b = (const uint8_t *)p;
    for (int q = 0; q < 4; q++)
        if (b >= s_plane_rows[q] && b < s_plane_rows[q] + PLANE_ROOM) {
            *lin = s_planes.lin[q] + (uint32_t)(b - s_plane_rows[q]);
            return true;
        }
    return false;
}

extern "C" uint8_t *planes_native_at(uint32_t lin)
{
    for (int p = 0; p < 4; p++)
        if (lin - s_planes.lin[p] < s_planes.bytes)
            return s_plane_rows[p] + (lin - s_planes.lin[p]);
    return g_mem + lin; /* between two blocks */
}

extern "C" uint32_t planes_redirect(uint16_t seg, uint16_t off)
{
    uint32_t lin = ((uint32_t)seg << 4) + off;
    for (int p = 0; p < 4; p++)
        if (lin - s_planes.lin[p] < s_planes.bytes)
            return (uint32_t)(REGION_SEG + s_planes.region[p]) << 16 | (lin - s_planes.lin[p]);
    return (uint32_t)seg << 16 | off;
}

uint8_t *plane_byte_slow(int p, long n)
{
    far_ptr<uint8_t> &fp = plane_ptr(p);
    PlaneView &v = g_plane_views[p];
    v.key = fp.value();
    v.room = 0;
    v.base = nullptr;
    if (fp.seg >= REGION_SEG && fp.seg < REGION_SEG + REGION_COUNT) { /* a bigger map's, the editor's */
        uint32_t size = mem_region_size(fp.seg - REGION_SEG);
        if (fp.off < size) {
            v.base = g_regions[fp.seg - REGION_SEG] + fp.off;
            v.room = size - fp.off;
        }
    } else if (s_planes.active) { /* a projected plane's block */
        uint32_t lin = ((uint32_t)fp.seg << 4) + fp.off;
        for (int q = 0; q < 4; q++)
            if (lin - s_planes.lin[q] < s_planes.bytes) {
                v.base = s_plane_rows[q] + (lin - s_planes.lin[q]);
                v.room = s_planes.bytes - (lin - s_planes.lin[q]);
            }
    }
    if (v.room > 0x10000u - fp.off) /* an offset that wraps goes the original's way */
        v.room = 0x10000u - fp.off;
    return (uint8_t *)mem_at(fp.seg, (uint16_t)(fp.off + n));
}

extern "C" void projection_dos_block_changing(uint16_t seg)
{
    if (!s_planes.active)
        return;
    for (int p = 0; p < 4; p++)
        if (s_planes.seg[p] == seg) {
            planes_end(true);
            return;
        }
}

void projection_rebase(void)
{
    uint32_t lo = 0xffffffffu, hi = 0;
    for (Projection &t : s_tables) {
        t.lin = (uint32_t)(t.place() - g_mem);
        lo = t.lin < lo ? t.lin : lo;
        hi = t.lin + t.bytes > hi ? t.lin + t.bytes : hi;
    }
    g_projected_lo = lo;
    g_projected_span = hi > lo ? hi - lo : 0;
    /* the counts lie far from the tables, in the data segment's upper half: the address map leaves
     * them out (nothing stores their address: docs/memory-plan.md, step 6), so that a stored
     * pointer elsewhere pays no more for them */
    for (CountProjection &c : s_counts)
        c.lin = (uint32_t)(c.place() - g_mem);
}

extern "C" void count_set_byte(uint8_t *p, uint8_t b)
{
    uint32_t lin = (uint32_t)(p - g_mem);
    for (CountProjection &c : s_counts)
        if (lin - c.lin < c.n) {
            c.take((int)(lin - c.lin), b);
            *p = b;
            return;
        }
    *mem_lin(lin) = b;
}

extern "C" uint8_t *projection_native_at(uint32_t lin)
{
    for (Projection &t : s_tables)
        if (lin - t.lin < t.bytes)
            return t.rows + (lin - t.lin);
    return g_mem + lin; /* between two projections */
}

extern "C" void *projection_before(const void *first, long offset)
{
    return projection_native_at((uint32_t)((const uint8_t *)first + offset - g_mem));
}

bool projection_address_of(const void *p, uint32_t *lin)
{
    const uint8_t *b = (const uint8_t *)p;
    for (Projection &t : s_tables)
        if (b >= t.rows && b < t.rows + t.bytes) {
            *lin = (uint32_t)(t.place() - g_mem) + (uint32_t)(b - t.rows);
            return true;
        }
    return projection_plane_address_of(p, lin);
}

void projection_read(void)
{
    planes_end(false); /* the 1 MB loaded anew: the blocks are gone, and so is the projection */
    planes_rebase();
    for (Projection &t : s_tables) {
        memcpy(t.rows, t.place(), t.bytes);
        memcpy(t.written.data(), t.place(), t.bytes);
        if (t.changed)
            t.changed();
    }
    counts_take();
    s_poisoned = false;
}

void projection_write(void)
{
    planes_write();
    for (Projection &t : s_tables) {
        memcpy(t.place(), t.rows, t.bytes);
        memcpy(t.written.data(), t.rows, t.bytes);
    }
    counts_take();
    s_poisoned = false;
}

void projection_take_changes(void)
{
    counts_take(); /* (never poisoned) */
    planes_take_changes();
    planes_rebase(); /* the plane pointers came in by bytes too (a state loaded) */
    if (s_poisoned)  /* the poison is no one's write */
        return;
    for (Projection &t : s_tables) {
        const uint8_t *now = t.place();
        if (!memcmp(now, t.written.data(), t.bytes))
            continue;
        for (uint32_t b = 0; b < t.bytes; b++)
            if (now[b] != t.written[b])
                t.rows[b] = t.written[b] = now[b];
        if (t.changed)
            t.changed();
    }
}

void projection_run_start(void)
{
    projection_take_changes();
    if (s_trap)
        poison();
}

void projection_checkpoint_before(void)
{
    if (s_trap)
        check_intact("between two sync points");
    projection_write();
}

void projection_checkpoint_after(void)
{
    projection_take_changes(); /* what the checkpoint's callback wrote by bytes */
    if (s_trap)
        poison();
}

void projection_run_end(void)
{
    if (s_trap)
        check_intact("before the run's end");
    projection_write();
}

size_t projection_keep_size(void)
{
    size_t n = 0;
    for (Projection &t : s_tables)
        n += t.bytes;
    for (CountProjection &c : s_counts)
        n += c.n * sizeof(int16_t);
    return n;
}

void projection_keep(uint8_t *kept)
{
    for (Projection &t : s_tables) {
        memcpy(kept, t.rows, t.bytes);
        kept += t.bytes;
    }
    for (CountProjection &c : s_counts) {
        memcpy(kept, c.values, c.n * sizeof(int16_t));
        kept += c.n * sizeof(int16_t);
    }
}

void projection_give_back(const uint8_t *kept)
{
    for (Projection &t : s_tables) {
        if (t.changed && memcmp(t.rows, kept, t.bytes))
            t.changed();
        memcpy(t.rows, kept, t.bytes);
        kept += t.bytes;
    }
    for (CountProjection &c : s_counts) { /* and their projection, which the game reads by address */
        memcpy(c.values, kept, c.n * sizeof(int16_t));
        kept += c.n * sizeof(int16_t);
        for (int i = 0; i < c.n; i++)
            c.place()[i] = (uint8_t)c.values[i];
    }
}

uint64_t projection_hash(uint64_t h)
{
    for (Projection &t : s_tables)
        for (uint32_t b = 0; b < t.bytes; b++)
            h = (h ^ t.rows[b]) * 1099511628211ULL;
    for (CountProjection &c : s_counts)
        for (int i = 0; i < c.n; i++)
            h = ((h ^ (uint8_t)c.values[i]) * 1099511628211ULL ^ (uint8_t)((uint16_t)c.values[i] >> 8))
                * 1099511628211ULL;
    return h;
}

extern "C" void port_memory_changed(void)
{
    projection_take_changes();
    units_moved();
}

extern "C" void port_memory_sync(void)
{
    projection_write();
}

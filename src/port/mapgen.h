/* mapgen.h -- the New World's generator, chosen (mapgen.cpp, docs/proposals/map-generators.md).
 *
 * build_map(0) makes a New World in one block, between the scenery seed's draw and the frame, the
 * continents, the Pacific and the start squares, which stay the original's for every generator.
 * A generator replaces that block and nothing else (generate_new_world, map/generate.cpp, is the
 * original's). So a generated map plays as a New World: random villages, the Pacific to w/2, the
 * human's start slot drawn as on a New World, unless the generator sets start squares or villages
 * through map_layers.h, which build_map and settle.cpp read.
 *
 * Chosen by name, for now only by the tests and OPENCOL_MAP_GENERATOR (debug_env.h), not by the
 * player:
 *   "original" (or unset): the original's block, called as build_map always called it;
 *   "classic-cpp": the original's block as a generator, through this interface (its proof);
 *   a path ending in ".lua": a script (script.h), its function generate(w, h, c0, c1, c2, c3, c4)
 *     called with the map's size and g_custom_choice[0..4], the table `classic` open to it.
 *
 * While a generator runs (mapgen_active), it reaches the game through the calls below and nothing
 * else. They are the calls the original's block makes, so that a generator can be the original's
 * again, draw for draw (the next step: the original's block in Lua):
 *   - the planes 0, 1 and 3 (1 and 3 are scratch while it runs, as the original uses them);
 *   - the original's rand(): mapgen_rand_range draws with Microsoft C's LCG and rand_range's
 *     formula on rand()'s own state, which it takes at its first draw and hands back (with the
 *     count of its draws, g_rand_calls) before any call into the game and when the generator
 *     ends. A generator that never draws never touches rand();
 *   - map_find_continents, water_access, build_check, ocean, on_map, terrain_is_ocean,
 *     terrain_at, port_fill, fill_rect, frame_rect, the planes' copy, the direction tables;
 *   - what the original's block leaves behind for the tests' comparison of the data segment:
 *     g_land_count, the land's box (g_x_lo .. g_y_hi), build_map's x, and do_rivers' frame
 *     (mapgen_rivers_begin/_end: its two DOS_LOCALs, move and ni, where do_rivers keeps them,
 *     so that build_check called inside it puts its own below them as in the original).
 * Plain C types: script.cpp includes this. */
#ifndef PORT_MAPGEN_H
#define PORT_MAPGEN_H
#include <stdint.h>

#define MAPGEN_ORIGINAL    "original"
#define MAPGEN_CLASSIC_CPP "classic-cpp"

/* the direction tables, by number (mapgen_dir) */
enum MapGenDirs { MAPGEN_DIR, MAPGEN_ORTHO, MAPGEN_RING, MAPGEN_DIRS };

#ifdef __cplusplus
extern "C" {
#endif
/* ---- choosing */
/* the generator by name (above; "" the original), for the next build_map(0)s in place of
 * OPENCOL_MAP_GENERATOR (null: that again); 0, or 1 for a name that is no generator (then nothing
 * changes) */
int mapgen_use(const char *name);
/* the generator build_map(0) runs now: mapgen_use's, else OPENCOL_MAP_GENERATOR's, else the
 * original's */
const char *mapgen_using(void);
/* build_map(0)'s block: the original's or the generator's. x is build_map's DOS_LOCAL x. A script
 * that fails (an error, over its budget) is logged and the original's block runs in its place,
 * from rand()'s state as the block found it */
void mapgen_new_world(int16_t *x);
/* the tests': rand()'s state and g_rand_calls where the last block began and where it ended */
void mapgen_last_block(uint32_t *state_in, uint32_t *calls_in, uint32_t *state_out, uint32_t *calls_out);

/* ---- a generator's calls: only while it runs. Outside of one, each does nothing and returns 0 */
/* 1 while a generator runs in build_map(0), 2 in the tests' session (below), else 0 */
int mapgen_active(void);
int16_t mapgen_width(void);
int16_t mapgen_height(void);
int16_t mapgen_choice(int i); /* g_custom_choice[i], i 0..4 */
/* plane 0, 1 or 3's byte at x, y, addressed as buffer_get addresses it: y * w + x in 16 bits from the
 * plane's start, so a row's x -1 is the row before's last square, and row -1 is where the original's
 * far pointer wrapped to in the plane's segment. x from -1 to w and y from -1 to h, the reach of the
 * original's own reads and writes (do_rivers' ring around a river's head on row 1 reaches row -1).
 * 0, or -1 for another plane or a square past that */
int mapgen_get(int plane, int16_t x, int16_t y, uint8_t *v);
int mapgen_set(int plane, int16_t x, int16_t y, uint8_t v);
/* port_fill, fill_rect(x, y, w, port, h, v), frame_rect(x0, y0, x1, port, y1, v) on plane 0, 1 or
 * 3; 0, or -1 for another plane */
int mapgen_fill(int plane, uint8_t v);
int mapgen_fill_rect(int plane, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t v);
int mapgen_frame_rect(int plane, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t v);
/* the map's bytes (g_map_bytes) of plane src copied over plane dst, as do_rivers copies them */
int mapgen_copy(int dst, int src);
/* rand_range(lo, hi) on the original's rand() (above) */
int16_t mapgen_rand_range(int16_t lo, int16_t hi);
/* the game's calls: each hands rand() back first. One that throws (the player quits while it waits)
 * returns 0 and keeps the exception, which mapgen_new_world throws again when the generator has
 * returned; mapgen_stopped says so, and a script is stopped there */
int mapgen_stopped(void);
int16_t mapgen_find_continents(void); /* map_find_continents */
int16_t mapgen_region_size(int i);    /* g_region_size[i], i 0..15 */
int16_t mapgen_water_access(int16_t x, int16_t y);
int16_t mapgen_build_check(void);
int16_t mapgen_ocean(int16_t x, int16_t y);
int16_t mapgen_on_map(int16_t x, int16_t y);
int16_t mapgen_is_ocean(int16_t x, int16_t y); /* terrain_is_ocean */
int16_t mapgen_terrain_at(int16_t x, int16_t y);
int16_t mapgen_per_area(int32_t n); /* the generator's amounts scaled to the map (generate.cpp) */
int16_t mapgen_per_width(int32_t n);
/* table's length, and its entry i's dx and dy (dir: g_dir_dx/dy, 10; ortho: g_ortho_dx/dy, 6;
 * ring: g_ring_dx/dy, 22, as the data segment has them) */
int mapgen_dir(int table, int i, int16_t *dx, int16_t *dy);
/* what the original's block leaves: g_land_count, g_x_lo, g_x_hi, g_y_lo, g_y_hi and build_map's x.
 * g_x_lo and g_y_lo are bytes; g_x_hi and g_y_hi are counts (dgroup.h), kept whole by OpenCol on a
 * bigger map, their bytes in the data segment as the original's */
void mapgen_leave(int16_t land_count, int16_t x_lo, int16_t x_hi, int16_t y_lo, int16_t y_hi, int16_t x);
/* do_rivers' two DOS_LOCALs pushed (zeroed, as do_rivers' entry does), and popped with their last
 * values; 0, or -1 when already pushed (begin) or not (end). The generator's end pops them */
int mapgen_rivers_begin(void);
int mapgen_rivers_end(int16_t move, int16_t ni);

/* ---- the tests' only: the calls open without a build_map (no planes: only the rand session and
 * what needs no map), and closed again, rand()'s state handed back */
void mapgen_test_open(void);
void mapgen_test_close(void);
/* the tests': the four planes' w x h squares, one after the other, as buffer_get reads them */
void mapgen_planes_copy(uint8_t *out);
#ifdef __cplusplus
}
#endif
#endif

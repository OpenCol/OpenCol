/* mapgen.cpp -- the New World's generator, chosen (mapgen.h). */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <exception>
#include <new>
#include "port.h"
#include "mapgen.h"
#include "map/map.h"
#include "colony/colony.h" /* water_access */
#include "gfx/gfx.h"
#include "ui/ui.h" /* build_check */
#include "debug_env.h"
#include "log.h"
#include "script.h"

extern uint32_t g_rand_calls; /* run.cpp: the checkpoints carry the count */

static const char *s_chosen; /* mapgen_use's: null, follow OPENCOL_MAP_GENERATOR */
static char s_chosen_buf[512];
static int s_active;      /* 1: a generator runs in build_map; 2: the tests' session, no map */
static int16_t *s_x;      /* build_map's DOS_LOCAL x */
static bool s_rand_taken; /* the generator holds rand()'s state */
static uint32_t s_rand_state, s_rand_draws;
static MemStackFrame *s_rivers_move, *s_rivers_ni; /* do_rivers' DOS_LOCALs, in its order */
static uint32_t s_block[4];                        /* mapgen_last_block */
static std::exception_ptr
    s_thrown; /* what a game call threw under a script (a quit), thrown again after it */

static bool is_script(const char *name)
{
    size_t n = strlen(name);
    return n > 4 && strcmp(name + n - 4, ".lua") == 0;
}

static bool is_generator(const char *name)
{
    return !*name || !strcmp(name, MAPGEN_ORIGINAL) || !strcmp(name, MAPGEN_CLASSIC_CPP) || is_script(name);
}

extern "C" int mapgen_use(const char *name)
{
    if (!name) {
        s_chosen = nullptr;
        return 0;
    }
    if (!is_generator(name) || strlen(name) >= sizeof s_chosen_buf)
        return 1;
    snprintf(s_chosen_buf, sizeof s_chosen_buf, "%s", *name ? name : MAPGEN_ORIGINAL);
    s_chosen = s_chosen_buf;
    return 0;
}

extern "C" const char *mapgen_using(void)
{
    if (s_chosen)
        return s_chosen;
    const char *e = debug_env(ENV_OPENCOL_MAP_GENERATOR);
    if (!e || !*e)
        return MAPGEN_ORIGINAL;
    if (!is_generator(e)) {
        static bool said;
        if (!said)
            log_msg(LOG_WARN, "OPENCOL_MAP_GENERATOR=%s: no such generator; the original's New World", e);
        said = true;
        return MAPGEN_ORIGINAL;
    }
    return e;
}

/* ---- the original's rand(), held by the generator */

static void rand_take(void)
{
    if (!s_rand_taken) {
        s_rand_state = msc_rand_state();
        s_rand_draws = 0;
        s_rand_taken = true;
    }
}

/* rand()'s state and its count handed back: before every call into the game, and at the end */
static void rand_hand_back(void)
{
    if (s_rand_taken) {
        msc_rand_restore(s_rand_state);
        g_rand_calls += s_rand_draws;
        s_rand_taken = false;
    }
}

extern "C" int16_t mapgen_rand_range(int16_t lo, int16_t hi)
{
    if (!s_active)
        return lo;
    rand_take();
    s_rand_state = s_rand_state * 214013u + 2531011u; /* msc_rand */
    s_rand_draws++;
    int16_t v = (int16_t)((s_rand_state >> 16) & 0x7fff);
    int32_t r = (int32_t)v * ((int16_t)((hi - lo) + 1)); /* rand_range (lib/random.cpp) */
    return (int16_t)((int16_t)(r >> 15) + lo);
}

/* ---- the generator's calls */

extern "C" int mapgen_active(void)
{
    return s_active;
}

static bool has_map(void)
{
    return s_active == 1;
}

static DosPort *plane_port(int plane)
{
    if (!has_map())
        return nullptr;
    switch (plane) {
    case 0:
        return &g_plane0_port;
    case 1:
        return &g_plane1_port;
    case 3:
        return &g_plane3_port;
    }
    return nullptr;
}

extern "C" int16_t mapgen_width(void)
{
    return s_active ? g_map_size.w : 0;
}

extern "C" int16_t mapgen_height(void)
{
    return s_active ? g_map_size.h : 0;
}

extern "C" int16_t mapgen_choice(int i)
{
    return s_active && i >= 0 && i < 5 ? g_custom_choice[i] : 0;
}

static bool in_reach(int16_t x, int16_t y)
{
    return x >= -1 && x <= g_map_size.w && y >= -1 && y <= g_map_size.h;
}

extern "C" int mapgen_get(int plane, int16_t x, int16_t y, uint8_t *v)
{
    DosPort *p = plane_port(plane);
    if (!p || !in_reach(x, y))
        return -1;
    *v = buffer_get(x, y, *p);
    return 0;
}

extern "C" int mapgen_set(int plane, int16_t x, int16_t y, uint8_t v)
{
    DosPort *p = plane_port(plane);
    if (!p || !in_reach(x, y))
        return -1;
    buffer_put(x, y, (int16_t)v, *p);
    return 0;
}

extern "C" int mapgen_fill(int plane, uint8_t v)
{
    DosPort *p = plane_port(plane);
    if (!p)
        return -1;
    port_fill((char)v, *p);
    return 0;
}

extern "C" int mapgen_fill_rect(int plane, int16_t x, int16_t y, int16_t w, int16_t h, uint8_t v)
{
    DosPort *p = plane_port(plane);
    if (!p)
        return -1;
    fill_rect(x, y, w, *p, h, (char)v);
    return 0;
}

extern "C" int mapgen_frame_rect(int plane, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t v)
{
    DosPort *p = plane_port(plane);
    if (!p)
        return -1;
    frame_rect(x0, y0, x1, *p, y1, (char)v);
    return 0;
}

static void *plane_bytes(int plane)
{
    switch (plane) {
    case 0:
        return g_plane0;
    case 1:
        return g_plane1;
    case 3:
        return g_plane3;
    }
    return nullptr;
}

extern "C" int mapgen_copy(int dst, int src)
{
    if (!plane_port(dst) || !plane_port(src))
        return -1;
    _fmemcpy(plane_bytes(dst), plane_bytes(src), g_map_bytes__u16); /* as do_rivers copies */
    return 0;
}

/* a call into the game, which may throw (the player quits while it waits for a key or the host): a
 * script's Lua frames (C, its errors longjmps) cannot be unwound, so the exception is kept, the
 * script stopped (mapgen_stopped) and the exception thrown again when the script has returned */
template <class F> static int16_t game_call(F fn)
{
    if (!has_map() || s_thrown)
        return 0;
    rand_hand_back();
    try {
        return fn();
    } catch (...) {
        s_thrown = std::current_exception();
        return 0;
    }
}

extern "C" int mapgen_stopped(void)
{
    return s_thrown ? 1 : 0;
}

extern "C" int16_t mapgen_find_continents(void)
{
    return game_call([] { return map_find_continents(); });
}

extern "C" int16_t mapgen_region_size(int i)
{
    return has_map() && i >= 0 && i < 16 ? g_region_size[i] : 0;
}

extern "C" int16_t mapgen_water_access(int16_t x, int16_t y)
{
    return game_call([=] { return water_access(x, y); });
}

extern "C" int16_t mapgen_build_check(void)
{
    return game_call([] { return build_check(); });
}

extern "C" int16_t mapgen_ocean(int16_t x, int16_t y)
{
    return game_call([=] { return ocean(x, y); });
}

extern "C" int16_t mapgen_on_map(int16_t x, int16_t y)
{
    return s_active ? on_map(x, y) : 0;
}

extern "C" int16_t mapgen_is_ocean(int16_t x, int16_t y)
{
    return has_map() ? terrain_is_ocean(x, y) : 0;
}

extern "C" int16_t mapgen_terrain_at(int16_t x, int16_t y)
{
    return has_map() ? terrain_at(x, y) : 0;
}

extern "C" int16_t mapgen_per_area(int32_t n)
{
    return s_active ? generate_per_area(n) : 0;
}

extern "C" int16_t mapgen_per_width(int32_t n)
{
    return s_active ? generate_per_width(n) : 0;
}

extern "C" int mapgen_dir(int table, int i, int16_t *dx, int16_t *dy)
{
    const int8_t *tx, *ty;
    int n;
    switch (table) {
    case MAPGEN_DIR:
        tx = g_dir_dx, ty = g_dir_dy, n = (int)sizeof g_dir_dx;
        break;
    case MAPGEN_ORTHO:
        tx = g_ortho_dx, ty = g_ortho_dy, n = (int)sizeof g_ortho_dx;
        break;
    case MAPGEN_RING:
        tx = g_ring_dx, ty = g_ring_dy, n = (int)sizeof g_ring_dx;
        break;
    default:
        return 0;
    }
    if (i >= 0 && i < n) {
        *dx = tx[i];
        *dy = ty[i];
    }
    return n;
}

extern "C" void mapgen_leave(int16_t land_count, int16_t x_lo, int16_t x_hi, int16_t y_lo, int16_t y_hi,
                             int16_t x)
{
    if (!has_map())
        return;
    g_land_count = land_count;
    g_x_lo = (int8_t)x_lo;
    g_x_hi = x_hi; /* counts (dgroup.h): kept whole, their bytes projected, as the block writes them */
    g_y_lo = (int8_t)y_lo;
    g_y_hi = y_hi;
    *s_x = x;
}

extern "C" int mapgen_rivers_begin(void)
{
    if (!has_map() || s_rivers_move)
        return -1;
    s_rivers_move = new (std::nothrow) MemStackFrame(sizeof(int16_t)); /* DOS_LOCAL(int16_t, move, ) */
    s_rivers_ni = s_rivers_move ? new (std::nothrow) MemStackFrame(sizeof(int16_t)) : nullptr; /* ni */
    if (!s_rivers_ni) {
        delete s_rivers_move;
        s_rivers_move = nullptr;
        return -1;
    }
    return 0;
}

extern "C" int mapgen_rivers_end(int16_t move, int16_t ni)
{
    if (!s_rivers_move)
        return -1;
    *(int16_t *)s_rivers_move->p = move;
    *(int16_t *)s_rivers_ni->p = ni;
    delete s_rivers_ni; /* the frames go as do_rivers' return takes them: the last first */
    delete s_rivers_move;
    s_rivers_ni = s_rivers_move = nullptr;
    return 0;
}

static void rivers_pop(void)
{
    if (s_rivers_move)
        mapgen_rivers_end(*(int16_t *)s_rivers_move->p, *(int16_t *)s_rivers_ni->p);
}

/* ---- the generators */

/* the original's block as a generator, through the calls above: it runs on a copy of build_map's
 * x and hands the block's leftovers back with mapgen_leave. Its proof (tests/rules/test_mapgen.py):
 * a New World the same as the original's, byte for byte, the memory, rand() and its count too */
static void classic_cpp(void)
{
    int16_t x = *s_x;
    generate_new_world(&x);
    mapgen_leave(g_land_count, g_x_lo, g_x_hi, g_y_lo, g_y_hi, x);
}

/* a script's generate(w, h, c0 .. c4); false when it could not run (logged) */
static bool run_script(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        log_msg(LOG_WARN, "map generator %s: cannot open it; the original's New World", path);
        return false;
    }
    char *text = nullptr;
    size_t len = 0, cap = 0, got;
    char buf[8192];
    while ((got = fread(buf, 1, sizeof buf, f)) > 0) {
        if (len + got > cap) {
            cap = (len + got) * 2;
            char *t = (char *)realloc(text, cap);
            if (!t) {
                free(text);
                fclose(f);
                log_msg(LOG_WARN, "map generator %s: no memory to read it; the original's New World", path);
                return false;
            }
            text = t;
        }
        memcpy(text + len, buf, got);
        len += got;
    }
    fclose(f);
    const char *name = strrchr(path, '/');
    const char *back = strrchr(path, '\\');
    name = back && (!name || back > name) ? back + 1 : name ? name + 1 : path;

    bool ok = false;
    Script *s = script_new(nullptr, (uint64_t)(uint16_t)g_scenery_seed__i32);
    if (s) {
        int64_t args[7] = {g_map_size.w, g_map_size.h};
        for (int i = 0; i < 5; i++)
            args[2 + i] = g_custom_choice[i];
        ok = script_open_classic(s) == SCRIPT_OK && script_load(s, name, text ? text : "", len) == SCRIPT_OK
            && script_call(s, "generate", args, 7) == SCRIPT_OK;
        if (!ok && !s_thrown)
            log_msg(LOG_WARN, "map generator %s: %s; the original's New World", path, script_error(s));
        script_close(s);
    }
    free(text);
    return ok;
}

extern "C" void mapgen_new_world(int16_t *x)
{
    const char *name = mapgen_using();
    s_block[0] = msc_rand_state();
    s_block[1] = g_rand_calls;
    if (!strcmp(name, MAPGEN_ORIGINAL)) {
        generate_new_world(x);
    } else {
        s_active = 1;
        s_x = x;
        s_rand_taken = false;
        s_thrown = nullptr;
        bool ok = true;
        try {
            if (!strcmp(name, MAPGEN_CLASSIC_CPP))
                classic_cpp();
            else
                ok = run_script(name);
        } catch (...) {
            s_thrown = std::current_exception();
        }
        rand_hand_back();
        rivers_pop();
        s_active = 0;
        s_x = nullptr;
        if (s_thrown) { /* the game stopped under the generator: it goes on stopping */
            std::exception_ptr e = s_thrown;
            s_thrown = nullptr;
            std::rethrow_exception(e);
        }
        if (!ok) { /* the original's, from rand() as the block found it */
            msc_rand_restore(s_block[0]);
            g_rand_calls = s_block[1];
            generate_new_world(x);
        }
    }
    s_block[2] = msc_rand_state();
    s_block[3] = g_rand_calls;
}

extern "C" void mapgen_last_block(uint32_t *state_in, uint32_t *calls_in, uint32_t *state_out,
                                  uint32_t *calls_out)
{
    *state_in = s_block[0];
    *calls_in = s_block[1];
    *state_out = s_block[2];
    *calls_out = s_block[3];
}

extern "C" void mapgen_test_open(void)
{
    if (s_active)
        return;
    s_active = 2;
    s_rand_taken = false;
}

extern "C" void mapgen_test_close(void)
{
    if (s_active != 2)
        return;
    rand_hand_back();
    s_active = 0;
}

extern "C" void mapgen_planes_copy(uint8_t *out)
{
    DosPort *ports[4] = {&g_plane0_port, &g_plane1_port, &g_plane2_port, &g_plane3_port};
    for (int p = 0; p < 4; p++)
        for (int16_t y = 0; y < g_map_size.h; y++)
            for (int16_t x = 0; x < g_map_size.w; x++)
                *out++ = buffer_get(x, y, *ports[p]);
}

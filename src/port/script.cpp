/* script.cpp -- Lua scripts run in a sandbox (script.h, docs/scripting.md).
 *
 * Lua is C, built as C (third_party/lua): its errors are longjmps. So no function here that Lua
 * calls, or that calls Lua unprotected, holds an object with a destructor: the Script is a plain
 * struct, the text plain buffers. Everything that can raise an error (an allocation past the cap
 * too) runs inside one lua_pcall, never at the top level, where it would end in Lua's panic. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lua.hpp"
#include "log.h"
#include "mapgen.h"
#include "script.h"
#include "watchdog.h"

#define HOOK_STEP 1000 /* the count hook's period, in VM instructions (no watchdog only) */
/* with no watchdog (its thread could not be made, or one is armed already), a run is counted in
 * instructions instead: this many per millisecond of its time limit */
#define INSTRUCTIONS_PER_MS 250000ull
#define PRINT_LINE          400 /* the longest line print() writes to the log */
#define RNG_TYPE            "opencol.rng"

struct Pcg {
    uint64_t state, inc;
};

struct Script {
    lua_State *L;
    uint32_t time_limit;  /* milliseconds a run may take */
    uint64_t budget, ran; /* no watchdog: instructions a run may take, and taken (HOOK_STEP steps) */
    int counting;         /* this run is counted in instructions (no watchdog) */
    size_t memory_cap, memory_used;
    uint32_t print_left;
    int over_memory, over_budget, print_cut;
    int results;    /* the last run's results: stack slots 2 .. 1 + results */
    int module_ref; /* the table the script returned (LUA_NOREF: none) */
    Pcg rng;
    char name[64]; /* the chunk's name */
    char error[512];
    char line[PRINT_LINE + 1];
};

/* ---- the generator: PCG32 (pcg-random.org, XSH RR), random_streams.cpp's, seeded as
 * pcg32_srandom_r(seed, "OpenCol") */

static uint32_t pcg_next(Pcg *g)
{
    uint64_t old = g->state;
    g->state = old * 6364136223846793005ULL + g->inc;
    uint32_t xorshifted = (uint32_t)(((old >> 18) ^ old) >> 27);
    uint32_t rot = (uint32_t)(old >> 59);
    return (xorshifted >> rot) | (xorshifted << ((-rot) & 31));
}

static void pcg_seed(Pcg *g, uint64_t seed)
{
    g->state = 0;
    g->inc = (0x4f70656e436f6cULL << 1) | 1; /* "OpenCol": the sequence */
    pcg_next(g);
    g->state += seed;
    pcg_next(g);
}

static Script *script_of(lua_State *L)
{
    Script *s;
    memcpy(&s, lua_getextraspace(L), sizeof s);
    return s;
}

/* rng:int(lo, hi): lo .. hi, both included, without bias; at most 2^32 values */
static int rng_int(lua_State *L)
{
    Pcg *g = (Pcg *)luaL_checkudata(L, 1, RNG_TYPE);
    lua_Integer lo = luaL_checkinteger(L, 2), hi = luaL_checkinteger(L, 3);
    luaL_argcheck(L, hi >= lo, 3, "hi is below lo");
    uint64_t span = (uint64_t)hi - (uint64_t)lo; /* the count - 1 */
    luaL_argcheck(L, span <= 0xffffffffULL, 3, "more than 2^32 values");
    if (span == 0xffffffffULL) {
        lua_pushinteger(L, (lua_Integer)((uint64_t)lo + pcg_next(g)));
        return 1;
    }
    uint32_t bound = (uint32_t)span + 1, threshold = (uint32_t)(-bound) % bound, r;
    do /* draws below the threshold are drawn again */
        r = pcg_next(g);
    while (r < threshold);
    lua_pushinteger(L, (lua_Integer)((uint64_t)lo + r % bound));
    return 1;
}

/* rng:chance(pct): true pct times in 100; one draw always, whatever pct (0 and 100 too), so the
 * draws after it do not depend on it */
static int rng_chance(lua_State *L)
{
    Pcg *g = (Pcg *)luaL_checkudata(L, 1, RNG_TYPE);
    lua_Integer pct = luaL_checkinteger(L, 2);
    luaL_argcheck(L, pct >= 0 && pct <= 100, 2, "not 0 to 100");
    uint32_t threshold = (uint32_t)(-100u) % 100u, r;
    do
        r = pcg_next(g);
    while (r < threshold);
    lua_pushboolean(L, (lua_Integer)(r % 100) < pct);
    return 1;
}

/* ---- the sandbox */

/* the allocator: the state's whole heap, capped. A refusal is Lua's "not enough memory", an error
 * the script may catch; freeing and shrinking always succeed */
static void *script_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
    Script *s = (Script *)ud;
    size_t old = ptr ? osize : 0;
    if (nsize == 0) {
        free(ptr);
        s->memory_used -= old;
        return nullptr;
    }
    if (nsize > old && nsize - old > s->memory_cap - s->memory_used) {
        s->over_memory = 1;
        return nullptr;
    }
    void *p = realloc(ptr, nsize);
    if (p)
        s->memory_used = s->memory_used - old + nsize;
    return p;
}

/* The time limit. A run has no hook while it runs: in Lua 5.4 any count hook makes the VM stop at
 * every instruction, whatever its period, which costs a script about a third of its time. Instead
 * the watchdog (watchdog.h) waits on its own thread, and when the run's time is up sets the hook
 * from outside, as Lua allows (lua.c stops a script on Ctrl-C so). The hook then raises an error,
 * and from then on raises one at every instruction, so a script that catches it (pcall in a loop)
 * is stopped at the next instruction outside the pcall. (Lua runs no hook inside a __gc
 * finalizer: the sandbox's setmetatable refuses __gc.)
 *
 * With no watchdog, the run is counted in instructions as before: the hook every HOOK_STEP. */
static void script_hook(lua_State *L, lua_Debug *)
{
    Script *s = script_of(L);
    if (!s->over_budget && s->counting) {
        s->ran += HOOK_STEP;
        if (s->ran <= s->budget)
            return;
    }
    if (!s->over_budget) {
        s->over_budget = 1;
        lua_sethook(L, script_hook, LUA_MASKCOUNT, 1);
    }
    luaL_error(L, "the script ran too long (more than %d ms)", (int)s->time_limit);
}

/* the watchdog's: the run's time is up. Called with the script's thread stopped anywhere (a signal
 * handler, or that thread suspended): lua_sethook only */
static void script_time_up(void *arg)
{
    Script *s = (Script *)arg;
    lua_sethook(s->L, script_hook, LUA_MASKCOUNT, 1);
}

static void print_flush(Script *s)
{
    log_msg(LOG_PORT, "script %s: %s", s->name, s->line);
    s->line[0] = 0;
}

/* print(...): a line in OPENCOL.LOG, its values as tostring writes them, separated by tabs; a line
 * cut at PRINT_LINE bytes, and the script's lines past its print limit dropped (said once) */
static int script_print(lua_State *L)
{
    Script *s = script_of(L);
    int n = lua_gettop(L);
    size_t at = 0;
    s->line[0] = 0;
    for (int i = 1; i <= n; i++) {
        size_t len;
        const char *text = luaL_tolstring(L, i, &len); /* (may run __tostring: raises no C++ here) */
        if (i > 1 && at < PRINT_LINE)
            s->line[at++] = '\t';
        size_t take = len < PRINT_LINE - at ? len : PRINT_LINE - at;
        memcpy(s->line + at, text, take);
        at += take;
        lua_pop(L, 1);
    }
    for (size_t i = 0; i < at; i++) /* a line of the log stays one line */
        if (s->line[i] == '\n' || s->line[i] == '\r' || s->line[i] == 0)
            s->line[i] = ' ';
    s->line[at] = 0;
    if (s->print_cut)
        return 0;
    if (at + 1 > s->print_left) {
        s->print_cut = 1;
        log_msg(LOG_PORT, "script %s: (its further print output is dropped)", s->name);
        return 0;
    }
    s->print_left -= (uint32_t)(at + 1);
    print_flush(s);
    return 0;
}

/* setmetatable(t, mt), as Lua's, but a metatable with __gc is refused: a finalizer runs without
 * the count hook, so its loop could never be stopped */
static int script_setmetatable(lua_State *L)
{
    int t = lua_type(L, 2);
    luaL_checktype(L, 1, LUA_TTABLE);
    luaL_argexpected(L, t == LUA_TNIL || t == LUA_TTABLE, 2, "nil or table");
    if (t == LUA_TTABLE && lua_getfield(L, 2, "__gc") != LUA_TNIL)
        return luaL_error(L, "a metatable with __gc is not allowed in a script");
    if (t == LUA_TTABLE)
        lua_pop(L, 1);
    if (luaL_getmetafield(L, 1, "__metatable") != LUA_TNIL)
        return luaL_error(L, "cannot change a protected metatable");
    lua_settop(L, 2);
    lua_setmetatable(L, 1);
    return 1;
}

static void remove_field(lua_State *L, const char *table, const char *field)
{
    if (table)
        lua_getglobal(L, table);
    else
        lua_pushglobaltable(L);
    lua_pushnil(L);
    lua_setfield(L, -2, field);
    lua_pop(L, 1);
}

/* the sandbox built, in protected mode: the five libraries, the functions taken out, print,
 * setmetatable and the rng */
static int script_open(lua_State *L)
{
    Script *s = script_of(L);
    static const luaL_Reg libs[] = {{LUA_GNAME, luaopen_base},       {LUA_STRLIBNAME, luaopen_string},
                                    {LUA_TABLIBNAME, luaopen_table}, {LUA_MATHLIBNAME, luaopen_math},
                                    {LUA_UTF8LIBNAME, luaopen_utf8}, {nullptr, nullptr}};
    for (const luaL_Reg *lib = libs; lib->func; lib++) {
        luaL_requiref(L, lib->name, lib->func, 1);
        lua_pop(L, 1);
    }
    /* what reads files, runs code made at run time, or controls the collector */
    static const char *const base_out[] = {"load", "loadfile", "dofile", "collectgarbage", nullptr};
    for (const char *const *f = base_out; *f; f++)
        remove_field(L, nullptr, *f);
    remove_field(L, LUA_STRLIBNAME, "dump");    /* bytecode out of a function */
    remove_field(L, LUA_MATHLIBNAME, "random"); /* chance is the rng's, seeded by the game */
    remove_field(L, LUA_MATHLIBNAME, "randomseed");
    /* luaL_requiref keeps the libraries in the registry's _LOADED, which no script reaches (no
     * require, no debug.getregistry) */
    lua_register(L, "print", script_print);
    lua_register(L, "setmetatable", script_setmetatable);

    /* the strings' metatable hidden: getmetatable("") gives false, not the string library */
    lua_pushliteral(L, "");
    lua_getmetatable(L, -1);
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "__metatable");
    lua_pop(L, 2);

    Pcg *g = (Pcg *)lua_newuserdatauv(L, sizeof(Pcg), 0);
    *g = s->rng;
    luaL_newmetatable(L, RNG_TYPE);
    static const luaL_Reg rng_methods[] = {{"int", rng_int}, {"chance", rng_chance}, {nullptr, nullptr}};
    luaL_newlib(L, rng_methods);
    lua_setfield(L, -2, "__index");
    lua_pushboolean(L, 0);
    lua_setfield(L, -2, "__metatable");
    lua_setmetatable(L, -2);
    lua_setglobal(L, "rng");
    return 0;
}

static int script_panic(lua_State *L)
{
    const char *msg = lua_tostring(L, -1);
    log_msg(LOG_ERROR, "script: Lua's panic: %s", msg ? msg : "(no message)");
    return 0; /* (Lua aborts) */
}

/* ---- the runs */

/* the message handler: the error's text with the script's stack, for the log */
static int script_traceback(lua_State *L)
{
    const char *msg = lua_tostring(L, 1);
    if (!msg)
        msg = lua_pushfstring(L, "(an error object that is a %s)", luaL_typename(L, 1));
    luaL_traceback(L, L, msg, 1);
    return 1;
}

struct Run {
    const char *name, *text; /* a load: its text; a call: the function's name */
    size_t len;
    const int64_t *args;
    int nargs, load, status;
};

/* a load or a call, in protected mode: its results left on the stack after the Run */
static int script_entry(lua_State *L)
{
    Script *s = script_of(L);
    Run *r = (Run *)lua_touserdata(L, 1);
    if (r->load) {
        char chunk[sizeof s->name + 1];
        snprintf(chunk, sizeof chunk, "=%s", s->name);
        if (luaL_loadbufferx(L, r->text, r->len, chunk, "t") != LUA_OK) {
            r->status = SCRIPT_ERR_SYNTAX;
            return lua_error(L);
        }
        lua_call(L, 0, LUA_MULTRET);
        if (lua_gettop(L) >= 2 && lua_type(L, 2) == LUA_TTABLE) {
            lua_pushvalue(L, 2);
            luaL_unref(L, LUA_REGISTRYINDEX, s->module_ref);
            s->module_ref = luaL_ref(L, LUA_REGISTRYINDEX);
        }
        return lua_gettop(L) - 1;
    }
    int found = 0;
    if (s->module_ref != LUA_NOREF) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, s->module_ref);
        lua_pushstring(L, r->name);
        found = lua_rawget(L, -2) == LUA_TFUNCTION;
        lua_remove(L, -2);
        if (!found)
            lua_pop(L, 1);
    }
    if (!found) {
        lua_pushglobaltable(L);
        lua_pushstring(L, r->name);
        found = lua_rawget(L, -2) == LUA_TFUNCTION;
        lua_remove(L, -2);
    }
    if (!found) {
        r->status = SCRIPT_ERR_FUNCTION;
        return luaL_error(L, "the script has no function %s", r->name);
    }
    luaL_checkstack(L, r->nargs, "too many arguments");
    for (int i = 0; i < r->nargs; i++)
        lua_pushinteger(L, (lua_Integer)r->args[i]);
    lua_call(L, r->nargs, LUA_MULTRET);
    return lua_gettop(L) - 1;
}

static void set_error(Script *s, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s->error, sizeof s->error, fmt, ap);
    va_end(ap);
}

static int script_run(Script *s, Run *r)
{
    lua_State *L = s->L;
    lua_settop(L, 0);
    s->results = 0;
    s->error[0] = 0;
    s->ran = 0;
    s->over_budget = s->over_memory = 0;
    s->counting = watchdog_arm(s->time_limit, script_time_up, s) != 0;
    if (s->counting)
        lua_sethook(L, script_hook, LUA_MASKCOUNT, HOOK_STEP);
    lua_pushcfunction(L, script_traceback);
    lua_pushcfunction(L, script_entry);
    lua_pushlightuserdata(L, r);
    int status = lua_pcall(L, 1, LUA_MULTRET, 1);
    if (!s->counting)
        watchdog_disarm(); /* first: a hook set after this is taken off below */
    lua_sethook(L, nullptr, 0, 0);
    if (status == LUA_OK) {
        s->results = lua_gettop(L) - 1;
        return SCRIPT_OK;
    }
    const char *full = lua_tostring(L, -1);
    if (!full)
        full = "(no message)";
    int kind = r->status ? r->status : SCRIPT_ERR_RUN;
    if (s->over_budget)
        kind = SCRIPT_ERR_BUDGET;
    else if (s->over_memory)
        kind = SCRIPT_ERR_MEMORY;
    if (kind == SCRIPT_ERR_MEMORY)
        set_error(s, "%s: the script needed more than %u MB of memory", s->name,
                  (unsigned)(s->memory_cap >> 20));
    else if (kind == SCRIPT_ERR_SYNTAX && r->len >= 4 && memcmp(r->text, LUA_SIGNATURE, 4) == 0) {
        kind = SCRIPT_ERR_BYTECODE;
        set_error(s, "%s: precompiled Lua is not accepted, only a script's text", s->name);
    } else {
        size_t n = strcspn(full, "\n"); /* the first line, the stack after it is the log's */
        set_error(s, "%.*s", (int)n, full);
    }
    /* the log: the whole message with the script's stack (it starts with the chunk's name) */
    log_msg(LOG_WARN, "script: %s",
            kind == SCRIPT_ERR_RUN || kind == SCRIPT_ERR_FUNCTION || kind == SCRIPT_ERR_SYNTAX ? full
                                                                                               : s->error);
    lua_settop(L, 0);
    return kind;
}

/* ---- classic: the original's generation calls, for a map generator (mapgen.h). Each that reaches
 * the game raises an error unless a generator runs in build_map(0) now: the original's rand() and
 * the map are reached through this table only, and only then. None holds an object with a
 * destructor (their errors are longjmps). */

static int16_t arg16(lua_State *L, int i)
{
    lua_Integer v = luaL_checkinteger(L, i);
    luaL_argcheck(L, v >= -32768 && v <= 32767, i, "not a 16-bit integer");
    return (int16_t)v;
}

static int need_generator(lua_State *L, const char *what)
{
    if (mapgen_active() != 1 && !(mapgen_active() == 2 && what[0] == '-'))
        return luaL_error(L, "classic.%s: only in a map generator, while build_map runs it",
                          what[0] == '-' ? what + 1 : what);
    return 0;
}

static int need_plane(lua_State *L, int arg)
{
    lua_Integer p = luaL_checkinteger(L, arg);
    luaL_argcheck(L, p == 0 || p == 1 || p == 3, arg, "plane 0, 1 or 3");
    return (int)p;
}

static int classic_width(lua_State *L)
{
    need_generator(L, "-width");
    lua_pushinteger(L, mapgen_width());
    return 1;
}

static int classic_height(lua_State *L)
{
    need_generator(L, "-height");
    lua_pushinteger(L, mapgen_height());
    return 1;
}

static int classic_choice(lua_State *L)
{
    need_generator(L, "-choice");
    lua_Integer i = luaL_checkinteger(L, 1);
    luaL_argcheck(L, i >= 0 && i < 5, 1, "0 to 4");
    lua_pushinteger(L, mapgen_choice((int)i));
    return 1;
}

static int classic_get(lua_State *L)
{
    need_generator(L, "get");
    int p = need_plane(L, 1);
    int16_t x = arg16(L, 2), y = arg16(L, 3);
    uint8_t v;
    if (mapgen_get(p, x, y, &v))
        return luaL_error(L, "classic.get: %d, %d is past the plane's edge", (int)x, (int)y);
    lua_pushinteger(L, v);
    return 1;
}

static int classic_set(lua_State *L)
{
    need_generator(L, "set");
    int p = need_plane(L, 1);
    int16_t x = arg16(L, 2), y = arg16(L, 3);
    int16_t v = arg16(L, 4); /* its low byte, as buffer_put's (char) */
    if (mapgen_set(p, x, y, (uint8_t)v))
        return luaL_error(L, "classic.set: %d, %d is past the plane's edge", (int)x, (int)y);
    return 0;
}

static int classic_fill(lua_State *L)
{
    need_generator(L, "fill");
    int p = need_plane(L, 1);
    mapgen_fill(p, (uint8_t)arg16(L, 2));
    return 0;
}

static int classic_fill_rect(lua_State *L)
{
    need_generator(L, "fill_rect");
    int p = need_plane(L, 1);
    int16_t x = arg16(L, 2), y = arg16(L, 3), w = arg16(L, 4), h = arg16(L, 5);
    mapgen_fill_rect(p, x, y, w, h, (uint8_t)arg16(L, 6));
    return 0;
}

static int classic_frame_rect(lua_State *L)
{
    need_generator(L, "frame_rect");
    int p = need_plane(L, 1);
    int16_t x0 = arg16(L, 2), y0 = arg16(L, 3), x1 = arg16(L, 4), y1 = arg16(L, 5);
    mapgen_frame_rect(p, x0, y0, x1, y1, (uint8_t)arg16(L, 6));
    return 0;
}

static int classic_copy(lua_State *L)
{
    need_generator(L, "copy");
    int dst = need_plane(L, 1), src = need_plane(L, 2);
    mapgen_copy(dst, src);
    return 0;
}

static int classic_rand_range(lua_State *L)
{
    need_generator(L, "-rand_range");
    int16_t lo = arg16(L, 1), hi = arg16(L, 2);
    lua_pushinteger(L, mapgen_rand_range(lo, hi));
    return 1;
}

/* a game call's result, or the script stopped when the game stopped under it (mapgen_stopped) */
static int game_result(lua_State *L, int16_t v)
{
    if (mapgen_stopped())
        return luaL_error(L, "the game stopped while the generator ran");
    lua_pushinteger(L, v);
    return 1;
}

/* find_continents and build_check are the game's own work, which may wait on its loading screen:
 * their time is not the script's (watchdog_pause) */
static int classic_find_continents(lua_State *L)
{
    need_generator(L, "find_continents");
    watchdog_pause();
    int16_t v = mapgen_find_continents();
    watchdog_resume();
    return game_result(L, v);
}

static int classic_region_size(lua_State *L)
{
    need_generator(L, "region_size");
    lua_Integer i = luaL_checkinteger(L, 1);
    luaL_argcheck(L, i >= 0 && i < 16, 1, "0 to 15");
    lua_pushinteger(L, mapgen_region_size((int)i));
    return 1;
}

/* the calls on a square: water_access, ocean, on_map, is_ocean, terrain_at */
static int square_call(lua_State *L, const char *what, int16_t (*fn)(int16_t, int16_t))
{
    need_generator(L, what);
    int16_t x = arg16(L, 1), y = arg16(L, 2);
    return game_result(L, fn(x, y));
}

static int classic_water_access(lua_State *L)
{
    return square_call(L, "water_access", mapgen_water_access);
}

static int classic_ocean(lua_State *L)
{
    return square_call(L, "ocean", mapgen_ocean);
}

static int classic_on_map(lua_State *L)
{
    return square_call(L, "on_map", mapgen_on_map);
}

static int classic_is_ocean(lua_State *L)
{
    return square_call(L, "is_ocean", mapgen_is_ocean);
}

static int classic_terrain_at(lua_State *L)
{
    return square_call(L, "terrain_at", mapgen_terrain_at);
}

static int classic_build_check(lua_State *L)
{
    need_generator(L, "build_check");
    watchdog_pause();
    int16_t v = mapgen_build_check();
    watchdog_resume();
    return game_result(L, v);
}

static int32_t arg32(lua_State *L, int i)
{
    lua_Integer v = luaL_checkinteger(L, i);
    luaL_argcheck(L, v >= INT32_MIN && v <= INT32_MAX, i, "not a 32-bit integer");
    return (int32_t)v;
}

static int classic_per_area(lua_State *L)
{
    need_generator(L, "-per_area");
    lua_pushinteger(L, mapgen_per_area(arg32(L, 1)));
    return 1;
}

static int classic_per_width(lua_State *L)
{
    need_generator(L, "-per_width");
    lua_pushinteger(L, mapgen_per_width(arg32(L, 1)));
    return 1;
}

/* classic.leave{land_count = , x_lo = , x_hi = , y_lo = , y_hi = , x = }: every field */
static int classic_leave(lua_State *L)
{
    static const char *const fields[] = {"land_count", "x_lo", "x_hi", "y_lo", "y_hi", "x"};
    int16_t v[6];
    need_generator(L, "leave");
    luaL_checktype(L, 1, LUA_TTABLE);
    for (int i = 0; i < 6; i++) {
        lua_getfield(L, 1, fields[i]);
        int isnum;
        lua_Integer n = lua_tointegerx(L, -1, &isnum);
        if (!isnum || n < -32768 || n > 32767)
            return luaL_error(L, "classic.leave: %s is not a 16-bit integer", fields[i]);
        v[i] = (int16_t)n;
        lua_pop(L, 1);
    }
    mapgen_leave(v[0], v[1], v[2], v[3], v[4], v[5]);
    return 0;
}

static int classic_rivers_begin(lua_State *L)
{
    need_generator(L, "rivers_begin");
    if (mapgen_rivers_begin())
        return luaL_error(L, "classic.rivers_begin: do_rivers' frame is already there");
    return 0;
}

static int classic_rivers_end(lua_State *L)
{
    need_generator(L, "rivers_end");
    int16_t move = arg16(L, 1), ni = arg16(L, 2);
    if (mapgen_rivers_end(move, ni))
        return luaL_error(L, "classic.rivers_end: no rivers_begin before it");
    return 0;
}

/* C's integer arithmetic, which Lua's differs from: always there, no game reached */

static int classic_i16(lua_State *L) /* wrapped to 16 bits, signed */
{
    lua_Integer v = luaL_checkinteger(L, 1);
    lua_pushinteger(L, (lua_Integer)(int16_t)(uint16_t)(uint64_t)v);
    return 1;
}

static int classic_i8(lua_State *L) /* wrapped to 8 bits, signed (g_x_lo .. g_y_hi are bytes) */
{
    lua_Integer v = luaL_checkinteger(L, 1);
    lua_pushinteger(L, (lua_Integer)(int8_t)(uint8_t)(uint64_t)v);
    return 1;
}

static void div_args(lua_State *L, lua_Integer *a, lua_Integer *b)
{
    *a = luaL_checkinteger(L, 1);
    *b = luaL_checkinteger(L, 2);
    luaL_argcheck(L, *b != 0, 2, "division by zero");
    luaL_argcheck(L, !(*b == -1 && *a == LUA_MININTEGER), 2, "overflow");
}

static int classic_div(lua_State *L) /* C's /: towards zero (Lua's // rounds down) */
{
    lua_Integer a, b;
    div_args(L, &a, &b);
    lua_pushinteger(L, a / b);
    return 1;
}

static int classic_mod(lua_State *L) /* C's %: the sign of a (Lua's % takes b's) */
{
    lua_Integer a, b;
    div_args(L, &a, &b);
    lua_pushinteger(L, a % b);
    return 1;
}

static int classic_sar(lua_State *L) /* >> that keeps the sign (Lua's >> shifts zeroes in) */
{
    lua_Integer v = luaL_checkinteger(L, 1), n = luaL_checkinteger(L, 2);
    luaL_argcheck(L, n >= 0 && n <= 63, 2, "0 to 63");
    lua_pushinteger(L, v < 0 ? ~(~v >> n) : v >> n);
    return 1;
}

/* the table's dx and dy as two Lua tables, from 0 as the C indexes them */
static void push_dirs(lua_State *L, int table, const char *dx_name, const char *dy_name)
{
    int16_t dx = 0, dy = 0;
    int n = mapgen_dir(table, -1, &dx, &dy);
    lua_createtable(L, 0, n);
    lua_createtable(L, 0, n);
    for (int i = 0; i < n; i++) {
        mapgen_dir(table, i, &dx, &dy);
        lua_pushinteger(L, dx);
        lua_rawseti(L, -3, i);
        lua_pushinteger(L, dy);
        lua_rawseti(L, -2, i);
    }
    lua_setfield(L, -3, dy_name);
    lua_setfield(L, -2, dx_name);
}

static int classic_open(lua_State *L)
{
    static const luaL_Reg fns[] = {{"width", classic_width},
                                   {"height", classic_height},
                                   {"choice", classic_choice},
                                   {"get", classic_get},
                                   {"set", classic_set},
                                   {"fill", classic_fill},
                                   {"fill_rect", classic_fill_rect},
                                   {"frame_rect", classic_frame_rect},
                                   {"copy", classic_copy},
                                   {"rand_range", classic_rand_range},
                                   {"find_continents", classic_find_continents},
                                   {"region_size", classic_region_size},
                                   {"water_access", classic_water_access},
                                   {"build_check", classic_build_check},
                                   {"ocean", classic_ocean},
                                   {"on_map", classic_on_map},
                                   {"is_ocean", classic_is_ocean},
                                   {"terrain_at", classic_terrain_at},
                                   {"per_area", classic_per_area},
                                   {"per_width", classic_per_width},
                                   {"leave", classic_leave},
                                   {"rivers_begin", classic_rivers_begin},
                                   {"rivers_end", classic_rivers_end},
                                   {"i16", classic_i16},
                                   {"i8", classic_i8},
                                   {"div", classic_div},
                                   {"mod", classic_mod},
                                   {"sar", classic_sar},
                                   {nullptr, nullptr}};
    luaL_newlib(L, fns);
    push_dirs(L, MAPGEN_DIR, "dir_dx", "dir_dy");
    push_dirs(L, MAPGEN_ORTHO, "ortho_dx", "ortho_dy");
    push_dirs(L, MAPGEN_RING, "ring_dx", "ring_dy");
    lua_setglobal(L, "classic");
    return 0;
}

/* ---- script.h */

extern "C" Script *script_new(const ScriptLimits *limits, uint64_t seed)
{
    Script *s = (Script *)calloc(1, sizeof(Script));
    if (!s)
        return nullptr;
    s->time_limit = limits && limits->milliseconds ? limits->milliseconds : SCRIPT_MILLISECONDS_DEFAULT;
    s->budget = s->time_limit * INSTRUCTIONS_PER_MS;
    s->memory_cap = limits && limits->memory ? limits->memory : SCRIPT_MEMORY_DEFAULT;
    s->print_left = limits && limits->print ? limits->print : SCRIPT_PRINT_DEFAULT;
    s->module_ref = LUA_NOREF;
    snprintf(s->name, sizeof s->name, "script");
    pcg_seed(&s->rng, seed);
    s->L = lua_newstate(script_alloc, s);
    if (!s->L) {
        log_msg(LOG_WARN, "script: no memory for a script's state (%zu bytes allowed)", s->memory_cap);
        free(s);
        return nullptr;
    }
    memcpy(lua_getextraspace(s->L), &s, sizeof s);
    lua_atpanic(s->L, script_panic);
    lua_pushcfunction(s->L, script_open);
    if (lua_pcall(s->L, 0, 0, 0) != LUA_OK) {
        log_msg(LOG_WARN, "script: its sandbox could not be made: %s", lua_tostring(s->L, -1));
        script_close(s);
        return nullptr;
    }
    return s;
}

extern "C" void script_close(Script *s)
{
    if (!s)
        return;
    if (s->L)
        lua_close(s->L);
    free(s);
}

extern "C" int script_load(Script *s, const char *name, const char *text, size_t len)
{
    snprintf(s->name, sizeof s->name, "%s", name && *name ? name : "script");
    Run r = {name, text, len, nullptr, 0, 1, 0};
    return script_run(s, &r);
}

extern "C" int script_call(Script *s, const char *name, const int64_t *args, int nargs)
{
    Run r = {name, nullptr, 0, args, nargs < 0 ? 0 : nargs, 0, 0};
    return script_run(s, &r);
}

extern "C" int script_results(Script *s)
{
    return s->results;
}

static int result_slot(Script *s, int i)
{
    return i >= 0 && i < s->results ? i + 2 : 0;
}

extern "C" int script_result_type(Script *s, int i)
{
    int at = result_slot(s, i);
    if (!at)
        return SCRIPT_NIL;
    switch (lua_type(s->L, at)) {
    case LUA_TNIL:
        return SCRIPT_NIL;
    case LUA_TBOOLEAN:
        return SCRIPT_BOOLEAN;
    case LUA_TNUMBER:
        return lua_isinteger(s->L, at) ? SCRIPT_INTEGER : SCRIPT_NUMBER;
    case LUA_TSTRING:
        return SCRIPT_STRING;
    default:
        return SCRIPT_OTHER;
    }
}

extern "C" int64_t script_result_int(Script *s, int i)
{
    int at = result_slot(s, i);
    if (at && lua_type(s->L, at) == LUA_TBOOLEAN)
        return lua_toboolean(s->L, at);
    return at && lua_type(s->L, at) == LUA_TNUMBER ? (int64_t)lua_tointeger(s->L, at) : 0;
}

extern "C" double script_result_number(Script *s, int i)
{
    int at = result_slot(s, i);
    return at && lua_type(s->L, at) == LUA_TNUMBER ? (double)lua_tonumber(s->L, at) : 0.0;
}

extern "C" const char *script_result_string(Script *s, int i)
{
    int at = result_slot(s, i);
    return at && lua_type(s->L, at) == LUA_TSTRING ? lua_tostring(s->L, at) : nullptr;
}

extern "C" int script_open_classic(Script *s)
{
    lua_State *L = s->L;
    lua_settop(L, 0);
    s->results = 0;
    s->error[0] = 0;
    s->over_memory = 0;
    lua_pushcfunction(L, classic_open);
    if (lua_pcall(L, 0, 0, 0) == LUA_OK)
        return SCRIPT_OK;
    set_error(s, "%s: the table classic could not be made: %s", s->name, lua_tostring(L, -1));
    log_msg(LOG_WARN, "script: %s", s->error);
    lua_settop(L, 0);
    return s->over_memory ? SCRIPT_ERR_MEMORY : SCRIPT_ERR_RUN;
}

extern "C" const char *script_error(Script *s)
{
    return s->error;
}

extern "C" size_t script_memory(Script *s)
{
    return s->memory_used;
}

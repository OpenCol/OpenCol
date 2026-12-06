/* run.cpp -- running the game's main (load.h). */
#define MSC_IMPL
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdexcept>
#include <string>
#include <vector>
#include "port.h"
#include "politics/politics.h"
#include "start/start.h"
#include "load.h"
#include "run.h"
#include "debug_env.h"
#include "fiber.h"
#include "i18n.h"
#include "../platform/backend.h"
#include "crash.h"
#include "projection.h"
#include "lib/lib.h"

void msc_files_reset(void); /* msc.cpp */

static PortCheckpoint s_checkpoint;
static const char *s_stall = "";
uint32_t g_rand_calls;

extern "C" void port_set_checkpoint(PortCheckpoint cb)
{
    s_checkpoint = cb;
}

static int s_stop;
static int s_restart;
static const char *s_restart_arg;

extern "C" void port_restart_request(void)
{
    s_restart = 1;
}

extern "C" void port_restart_request_arg(const char *arg)
{
    s_restart = 1;
    s_restart_arg = arg;
}

extern "C" const char *port_restart_arg(void)
{
    const char *r = s_restart_arg;
    s_restart_arg = nullptr;
    return r;
}

extern "C" int port_restart_wanted(void)
{
    int r = s_restart;
    s_restart = 0;
    return r;
}

/* opencol: the map the game was started on from the map editor's Play This Map, which outlives
 * the program's run (Return to Map Editor runs it again) */
static char s_editor_map[DOS_NAME_MAX];
static int s_to_editor;
static char s_map_file[DOS_NAME_MAX]; /* port_map_file's whole name */

extern "C" void port_map_file_set(const char *name)
{
    snprintf(s_map_file, sizeof s_map_file, "%s", name);
    size_t n = strlen(s_map_file); /* g_map_file: its bytes and the 0, as strcpy writes a name that fits */
    if (n > sizeof g_map_file - 1)
        n = sizeof g_map_file - 1;
    memcpy(g_map_file, s_map_file, n);
    g_map_file[n] = 0;
}

extern "C" const char *port_map_file(void)
{
    if (s_map_file[0] && strncmp(s_map_file, g_map_file, sizeof g_map_file - 1) == 0)
        return s_map_file;
    return g_map_file;
}

extern "C" void port_editor_map_set(const char *map)
{
    snprintf(s_editor_map, sizeof s_editor_map, "%s", map ? map : "");
}

extern "C" const char *port_editor_map(void)
{
    return s_editor_map[0] ? s_editor_map : nullptr;
}

extern "C" void port_return_to_editor_request(void)
{
    s_to_editor = 1;
    s_restart = 1;
}

extern "C" int port_return_to_editor_wanted(void)
{
    int r = s_to_editor;
    s_to_editor = 0;
    return r;
}

static int s_yield_wait;

/* OPENCOL_CRASH_TEST=KIND[@N]: the run stopped at the Nth polling place, as KIND would stop it */
static void crash_test(void)
{
    static const char *kind = debug_env(ENV_OPENCOL_CRASH_TEST);
    static long left = -1;
    if (!kind)
        return;
    if (left < 0) {
        const char *at = strchr(kind, '@');
        left = at ? atol(at + 1) : 1;
    }
    if (--left != 0)
        return;
    std::string k(kind, strcspn(kind, "@"));
    if (k == "fatal")
        port_fatal("crash test: a failed check");
    if (k == "stall")
        throw PortStall{"crash test: a routine the port does not have"};
    if (k == "throw")
        throw std::runtime_error("crash test: an exception");
    if (k == "error")
        fatal_error(-60, 2, 1, 123456, 0); /* memory.cpp's: no room for an allocation */
    if (k == "kill")
        abort();
}

extern "C" void port_yield(int wait_ms)
{
    crash_test();
    if (!fiber_running()) {
        backend_host(wait_ms);
        return;
    }
    s_yield_wait = wait_ms;
    fiber_yield();
    s_yield_wait = 0;
}

extern "C" int port_yield_wait(void)
{
    return s_yield_wait;
}

extern "C" void port_request_stop(void)
{
    s_stop = 1;
}

extern "C" void port_checkpoint(int kind)
{
    side_tables_check();
    /* a sync point (projection.h): the tests compare the 1 MB here, so the moved tables'
     * projections are written first, and what the callback wrote there by bytes is taken back */
    projection_checkpoint_before();
    if (s_checkpoint)
        s_checkpoint(kind, g_rand_calls);
    projection_checkpoint_after();
    if (s_stop)
        throw PortStall{"stopped at a checkpoint"};
}

extern "C" uint32_t port_rand_calls(void)
{
    return g_rand_calls;
}

extern "C" const char *port_stall_reason(void)
{
    return s_stall;
}

extern "C" int port_run(const char *game_dir, const char *write_dir, int argc, const char **argv)
{
    dos_set_dirs(game_dir, write_dir);
    i18n_folders_set(); /* a translator's LANG.po in them (i18n.h) */
    msc_files_reset();
    g_rand_calls = 0;
    s_stop = 0;
    /* argv lives in the original's memory: the strings in the stack area's pool, the array of
     * near pointers after them (main's argv is a near char **) */
    std::vector<char *> args;
    for (int i = 0; i < argc; i++)
        args.push_back((char *)mem_near(mem_copy_string(argv[i])));
    args.push_back(nullptr);
    projection_run_start(); /* a sync point (projection.h): the run's start, and its end below */
    int r = 0;
    try {
        viceroy_main((int16_t)argc, args.data());
    } catch (const PortExit &e) {
        r = e.code;
    } catch (const PortStall &e) {
        s_stall = e.what;
        r = -1000;
    }
    projection_run_end();
    return r;
}

/* ---------------------------------------------------------------- the scenario */

static int s_declare, s_allai, s_done, s_skip;

extern "C" void port_scenario(int declare, int allai)
{
    s_declare = declare;
    s_allai = allai;
    s_done = s_skip = 0;
}

extern "C" void port_scenario_hook(void)
{
    if (!(s_declare || s_allai) || s_done)
        return;
    s_done = 1;
    g_autoplay = 1; /* popups close themselves from now on */
    if (s_declare)
        revolution();           /* the declaration and the war's start */
    for (int n = 0; n < 4; n++) /* a human nation to the computer; one out stays out */
        if (nation_is_human(n))
            g_nation_text[n].control = 1;
    s_skip = 1;
}

extern "C" int port_skip_human_turn(void)
{
    if (!s_skip)
        return 0;
    s_skip = 0;
    return 1;
}

extern "C" void port_trace(const char *name, int a, int b, int c, int d, int e, int f)
{
    static const char *want = debug_env(ENV_PORT_TRACE);
    if (want && !strcmp(want, name))
        fprintf(stderr, "A %08x %04x %04x %04x %04x %04x %04x\n", (unsigned)platform_ticks(), a & 0xffff,
                b & 0xffff, c & 0xffff, d & 0xffff, e & 0xffff, f & 0xffff);
}

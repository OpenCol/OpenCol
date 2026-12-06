/* debug_env.cpp -- the port's switches in the environment (debug_env.h): their names, the programs
 * that read them, and what they do. */
#define MSC_IMPL /* the native C library, not the game's */
#include "debug_env.h"
#include <stdlib.h>
#include <string.h>

namespace {
struct Switch {
    const char *name;
    const char *programs;
    const char *what;
};

/* in DebugEnv's order */
const Switch s_switches[ENV_COUNT] = {
    {"PORT_SAVES", "both",
     "DIR: a copy of every saved game the game writes, as DIR/NNN_NAME.SAV in the order written "
     "(tests/lockstep compares them with the original's)"},
    {"PORT_KEYLOG", "headless", "1: every key and mouse step to stderr, with the functions that read it"},
    {"PORT_RANDLOG", "both",
     "FILE[,TICK]: every rand() with its callers, from the tick TICK on (compare with oracle.py --randlog)"},
    {"PORT_TICKLOG", "both", "LO,HI: the tick reads between those ticks, with their callers"},
    {"PORT_TRACE", "both",
     "NAME: the arguments of each port_trace(NAME, ...) (compare with oracle.py --trace)"},
    {"OPENCOL_IDLE_STOP", "headless", "N: end the run N keyboard polls after the key script's last step"},
    {"OPENCOL_SHOT", "both",
     "headless FILE.ppm: the screen when the run ends; opencol PREFIX: PREFIX-0001.png every "
     "OPENCOL_SHOT_EVERY seconds and PREFIX-last.png at the end"},
    {"OPENCOL_SHOTS", "headless", "PREFIX: the screen before every key, PREFIX-0000.ppm, ..."},
    {"OPENCOL_SHOT_EVERY", "opencol", "SECONDS between OPENCOL_SHOT's screenshots (5)"},
    {"OPENCOL_SHOT_SCALE", "opencol", "N: the screenshots' scale (2)"},
    {"OPENCOL_SCRIPT", "opencol",
     "input, in order: wait:MS key:NAME (an SDL scancode name, shift+ ctrl+ alt+ before it) move:X,Y "
     "click:X,Y rclick:X,Y down:B up:B shot[:NAME] winshot:NAME size:W,H wmove:X,Y pmove:X,Y mdown mup ldown "
     "lup "
     "pwheel:N pinch:N quit"},
    {"OPENCOL_RECORD", "opencol",
     "FILE (with --virtual-clock and --seed): what the player does, as a key script the original "
     "replays (oracle.py run ... --script)"},
    {"OPENCOL_SCALE", "opencol", "N: the window's first UI scale"},
    {"OPENCOL_CANVAS_TRAP", "both",
     "1: the wide view's canvases unreadable by segment: code addressing one stops, with its callers"},
    {"OPENCOL_CANVAS_SELFTEST", "both",
     "N: the wide view's canvas against the DOS port on N random operations, then exit (gate step)"},
    {"SELFTEST_DEBUG", "both", "1: the canvas selftest reports every operation"},
    {"OPENCOL_CLASSIC_CHECK", "both",
     "1: stop at the first use of what only a raised limit needs (docs/limits-plan.md), naming it; "
     "the lockstep and golden replays set it"},
    {"OPENCOL_INDEX_CHECK", "both",
     "1: every square's first unit, from the port's index (unit_first_at), compared with the "
     "original's scan of every unit; the lockstep and golden replays set it"},
    {"OPENCOL_TABLE_CHECK", "both",
     "1: at every checkpoint, each side table's rows against its table's count (side_tables.h); "
     "the lockstep, golden and rules replays set it"},
    {"OPENCOL_PROJECTION_TRAP", "both",
     "1: the projections of the tables moved out of the original's memory (projection.h) poisoned "
     "between two sync points, so that the game reading one by address parts from the original's, "
     "and a write by address stops the run at the next sync point, naming the table; the lockstep, "
     "golden and rules replays set it"},
    {"OPENCOL_DRAW_CHECK", "both",
     "1: stop at a draw that changes the game's state (draw_check.h); report: list each such draw and "
     "the first global it changed, once (docs/render-plan.md)"},
    {"OPENCOL_CRASH_TEST", "opencol",
     "KIND[@N]: stop the run at the Nth polling place (1) to see its crash report (crash.h): fatal (a "
     "failed check), stall, throw, error (the game's out-of-memory error), or kill (no report: the next "
     "start finds the run's marker)"},
    {"OPENCOL_DECISIONS", "both",
     "FILE (- for stderr): every question the player is asked, what it was about and the answer, a "
     "line each (decisions.h, docs/decisions-plan.md)"},
    {"OPENCOL_VILLAGE_NOTES", "both",
     "1: the sidebar draws what your nation was told at a village (village_notes.h); opencol's own "
     "switch is Settings > Interface"},
    {"OPENCOL_CONGRESS_DETAILS", "both",
     "1: the Founding Father choice shows a card for each candidate (congress_choice.h); opencol's "
     "own switch is Settings > Interface"},
    {"OPENCOL_TURN_REPORT", "both",
     "1: the colonies' turn messages kept for one page, the Turn Report, not a popup each "
     "(turn_report.h); opencol's own switch is Settings > Interface"},
    {"OPENCOL_COLONY_NAME_DIE", "both",
     "1: the founding name box has a die for another random free name, and a computer player's colonies "
     "take random free names (colony_names.h); opencol's own switch is Settings > Interface"},
    {"OPENCOL_ROUTE_NOTICE", "both",
     "1: a human's unit that leaves its trade route says so on the message line, and why "
     "(route_notice.h); opencol's own switch is Settings > Interface"},
    {"OPENCOL_PATH_PREVIEW", "both",
     "1: work out the go-to route the map shows without Settings (with OPENCOL_DRAW_CHECK=1 a replay "
     "proves it changes nothing; path_preview.cpp)"},
    {"OPENCOL_ACTION_CURSORS", "both",
     "1: the action cursors without Settings: while a move is dragged, the pointer over the square next "
     "to the unit says what the move does (action_cursor.h)"},
    {"OPENCOL_CURSOR_SELFTEST", "both",
     "1: every move is classified by the action cursors before it is made; the classifier must leave the "
     "memory as it was and agree with what the move did, else the run stops (a summary at exit)"},
    {"OPENCOL_WORLD_LOG", "opencol",
     "1: each time the world view draws the map, its size and how long it took"},
    {"OPENCOL_WORLD_SELFTEST", "both",
     "N: the world view on without Settings and without its camera, checked each time it drew and every "
     "Nth time human_input's loop comes by: its picture against one drawn whole, its background against its "
     "picture, and each "
     "slide's picture on its way (a summary at exit, its failures counted)"},
    {"OPENCOL_MAP_GENERATOR", "both",
     "NAME: a new game's New World made by another generator (mapgen.h): original (the default), "
     "classic-cpp (the original's through the generators' interface), or a script's path, FILE.lua, "
     "whose generate() makes it (docs/proposals/map-generators.md); not yet a player's option"},
};
} // namespace

const char *debug_env(DebugEnv e)
{
    return getenv(s_switches[e].name);
}

bool debug_env_on(DebugEnv e)
{
    const char *v = debug_env(e);
    return v && *v && strcmp(v, "0") != 0;
}

void debug_env_help(FILE *f)
{
    fprintf(f,
            "OpenCol reads these variables, for the tests and for runs nobody watches\n"
            "(\"both\": opencol and opencol-headless):\n\n");
    for (const Switch &s : s_switches)
        fprintf(f, "  %-24s %-9s %s\n", s.name, s.programs, s.what);
}

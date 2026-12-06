/* debug_env.h -- the port's switches in the environment: for the tests, and for runs nobody watches.
 *
 * Every variable the port reads is named here once, with what it does (debug_env.cpp), and is
 * read through debug_env(ENV_...): `opencol --help-env` (or opencol-headless) prints the table.
 * A new switch is a new line in both files, never a getenv of its own. The game's own
 * environment (COLONIZE=MULTI, read through the game's getenv) is not one of these. */
#ifndef PORT_DEBUG_ENV_H
#define PORT_DEBUG_ENV_H
#include <stdio.h>

enum DebugEnv {
    ENV_PORT_SAVES,               /* the tests: keep every saved game the game writes */
    ENV_PORT_KEYLOG,              /* log each key and mouse step with its caller */
    ENV_PORT_RANDLOG,             /* log every rand() with its callers */
    ENV_PORT_TICKLOG,             /* log the tick reads in a range */
    ENV_PORT_TRACE,               /* log one function's arguments (port_trace) */
    ENV_OPENCOL_IDLE_STOP,        /* end a scripted run N polls after its last key */
    ENV_OPENCOL_SHOT,             /* screenshots */
    ENV_OPENCOL_SHOTS,            /* the screen before every key (headless) */
    ENV_OPENCOL_SHOT_EVERY,       /* opencol: seconds between screenshots */
    ENV_OPENCOL_SHOT_SCALE,       /* opencol: the screenshots' scale */
    ENV_OPENCOL_SCRIPT,           /* opencol: scripted input */
    ENV_OPENCOL_RECORD,           /* opencol: record a session as a key script */
    ENV_OPENCOL_SCALE,            /* opencol: the window's first UI scale */
    ENV_OPENCOL_CANVAS_TRAP,      /* the wide view: stop at code addressing a canvas by segment */
    ENV_OPENCOL_CANVAS_SELFTEST,  /* the wide view: canvas against DOS port, N operations */
    ENV_SELFTEST_DEBUG,           /* the canvas selftest: report every operation */
    ENV_OPENCOL_CLASSIC_CHECK,    /* stop at what only a raised limit needs (the corpus replays) */
    ENV_OPENCOL_INDEX_CHECK,      /* the square index against the original's scan (the corpus replays) */
    ENV_OPENCOL_TABLE_CHECK,      /* the side tables' lengths against the original's counts */
    ENV_OPENCOL_PROJECTION_TRAP,  /* poison the moved tables' projections between sync points */
    ENV_OPENCOL_DRAW_CHECK,       /* a draw changes no game state (docs/render-plan.md) */
    ENV_OPENCOL_CRASH_TEST,       /* opencol: stop the run on purpose, to see its crash report */
    ENV_OPENCOL_DECISIONS,        /* log every question the player is asked (decisions.h) */
    ENV_OPENCOL_VILLAGE_NOTES,    /* the sidebar draws the village notes (village_notes.h) */
    ENV_OPENCOL_CONGRESS_DETAILS, /* the Congress choice's cards (congress_choice.h) */
    ENV_OPENCOL_TURN_REPORT,      /* the colonies' turn messages on one page (turn_report.h) */
    ENV_OPENCOL_COLONY_NAME_DIE,  /* the founding name box's die (colony_names.h) */
    ENV_OPENCOL_ROUTE_NOTICE,     /* a unit leaving its trade route says why (route_notice.h) */
    ENV_OPENCOL_PATH_PREVIEW,     /* work out the go-to route without Settings (path_preview.cpp) */
    ENV_OPENCOL_ACTION_CURSORS,   /* the action cursors without Settings (action_cursor.h) */
    ENV_OPENCOL_CURSOR_SELFTEST,  /* every move predicted by the action cursors, then checked */
    ENV_OPENCOL_WORLD_LOG,        /* opencol: the world view's draws and their time */
    ENV_OPENCOL_WORLD_SELFTEST,   /* the world view checked against a full draw, its slides followed */
    ENV_OPENCOL_MAP_GENERATOR,    /* build_map(0)'s New World by another generator (mapgen.h) */
    ENV_COUNT
};

/* the variable's value, or NULL when it is not set */
const char *debug_env(DebugEnv e);
/* a switch that is on or off: set, and neither empty nor "0" */
bool debug_env_on(DebugEnv e);
/* the table: each variable, the programs that read it, and what it does */
void debug_env_help(FILE *f);
#endif

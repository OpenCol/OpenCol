/* script.h -- Lua scripts run in a sandbox (script.cpp, docs/scripting.md).
 *
 * A script may come from a download, so it is untrusted: it gets Lua's base (without load,
 * loadfile, dofile and collectgarbage), string (without dump), table, math (without random and
 * randomseed) and utf8, and nothing else: no files, no clock, no system, no require. Only text is
 * loaded, never precompiled bytecode. Its memory is capped and its run counted in VM
 * instructions: over either, it stops with an error, and the program goes on.
 *
 * Its chance is its own: `rng:int(lo, hi)` and `rng:chance(pct)`, a PCG32 seeded by the caller.
 * It never draws from the original's rand() nor from random_streams.h, so running a script
 * changes nothing of the classic game.
 *
 *     Script *s = script_new(nullptr, seed);              // the defaults' limits
 *     if (script_load(s, "pangaea.lua", text, len) == SCRIPT_OK
 *         && script_call(s, "generate", args, 2) == SCRIPT_OK)
 *         n = script_result_int(s, 0);
 *     else
 *         show(script_error(s));                           // also in OPENCOL.LOG
 *     script_close(s);
 *
 * script.cpp is the only file of OpenCol that includes Lua's headers. Plain C types here. */
#ifndef PORT_SCRIPT_H
#define PORT_SCRIPT_H
#include <stddef.h>
#include <stdint.h>

#define SCRIPT_MEMORY_DEFAULT       (64u << 20)  /* bytes: a script's whole heap */
#define SCRIPT_INSTRUCTIONS_DEFAULT 500000000ull /* VM instructions a load or a call may run */
#define SCRIPT_PRINT_DEFAULT        (64u << 10)  /* bytes print() may write to the log, in all */

typedef struct Script Script;

/* a script's limits; 0 in a field is its default */
typedef struct ScriptLimits {
    uint64_t instructions; /* per script_load or script_call, counted in steps of 1000 */
    uint32_t memory;       /* bytes */
    uint32_t print;        /* bytes */
} ScriptLimits;

/* what a load or a call ended with */
enum ScriptStatus {
    SCRIPT_OK,
    SCRIPT_ERR_SYNTAX,   /* the text is not Lua */
    SCRIPT_ERR_BYTECODE, /* precompiled Lua, refused */
    SCRIPT_ERR_RUN,      /* an error while it ran (Lua's error(), a nil indexed, ...) */
    SCRIPT_ERR_MEMORY,   /* over its memory */
    SCRIPT_ERR_BUDGET,   /* over its instructions */
    SCRIPT_ERR_FUNCTION  /* no function of that name */
};

/* a result's type */
enum ScriptType { SCRIPT_NIL, SCRIPT_BOOLEAN, SCRIPT_INTEGER, SCRIPT_NUMBER, SCRIPT_STRING, SCRIPT_OTHER };

#ifdef __cplusplus
extern "C" {
#endif
/* a new sandboxed state (limits null: the defaults), its rng seeded with seed; null when there is
 * no memory for it */
Script *script_new(const ScriptLimits *limits, uint64_t seed);
/* the state closed, its memory freed (null: nothing) */
void script_close(Script *s);

/* text (len bytes, not bytecode) loaded under the chunk name name ("pangaea.lua", which errors
 * name) and run: its top level defines what it defines. When it returns a table, script_call
 * finds its functions there first. Its results are the results (script_result_*) */
int script_load(Script *s, const char *name, const char *text, size_t len);
/* the function name (a field of the table the script returned, else a global) called with nargs
 * integers; its results are the results */
int script_call(Script *s, const char *name, const int64_t *args, int nargs);

/* the last load's or call's results: how many, and the i-th's (0 the first) type and value. A
 * string is the script's, good until the next load, call or close; null when not a string */
int script_results(Script *s);
int script_result_type(Script *s, int i);
int64_t script_result_int(Script *s, int i);
double script_result_number(Script *s, int i);
const char *script_result_string(Script *s, int i);

/* the table `classic` opened in s, for a map generator that build_map(0) runs (mapgen.h,
 * docs/scripting.md): the original's generation calls, its rand() among them, which work only
 * while that generator runs, and C's integer arithmetic (i16, i8, div, mod, sar), which work
 * always. SCRIPT_OK, or what stopped it (no memory) */
int script_open_classic(Script *s);

/* the last load's or call's error for the player, one line ("pangaea.lua:12: attempt to index a
 * nil value"); "" when it ended well. The log has it too, with the script's stack */
const char *script_error(Script *s);
/* the bytes the state uses now */
size_t script_memory(Script *s);
#ifdef __cplusplus
}
#endif
#endif

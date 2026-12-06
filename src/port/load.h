/* load.h -- starting the port (load.cpp, run.cpp). */
#ifndef PORT_LOAD_H
#define PORT_LOAD_H
#include <stdint.h>

extern "C" {
/* g_mem as DOS leaves it after loading the player's VICEROY.EXE with its PSP at `psp`, memory
 * ending at segment `top` (A000 for 640 KB). 0, or a negative error. */
int port_load(const char *exe_path, uint16_t psp, uint16_t top);

/* Run the game's main with these arguments (argv[0] is the program's name): the game reads its
 * files from `game_dir` and writes into `write_dir`. Returns the exit code; -1000 when the run
 * stalled (port_stall_reason says why). */
int port_run(const char *game_dir, const char *write_dir, int argc, const char **argv);
const char *port_stall_reason(void);

/* A checkpoint: called at the original's checkpoint places (kind 1 indian_turns, kind 2
 * new_turn_bookkeeping, as tests/oracle's hooks) with the count of rand() calls so far. */
typedef void (*PortCheckpoint)(int kind, uint32_t rand_calls);
void port_set_checkpoint(PortCheckpoint cb);
void port_checkpoint(int kind);
void port_screens(int on);    /* headless.cpp: kind 3 checkpoints at each input step */
void port_request_stop(void); /* from a checkpoint callback: end the run there */
/* opencol's Exit to Main Menu: the game ends as Exit to DOS ends it, then main.cpp loads the
 * program again and runs it; port_restart_wanted says so once */
void port_restart_request(void);
int port_restart_wanted(void);
/* the same, the program run again with one more switch (the war won: -W, play_closing); and that
 * switch, once, or NULL */
void port_restart_request_arg(const char *arg);
const char *port_restart_arg(void);
/* opencol: the map a game was started on from the map editor (Play This Map), or NULL; and
 * Return to Map Editor: the program runs again (port_restart_request), into the editor with that
 * map (port_return_to_editor_wanted, once) */
void port_editor_map_set(const char *map);
const char *port_editor_map(void);
void port_return_to_editor_request(void);
int port_return_to_editor_wanted(void);
uint32_t port_rand_calls(void);
/* PORT_TRACE=name: a traced function's first argument words, as tests/oracle's --trace logs them */
void port_trace(const char *name, int a, int b, int c, int d, int e, int f);
/* The scenario, as tests/oracle's hooks: at buy_mercs, once -- autoplay on, revolution() if
 * declare, every human nation handed to the computer -- then that human_turn skipped. */
void port_scenario(int declare, int allai);
void port_scenario_hook(void);
int port_skip_human_turn(void);
}
#endif

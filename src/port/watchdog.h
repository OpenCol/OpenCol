/* watchdog.h -- a time limit on what this thread runs (watchdog.cpp): script.cpp's scripts.
 *
 * Armed, it waits on a thread of its own. When the time is up (the paused time not counted), it
 * calls fire(arg) once, while the armed thread is stopped wherever it was: on POSIX in a signal
 * handler on that thread (pthread_kill), on Windows on the watchdog's thread while that thread is
 * suspended. So fire may do only what is safe at any point of the armed thread: set a flag, or
 * Lua's lua_sethook, which Lua allows "during a signal" (lua.c stops a script on Ctrl-C so).
 *
 *     if (watchdog_arm(5000, stop_it, s) == 0) { ... run ...; watchdog_disarm(); }
 *
 * One thread is armed at a time; arming while one is (another thread, or a run inside a run)
 * fails, and the caller uses its own limit. Nothing here allocates once the thread is made. */
#ifndef PORT_WATCHDOG_H
#define PORT_WATCHDOG_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*WatchdogFire)(void *arg);

/* armed for this thread: fire(arg) after ms milliseconds of it. 0 armed; -1 not (one is armed
 * already, or the watchdog's thread could not be made) */
int watchdog_arm(uint32_t ms, WatchdogFire fire, void *arg);
/* this thread's arming ended: fire is not called from now on (one fired already stays done) */
void watchdog_disarm(void);
/* the time from pause to resume is not counted (the game's own work inside a run: its loading
 * screen). Only the armed thread's calls count; they nest */
void watchdog_pause(void);
void watchdog_resume(void);

#ifdef __cplusplus
}
#endif

#endif

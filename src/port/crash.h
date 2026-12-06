/* crash.h -- when opencol cannot go on: a report the player can attach to a bug report (crash.cpp).
 *
 * A run that stops on an error writes CRASH-YYYYMMDD-HHMMSS.txt beside OPENCOL.LOG (log.h): what
 * stopped it, which OpenCol on which system, the game's date, its rule options (rules.h) and the
 * last save written, the native stack (a module and an offset per frame: the release's symbols,
 * kept in CI, name them), and the log's last lines. The player is told where it is. A run that
 * ends without a report -- killed, hung, or a crash no check saw -- leaves its marker (OPENCOL.RUN)
 * behind: the next start writes the report from that run's log instead.
 *
 * Only a program with a player's folder writes any of it (crash_open); the tests' program says what
 * stopped it on stderr, as before. */
#ifndef PORT_CRASH_H
#define PORT_CRASH_H

/* the reports' folder (the player's), before log_open turns the last run's log over: a marker left by
 * a run that ended without a report is reported now, from OPENCOL.LOG; this run's marker written. The
 * clean exit's crash_closed is registered with atexit */
void crash_open(const char *dir);
/* the run ended as it should: its marker removed */
void crash_closed(void);
/* the game's folder and the saved games', for the report */
void crash_folders(const char *game, const char *save);
/* a save was written (svx.cpp, saves.cpp): the report names the last */
void crash_note_save(const char *name);

/* the run stops on what ("an error of the game's": the player reads "OpenCol stopped on WHAT."), and
 * detail (the error's text, may be ""). Logged (LOG_ERROR: stderr too), the report written, the player
 * told; once a run. The caller then stops the program as it did before */
void crash_report(const char *what, const char *detail);

/* the port cannot go on (a check failed, the original's memory is not what it should be): the
 * message (printf's format) on stderr and in the log with the native stack, a report, abort() */
void port_fatal(const char *fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(__printf__, 1, 2), noreturn))
#endif
    ;
#endif

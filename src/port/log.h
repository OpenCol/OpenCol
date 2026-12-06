/* log.h -- opencol's log: one record of what happened in this run (log.cpp).
 *
 * The log takes lines from anywhere: the game's messages as the player saw them (log_popup, from
 * Popup_exec), what the game wrote to its standard output (an error's text: the original printed it
 * on the DOS screen as it stopped), and the port's own notes (log_msg), which went to stderr alone
 * before -- and a Windows release has no stderr. Each line is kept in memory (the last LOG_KEEP, which
 * a crash report copies: crash.h) and written to OPENCOL.LOG in the player's folder (log_open; the
 * tests' program writes none).
 *
 * Nothing here writes the game's memory: the hooks copy what they read. Plain C types here: the
 * game's files include it, whose names (printf, min) are the MSC library's. */
#ifndef PORT_LOG_H
#define PORT_LOG_H
#include <stdint.h>

struct DosPopup;

enum LogCat {
    LOG_GAME,  /* a message the game showed the player */
    LOG_DATE,  /* the date over the game's messages that follow it */
    LOG_OUT,   /* a line the game wrote to its standard output or error */
    LOG_PORT,  /* the port's own notes */
    LOG_WARN,  /* the port's trouble: also on stderr, as "opencol: TEXT" */
    LOG_ERROR, /* the port cannot go on: also on stderr, as TEXT (crash.h) */
    LOG_COUNT
};

/* a line for the log (printf's format). Any thread (the sound card's) */
void log_msg(LogCat cat, const char *fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(__printf__, 2, 3)))
#endif
    ;
/* the log file: OPENCOL.LOG in dir, the two before it kept as OPENCOL.LOG.1 and .2 (a crash's log
 * survives the next starts). Its first lines say which OpenCol on which system; the lines logged
 * before it are written to it at once */
void log_open(const char *dir);
const char *log_path(void); /* "" when none */

/* Popup_exec: popup p was shown and closed with p->result. A message while a game is played
 * (lines of text, no edit field) is logged with the choice taken */
void log_popup(DosPopup *p);
/* dos_write to handle 1 or 2: the game's text, logged a line at a time */
void log_game_output(const void *buf, unsigned n);
/* the game set the text mode (int 10h, mode 3): it leaves for DOS, as it does before its error's text */
void log_text_mode(void);
/* the game's output lines since it last set the text mode: an error's text when it exits with 3 (its
 * debug keys in the demo exit with 3 too, and write nothing) */
uint32_t log_game_output_lines(void);

/* ---- for a crash report (crash.cpp): each fills out (size bytes, NUL-terminated, cut to fit) */
/* the last n lines as the file has them, oldest first */
void log_tail(char *out, unsigned size, int n);
/* the last n lines the game wrote to its output, oldest first */
void log_game_output_tail(char *out, unsigned size, int n);
/* which OpenCol on which system: "OpenCol 0.5.1 (macOS 25.5.0 arm64, clang 17.0.0)" */
const char *log_build_line(void);
/* text with the player's home folder written as ~ (a report names no user) */
void log_shorten(const char *text, char *out, unsigned size);
#endif

/* crash.cpp -- crash reports (crash.h). */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <exception>
#include <string>
#include <vector>
#include "port.h"
#include "data/data.h"
#include "../platform/backend.h"
#include "crash.h"
#include "host_os.h"
#include "log.h"

namespace {

enum { TAIL_LINES = 300 }; /* the log's lines a report copies */

std::string s_dir;    /* the player's folder; "": no reports */
std::string s_marker; /* OPENCOL.RUN */
std::string s_game, s_save, s_last_save;
bool s_reported;

std::string stamp(const char *fmt)
{
    time_t t = time(nullptr);
    char buf[32];
    strftime(buf, sizeof buf, fmt, localtime(&t));
    return buf;
}

std::string shortened(const std::string &s)
{
    std::vector<char> buf(s.size() * 2 + 64);
    log_shorten(s.c_str(), buf.data(), (unsigned)buf.size());
    return buf.data();
}

/* the file's last n lines */
std::string file_tail(const std::string &path, int n)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return "";
    std::string s;
    char chunk[4096];
    size_t got;
    while ((got = fread(chunk, 1, sizeof chunk, f)) > 0) {
        s.append(chunk, got);
        if (s.size() > (1u << 20))
            s.erase(0, s.size() - (1u << 19)); /* the end is what counts */
    }
    fclose(f);
    size_t at = s.size();
    for (int i = 0; i <= n && at != std::string::npos && at > 0; i++)
        at = s.rfind('\n', at - 1);
    return at == std::string::npos || at == 0 ? s : s.substr(at + 1);
}

/* CRASH-YYYYMMDD-HHMMSS.txt in the player's folder, a name no report has yet */
std::string new_report_path(void)
{
    std::string base = s_dir + "/CRASH-" + stamp("%Y%m%d-%H%M%S");
    std::string path = base + ".txt";
    for (int i = 2; i < 100; i++) {
        FILE *f = fopen(path.c_str(), "rb");
        if (!f)
            break;
        fclose(f);
        path = base + "-" + std::to_string(i) + ".txt";
    }
    return path;
}

bool write_file(const std::string &path, const std::string &text)
{
    FILE *f = fopen(path.c_str(), "wb");
    if (!f)
        return false;
    bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    return fclose(f) == 0 && ok;
}

std::string file_name(const std::string &path)
{
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

/* the game's date and whose turn, read from its memory (nothing called: the memory may be wrong) */
std::string game_state(void)
{
    if (!g_game.game_in_progress)
        return "no game in progress";
    char buf[128];
    snprintf(buf, sizeof buf, "%s %d, turn %d, nation %d to move", g_game.season ? "autumn" : "spring",
             (int)g_game.year, (int)g_game.turn_counter, (int)g_game.turn_nation);
    return buf;
}

/* the player told where the report is */
void tell(const std::string &headline, const std::string &detail, const std::string &path)
{
    std::string text = headline + (detail.empty() ? "" : "\n\n" + detail) + "\n\nA report was saved as "
        + file_name(path) + " in\n" + s_dir
        + "\n\nPlease attach it, with OPENCOL.LOG from the same folder, when you report the problem.";
    backend_crash_message(text.c_str(), path.c_str());
}

void on_terminate(void)
{
    std::string what = "an exception of a kind the port does not know";
    if (std::exception_ptr e = std::current_exception()) {
        try {
            std::rethrow_exception(e);
        } catch (const std::exception &x) {
            what = x.what();
        } catch (...) {
        }
    } else
        what = "std::terminate";
    crash_report("an error it did not expect", what.c_str());
    abort();
}

} // namespace

void crash_open(const char *dir)
{
    s_dir = dir;
    s_marker = s_dir + "/OPENCOL.RUN";
    if (FILE *f = fopen(s_marker.c_str(), "rb")) {
        char buf[512] = "";
        size_t n = fread(buf, 1, sizeof buf - 1, f);
        buf[n] = 0;
        fclose(f);
        long pid = 0;
        const char *p = strstr(buf, "pid ");
        if (p)
            pid = atol(p + 4);
        if (!host_pid_alive(pid) || pid == host_pid()) {
            /* that run ended without a report: its log says how far it got */
            std::string path = new_report_path();
            std::string text =
                std::string("OpenCol did not close properly: the run below ended without a report.\n"
                            "(It was stopped from outside, it hung, or it crashed where no check saw "
                            "it.)\n\nThat run:\n")
                + buf + "\nThis run: " + log_build_line() + "\nFound: " + stamp("%Y-%m-%d %H:%M:%S")
                + "\n\nThe end of that run's log (OPENCOL.LOG.1 after this start):\n"
                + file_tail(s_dir + "/OPENCOL.LOG", TAIL_LINES);
            if (write_file(path, shortened(text))) {
                log_msg(LOG_WARN, "the last run ended without a report: %s", file_name(path).c_str());
                tell("OpenCol did not close properly the last time it ran.", "", path);
            }
        } else
            log_msg(LOG_PORT, "another OpenCol runs (process %ld)", pid);
    }
    std::string marker = "pid " + std::to_string(host_pid()) + "\nversion " + opencol_version() + "\nstarted "
        + stamp("%Y-%m-%d %H:%M:%S") + "\n";
    write_file(s_marker, marker);
    atexit(crash_closed);
    std::set_terminate(on_terminate);
}

void crash_closed(void)
{
    if (!s_marker.empty())
        remove(s_marker.c_str());
}

void crash_folders(const char *game, const char *save)
{
    s_game = game ? game : "";
    s_save = save ? save : "";
}

void crash_note_save(const char *name)
{
    s_last_save = name;
}

/* the report written and the player told: once a run, and only with a player's folder */
static void write_report(const char *what, const char *detail, const char *stack)
{
    if (s_reported || s_dir.empty())
        return;
    s_reported = true;
    static char tail[1 << 18];
    log_tail(tail, sizeof tail, TAIL_LINES);
    std::string text = std::string("OpenCol stopped on ") + what + ".\n"
        + (*detail ? std::string(detail) + "\n" : "") + "\nWhen: " + stamp("%Y-%m-%d %H:%M:%S")
        + "\nBuild: " + log_build_line() + "\nGame folder: " + s_game + "\nSaved games: " + s_save
        + "\nLast save written: " + (s_last_save.empty() ? "none this run" : s_last_save)
        + "\nThe game: " + game_state() + "\nRules: " + (*rules_text() ? rules_text() : "the original's")
        + "\n\nThe native stack where this report was written:\n" + stack
        + "\nThe log's last lines (OPENCOL.LOG has them all):\n" + tail;
    std::string path = new_report_path();
    if (!write_file(path, shortened(text))) {
        log_msg(LOG_WARN, "cannot write %s", path.c_str());
        return;
    }
    log_msg(LOG_PORT, "the report: %s", file_name(path).c_str());
    crash_closed(); /* this end is reported: the next start has nothing to say */
    tell(std::string("OpenCol stopped on ") + what + ".", detail, path);
}

void crash_report(const char *what, const char *detail)
{
    if (s_reported)
        return;
    log_msg(LOG_ERROR, "stopped on %s%s%s", what, *detail ? ": " : "", detail);
    static char stack[16384];
    host_backtrace(stack, sizeof stack, 1);
    write_report(what, detail, stack);
}

void port_fatal(const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    log_msg(LOG_ERROR, "%s", buf);
    static char stack[16384];
    host_backtrace(stack, sizeof stack, 1);
    fputs(stack, stderr);
    write_report("an internal error", buf, stack);
    abort();
}

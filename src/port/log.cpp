/* log.cpp -- opencol's log: the lines kept in memory, and OPENCOL.LOG (log.h).
 *
 * The game's text is code page 437 (the font's own order; assumed for the accented letters): the
 * log keeps it as UTF-8, so the file reads in any editor. The player's home folder is written as ~
 * in every line, so a log attached to a report names no user. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <deque>
#include <mutex>
#include <string>
#include "port.h"
#include "log.h"
#include "host_os.h"
#include "data/data.h"

namespace {

enum {
    LOG_KEEP = 5000,        /* lines kept in memory */
    LOG_FILES = 3,          /* OPENCOL.LOG and the two before it */
    LOG_FILE_MAX = 5 << 20, /* bytes: then the file is turned over, as at a start */
    OUT_KEEP = 40,          /* the game's output lines kept apart (an error's text) */
};

struct Entry {
    time_t when;
    LogCat cat;
    std::string text;
};

std::mutex s_mu; /* the log and its file: the sound card logs from the audio thread */
std::deque<Entry> s_log;
std::deque<std::string> s_out; /* the game's output lines */
uint32_t s_out_lines;
std::string s_out_part; /* the game's output line not ended yet */
FILE *s_file;
long s_file_bytes;
std::string s_path;
std::string s_home, s_home_real; /* the player's home folder, written as ~ (and as the system resolves it) */

/* the date last written over the game's messages */
int s_date_year = -1, s_date_season = -1;

const char *const s_cat_name[LOG_COUNT] = {"game", "date", "out", "port", "warn", "error"};

const char *const s_cp437[128] = {
    "Ç", "ü", "é", "â", "ä", "à", "å", "ç", "ê", "ë", "è", "ï", "î", "ì", "Ä", "Å", "É", "æ", "Æ",
    "ô", "ö", "ò", "û", "ù", "ÿ", "Ö", "Ü", "¢", "£", "¥", "₧", "ƒ", "á", "í", "ó", "ú", "ñ", "Ñ",
    "ª", "º", "¿", "⌐", "¬", "½", "¼", "¡", "«", "»", "░", "▒", "▓", "│", "┤", "╡", "╢", "╖", "╕",
    "╣", "║", "╗", "╝", "╜", "╛", "┐", "└", "┴", "┬", "├", "─", "┼", "╞", "╟", "╚", "╔", "╩", "╦",
    "╠", "═", "╬", "╧", "╨", "╤", "╥", "╙", "╘", "╒", "╓", "╫", "╪", "┘", "┌", "█", "▄", "▌", "▐",
    "▀", "α", "ß", "Γ", "π", "Σ", "σ", "µ", "τ", "Φ", "Θ", "Ω", "δ", "∞", "φ", "ε", "∩", "≡", "±",
    "≥", "≤", "⌠", "⌡", "÷", "≈", "°", "∙", "·", "√", "ⁿ", "²", "■", " "};

/* the game's text as UTF-8; marks: its hot-key (~) and highlight ({ }) marks left out */
std::string from_game(const char *s, size_t n, bool marks)
{
    std::string out;
    for (size_t i = 0; i < n && s[i]; i++) {
        unsigned char c = (unsigned char)s[i];
        if (marks && (c == '~' || c == '{' || c == '}'))
            continue;
        if (c >= 0x80)
            out += s_cp437[c - 0x80];
        else if (c >= 0x20 || c == '\t')
            out += (char)c;
    }
    return out;
}

std::string from_game(const char *s)
{
    return from_game(s, (size_t)-1, true);
}

std::string home_dir(void)
{
#ifdef _WIN32
    const char *h = getenv("USERPROFILE");
#else
    const char *h = getenv("HOME");
#endif
    std::string s = h ? h : "";
    while (s.size() > 1 && (s.back() == '/' || s.back() == '\\'))
        s.pop_back();
    return s.size() > 1 ? s : "";
}

std::string shorten_one(std::string s, const std::string &home)
{
    if (home.empty())
        return s;
    for (size_t at = 0; (at = s.find(home, at)) != std::string::npos;) {
        size_t end = at + home.size();
        if (end < s.size() && s[end] != '/' && s[end] != '\\') { /* /Users/ann is not /Users/anna */
            at = end;
            continue;
        }
        s.replace(at, home.size(), "~");
        at++;
    }
    return s;
}

std::string shorten(std::string s)
{
    return shorten_one(shorten_one(std::move(s), s_home), s_home_real);
}

void find_home(void)
{
    s_home = home_dir();
    s_home_real.clear();
#ifndef _WIN32
    if (!s_home.empty())
        if (char *r = realpath(s_home.c_str(), nullptr)) { /* /tmp is /private/tmp on macOS */
            if (s_home != r)
                s_home_real = r;
            free(r);
        }
#endif
}

std::string line_of(const Entry &e)
{
    struct tm tm_ = *localtime(&e.when);
    char t[16];
    snprintf(t, sizeof t, "%02d:%02d:%02d", tm_.tm_hour, tm_.tm_min, tm_.tm_sec);
    return std::string(t) + " " + s_cat_name[e.cat] + std::string(6 - strlen(s_cat_name[e.cat]), ' ')
        + e.text;
}

/* path, and the ones before it turned over: path.1 to path.2, path to path.1 */
void turn_over(const std::string &path)
{
    for (int i = LOG_FILES - 1; i > 0; i--) {
        std::string to = path + "." + std::to_string(i);
        std::string from = i == 1 ? path : path + "." + std::to_string(i - 1);
        remove(to.c_str());
        rename(from.c_str(), to.c_str());
    }
}

void file_write(const Entry &e)
{
    if (!s_file)
        return;
    std::string l = line_of(e) + "\n";
    fputs(l.c_str(), s_file);
    fflush(s_file); /* a crash keeps every line before it */
    s_file_bytes += (long)l.size();
    if (s_file_bytes > LOG_FILE_MAX) {
        fclose(s_file);
        turn_over(s_path);
        s_file = fopen(s_path.c_str(), "w");
        s_file_bytes = 0;
        if (s_file) {
            fprintf(s_file, "%s\n", "(continued from OPENCOL.LOG.1)");
            fflush(s_file);
        }
    }
}

void add(LogCat cat, std::string text)
{
    std::lock_guard<std::mutex> lock(s_mu);
    s_log.push_back({time(nullptr), cat, shorten(std::move(text))});
    if (s_log.size() > LOG_KEEP)
        s_log.pop_front();
    file_write(s_log.back());
}

void fill(char *out, unsigned size, const std::string &s)
{
    if (!size)
        return;
    size_t n = s.size() < size - 1 ? s.size() : size - 1;
    memcpy(out, s.data(), n);
    out[n] = 0;
}

} // namespace

void log_msg(LogCat cat, const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    size_t n = strlen(buf);
    while (n && buf[n - 1] == '\n')
        buf[--n] = 0;
    if (cat == LOG_WARN)
        fprintf(stderr, "opencol: %s\n", buf);
    else if (cat == LOG_ERROR)
        fprintf(stderr, "%s\n", buf);
    for (char *line = buf, *nl; line; line = nl) { /* a line of the file each */
        nl = strchr(line, '\n');
        if (nl)
            *nl++ = 0;
        if (*line)
            add(cat, line);
    }
}

const char *log_build_line(void)
{
    static std::string s;
    if (!s.empty())
        return s.c_str();
    std::string os = host_os_name(), arch, cc;
#if defined(__aarch64__) || defined(_M_ARM64)
    arch = "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
    arch = "x86-64";
#elif defined(__i386__) || defined(_M_IX86)
    arch = "x86";
#else
    arch = "?";
#endif
#if defined(__clang__)
    cc = std::string("clang ") + __clang_version__;
#elif defined(__GNUC__)
    cc = std::string("gcc ") + __VERSION__;
#else
    cc = "?";
#endif
    size_t sp = cc.find(" (");
    if (sp != std::string::npos)
        cc.resize(sp); /* "clang 17.0.0 (https://...)": the version alone */
    s = std::string("OpenCol ") + opencol_version() + " (" + os + " " + arch + ", " + cc + ")";
    return s.c_str();
}

void log_open(const char *dir)
{
    {
        std::lock_guard<std::mutex> lock(s_mu);
        find_home();
        if (s_file)
            fclose(s_file);
        std::string path = std::string(dir) + "/OPENCOL.LOG";
        turn_over(path);
        s_file = fopen(path.c_str(), "w");
        s_file_bytes = 0;
        s_path = s_file ? path : "";
        for (Entry &e : s_log) {
            e.text = shorten(e.text);
            file_write(e);
        }
    }
    time_t t = time(nullptr);
    struct tm tm_ = *localtime(&t);
    log_msg(LOG_PORT, "%s", log_build_line());
    log_msg(LOG_PORT, "started %04d-%02d-%02d %02d:%02d:%02d", tm_.tm_year + 1900, tm_.tm_mon + 1,
            tm_.tm_mday, tm_.tm_hour, tm_.tm_min, tm_.tm_sec);
}

const char *log_path(void)
{
    return s_path.c_str();
}

void log_popup(DosPopup *p)
{
    if (!g_game.game_in_progress || !p->n_lines || p->n_edits)
        return;
    if (g_game.year != s_date_year || g_game.season != s_date_season) {
        s_date_year = g_game.year;
        s_date_season = g_game.season;
        add(LOG_DATE, from_game(strings(g_season_word[g_game.season])) + " " + std::to_string(g_game.year));
    }
    std::string text;
    for (DosLine *l = p->lines; l; l = l->next) {
        std::string t = from_game((const char *)l->text);
        if (t.empty())
            continue;
        if (!text.empty())
            text += text.back() == '.' || text.back() == ':' || text.back() == '!' || text.back() == '?'
                ? "  "
                : " ";
        text += t;
    }
    if (text.empty())
        return;
    for (DosItem *it = p->items; it; it = it->next)
        if (p->n_items > 1 && it->key == p->result) {
            text += "  > " + from_game((const char *)it->text);
            break;
        }
    add(LOG_GAME, text);
}

void log_game_output(const void *buf, unsigned n)
{
    const char *s = (const char *)buf;
    for (unsigned i = 0; i < n; i++) {
        if (s[i] == '\r')
            continue;
        if (s[i] != '\n') {
            if (s_out_part.size() < 1000)
                s_out_part += s[i];
            continue;
        }
        std::string line = from_game(s_out_part.data(), s_out_part.size(), false);
        s_out_part.clear();
        if (line.find_first_not_of(' ') == std::string::npos)
            continue;
        {
            std::lock_guard<std::mutex> lock(s_mu);
            s_out.push_back(shorten(line));
            if (s_out.size() > OUT_KEEP)
                s_out.pop_front();
            s_out_lines++;
        }
        add(LOG_OUT, line);
    }
}

void log_text_mode(void)
{
    s_out_lines = 0;
}

uint32_t log_game_output_lines(void)
{
    return s_out_lines;
}

void log_tail(char *out, unsigned size, int n)
{
    std::string s;
    {
        std::lock_guard<std::mutex> lock(s_mu);
        size_t from = s_log.size() > (size_t)n ? s_log.size() - (size_t)n : 0;
        for (size_t i = from; i < s_log.size(); i++)
            s += line_of(s_log[i]) + "\n";
    }
    fill(out, size, s);
}

void log_game_output_tail(char *out, unsigned size, int n)
{
    std::string s;
    {
        std::lock_guard<std::mutex> lock(s_mu);
        size_t from = s_out.size() > (size_t)n ? s_out.size() - (size_t)n : 0;
        for (size_t i = from; i < s_out.size(); i++)
            s += s_out[i] + "\n";
    }
    fill(out, size, s);
}

void log_shorten(const char *text, char *out, unsigned size)
{
    std::lock_guard<std::mutex> lock(s_mu);
    if (s_home.empty())
        find_home();
    fill(out, size, shorten(text));
}

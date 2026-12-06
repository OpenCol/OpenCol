/* ini.cpp -- OPENCOL.INI's lines: read, changed in place, written (ini.h) */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <string>
#include <vector>
#include <filesystem>
#include "ini.h"
#include "rules.h"

/* each key opencol writes, its section, and the skeleton's words for it (lines of "; "); a key
 * whose line in the skeleton has a value is that value's own, the others are left out */
struct IniKey {
    const char *section, *key, *example, *about;
};
static const IniKey k_keys[] = {
    {"Game", "game", "C:\\GAMES\\COLONIZE",
     "The folder of your copy of Colonization for DOS, the one with VICEROY.EXE. OpenCol asks\n"
     "for it when this line is not here."},
    {"Game", "language", "en",
     "OpenCol's own words (its menus and messages): en, or a LANG.po in the game's folder."},
    {"Display", "screen", "fit",
     "How much of the map you see: fit (the window's size: a larger window shows more of the\n"
     "map; the default), original (320x200), or a size such as 800x600."},
    {"Display", "scale", "2",
     "The UI scale, 1 to 6: each of the game's pixels is this many of the screen's. Not here:\nthe largest "
     "that fits your display (filling the window: that leaves it at least 360 pixels tall)."},
    {"Display", "pixels", "square", "square, or tall (as a 1994 monitor showed them)."},
    {"Display", "pages", "over-map",
     "The colony, Europe and the reports: over-map (in a window over the map), or full."},
    {"Display", "stretch", "off",
     "on: the picture fills the window, its shape kept; off: whole pixels, black borders."},
    {"Display", "world-view", "on",
     "on: the map moves by the pixel (the middle button, two fingers, the window's edge) and zooms\n"
     "by any amount (the wheel, a pinch); off: by squares and the original's four zooms."},
    {"Display", "outside-map", "wood",
     "What the world view shows past the map's edges: wood (as the original's margins), or black."},
    {"Display", "follow-unit", "off",
     "on: the world view centres on the active unit each time it is chosen or moves; off: only when\n"
     "it leaves the screen."},
    {"Sound", "music-volume", "100", "0 to 100, by 10s; 0 is the original's Event Music off."},
    {"Sound", "sound-volume", "100", "0 to 100, by 10s; 0 is the original's Sound Effects off."},
    {"Sound", "background-music", "on", "on or off: the original's Background Music."},
    {"Input", "edge-scroll", "on", "on: the map scrolls while the pointer rests at the window's edge."},
    {"Input", "edge-scroll-speed", "5", "How fast it scrolls there, 1 (slow) to 10 (fast)."},
    {"Input", "middle-drag", "on", "on: holding the middle button drags the map."},
    {"Input", "left-drag", "on",
     "on: dragging the world view's map with the left button moves it, but from the active unit's\n"
     "square (its go-to drag, as the original's); off: a held left button is the original's go-to drag."},
    {"Input", "wheel-zoom", "on", "on: the wheel zooms the map."},
    {"Input", "list-wheel-pixels", "24",
     "The pixels a notch of the wheel moves a long list (a report, an adviser), 4 to 64."},
    {"Interface", "path-preview", "on", "on: a unit's go-to route is shown on the map."},
    {"Editor", "click-paint", "off",
     "on: in the map editor a click paints and a right click picks up, as Shift with a click does."},
    {"Interface", "village-notes", "on", "on: the sidebar shows what your nation was told at a village."},
    {"Interface", "congress-details", "on",
     "on: the Founding Father choice shows each candidate's face, what he does and what he would\n"
     "change now; off: the original's list."},
    {"Interface", "turn-report", "off",
     "on: the colonies' messages at the start of a turn on one page, the Turn Report;\n"
     "off: the original's popup for each."},
    {"Interface", "action-cursors", "on",
     "on: while a move is dragged on the map, the pointer over the square next to the unit shows\n"
     "what the move does (talk, attack, landfall); off: the original's pointer."},
    {"Interface", "combat-analysis", "full",
     "full: the Combat Analysis lists every step of both strengths, each side's combat strength\n"
     "and the attacker's chance to win; original: the original's list of bonuses."},
    {"Interface", "combat-difficulty", "on",
     "on: the full Combat Analysis lists the difficulty level's steps; off: they still count,\n"
     "unlisted."},
    {"Interface", "colony-name-die", "on",
     "on: the box that names a new colony has a die for another random free name (a click, or Tab),\n"
     "and computer players name their colonies at random; off: the original's names, in order."},
    {"Interface", "route-notice", "on",
     "on: a wagon train or ship that leaves its trade route says so on the message line, and why;\n"
     "off: the original's silence."},
    {"Saves", "autosave-turns", "10", "The autosaves kept, one a turn, 0 to 99; 0: none."},
    {"Saves", "save-browser", "on",
     "on: Load Game and Save Game show each saved game's map, nation, difficulty, year, turn,\n"
     "colonies and gold; off: the original's list of lines."},
    {"New Game", "game-options", "0xc600",
     "The main menu's Game Options and Colony Report Options for a new game, as the\n"
     "original's bits; Settings writes them."},
    {"New Game", "colony-reports", "0x0000", nullptr},
};

/* [Rules]: a line for each rule option of rules.cpp's table, its description above it */
static const char *const k_rules_about =
    "Fixes for the original's bugs and changes to its rules (docs/proposals/rule-options.md), a line\n"
    "each: 0 is the original's rule, 1 turns it on. A new game takes them; a game keeps the rules it\n"
    "started with, and a saved game plays by its own.";

/* text as comment lines of at most width characters */
static void comment(Ini &ini, const char *text, size_t width)
{
    std::string line;
    for (const char *p = text; *p;) {
        size_t n = strcspn(p, " \n");
        if (!line.empty() && line.size() + 1 + n > width) {
            ini.lines.push_back("; " + line);
            line.clear();
        }
        line += (line.empty() ? "" : " ") + std::string(p, n);
        p += n;
        if (*p == '\n') {
            ini.lines.push_back("; " + line);
            line.clear();
        }
        if (*p)
            p++;
    }
    if (!line.empty())
        ini.lines.push_back("; " + line);
}

static const IniKey *known(const std::string &key)
{
    for (const IniKey &k : k_keys)
        if (!strcasecmp(k.key, key.c_str()))
            return &k;
    return nullptr;
}

static std::string trim(const std::string &s)
{
    size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

/* a line's key and value: 1 for key = value, 2 for a commented-out one ("; key = ..."), the
 * section's name for [Section] (3), else 0 */
static int parse(const std::string &line, std::string *key, std::string *value)
{
    std::string t = trim(line);
    if (t.size() > 1 && t[0] == '[' && t.back() == ']') {
        *key = trim(t.substr(1, t.size() - 2));
        return 3;
    }
    int kind = 1;
    if (!t.empty() && (t[0] == ';' || t[0] == '#')) {
        t = trim(t.substr(1));
        kind = 2;
    }
    size_t eq = t.find('=');
    if (eq == std::string::npos || eq == 0)
        return 0;
    *key = trim(t.substr(0, eq));
    *value = trim(t.substr(eq + 1));
    if (key->find_first_of(" \t") != std::string::npos) /* (a comment's sentence with an =) */
        return 0;
    return kind;
}

Ini ini_new(void)
{
    Ini ini;
    ini.lines = {
        "; OpenCol's settings. Settings changes them (in the main menu, and in the GAME menu while",
        "; you play); you may change them here too while OpenCol is not running. A line that starts",
        "; with ; is a comment: take the ; away to use a setting it shows.",
    };
    const char *section = "";
    for (const IniKey &k : k_keys) {
        if (strcmp(section, k.section)) {
            section = k.section;
            ini.lines.push_back("");
            ini.lines.push_back(std::string("[") + section + "]");
        }
        if (k.about) {
            ini.lines.push_back("");
            comment(ini, k.about, 200);
        }
        ini.lines.push_back(std::string("; ") + k.key + " = " + k.example);
    }
    ini.lines.push_back("");
    ini.lines.push_back("[Rules]");
    ini.lines.push_back("");
    comment(ini, k_rules_about, 200);
    ini_rules_lines(ini);
    return ini;
}

bool ini_rules_lines(Ini &ini)
{
    bool changed = false;
    std::vector<std::pair<std::string, std::string>> old;
    std::string text = ini_get(ini, "rules"), k, v;
    for (size_t i = 0, end; !text.empty() && i <= text.size(); i = end + 1) {
        end = text.find(',', i);
        if (end == std::string::npos)
            end = text.size();
        std::string item = trim(text.substr(i, end - i));
        size_t colon = item.find(':');
        if (!item.empty())
            old.emplace_back(trim(item.substr(0, colon)),
                             colon == std::string::npos ? "1" : trim(item.substr(colon + 1)));
    }
    for (const std::string &l : ini.lines)
        changed |= parse(l, &k, &v) == 1 && !strcasecmp(k.c_str(), "rules");
    ini_remove(ini, "rules");
    std::vector<std::pair<std::string, std::string>> have = ini_section_entries(ini, "Rules");
    for (int r = 0; const RuleInfo *info = rule_info(r); r++) {
        bool there = false;
        for (auto &e : have)
            there |= !strcasecmp(e.first.c_str(), info->name);
        if (there)
            continue;
        ini_set(ini, info->name, std::to_string(info->initial), "Rules"); /* its default */
        /* its description above it, the line now last in [Rules] */
        Ini about;
        about.lines.push_back("");
        comment(about, info->description, 92);
        for (size_t i = ini.lines.size(); i-- > 0;)
            if (parse(ini.lines[i], &k, &v) == 1 && !strcasecmp(k.c_str(), info->name)) {
                ini.lines.insert(ini.lines.begin() + (long)i, about.lines.begin(), about.lines.end());
                break;
            }
        changed = true;
    }
    for (auto &e : old) /* (an option this OpenCol lacks too: rules_choose says so) */
        ini_set(ini, e.first, e.second, "Rules");
    return changed;
}

bool ini_load(Ini &ini, const std::string &path)
{
    ini.lines.clear();
    FILE *f = fopen(path.c_str(), "r");
    if (!f)
        return false;
    char line[4096];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        ini.lines.push_back(line);
    }
    fclose(f);
    return true;
}

std::vector<std::pair<std::string, std::string>> ini_entries(const Ini &ini)
{
    std::vector<std::pair<std::string, std::string>> out;
    std::string key, value;
    for (const std::string &l : ini.lines)
        if (parse(l, &key, &value) == 1)
            out.emplace_back(key, value);
    return out;
}

std::vector<std::pair<std::string, std::string>> ini_section_entries(const Ini &ini, const char *section)
{
    std::vector<std::pair<std::string, std::string>> out;
    std::string key, value;
    bool in = false;
    for (const std::string &l : ini.lines) {
        int kind = parse(l, &key, &value);
        if (kind == 3)
            in = !strcasecmp(key.c_str(), section);
        else if (kind == 1 && in)
            out.emplace_back(key, value);
    }
    return out;
}

std::string ini_get(const Ini &ini, const std::string &key)
{
    for (auto &e : ini_entries(ini))
        if (!strcasecmp(e.first.c_str(), key.c_str()))
            return e.second;
    return "";
}

void ini_set(Ini &ini, const std::string &key, const std::string &value, const char *section_of)
{
    std::string line = key + " = " + value, k, v;
    for (std::string &l : ini.lines)
        if (parse(l, &k, &v) == 1 && !strcasecmp(k.c_str(), key.c_str())) {
            l = line;
            return;
        }
    for (std::string &l : ini.lines)
        if (parse(l, &k, &v) == 2 && !strcasecmp(k.c_str(), key.c_str())) {
            l = line;
            return;
        }
    /* last in its section (a rule option's [Rules], an unknown key's [Other]), made last in the
     * file if need be */
    const IniKey *ik = known(key);
    std::string section = section_of ? section_of
        : ik                         ? ik->section
        : rule_named(key.c_str())    ? "Rules"
                                     : "Other";
    size_t at = 0;
    bool in = false, seen = false;
    for (size_t i = 0; i < ini.lines.size(); i++) {
        int kind = parse(ini.lines[i], &k, &v);
        if (kind == 3)
            seen |= in = !strcasecmp(k.c_str(), section.c_str());
        if (in && !trim(ini.lines[i]).empty())
            at = i + 1;
    }
    if (!seen) {
        if (!ini.lines.empty())
            ini.lines.push_back("");
        ini.lines.push_back("[" + section + "]");
        at = ini.lines.size();
    }
    ini.lines.insert(ini.lines.begin() + (long)at, line);
}

void ini_remove(Ini &ini, const std::string &key)
{
    std::string k, v;
    for (size_t i = 0; i < ini.lines.size();)
        if (parse(ini.lines[i], &k, &v) == 1 && !strcasecmp(k.c_str(), key.c_str()))
            ini.lines.erase(ini.lines.begin() + (long)i);
        else
            i++;
}

bool ini_save(const Ini &ini, const std::string &path)
{
    std::string tmp = path + ".new";
    FILE *f = fopen(tmp.c_str(), "w");
    if (!f)
        return false;
    for (const std::string &l : ini.lines)
        fprintf(f, "%s\n", l.c_str());
    bool ok = fclose(f) == 0;
    std::error_code ec;
    if (ok)
        std::filesystem::rename(tmp, path, ec);
    return ok && !ec;
}

bool ini_convert(const std::string &old, const std::string &path)
{
    Ini from, ini = ini_new();
    if (!ini_load(from, old))
        return false;
    for (auto &e : ini_entries(from))
        ini_set(ini, e.first, e.second);
    return ini_save(ini, path);
}

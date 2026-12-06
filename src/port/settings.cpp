/* settings.cpp -- opencol's own settings: Settings in the main menu and the GAME menu (Display:
 * Screen Size, UI Scale, Pixels, Screens; Sound: the volumes and Background Music), remembered in
 * OPENCOL.INI (docs/settings-plan.md, docs/volume-plan.md).
 *
 * Only opencol offers them (settings_enable, from main.cpp); the tests' program never does, so
 * its menus and its runs stay the original's. The file is an .ini a person reads (ini.h: its
 * sections and comments, the skeleton a new one starts from); its settings, key = value:
 *   screen=original | screen=WxH | screen=fit     (the game's pixels: how much map is seen)
 *   scale=N                                       (the UI scale: each game pixel N points)
 *   pixels=square | pixels=tall
 *   pages=over-map | pages=full     (the colony, Europe, the reports... over the dimmed map, or alone)
 *   game-options=0xHHHH, colony-reports=0xHHHH
 *                                   (the main menu's Game and Colony Report Options: a new game's,
 *                                    over start_new_game's own; a loaded game keeps its own)
 *   music-volume=N, sound-volume=N  (0 to 100: the music's and the effects'; 0 is the original's
 *                                    Event Music or Sound Effects off)
 *   background-music=on | off       (the original's Background Music)
 *                                   (the sound is the player's: every game, new or loaded, plays
 *                                    with it; an older sound=0xH, its three switches, is read once)
 *   stretch=on | off                (the picture fills the window, its shape kept)
 *   world-view=on | off             (the map drawn whole and shown through a camera that pans by the
 *                                    pixel and zooms by any amount: world_view.h)
 *   outside-map=wood | black        (what the world view shows past the map's edges)
 *   follow-unit=off | on            (the world view's camera centres on the active unit each time it
 *                                    is chosen or moves)
 *   edge-scroll=on | off            (the map scrolls while the pointer rests at the window's edge)
 *   edge-scroll-speed=N             (how fast, 1 to 10; 5 is 900 points a second in the world view,
 *                                    a square every 90 ms without it)
 *   middle-drag=on | off            (the middle button held drags the map; map_pan.cpp)
 *   left-drag=on | off              (the left button dragged on the world view's map pans it, but
 *                                    from the active unit's square: the original's go-to drag)
 *   wheel-zoom=on | off             (the wheel zooms the map)
 *   list-wheel-pixels=N             (the pixels a notch of the wheel moves a long list, 4 to 64;
 *                                    scroll_list.cpp)
 *   path-preview=on | off           (the go-to route shown on the map; path_preview.cpp)
 *   autosave-turns=N                (the autosaves kept, one a turn; 0 none: saves.cpp)
 *   save-browser=on | off           (Load Game and Save Game show each slot's map and facts:
 *                                    save_browser.h)
 *   [Rules] NAME=VALUE              (each rule option a new game takes, 0 the original's: rules.h.
 *                                    A line for each is added at its default when the file
 *                                    lacks it, and 0.7's rules=NAME:VALUE,... made those lines
 *                                    (ini_rules_lines); the
 *                                    values are never changed here: a game keeps the rules it
 *                                    started with, a loaded game its saved game's)
 *   village-notes=on | off          (the sidebar shows what your nation was told at a village:
 *                                    village_notes.h)
 *   action-cursors=on | off         (the pointer over a move's square says what the move does:
 *                                    action_cursor.h)
 *   turn-report=off | on            (the colonies' turn messages on one page, not a popup each:
 *                                    turn_report.h)
 *   combat-analysis=full | original (the Combat Analysis lists every step of both strengths and
 *                                    the odds, or the original's bonuses: combat_detail.h)
 *   combat-difficulty=on | off      (the full Combat Analysis lists the difficulty level's steps:
 *                                    combat_detail.h)
 *   colony-name-die=on | off        (the founding name box's die, and computer players' colonies
 *                                    named at random: colony_names.h)
 *   route-notice=on | off           (a unit that leaves its trade route says why: route_notice.h)
 *   game=FOLDER                     (the game's folder the player chose: main.cpp's, kept here)
 * scale= is written once the player chose a scale: until then the window opens at the largest that
 * fits the display (display_fit_scale).
 * Lines this program does not know, and the comments, are kept as they were. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>
#include <strings.h>
#include "port.h"
#include "log.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "ui/ui.h"
#include "sound/sound.h"
#include "canvas.h"
#include "scroll_list.h"
#include "saves.h"
#include "i18n.h"
#include "village_notes.h"
#include "congress_choice.h"
#include "turn_report.h"
#include "combat_detail.h"
#include "colony_names.h"
#include "route_notice.h"
#include "save_browser.h"
#include "ini.h"
#include "world_view.h"
#include "dos_files.h"

static bool s_offered;
/* a new game's options (the original's dialogs' bits): start_new_game's own until chosen */
enum { GAME_OPTION_BITS = 0xdf80, COLONY_REPORT_BITS = 0x3ff, SOUND_BITS = 0xe };
static bool s_defaults;
static int s_def_game = 0xc600, s_def_colony = 0;
/* the sound (SOUND): the volumes, 0 to 100 by 10, and Background Music */
static int s_music = 100, s_sound = 100;
static bool s_background_music = true;
/* INPUT */
static bool s_edge_scroll = true, s_middle_drag = true, s_wheel_zoom = true, s_path_preview = true;
static bool s_left_drag = true;
static bool s_editor_click_paint = false; /* the map editor's Map > Paint Without Shift */
static int s_list_wheel = 24, s_edge_speed = 5;
/* INTERFACE */
static bool s_village_notes = true, s_action_cursors = true, s_congress_details = true;
static bool s_turn_report = false; /* off by default: the player turns it on */
static bool s_combat_detail = true, s_combat_difficulty = true;
static bool s_colony_name_die = true;
static bool s_route_notice = true;
/* SAVES */
static bool s_save_browser = true;
static std::string s_path;
static std::vector<std::string>
    s_lines; /* the file's settings as key=value, those we do not write included */

/* the sizes offered: w x h, 0 x 0 the original's, -1 x -1 the window's size at the UI scale */
static const struct {
    int w, h;
} k_presets[] = {
    {0, 0}, {640, 400}, {640, 480}, {800, 600}, {960, 600}, {1024, 768}, {1280, 800}, {-1, -1},
};
enum { N_PRESETS = sizeof k_presets / sizeof k_presets[0] };

bool settings_offered(void)
{
    return s_offered;
}

bool settings_edge_scroll(void)
{
    return s_edge_scroll;
}

int settings_edge_scroll_speed(void)
{
    return s_edge_speed;
}

bool settings_middle_drag(void)
{
    return s_middle_drag;
}

bool settings_left_drag(void)
{
    return s_left_drag;
}

bool settings_wheel_zoom(void)
{
    return s_wheel_zoom;
}

bool settings_editor_click_paint(void)
{
    return s_editor_click_paint;
}

void settings_set_editor_click_paint(bool on)
{
    if (on == s_editor_click_paint)
        return;
    s_editor_click_paint = on;
    if (settings_offered())
        settings_save();
}

int settings_list_wheel(void)
{
    return s_list_wheel;
}

bool settings_path_preview(void)
{
    return s_path_preview;
}

bool settings_action_cursors(void)
{
    return s_action_cursors;
}

static bool parse_screen(const char *v, int *w, int *h, bool *lines)
{
    *lines = false;
    if (!strcmp(v, "original")) {
        *w = *h = 0;
        return true;
    }
    if (!strcmp(v, "fit") || !strncmp(v, "lines:", 6)) { /* (lines:H, an earlier fit) */
        *w = *h = -1;
        *lines = true;
        return true;
    }
    return sscanf(v, "%dx%d", w, h) == 2 && *w >= 320 && *h >= 200;
}

void settings_enable(const char *path, bool screen_given, bool pixels_given, bool scale_given)
{
    s_offered = true;
    s_path = path;
    s_lines.clear();
    Ini ini;
    if (ini_load(ini, s_path) && ini_rules_lines(ini) && !ini_save(ini, s_path))
        log_msg(LOG_WARN, "cannot write %s", s_path.c_str());
    /* the next new games' rule options (rules.h): [Rules]' lines, NAME = VALUE */
    std::string rules;
    for (auto &e : ini_section_entries(ini, "Rules"))
        rules += (rules.empty() ? "" : ",") + e.first + ":" + e.second;
    rules_choose(rules.c_str());
    for (auto &e : ini_entries(ini)) { /* (as key=value, whatever the file's spacing and case) */
        std::string key = e.first;
        for (char &c : key)
            c = (char)tolower((unsigned char)c);
        s_lines.push_back(key + "=" + e.second);
    }
    for (const std::string &l : s_lines) {
        int w, h;
        bool lines;
        if (!l.compare(0, 7, "screen=") && !screen_given && parse_screen(l.c_str() + 7, &w, &h, &lines))
            wide_configure(h ? w : 0, h);
        else if (!l.compare(0, 7, "pixels=") && !pixels_given)
            display_set_tall_pixels(l == "pixels=tall");
        else if (!l.compare(0, 6, "pages="))
            display_set_pages_over_map(l != "pages=full");
        else if (!l.compare(0, 6, "scale=") && !scale_given)
            display_set_scale(atoi(l.c_str() + 6));
        else if (!l.compare(0, 13, "game-options="))
            s_def_game = (int)strtol(l.c_str() + 13, nullptr, 0) & GAME_OPTION_BITS, s_defaults = true;
        else if (!l.compare(0, 15, "colony-reports="))
            s_def_colony = (int)strtol(l.c_str() + 15, nullptr, 0) & COLONY_REPORT_BITS, s_defaults = true;
        else if (!l.compare(0, 9, "language=")) /* OpenCol's own words (i18n.h); none yet in the menus */
            i18n_set_language(l.c_str() + 9);
    }
    bool volumes = false, old = false;
    int old_bits = 0;
    for (const std::string &l : s_lines) {
        if (!l.compare(0, 13, "music-volume="))
            s_music = atoi(l.c_str() + 13), volumes = true;
        else if (!l.compare(0, 13, "sound-volume="))
            s_sound = atoi(l.c_str() + 13), volumes = true;
        else if (!l.compare(0, 17, "background-music="))
            s_background_music = l != "background-music=off", volumes = true;
        else if (!l.compare(0, 6, "sound="))
            old_bits = (int)strtol(l.c_str() + 6, nullptr, 0), old = true;
        else if (!l.compare(0, 12, "edge-scroll="))
            s_edge_scroll = l != "edge-scroll=off";
        else if (!l.compare(0, 18, "edge-scroll-speed=")) {
            int n = atoi(l.c_str() + 18);
            s_edge_speed = n < 1 ? 1 : n > 10 ? 10 : n;
        } else if (!l.compare(0, 12, "outside-map="))
            world_view_set_wood(l != "outside-map=black");
        else if (!l.compare(0, 12, "middle-drag="))
            s_middle_drag = l != "middle-drag=off";
        else if (!l.compare(0, 10, "left-drag="))
            s_left_drag = l != "left-drag=off";
        else if (!l.compare(0, 12, "follow-unit="))
            world_view_set_follow(l == "follow-unit=on");
        else if (!l.compare(0, 11, "wheel-zoom="))
            s_wheel_zoom = l != "wheel-zoom=off";
        else if (!l.compare(0, 18, "list-wheel-pixels=")) {
            int n = atoi(l.c_str() + 18);
            s_list_wheel = n < 4 ? 4 : n > 64 ? 64 : n;
        } else if (!l.compare(0, 13, "path-preview="))
            s_path_preview = l != "path-preview=off";
        else if (!l.compare(0, 12, "click-paint="))
            s_editor_click_paint = l == "click-paint=on";
        else if (!l.compare(0, 8, "stretch="))
            display_set_stretch(l == "stretch=on");
        else if (!l.compare(0, 11, "world-view="))
            world_view_set(l != "world-view=off");
        else if (!l.compare(0, 15, "autosave-turns="))
            saves_set_keep(atoi(l.c_str() + 15));
        else if (!l.compare(0, 13, "save-browser="))
            s_save_browser = l != "save-browser=off";
        else if (!l.compare(0, 14, "village-notes="))
            s_village_notes = l != "village-notes=off";
        else if (!l.compare(0, 15, "action-cursors="))
            s_action_cursors = l != "action-cursors=off";
        else if (!l.compare(0, 17, "congress-details="))
            s_congress_details = l != "congress-details=off";
        else if (!l.compare(0, 12, "turn-report="))
            s_turn_report = l == "turn-report=on";
        else if (!l.compare(0, 16, "combat-analysis="))
            s_combat_detail = l != "combat-analysis=original";
        else if (!l.compare(0, 18, "combat-difficulty="))
            s_combat_difficulty = l != "combat-difficulty=off";
        else if (!l.compare(0, 16, "colony-name-die="))
            s_colony_name_die = l != "colony-name-die=off";
        else if (!l.compare(0, 13, "route-notice="))
            s_route_notice = l != "route-notice=off";
    }
    village_notes_show(s_village_notes);
    congress_details_show(s_congress_details);
    turn_report_show(s_turn_report);
    combat_detail_show(s_combat_detail);
    combat_difficulty_show(s_combat_difficulty);
    colony_name_die_show(s_colony_name_die);
    route_notice_show(s_route_notice);
    save_browser_show(s_save_browser);
    if (old && !volumes) { /* OpenCol 0.5's line: the original's three switches for a new game */
        s_music = old_bits & 4 ? 100 : 0;
        s_sound = old_bits & 8 ? 100 : 0;
        s_background_music = (old_bits & 2) != 0;
    }
    s_music = s_music < 0 ? 0 : s_music > 100 ? 100 : s_music / 10 * 10;
    s_sound = s_sound < 0 ? 0 : s_sound > 100 ? 100 : s_sound / 10 * 10;
    soundcard_set_volume(s_music, s_sound);
}

void settings_save(void)
{
    if (!s_offered)
        return;
    int w, h;
    bool lines;
    screen_current(&w, &h, &lines);
    char screen[64];
    if (!h)
        snprintf(screen, sizeof screen, "screen=original");
    else if (lines)
        snprintf(screen, sizeof screen, "screen=fit");
    else
        snprintf(screen, sizeof screen, "screen=%dx%d", w, h);
    std::string pixels = display_height(5) == 6 ? "pixels=tall" : "pixels=square";
    std::string pages = display_pages_over_map_setting() ? "pages=over-map" : "pages=full";
    std::string scale = "scale=" + std::to_string(display_scale());
    bool put_screen = false, put_pixels = false, put_pages = false, put_scale = false;
    char opts[2][40];
    snprintf(opts[0], sizeof opts[0], "game-options=0x%04x", s_def_game);
    snprintf(opts[1], sizeof opts[1], "colony-reports=0x%04x", s_def_colony);
    bool put_opts[2] = {false, false};
    static const char *keys[2] = {"game-options=", "colony-reports="};
    for (std::string &l : s_lines)
        for (int k = 0; k < 2; k++)
            if (s_defaults && !l.compare(0, strlen(keys[k]), keys[k]))
                l = opts[k], put_opts[k] = true;
    for (int k = 0; k < 2; k++)
        if (s_defaults && !put_opts[k])
            s_lines.push_back(opts[k]);
    /* the sound: its three lines, in place of an older sound= */
    std::string snd[3] = {"music-volume=" + std::to_string(s_music),
                          "sound-volume=" + std::to_string(s_sound),
                          s_background_music ? "background-music=on" : "background-music=off"};
    static const char *snd_keys[3] = {"music-volume=", "sound-volume=", "background-music="};
    bool put_snd[3] = {false, false, false};
    for (size_t i = 0; i < s_lines.size();) {
        if (!s_lines[i].compare(0, 6, "sound=")) {
            s_lines.erase(s_lines.begin() + (long)i);
            continue;
        }
        for (int k = 0; k < 3; k++)
            if (!s_lines[i].compare(0, strlen(snd_keys[k]), snd_keys[k]))
                s_lines[i] = snd[k], put_snd[k] = true;
        i++;
    }
    for (int k = 0; k < 3; k++)
        if (!put_snd[k])
            s_lines.push_back(snd[k]);
    /* INPUT, Stretch, SAVES: a line each, in place of its old one */
    std::string more[21] = {s_edge_scroll ? "edge-scroll=on" : "edge-scroll=off",
                            "edge-scroll-speed=" + std::to_string(s_edge_speed),
                            s_middle_drag ? "middle-drag=on" : "middle-drag=off",
                            s_left_drag ? "left-drag=on" : "left-drag=off",
                            s_wheel_zoom ? "wheel-zoom=on" : "wheel-zoom=off",
                            s_path_preview ? "path-preview=on" : "path-preview=off",
                            display_stretch() ? "stretch=on" : "stretch=off",
                            "autosave-turns=" + std::to_string(saves_keep()),
                            s_save_browser ? "save-browser=on" : "save-browser=off",
                            s_village_notes ? "village-notes=on" : "village-notes=off",
                            s_action_cursors ? "action-cursors=on" : "action-cursors=off",
                            s_congress_details ? "congress-details=on" : "congress-details=off",
                            s_turn_report ? "turn-report=on" : "turn-report=off",
                            s_combat_detail ? "combat-analysis=full" : "combat-analysis=original",
                            s_combat_difficulty ? "combat-difficulty=on" : "combat-difficulty=off",
                            s_colony_name_die ? "colony-name-die=on" : "colony-name-die=off",
                            s_route_notice ? "route-notice=on" : "route-notice=off",
                            s_editor_click_paint ? "click-paint=on" : "click-paint=off",
                            world_view_setting() ? "world-view=on" : "world-view=off",
                            world_view_wood() ? "outside-map=wood" : "outside-map=black",
                            world_view_follow() ? "follow-unit=on" : "follow-unit=off"};
    for (const std::string &line : more) {
        std::string key = line.substr(0, line.find('=') + 1);
        bool put = false;
        for (std::string &l : s_lines)
            if (!l.compare(0, key.size(), key))
                l = line, put = true;
        if (!put)
            s_lines.push_back(line);
    }
    for (std::string &l : s_lines) {
        if (!l.compare(0, 7, "screen="))
            l = screen, put_screen = true;
        else if (!l.compare(0, 7, "pixels="))
            l = pixels, put_pixels = true;
        else if (!l.compare(0, 6, "pages="))
            l = pages, put_pages = true;
        else if (!l.compare(0, 6, "scale="))
            l = scale, put_scale = true;
    }
    if (!put_screen)
        s_lines.push_back(screen);
    if (!put_pixels)
        s_lines.push_back(pixels);
    if (!put_pages)
        s_lines.push_back(pages);
    if (!put_scale && display_scale_chosen()) /* (else the display's, at every start) */
        s_lines.push_back(scale);
    /* into the file as it is now (its comments, and main.cpp's game=), else a new one */
    Ini ini;
    if (!ini_load(ini, s_path))
        ini = ini_new();
    ini_remove(ini, "sound");
    for (const std::string &l : s_lines) {
        size_t eq = l.find('=');
        if (eq != std::string::npos)
            ini_set(ini, l.substr(0, eq), l.substr(eq + 1));
    }
    if (!ini_save(ini, s_path))
        log_msg(LOG_WARN, "cannot write %s", s_path.c_str());
}

/* the squares a size shows at zoom 0 (the map's playable squares at most) */
static void squares(int w, int h, int *cols, int *rows)
{
    int mw = g_game.game_in_progress && g_map_size.w > 2 ? g_map_size.w - 2 : 56;
    int mh = g_game.game_in_progress && g_map_size.h > 2 ? g_map_size.h - 2 : 70;
    *cols = (w - 80) / 16 < mw ? (w - 80) / 16 : mw;
    *rows = (h - 8) / 16 < mh ? (h - 8) / 16 : mh;
}

/* one of the menus: a title, its items (keys 1, 2, ...), and the one to open on; the item
 * chosen, or 0 (Esc, or Back). width: the popup's, 0 the popup's own */
static int menu(const char *title, const std::vector<std::string> &items, int open_on, int width = 0)
{
    DosPopup *p = popup_create(0x800, (DosFont *)(void *)g_popup_font);
    if (!p)
        return 0;
    if (width)
        Popup_set_width(p, (int16_t)width);
    char buf[96];
    snprintf(buf, sizeof buf, "^%s", title); /* ^: a line of its own */
    Popup_string(p, buf);
    for (size_t i = 0; i < items.size(); i++) {
        snprintf(buf, sizeof buf, "%s", items[i].c_str());
        DosItem *it = Popup_item(p, buf, (int16_t)(i + 1));
        if ((int)i + 1 == open_on)
            p->sel_item = it;
    }
    int ans = Popup_exec(p);
    Popup_dtor(p);
    return ans >= 1 && ans <= (int)items.size() ? ans : 0;
}

/* a long list: a title and items (keys 1, 2, ...), eleven at a time (a page and its "(More)") in a
 * popup they scroll in (popup_scroll); the item chosen, or 0. width: the popup's least, 0 its own */
static int menu_scroll(const char *title, const std::vector<std::string> &items, int width = 0)
{
    DosPopup *p = popup_create(0x800, (DosFont *)(void *)g_popup_font);
    if (!p)
        return 0;
    if (width)
        Popup_set_width(p, (int16_t)width);
    char buf[96];
    snprintf(buf, sizeof buf, "^%s", title); /* ^: a line of its own */
    Popup_string(p, buf);
    int ans = popup_scroll(p, items, 11, 1);
    Popup_dtor(p);
    return ans;
}

bool settings_ask(const char *question, bool yes_first)
{
    return menu(question, {tr("menu.yes"), tr("menu.no")}, yes_first ? 1 : 2, 160) == 1;
}

int settings_choose(const char *question, const char *const *answers, int count, int open_on)
{
    return menu(question, std::vector<std::string>(answers, answers + count), open_on, 200);
}

void settings_tell(const char *text)
{
    DosPopup *p = popup_create(0x800, (DosFont *)(void *)g_popup_font);
    if (!p)
        return;
    Popup_set_width(p, 240);
    char buf[256];
    snprintf(buf, sizeof buf, "%s", text);
    Popup_string(p, buf);
    Popup_item(p, (char *)tr("menu.ok"), 1);
    Popup_exec(p);
    Popup_dtor(p);
}

bool settings_choose_map(char out[DOS_NAME_MAX])
{
    std::vector<std::string> names = dos_list("*.MPX");
    for (const std::string &name : dos_list("*.MP")) { /* (lists NAME.MPX as NAME.MP: once) */
        std::string mpx = name + "X";
        if (!dos_has_file(mpx.c_str()))
            names.push_back(name);
    }
    std::vector<std::string> shown;
    for (const std::string &n : names)
        if (strncasecmp(n.c_str(), "AMER2.", 6) != 0) /* the America map is America's */
            shown.push_back(n);
    std::sort(shown.begin(), shown.end());
    if (shown.empty()) {
        settings_tell(tr("maps.none"));
        return false;
    }
    int ans = menu_scroll(tr("mainmenu.custom_scenario"), shown, 160);
    if (ans == 0)
        return false;
    std::string chosen = shown[(size_t)(ans - 1)];
    if (chosen.size() > 4 && strcasecmp(chosen.c_str() + chosen.size() - 4, ".MPX") == 0)
        chosen.pop_back(); /* the game names it NAME.MP; the DOS layer serves the .MPX */
    snprintf(out, DOS_NAME_MAX, "%s", chosen.c_str());
    return true;
}

bool settings_choose_file(const char *title, const char *pattern, char out[DOS_NAME_MAX])
{
    std::vector<std::string> names = dos_list(pattern);
    if (names.empty())
        return false;
    int ans = menu_scroll(title, names, 160); /* the title's width, not the names' */
    if (ans == 0)
        return false;
    snprintf(out, DOS_NAME_MAX, "%s", names[(size_t)(ans - 1)].c_str());
    return true;
}

/* the size chosen, now: in a game the map screen is redrawn in it at once (every popup has put
 * back what it covered, so this is the map's safe point), from the main menu the next map uses it */
static void choose(int in_game, int w, int h, bool lines)
{
    if (in_game) {
        screen_request(w, h, lines);
        wide_resize_point();
    } else
        screen_set_now(w, h, lines);
    settings_save();
}

/* Screen Size: every size, the one in use first chosen; picking one changes the screen. The map's
 * squares keep their size on the screen (the UI scale): a larger size shows more of the map */
static void screen_size_menu(int in_game)
{
    int cw, ch;
    bool cfit;
    screen_current(&cw, &ch, &cfit);
    std::vector<std::string> items;
    int open_on = 0;
    char buf[96];
    for (int i = 0; i < N_PRESETS; i++) {
        int w = k_presets[i].w, h = k_presets[i].h, c, r;
        bool fit = w == -1;
        if (!h)
            snprintf(buf, sizeof buf, "%s", tr("screen_size.original"));
        else if (fit)
            snprintf(buf, sizeof buf, "%s", tr("screen_size.fit"));
        else {
            squares(w, h, &c, &r);
            trf(buf, sizeof buf, "screen_size.size", w, h, c, r);
        }
        items.push_back(buf);
        if ((!h && !ch) || (fit && cfit) || (!fit && h && !cfit && w == cw && h == ch))
            open_on = i + 1;
    }
    items.push_back(tr("menu.back"));
    int ans = menu(tr("screen_size.title"), items, open_on);
    if (ans < 1 || ans > N_PRESETS)
        return;
    int w = k_presets[ans - 1].w, h = k_presets[ans - 1].h;
    choose(in_game, w, h, w == -1);
}

/* UI Scale: each game pixel 1 to 6 of the window's points; everything, the map, the sidebar, the
 * pages, at once. Filling the window, the canvas follows (fewer game pixels at a larger scale) */
static void ui_scale_menu(int in_game)
{
    int cw, ch;
    bool cfit;
    screen_current(&cw, &ch, &cfit);
    if (!ch)
        cw = 320, ch = 200;
    std::vector<std::string> items;
    char buf[64];
    for (int k = 1; k <= 6; k++) {
        if (cfit)
            trf(buf, sizeof buf, "ui_scale.scale", k);
        else
            trf(buf, sizeof buf, "ui_scale.window", k, cw * k, display_height(ch) * k);
        items.push_back(buf);
    }
    items.push_back(tr("menu.back"));
    int ans = menu(tr("ui_scale.title"), items, display_scale());
    if (ans < 1 || ans > 6)
        return;
    display_set_scale(ans);
    if (cfit) /* the window's size at the new scale */
        choose(in_game, -1, -1, true);
    else
        settings_save();
}

/* Display: the screen's size, the UI scale, the pixels' shape, and the pages over the map or alone */
static void display_menu(int in_game)
{
    int open_on = 1;
    for (;;) {
        int cw, ch;
        bool clines;
        screen_current(&cw, &ch, &clines);
        char size[64], scale[32], pixels[64], pages[64], stretch[64], world[64], outside[64], follow[64];
        if (!ch)
            snprintf(size, sizeof size, "%s", tr("display.screen_size_original"));
        else
            trf(size, sizeof size, clines ? "display.screen_size_fit" : "display.screen_size", cw, ch);
        trf(scale, sizeof scale, "display.ui_scale", display_scale());
        bool tall = display_height(5) == 6;
        snprintf(pixels, sizeof pixels, "%s", tr(tall ? "display.pixels_tall" : "display.pixels_square"));
        bool over = display_pages_over_map_setting();
        snprintf(pages, sizeof pages, "%s", tr(over ? "display.screens_over" : "display.screens_full"));
        snprintf(stretch, sizeof stretch, "%s",
                 tr(display_stretch() ? "display.stretch_on" : "display.stretch_off"));
        snprintf(world, sizeof world, "%s",
                 tr(world_view_setting() ? "display.world_on" : "display.world_off"));
        snprintf(outside, sizeof outside, "%s",
                 tr(world_view_wood() ? "display.outside_wood" : "display.outside_black"));
        snprintf(follow, sizeof follow, "%s",
                 tr(world_view_follow() ? "display.follow_on" : "display.follow_off"));
        int ans =
            menu(tr("display.title"),
                 {size, scale, pixels, pages, stretch, world, outside, follow, tr("menu.back")}, open_on);
        if (ans == 1)
            screen_size_menu(in_game);
        else if (ans == 2)
            ui_scale_menu(in_game);
        else if (ans == 3) {
            display_set_tall_pixels(!tall);
            if (clines) /* the window's size, in the new pixels */
                choose(in_game, -1, -1, true);
            else
                settings_save();
        } else if (ans == 4) {
            display_set_pages_over_map(!over);
            settings_save();
        } else if (ans == 5) {
            display_set_stretch(!display_stretch());
            settings_save();
        } else if (ans == 6) {
            world_view_set(!world_view_setting());
            settings_save();
        } else if (ans == 7) {
            world_view_set_wood(!world_view_wood());
            settings_save();
        } else if (ans == 8) {
            world_view_set_follow(!world_view_follow());
            settings_save();
        } else
            return;
        open_on = ans;
    }
}

/* the game's three switches, as the sound is set: Background Music; Event Music, every tune, is
 * the Music above 0; Sound Effects the Sound above 0 (docs/volume-plan.md). The flags and
 * hint_flags' bits, as the original's Sound Options set them */
static void sound_switches(void)
{
    g_sound_music = (int16_t)s_background_music;
    g_sound_event_music = (int16_t)(s_music > 0);
    g_sound_effects = (int16_t)(s_sound > 0);
    g_game.hint_flags = (int16_t)((g_game.hint_flags & ~SOUND_BITS) | (g_sound_music ? 2 : 0)
                                  | (g_sound_event_music ? 4 : 0) | (g_sound_effects ? 8 : 0));
}

void settings_new_game(void)
{
    if (!s_offered)
        return;
    sound_switches();
    if (!s_defaults)
        return;
    g_game.game_flags = (int16_t)((g_game.game_flags & ~GAME_OPTION_BITS) | s_def_game);
    g_game.colony_options = (int16_t)((g_game.colony_options & ~COLONY_REPORT_BITS) | s_def_colony);
    g_water_cycling = !(g_game.game_flags & GAMEFLAG_NO_WATER_CYCLING);
}

void settings_loaded_game(void)
{
    if (s_offered)
        sound_switches();
}

/* one of the original's option dialogs from the main menu: on a new game's options, which it
 * keeps as OPENCOL.INI's; the options of a game in memory, the water's cycling and the palette
 * (which the Game Options dialog sets) are as they were after it */
static void new_game_options(bool colony_reports)
{
    int16_t gf = g_game.game_flags, co = g_game.colony_options, wc = g_water_cycling;
    std::vector<char> pal(0x300);
    read_palette(pal.data());
    g_game.game_flags = (int16_t)((gf & ~GAME_OPTION_BITS) | s_def_game);
    g_game.colony_options = (int16_t)((co & ~COLONY_REPORT_BITS) | s_def_colony);
    if (colony_reports)
        game_colony_options();
    else
        game_menu_options();
    s_def_game = g_game.game_flags & GAME_OPTION_BITS;
    s_def_colony = g_game.colony_options & COLONY_REPORT_BITS;
    s_defaults = true;
    g_game.game_flags = gf;
    g_game.colony_options = co;
    g_water_cycling = wc;
    set_palette((uint8_t *)pal.data());
    settings_save();
}

/* ---- the panel: a popup of rows the game's popups do not have (docs/volume-plan.md)
 *
 * A slider (a value 0 to 10, ten cells), a checkbox, or an item that closes it. The game's popup
 * lays the rows out and draws them, each an item ("Music|80%": the value right-aligned by the
 * game; "~[ Label": its checkbox, drawn by the font's two glyphs); the panel draws the cells over
 * a slider's row and runs the loop a popup runs, which knows left and right. Popup_exec, the
 * original's, stays as it is. */
enum RowKind { ROW_SLIDER, ROW_CHECK, ROW_ITEM };
struct PanelRow {
    RowKind kind;
    std::string label;
    int value;
    DosItem *item;
};
enum { CELLS = 10, CELL = 5, CELL_STEP = CELL + 1, TRACK_W = CELLS * CELL_STEP - 1, TRACK_GAP = 6 };

struct Panel {
    DosPopup *p;
    std::vector<PanelRow> &rows;
    void (*changed)(int row, int value);
    int label_w; /* the sliders' labels' column */
    int sel;
};

static int panel_row_h(const Panel &pn)
{
    return font_height(pn.p->style.font) + pn.p->row_gap;
}

/* where an item's text starts, and a slider's first cell */
static int panel_text_x(const Panel &pn)
{
    return pn.p->items_x + pn.p->margin + pn.p->list_rows;
}

static int panel_track_x(const Panel &pn)
{
    return panel_text_x(pn) + pn.label_w + TRACK_GAP;
}

/* each row's item text as its value has it */
static void panel_texts(Panel &pn)
{
    for (PanelRow &r : pn.rows) {
        if (r.kind == ROW_SLIDER) {
            char buf[96];
            if (r.value)
                snprintf(buf, sizeof buf, "%s|%d%%", r.label.c_str(), r.value * 10);
            else
                snprintf(buf, sizeof buf, "%s|Off", r.label.c_str());
            _fstrcpy(r.item->text, buf); /* (no longer than "|100%", the text it was made with) */
        } else if (r.kind == ROW_CHECK)
            r.item->text[1] = r.value ? ']' : '[';
    }
}

static void panel_cells(Panel &pn)
{
    int rh = panel_row_h(pn), fh = font_height(pn.p->style.font);
    for (size_t i = 0; i < pn.rows.size(); i++) {
        const PanelRow &r = pn.rows[i];
        if (r.kind != ROW_SLIDER)
            continue;
        int y = pn.p->items_y + (int)i * rh + 1 + (fh - CELL) / 2;
        for (int c = 0; c < CELLS; c++) {
            int x = panel_track_x(pn) + c * CELL_STEP;
            if (c < r.value)
                fill_rect((int16_t)x, (int16_t)y, CELL, g_screen_port, CELL, (char)pn.p->style.color);
            else
                frame_rect((int16_t)x, (int16_t)y, (int16_t)(x + CELL - 1), g_screen_port,
                           (int16_t)(y + CELL - 1), (char)pn.p->style.color);
        }
    }
}

/* the rows again (full: the whole popup), the cells over them, then shown */
static void panel_draw(Panel &pn, bool full)
{
    pn.p->sel_item = pn.rows[(size_t)pn.sel].item;
    panel_texts(pn);
    if (full)
        popup_draw(pn.p);
    else
        popup_draw_items(1, pn.p);
    panel_cells(pn);
    popup_show(pn.p);
}

/* the row at the mouse, or -1 */
static int panel_row_at(const Panel &pn, int x, int y)
{
    const DosPopup *p = pn.p;
    if (x < p->x || x >= p->x + p->w || y < p->items_y)
        return -1;
    int i = (y - p->items_y) / panel_row_h(pn);
    return i < (int)pn.rows.size() ? i : -1;
}

/* a slider's value at the mouse's x: a cell's, 0 left of the first */
static int panel_value_at(const Panel &pn, int x)
{
    int dx = x - panel_track_x(pn);
    if (dx < 0)
        return 0;
    int v = dx / CELL_STEP + 1;
    return v > CELLS ? CELLS : v;
}

static void panel_set(Panel &pn, int row, int value, bool *redraw)
{
    PanelRow &r = pn.rows[(size_t)row];
    value = value < 0 ? 0 : r.kind == ROW_SLIDER && value > CELLS ? CELLS : value;
    if (value == r.value)
        return;
    r.value = value;
    if (pn.changed)
        pn.changed(row, value);
    *redraw = true;
}

/* the panel, open on row open_on: until an item is chosen (its row) or Esc (-1). Up and Down
 * move between the rows, Left and Right (- and +) move a slider by a cell, Home and End to 0 and
 * 10; Enter or Space switches a checkbox, Enter moves on from a slider and chooses an item. The
 * mouse: a press on a row chooses it, on a slider's track sets the cell under it and follows it
 * while held; a click on a checkbox switches it, on an item chooses it */
static int panel(const char *title, std::vector<PanelRow> &rows, int open_on, void (*changed)(int, int))
{
    DosPopup *p = popup_create(0x800, (DosFont *)(void *)g_popup_font);
    if (!p)
        return -1;
    char buf[96];
    snprintf(buf, sizeof buf, "^%s", title);
    Popup_string(p, buf);
    Panel pn = {p, rows, changed, 0, open_on};
    for (PanelRow &r : rows) {
        if (r.kind == ROW_SLIDER) {
            snprintf(buf, sizeof buf, "%s", r.label.c_str());
            pn.label_w = max(pn.label_w, (int)style_text_width(&p->style, buf));
            snprintf(buf, sizeof buf, "%s|100%%", r.label.c_str());
        } else if (r.kind == ROW_CHECK)
            snprintf(buf, sizeof buf, "~[ %s", r.label.c_str());
        else
            snprintf(buf, sizeof buf, "%s", r.label.c_str());
        r.item = Popup_item(p, buf, (int16_t)(&r - rows.data() + 1));
    }
    /* wide enough for the labels, the track and "100%" */
    char pct[] = "100%";
    Popup_set_width(p,
                    (int16_t)(pn.label_w + TRACK_GAP + TRACK_W + TRACK_GAP + style_text_width(&p->style, pct)
                              + 2 * (p->margin + p->list_rows)));

    g_popup_over_europe = 0;
    g_text_alt = 0;
    text_close();
    while (key_ready())
        key_get();
    if (popup_layout(p) != 0) {
        Popup_dtor(p);
        return -1;
    }
    int16_t saved = port_save_under(&g_screen_port, -8, Rect4{p->r_h, p->r_w, p->r_y, p->r_x});
    input_reset();
    panel_draw(pn, true);

    int result = -1;
    bool running = true, dragging = false;
    while (running) {
        check_music();
        poll_input(0);
        bool redraw = false;
        int at = panel_row_at(pn, g_mouse_x, g_mouse_y);
        if (g_mouse_pressed && at >= 0) {
            if (at != pn.sel)
                pn.sel = at, redraw = true;
            int tx = panel_track_x(pn);
            dragging = rows[(size_t)at].kind == ROW_SLIDER && g_mouse_x >= tx - TRACK_GAP
                && g_mouse_x < tx + TRACK_W + TRACK_GAP;
        } else if (g_mouse_held && g_mouse_in_bar && !dragging && at >= 0 && at != pn.sel)
            pn.sel = at, redraw = true; /* (the button held: the row under it, as a popup's) */
        if (dragging && g_mouse_buttons)
            panel_set(pn, pn.sel, panel_value_at(pn, g_mouse_x), &redraw);
        if (g_mouse_clicked && !dragging && at >= 0 && at == pn.sel) {
            if (rows[(size_t)at].kind == ROW_CHECK)
                panel_set(pn, at, !rows[(size_t)at].value, &redraw);
            else if (rows[(size_t)at].kind == ROW_ITEM)
                result = at, running = false;
        }
        if (!g_mouse_buttons)
            dragging = false;
        if (key_ready()) {
            int key = key_get();
            PanelRow &r = rows[(size_t)pn.sel];
            int n = (int)rows.size();
            switch (key) {
            case 0x1b:
                running = false;
                break;
            case 0x148: /* Up */
                pn.sel = (pn.sel + n - 1) % n, redraw = true;
                break;
            case 0x150: /* Down */
                pn.sel = (pn.sel + 1) % n, redraw = true;
                break;
            case 0x14b: /* Left */
            case '-':
                if (r.kind == ROW_SLIDER)
                    panel_set(pn, pn.sel, r.value - 1, &redraw);
                break;
            case 0x14d: /* Right */
            case '+':
                if (r.kind == ROW_SLIDER)
                    panel_set(pn, pn.sel, r.value + 1, &redraw);
                break;
            case 0x147: /* Home */
                if (r.kind == ROW_SLIDER)
                    panel_set(pn, pn.sel, 0, &redraw);
                break;
            case 0x14f: /* End */
                if (r.kind == ROW_SLIDER)
                    panel_set(pn, pn.sel, CELLS, &redraw);
                break;
            case ' ':
            case 0xd:
                if (r.kind == ROW_CHECK)
                    panel_set(pn, pn.sel, !r.value, &redraw);
                else if (key == ' ')
                    break;
                else if (r.kind == ROW_SLIDER)
                    pn.sel = (pn.sel + 1) % n, redraw = true;
                else
                    result = pn.sel, running = false;
                break;
            }
        }
        if (running && redraw)
            panel_draw(pn, false);
        sync_frame(0, running && g_dragging ? 1 : 0);
    }
    port_restore_under(&g_screen_port, saved, -1, Rect4{p->r_h, p->r_w, p->r_y, p->r_x});
    popup_show(p);
    g_popup_nation = g_popup_dude = g_popup_tribe = -1;
    g_popup_help = g_popup_over_europe = 0;
    input_reset();
    Popup_dtor(p);
    return result;
}

/* an option's label in one of the original's dialogs, from the player's GAME.TXT (the section's
 * n-th option, from 0), so it is in the player's language; else `label` */
static std::string option_label(const char *section, int n, const char *label)
{
    std::string found = label;
    if (text_open(g_popup_game_txt, (char *)section) == 0) {
        int at = -1;
        while (char *l = text_get()) {
            if (at >= 0 && (!*l || *l == '@'))
                break;
            if (at == n) {
                found = l;
                break;
            }
            if (at >= 0 || !strcmp(l, "@options"))
                at++;
        }
        text_close();
    }
    return found;
}

/* SOUND's Background Music: the original's (SOUNDOPTIONS' first option) */
static std::string background_music_label(void)
{
    return option_label(LIT("SOUNDOPTIONS"), 0, tr("sound.background_music"));
}

static void sound_changed(int row, int value)
{
    if (row == 0)
        s_music = value * 10;
    else if (row == 1)
        s_sound = value * 10;
    soundcard_set_volume(s_music, s_sound); /* heard at once */
}

/* SOUND: the Music and the Sound, and Background Music. The volumes are heard as they move; the
 * game's three switches follow when the panel closes, as the original's Sound Options set them on
 * its OK (in a game; from the main menu the next game takes them). Esc keeps what was set */
static void sound_panel(int in_game)
{
    std::vector<PanelRow> rows = {{ROW_SLIDER, tr("sound.music"), s_music / 10, nullptr},
                                  {ROW_SLIDER, tr("sound.sound"), s_sound / 10, nullptr},
                                  {ROW_CHECK, background_music_label(), s_background_music, nullptr},
                                  {ROW_ITEM, tr("menu.done"), 0, nullptr}};
    panel(tr("sound.title"), rows, 0, sound_changed);
    s_background_music = rows[2].value != 0;
    if (in_game) {
        sound_switches();
        if (g_sound_event_music == 0 || g_sound_music == 0 || g_sound_effects == 0)
            sound_control(1);
    }
    settings_save();
}

/* INPUT: how the map scrolls besides the original's ways (map_pan.cpp). The player's, every game */
static void input_panel(void)
{
    std::vector<PanelRow> rows = {{ROW_CHECK, tr("input.edge_scroll"), s_edge_scroll, nullptr},
                                  {ROW_SLIDER, tr("input.edge_speed"), s_edge_speed, nullptr},
                                  {ROW_CHECK, tr("input.middle_drag"), s_middle_drag, nullptr},
                                  {ROW_CHECK, tr("input.left_drag"), s_left_drag, nullptr},
                                  {ROW_CHECK, tr("input.wheel_zoom"), s_wheel_zoom, nullptr},
                                  {ROW_CHECK, tr("input.path_preview"), s_path_preview, nullptr},
                                  {ROW_ITEM, tr("menu.done"), 0, nullptr}};
    panel(tr("input.title"), rows, 0, nullptr); /* (Esc keeps the switches as they are, as SOUND does) */
    s_edge_scroll = rows[0].value != 0;
    s_edge_speed = rows[1].value < 1 ? 1 : rows[1].value; /* (the slider's Off is its slowest) */
    s_middle_drag = rows[2].value != 0;
    s_left_drag = rows[3].value != 0;
    s_wheel_zoom = rows[4].value != 0;
    s_path_preview = rows[5].value != 0;
    settings_save();
}

/* INTERFACE: the original's Game and Colony Report Options: in a game the game's, as the GAME
 * menu's items called them (opencol's GAME menu leaves them out); from the main menu a new game's.
 * And opencol's Village Notes (village_notes.h), Action Cursors (action_cursor.h), Congress
 * Details (congress_choice.h), Turn Report (turn_report.h), Combat Analysis and its difficulty lines
 * (combat_detail.h), the colony name die (colony_names.h), the trade route notice (route_notice.h),
 * the player's, every game */
static void interface_menu(int in_game)
{
    int open_on = 1;
    for (;;) {
        int ans = menu(
            tr("interface.title"),
            {tr("interface.game_options"), tr("interface.colony_reports"),
             tr(s_village_notes ? "interface.village_notes_on" : "interface.village_notes_off"),
             tr(s_action_cursors ? "interface.action_cursors_on" : "interface.action_cursors_off"),
             tr(s_congress_details ? "interface.congress_details_on" : "interface.congress_details_off"),
             tr(s_turn_report ? "interface.turn_report_on" : "interface.turn_report_off"),
             tr(s_combat_detail ? "interface.combat_analysis_full" : "interface.combat_analysis_original"),
             tr(s_combat_difficulty ? "interface.combat_difficulty_on" : "interface.combat_difficulty_off"),
             tr(s_colony_name_die ? "interface.colony_name_die_on" : "interface.colony_name_die_off"),
             tr(s_route_notice ? "interface.route_notice_on" : "interface.route_notice_off"),
             tr("menu.back")},
            open_on);
        if (ans >= 3 && ans <= 10) {
            if (ans == 3) {
                s_village_notes = !s_village_notes;
                village_notes_show(s_village_notes);
            } else if (ans == 4)
                s_action_cursors = !s_action_cursors;
            else if (ans == 5) {
                s_congress_details = !s_congress_details;
                congress_details_show(s_congress_details);
            } else if (ans == 6) {
                s_turn_report = !s_turn_report;
                turn_report_show(s_turn_report);
            } else if (ans == 7) {
                s_combat_detail = !s_combat_detail;
                combat_detail_show(s_combat_detail);
            } else if (ans == 8) {
                s_combat_difficulty = !s_combat_difficulty;
                combat_difficulty_show(s_combat_difficulty);
            } else if (ans == 9) {
                s_colony_name_die = !s_colony_name_die;
                colony_name_die_show(s_colony_name_die);
            } else {
                s_route_notice = !s_route_notice;
                route_notice_show(s_route_notice);
            }
            settings_save();
            open_on = ans;
            continue;
        }
        if ((ans == 1 || ans == 2) && !in_game)
            new_game_options(ans == 2);
        else if (ans == 1)
            game_menu_options();
        else if (ans == 2)
            game_colony_options();
        else
            return;
        open_on = ans;
    }
}

/* SAVES: the original's Autosave (Game Options' switch, the same bit: in a game the game's, from
 * the main menu a new game's), which saves the game at the start of every turn and again every ten
 * years in the last two slots (demo_turn_check); and how many of those turns are kept besides
 * (saves.cpp: 0, or 10; another number written in OPENCOL.INI is kept until switched); and the
 * save browser (save_browser.h), the player's, every game. Quick Save and Quick Load have no
 * switch: Ctrl+S and Ctrl+L on the map */
static void saves_panel(int in_game)
{
    bool on = (in_game ? g_game.game_flags : s_def_game) & GAMEFLAG_AUTOSAVE;
    int keep = saves_keep();
    char kept[96];
    trf_n(kept, sizeof kept, "saves.keep", keep ? keep : 10, keep ? keep : 10);
    std::vector<PanelRow> rows = {
        {ROW_CHECK, option_label(LIT("GAMEOPTIONS"), 4, tr("saves.autosave")), on, nullptr},
        {ROW_CHECK, kept, keep > 0, nullptr},
        {ROW_CHECK, tr("saves.browser"), s_save_browser, nullptr},
        {ROW_ITEM, tr("menu.done"), 0, nullptr}};
    panel(tr("saves.title"), rows, 0, nullptr);
    s_save_browser = rows[2].value != 0;
    save_browser_show(s_save_browser);
    if ((rows[1].value != 0) != (keep > 0))
        saves_set_keep(rows[1].value ? 10 : 0);
    if ((rows[0].value != 0) != on) {
        if (in_game)
            g_game.game_flags = (int16_t)(g_game.game_flags ^ GAMEFLAG_AUTOSAVE);
        else {
            s_def_game ^= GAMEFLAG_AUTOSAVE;
            s_defaults = true;
        }
    }
    settings_save();
}

bool settings_has_more_saves(void)
{
    std::vector<std::string> files, labels;
    return saves_list(files, labels) > 0;
}

/* Load Game's "Quick save and autosaves...": the quick save, then the autosaves, the latest first,
 * ten at a time in a popup they scroll in */
bool settings_choose_more_saves(char out[13])
{
    std::vector<std::string> files, labels;
    if (saves_list(files, labels) == 0)
        return false;
    int ans = menu_scroll(tr("saves.more_title"), labels);
    if (ans == 0)
        return false;
    snprintf(out, 13, "%s", files[(size_t)(ans - 1)].c_str());
    return true;
}

/* SETTINGS: Display, Sound, Input, Interface (the original's Game and Colony Report Options) and
 * Saves. Sound has the original's Sound Options' switches (sound_panel) */
void settings_menu(int in_game)
{
    int open_on = 1;
    for (;;) {
        /* (OpenCol's own text, OPENCOL.TXT's @SETTINGS, read by the game's own text code) */
        int ans = ask_text_resource(LIT("OPENCOL"), LIT("SETTINGS"), (int16_t)open_on);
        if (ans == 1)
            display_menu(in_game);
        else if (ans == 2)
            sound_panel(in_game);
        else if (ans == 3)
            input_panel();
        else if (ans == 4)
            interface_menu(in_game);
        else if (ans == 5)
            saves_panel(in_game);
        else
            return;
        open_on = ans;
    }
}

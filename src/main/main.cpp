/* main.cpp -- the port's programs: the original's start, then its main.
 *
 *     opencol [--game DIR] [--exe VICEROY.EXE] [--save DIR] [--seed N] [--virtual-clock]
 *             [--no-sound] [--keys "down enter@300"] [game args]
 *     opencol-headless --exe PATH/VICEROY.EXE --game DIR --save DIR [--seed N] [--real-clock]
 *             [--keys "down enter@300 click@160,100"] [--declare] [--allai] [game args]
 *     opencol --help-env, opencol-headless --help-env: the switches in the environment
 *
 * The game's files are read from --game (the player's own copy) and everything the game writes
 * goes to --save. Without --game, the game is the folder with VICEROY.EXE that opencol is started
 * from or sits in, else the one remembered in OPENCOL.INI, else the one the player chooses (and
 * it is remembered). Without --save, opencol saves in saves/ in its own folder, the program's
 * (backend_own_dir), the saved games in the game's folder still seen beneath; its map editor saves
 * in maps/ there, where the game finds them; opencol-headless saves in the game's folder.
 * opencol's OPENCOL.INI and its log are beside the program: each copy of OpenCol keeps its
 * own, and may play its own copy of the game. opencol (built with OPENCOL_SDL,
 * src/platform/sdl.cpp) plays in a window, on the host's clock, with the seed from the clock as
 * the original's, and with the original's sound driver (soundcard.cpp); its --keys are typed
 * into the BIOS's buffer, @N being milliseconds after the key before. opencol-headless
 * (src/platform/headless.cpp) is the tests': the screen is drawn into memory nobody shows,
 * there is no sound card, the clock is the tests' unless --real-clock. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <string>
#include <vector>
#include <algorithm>
#include <exception>
#include <filesystem>
#include "port.h"
#include "data/data.h"
#include "map/map.h"
#include "run.h"
#include "../platform/backend.h"
#include "../platform/soundcard.h"
#include "debug_env.h"
#include "log.h"
#include "crash.h"
#include "fiber.h"
#include "ini.h"

/* A BIOS key code (INT 16h: scan code << 8 | ASCII) by name, as tests/oracle's key scripts name
 * them: a, A, alt-a, ctrl-a, 1, f1, shift-f1, ctrl-f1, alt-f1, enter, esc, up, pgdn, ... -1 if none. */
static int key_code(const char *name)
{
    if (name[0] == '0' && name[1] == 'x') /* a raw code, as opencol-sdl's recordings write them */
        return (int)strtol(name, nullptr, 16) & 0xffff;
    static const struct {
        const char *name;
        uint16_t key;
    } named[] = {{"esc", 0x011b},   {"bksp", 0x0e08},   {"tab", 0x0f09},    {"enter", 0x1c0d},
                 {"space", 0x3920}, {"home", 0x4700},   {"up", 0x4800},     {"pgup", 0x4900},
                 {"left", 0x4b00},  {"center", 0x4c00}, {"right", 0x4d00},  {"end", 0x4f00},
                 {"down", 0x5000},  {"pgdn", 0x5100},   {"ins", 0x5200},    {"del", 0x5300},
                 {"minus", 0x0c2d}, {"equals", 0x0d3d}, {"comma", 0x332c},  {"period", 0x342e},
                 {"slash", 0x352f}, {"plus", 0x4e2b},   {"kpminus", 0x4a2d}};
    for (auto &k : named)
        if (!strcmp(k.name, name))
            return k.key;
    static const struct {
        int base;
        const char *letters;
    } rows[] = {{0x10, "qwertyuiop"}, {0x1e, "asdfghjkl"}, {0x2c, "zxcvbnm"}};
    const char *n = name;
    int alt = 0, ctrl = 0, shift = 0;
    if (!strncmp(n, "alt-", 4))
        alt = 1, n += 4;
    else if (!strncmp(n, "ctrl-", 5))
        ctrl = 1, n += 5;
    else if (!strncmp(n, "shift-", 6))
        shift = 1, n += 6;
    if (n[0] && !n[1]) {
        for (auto &r : rows)
            for (int i = 0; r.letters[i]; i++) {
                int c = r.letters[i], sc = r.base + i;
                if (n[0] == c)
                    return alt ? sc << 8 : ctrl ? sc << 8 | (c - 0x60) : shift ? -1 : sc << 8 | c;
                if (n[0] == c - 0x20 && !alt && !ctrl && !shift)
                    return sc << 8 | (c - 0x20);
            }
        const char *digits = "1234567890";
        if (const char *d = strchr(digits, n[0]); d && !alt && !ctrl && !shift)
            return (0x02 + (int)(d - digits)) << 8 | n[0];
    }
    if ((n[0] == 'f') && n[1]) {
        int f = atoi(n + 1);
        if (f >= 1 && f <= 10)
            return ((alt ? 0x68 : ctrl ? 0x5e : shift ? 0x54 : 0x3b) + f - 1) << 8;
    }
    return -1;
}

/* A mouse entry of a key script, by name: click@X,Y (the left button down there, then up),
 * rclick@X,Y, press@X,Y (down, kept down), move@X,Y (up), drag@X1,Y1,X2,Y2 (down at one, moved
 * to the other, up), mouse@X,Y,B,N (one step: there, buttons B, after N reads; opencol-sdl's
 * recordings write these). X and Y are the screen's pixels; a last number N (click@X,Y,N) is the
 * mouse reads before each step (20). A read that moves the mouse still returns where it was
 * (the original's mouse_read takes the position first), so the mouse moves in a step of its
 * own before a button changes there. Each step is two entries, (N, F000h | x in the driver's 640
 * units) and (buttons << 8 | y, E000h), as tests/oracle's parse_script makes them; false if the
 * name is not the mouse's. */
static bool mouse_entries(const char *t, std::vector<uint16_t> &out)
{
    const char *at = strchr(t, '@');
    if (!at)
        return false;
    std::string name(t, at - t);
    int v[5], n = sscanf(at + 1, "%d,%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3], &v[4]);
    if (name == "mouse" && (n == 3 || n == 4)) { /* one step: X,Y, the buttons, the reads before it */
        out.push_back((uint16_t)(n == 4 ? v[3] : 20));
        out.push_back((uint16_t)(0xf000 | ((2 * v[0]) & 0x0fff)));
        out.push_back((uint16_t)(v[2] << 8 | (v[1] & 0xff)));
        out.push_back(0xe000);
        return true;
    }
    int pts = name == "drag" ? 4 : 2, reads = n == pts + 1 ? v[pts] : 20;
    if (n != pts && n != pts + 1)
        return false;
    auto put = [&](int b, int x, int y) {
        out.push_back((uint16_t)reads);
        out.push_back((uint16_t)(0xf000 | ((2 * x) & 0x0fff)));
        out.push_back((uint16_t)(b << 8 | (y & 0xff)));
        out.push_back(0xe000);
    };
    if (name == "click")
        put(0, v[0], v[1]), put(1, v[0], v[1]), put(0, v[0], v[1]);
    else if (name == "rclick")
        put(0, v[0], v[1]), put(2, v[0], v[1]), put(0, v[0], v[1]);
    else if (name == "press")
        put(0, v[0], v[1]), put(1, v[0], v[1]);
    else if (name == "move")
        put(0, v[0], v[1]);
    else if (name == "drag")
        put(0, v[0], v[1]), put(1, v[0], v[1]), put(1, v[2], v[3]), put(1, v[2], v[3]), put(0, v[2], v[3]);
    else
        return false;
    return true;
}

/* dir's file named name, in any case ("" if none) */
static std::string find_file(const std::string &dir, const char *name)
{
    std::error_code ec;
    for (auto &e : std::filesystem::directory_iterator(dir.empty() ? "." : dir, ec)) {
        std::string n = e.path().filename().string();
        if (n.size() == strlen(name) && !strncasecmp(n.c_str(), name, n.size()))
            return e.path().string();
    }
    return "";
}

/* the folder the program's file is in: the backend's answer, else argv[0]'s ("" if neither) */
static std::string own_dir(const char *argv0)
{
    std::string dir = backend_program_dir();
    if (!dir.empty())
        return dir;
    std::error_code ec;
    std::filesystem::path self = std::filesystem::absolute(argv0, ec);
    return !ec && self.has_parent_path() ? self.parent_path().string() : "";
}

/* 1 if a file can be made in dir (a program unpacked into Program Files, or one macOS runs from a
 * copy it made, cannot) */
static bool writable(const std::string &dir)
{
    std::string probe = dir + "/OPENCOL.TMP";
    FILE *f = fopen(probe.c_str(), "wb");
    if (!f)
        return false;
    fclose(f);
    remove(probe.c_str());
    return true;
}

/* the folder with VICEROY.EXE: the current one, else the program's own */
static std::string find_game(const std::string &own)
{
    if (!find_file(".", "VICEROY.EXE").empty())
        return ".";
    if (!own.empty() && !find_file(own, "VICEROY.EXE").empty())
        return own;
    return "";
}

/* the folder at or below dir (three levels down at most) with VICEROY.EXE: the shallowest, by
 * name; "" if none. The player may choose the game's install folder, not its COLONIZE. */
static std::string game_in(const std::string &dir)
{
    namespace fs = std::filesystem;
    std::vector<fs::path> level = {fs::path(dir)};
    int seen = 0;
    for (int depth = 0; depth <= 3 && !level.empty(); depth++) {
        std::vector<fs::path> next;
        for (const fs::path &d : level) {
            if (!find_file(d.string(), "VICEROY.EXE").empty())
                return d.string();
            std::error_code ec;
            std::vector<fs::path> subs;
            for (fs::directory_iterator it(d, fs::directory_options::skip_permission_denied, ec), end;
                 !ec && it != end; it.increment(ec)) {
                std::error_code e;
                if (it->path().filename().string()[0] != '.' && it->is_directory(e) && !it->is_symlink(e))
                    subs.push_back(it->path());
            }
            std::sort(subs.begin(), subs.end());
            for (const fs::path &sub : subs)
                if (++seen <= 2000) /* (a folder far above the game's) */
                    next.push_back(sub);
        }
        level.swap(next);
    }
    return "";
}

/* OpenCol 0.7 kept its saved games and maps beside the program: they move into saves/ and maps/,
 * a name already there staying where it was. Where the program sits in the game's folder, only
 * OpenCol's own .SVX and .MPX move: the .SAV, .MP and .MPP there are the 1994 game's. */
static void move_old_files(const std::string &own, const std::string &game, const std::string &saves,
                           const std::string &maps)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    bool in_game = fs::equivalent(own, game, ec) || ec; /* (unsure: the game's files stay) */
    std::vector<std::pair<fs::path, const std::string *>> moves;
    for (fs::directory_iterator it(own, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e;
        if (!it->is_regular_file(e))
            continue;
        std::string ext = it->path().extension().string();
        for (auto &c : ext)
            c = (char)toupper((unsigned char)c);
        const std::string *to = ext == ".SVX" ? &saves
            : ext == ".MPX"                   ? &maps
            : in_game                         ? nullptr
            : ext == ".SAV"                   ? &saves
            : ext == ".MP" || ext == ".MPP"   ? &maps
                                              : nullptr;
        if (to)
            moves.emplace_back(it->path(), to);
    }
    for (auto &[from, to] : moves) {
        std::string name = from.filename().string();
        if (!find_file(*to, name.c_str()).empty())
            continue;
        std::error_code e;
        fs::rename(from, fs::path(*to) / name, e);
        if (e)
            log_msg(LOG_WARN, "cannot move %s into %s", from.string().c_str(), to->c_str());
        else
            log_msg(LOG_PORT, "%s: moved into %s", from.string().c_str(), to->c_str());
    }
}

/* OPENCOL.INI's key = value (ini.h) */
static std::string cfg_get(const std::string &path, const std::string &key)
{
    Ini ini;
    ini_load(ini, path);
    return ini_get(ini, key);
}

/* key = value in the file, in its line or its section; the other lines as they were */
static void cfg_put(const std::string &path, const std::string &key, const std::string &value)
{
    Ini ini;
    if (!ini_load(ini, path))
        ini = ini_new();
    ini_set(ini, key, value);
    if (!ini_save(ini, path))
        log_msg(LOG_WARN, "cannot write %s", path.c_str());
}

/* the game's run, on its fiber (fiber.h): the program's run, and opencol's runs after it for Exit to
 * Main Menu (port_restart_request): the game ended as Exit to DOS ends it, the program is loaded
 * again and runs from its start, as if the player had started it again */
struct GameRun {
    const char *exe, *game, *save;
    std::vector<const char *> *args;
    int result;
    std::exception_ptr error; /* (an exception does not leave a fiber: the host rethrows it) */
};

static void game_run(void *p)
{
    GameRun &g = *(GameRun *)p;
    try {
        int r = port_run(g.game, g.save, (int)g.args->size(), g.args->data());
#ifdef OPENCOL_SDL
        while (r == 0 && port_restart_wanted()) {
            wide_restart();
            uint8_t bios[0x100]; /* the BIOS data area outlives the program: the keyboard, the clock */
            memcpy(bios, g_mem + 0x400, sizeof bios);
            if (port_load(g.exe, 0x08a3, 0xa000) != 0)
                break;
            memcpy(g_mem + 0x400, bios, sizeof bios);
            std::vector<const char *> args = *g.args; /* the war won: -W, the score (play_closing) */
            if (const char *arg = port_restart_arg())
                args.push_back(arg);
            r = port_run(g.game, g.save, (int)args.size(), args.data());
        }
#endif
        g.result = r;
    } catch (...) {
        g.error = std::current_exception();
    }
}

/* the log's first lines after the build's: what this run plays, and how (log.h) */
static void log_run(const char *game, const char *exe, const char *save, const std::string &cfg,
                    int virtual_clock, int32_t seed, const std::vector<const char *> &args)
{
    uint32_t hash = 2166136261u; /* FNV-1a of VICEROY.EXE: which release of the game */
    long size = 0;
    if (FILE *f = fopen(exe, "rb")) {
        int c;
        while ((c = fgetc(f)) != EOF) {
            hash = (hash ^ (uint32_t)c) * 16777619u;
            size++;
        }
        fclose(f);
    }
    log_msg(LOG_PORT, "the game: %s (VICEROY.EXE, %ld bytes, FNV-1a %08x)", game, size, (unsigned)hash);
    log_msg(LOG_PORT, "saved games: %s", save);
    Ini ini;
    if (!cfg.empty() && ini_load(ini, cfg))
        for (auto &e : ini_entries(ini))
            log_msg(LOG_PORT, "setting %s = %s", e.first.c_str(), e.second.c_str());
    std::string more;
    for (size_t i = 1; i < args.size(); i++)
        more += std::string(" ") + args[i];
    char seed_text[24];
    snprintf(seed_text, sizeof seed_text, "%ld", (long)seed);
    log_msg(LOG_PORT, "the clock: %s; the seed: %s%s%s", virtual_clock ? "virtual" : "real",
            seed < 0 ? "from the clock" : seed_text,
            more.empty() ? "" : "; the game's arguments:", more.c_str());
    crash_folders(game, save);
}

int main(int argc, char **argv)
{
    const char *exe = nullptr, *game = nullptr, *save = nullptr;
    int32_t seed = -1;
#ifdef OPENCOL_SDL
    int virtual_clock = 0, declare = 0, allai = 0;
    const char *name = "opencol";
#else
    int virtual_clock = 1, declare = 0, allai = 0;
    const char *name = "opencol-headless";
#endif
    std::vector<uint16_t> keys;
    std::vector<const char *> args = {"VICEROY.EXE"};
    std::string view; /* docs/resolution-plan.md */
    bool aspect_given = false, scale_given = false;
    int res_w = 800, res_h = 600;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help-env")) { /* the switches in the environment (debug_env.h) */
            debug_env_help(stdout);
            return 0;
        }
        if (!strcmp(argv[i], "--exe") && i + 1 < argc)
            exe = argv[++i];
        else if (!strcmp(argv[i], "--game") && i + 1 < argc)
            game = argv[++i];
        else if (!strcmp(argv[i], "--save") && i + 1 < argc)
            save = argv[++i];
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc)
            seed = (int32_t)strtol(argv[++i], nullptr, 0);
        else if (!strcmp(argv[i], "--real-clock"))
            virtual_clock = 0;
        else if (!strcmp(argv[i], "--virtual-clock"))
            virtual_clock = 1;
        else if (!strcmp(argv[i], "--declare"))
            declare = 1;
        else if (!strcmp(argv[i], "--allai"))
            allai = 1;
        else if (!strcmp(argv[i], "--no-sound"))
            soundcard_disable();
        else if (!strcmp(argv[i], "--view") && i + 1 < argc) {
            /* classic: the original's 320 x 200; wide: the map screen at --resolution */
            view = argv[++i];
            if (view != "classic" && view != "wide") {
                fprintf(stderr, "--view: classic or wide\n");
                return 2;
            }
        } else if (!strcmp(argv[i], "--resolution") && i + 1 < argc) {
            if (sscanf(argv[++i], "%dx%d", &res_w, &res_h) != 2 || res_w < 320 || res_h < 200) {
                fprintf(stderr, "--resolution: WxH, at least 320x200\n");
                return 2;
            }
            if (view.empty())
                view = "wide";
        } else if (!strcmp(argv[i], "--aspect") && i + 1 < argc) {
            /* 4:3: the pixels as tall as a 1994 monitor showed them; 1:1 square (the default) */
            const char *v = argv[++i];
            if (strcmp(v, "4:3") && strcmp(v, "1:1")) {
                fprintf(stderr, "--aspect: 4:3 or 1:1\n");
                return 2;
            }
            display_set_tall_pixels(!strcmp(v, "4:3"));
            aspect_given = true;
        } else if (!strcmp(argv[i], "--fit")) {
            /* the wide view filling the window: its size divided by the UI scale */
            res_w = res_h = -1;
            if (view.empty())
                view = "wide";
        } else if (!strcmp(argv[i], "--scale") && i + 1 < argc) {
            /* the UI scale: each game pixel N of the window's points (2 by default) */
            int k = atoi(argv[++i]);
            if (k < 1 || k > 16) {
                fprintf(stderr, "--scale: 1 to 16\n");
                return 2;
            }
            display_set_scale(k);
            scale_given = true;
        } else if (!strcmp(argv[i], "--keys") && i + 1 < argc) {
            /* tests/oracle's key script: "down down enter@300", a key and the polls before it */
            std::string script = argv[++i];
            for (char *t = strtok(&script[0], " "); t; t = strtok(nullptr, " ")) {
                if (mouse_entries(t, keys))
                    continue;
                char *at = strchr(t, '@');
                uint16_t polls = 200;
                if (at) {
                    *at = 0;
                    polls = (uint16_t)atoi(at + 1);
                }
                int k = key_code(t);
                if (k < 0) {
                    fprintf(stderr, "--keys: no key named %s\n", t);
                    return 2;
                }
                keys.push_back(polls);
                keys.push_back((uint16_t)k);
            }
        } else
            args.push_back(argv[i]);
    }
    /* the folder for opencol's files, the program's own (opencol's; the tests' program keeps
     * none), and its OPENCOL.INI */
    std::string own = own_dir(argc > 0 ? argv[0] : "");
    std::string user = backend_own_dir(), cfg, saves, maps;
    if (!user.empty()) {
        saves = user + "/saves";
        maps = user + "/maps";
        std::error_code made;
        std::filesystem::create_directories(saves, made);
        std::filesystem::create_directories(maps, made);
        if (!writable(user) || !writable(saves) || !writable(maps)) {
            std::string msg = "OpenCol keeps its saved games, maps and settings in its own folder, "
                              "and cannot write to\n"
                + user
                + "\n\nMove the OpenCol folder to one you can write to (your Documents, say) and "
                  "start it there.";
            backend_message(msg.c_str());
            return 2;
        }
        /* the run's log and its crash reports (log.h, crash.h): a run before that ended without a
         * report is reported from its log first, which log_open then keeps as OPENCOL.LOG.1 */
        crash_open(user.c_str());
        log_open(user.c_str());
        cfg = find_file(user, "OPENCOL.INI");
        if (cfg.empty())
            cfg = user + "/OPENCOL.INI";
        /* OpenCol 0.6 and before kept OPENCOL.CFG, bare key=value lines: the one beside the
         * program becomes the first OPENCOL.INI (its game= read below), the old file left as it
         * was */
        std::error_code ec;
        std::string old = find_file(user, "OPENCOL.CFG");
        if (!std::filesystem::exists(cfg, ec) && !old.empty() && ini_convert(old, cfg))
            log_msg(LOG_PORT, "%s: the settings of %s", cfg.c_str(), old.c_str());
    }
    /* the game's folder: --game; the one with VICEROY.EXE we are started from or sit in; the one
     * remembered; else the one the player chooses, remembered for the next start */
    std::string found_game, found_exe, chosen;
    if (!game) {
        found_game = find_game(own);
        std::string remembered = cfg.empty() ? "" : cfg_get(cfg, "game");
        if (found_game.empty() && !remembered.empty())
            found_game = game_in(remembered);
        if (found_game.empty()) {
            std::string text = "OpenCol plays your copy of Sid Meier's Colonization for DOS.\n\n"
                               "Choose its folder: the one with VICEROY.EXE (in the GOG version, "
                               "the COLONIZE folder), or a folder above it.";
            std::string start =
                remembered.empty() ? "" : std::filesystem::path(remembered).parent_path().string();
            char dir[4096];
            int r;
            while ((r = backend_choose_folder(text.c_str(), start.c_str(), dir, sizeof dir)) == 1) {
                found_game = game_in(dir);
                if (!found_game.empty())
                    break;
                text = std::string("There is no VICEROY.EXE in\n") + dir
                    + "\nnor in the folders below it.\n\n"
                      "Choose the folder of your copy of Sid Meier's Colonization for DOS.";
                start = dir;
            }
            if (r == 0)
                return 2; /* the player quit */
            chosen = found_game;
        }
        if (!found_game.empty())
            game = found_game.c_str();
    }
    if (game && !exe) {
        found_exe = find_file(game, "VICEROY.EXE");
        if (!found_exe.empty())
            exe = found_exe.c_str();
    }
    if (game && !save) {
        save = user.empty() ? game : saves.c_str();
        if (!user.empty())
            move_old_files(user, game, saves, maps);
    }
    if (game)
        backend_set_game_dir(game, maps.empty() ? save : maps.c_str());
    /* the maps, and beside the program a translator's LANG.po (i18n.h), read beneath the saves */
    const char *also[] = {maps.c_str(), user.c_str()};
    dos_set_read_also(also, 2);
    if (!exe || !game || !save) {
        char msg[1024];
#ifdef __linux__
        /* no folder dialog on Linux (sdl.cpp's backend_choose_folder): where the game must be */
        if (!game) {
            snprintf(msg, sizeof msg,
                     "OpenCol plays your copy of Sid Meier's Colonization for DOS, and did not find "
                     "it.\n\n"
                     "Put OpenCol into the game's folder, the one with VICEROY.EXE (in the GOG "
                     "version, the COLONIZE folder), and start it there.\n\n"
                     "Or start it with --game FOLDER, or name the folder in OPENCOL.INI "
                     "(game = FOLDER).");
            backend_message(msg);
            return 2;
        }
#endif
        snprintf(msg, sizeof msg,
                 "%s needs your copy of Colonization for DOS: the folder with VICEROY.EXE.\n\n"
                 "Start %s in that folder, or start it with --game FOLDER.\n\n"
                 "usage: %s [--game DIR] [--exe VICEROY.EXE] [--save DIR] [--seed N] [game args]",
                 name, name, name);
        backend_message(msg);
        return 2;
    }
    if (!cfg.empty()) {
        /* OpenCol 0.4 kept OPENCOL.CFG beside the saved games (the game's folder, or --save's):
         * the first OPENCOL.INI holds its settings; else it is the skeleton, every setting
         * explained */
        std::error_code ec;
        if (!std::filesystem::exists(cfg, ec)) {
            bool converted = false;
            for (const char *dir : {save, game}) {
                std::string old = find_file(dir, "OPENCOL.CFG");
                if (!old.empty() && ini_convert(old, cfg)) {
                    log_msg(LOG_PORT, "%s: the settings of %s", cfg.c_str(), old.c_str());
                    converted = true;
                    break;
                }
            }
            if (!converted && !ini_save(ini_new(), cfg))
                log_msg(LOG_WARN, "cannot write %s", cfg.c_str());
        }
        if (!chosen.empty())
            cfg_put(cfg, "game", std::filesystem::absolute(chosen, ec).lexically_normal().string());
    }
#ifdef OPENCOL_SDL
    /* opencol's map fills the window unless OPENCOL.INI or a flag says otherwise: a larger
     * window shows more of the map (the tests' program keeps the original's 320 x 200) */
    if (view.empty())
        wide_configure(-1, -1);
    /* opencol's settings (OPENCOL.INI above, else beside the saved games); a flag given here
     * wins this run */
    settings_enable(cfg.empty() ? (std::string(save) + "/OPENCOL.INI").c_str() : cfg.c_str(), !view.empty(),
                    aspect_given, scale_given);
    port_open_maps();   /* the community's bigger maps, and their games (game_limits.h) */
    port_open_routes(); /* 100 trade routes, not 12 (game_limits.h) */
#else
    (void)aspect_given; /* the tests' program has no settings */
    (void)scale_given;
#endif
    if (view == "wide")
        wide_configure(res_w, res_h);
    log_run(game, exe, save, cfg, virtual_clock, seed, args);
    if (port_load(exe, 0x08a3, 0xa000) != 0) {
        fprintf(stderr, "%s: not a DOS program\n", exe);
        return 1;
    }
    if (backend_open() != 0)
        return 1;
    port_configure(virtual_clock, seed);
    port_keys(keys.data(), (int)keys.size() / 2);
    port_scenario(declare, allai);
    /* the host's loop (docs/port.md): the game on its fiber until a polling place yields, then the
     * host's work (backend_host: the events, the screen, the wait it asked for) */
    GameRun run = {exe, game, save, &args, 0, nullptr};
    if (Fiber *f = fiber_create((size_t)64 << 20, game_run, &run)) {
        while (fiber_resume(f))
            backend_host(port_yield_wait());
        fiber_destroy(f);
    } else
        game_run(&run); /* no fiber: the game's loop is the program's, the host's work inside it */
    if (run.error) {
        try {
            std::rethrow_exception(run.error);
        } catch (const std::exception &e) {
            crash_report("an error it did not expect", e.what());
            throw;
        } catch (...) {
            crash_report("an error it did not expect", "an exception of a kind the port does not know");
            throw;
        }
    }
    int r = run.result;
#ifdef OPENCOL_SDL
    /* the player told why the game stopped, before the window goes: a part of the game the port
     * cannot run, or the game's own error (its text, which the original left on the DOS screen) */
    if (r == -1000)
        crash_report("a part of the game it cannot run", port_stall_reason());
    else if (r == 3 && log_game_output_lines() > 0) {
        char text[2048];
        log_game_output_tail(text, sizeof text, (int)std::min<uint32_t>(log_game_output_lines(), 12));
        crash_report("an error of the game's", text);
    }
#endif
#ifndef OPENCOL_SDL
    /* OPENCOL_SHOT=file.ppm: the screen as the run left it, through the DAC (a headless run's
     * only view: design a key script on the port, then record the original with it) */
    if (const char *shot = debug_env(ENV_OPENCOL_SHOT))
        display_write_ppm(shot);
#endif
    backend_close();
    if (r == -1000)
        fprintf(stderr, "the run stopped: %s\n", port_stall_reason());
    log_msg(LOG_PORT, "the end: %d", r);
    crash_closed();
    return r < 0 ? 1 : r;
}

/* run.cpp -- a session of the map editor in opencol (mapedit_run.h).
 *
 * The editor's main (editor_main) runs as its own main did, with the game's folder as its
 * root, and returns when the player leaves the editor. Its globals keep their values from a
 * session to the next, as a program's would while it runs: a second session starts from the
 * same files (it loads its art and a map again) with the last brush still chosen. Its two
 * ways out that are not a return -- the fatal error's exit (embed.h) and the window closed --
 * come back here through a longjmp; only the editor's C lies between.
 *
 * opencol turns on all of OpenCol/mapedit's improvements (options.h): 64 steps of Undo and
 * Redo, the checks before saving, Export Map as PNG (into the folder opencol was started in,
 * else opencol's maps/), Play This Map, and the new-map menu (New empty map, Load existing
 * map, Generate random map), whose generator is the game's own New World
 * (map_generate_for_editor, src/game/map/generate.cpp), and Exit to Main Menu with Exit Game for
 * Exit to DOS (Exit Game ends the program, as closing the window does). The game's folder is only read: the maps the
 * editor writes go to opencol's maps/, where the game looks before its own folder (src/port/dos.cpp). */
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "mapedit_run.h"
#include "../port/i18n.h"
#include "prefix.h"
extern "C" {
#include "host.h"
void editor_main(short argc, char **argv);
void msc_set_root(const char *dir);
void msc_set_write_root(const char *dir);
int16_t map_generate_for_editor(const int16_t *choice, uint8_t *terrain, uint8_t *continent, int16_t w, int16_t h);
#include "options.h" /* last: the editor's run-time header defines min, max and the ctype names */
extern i16 exit_value;
const char *map_error_text(void); /* core/mapfile.c: why the map did not open */
}
/* src/port/settings.cpp (canvas.h): the game's Settings > Input, and the editor's own switch */
bool settings_edge_scroll(void);
bool settings_middle_drag(void);
bool settings_wheel_zoom(void);
bool settings_editor_click_paint(void);
void settings_set_editor_click_paint(bool on);

static jmp_buf s_out;
static bool s_running;
static char s_failure[256];

extern "C" void mapedit_exit(int)
{
    longjmp(s_out, 1);                      /* the editor's exit(): its fatal error's (exit(3)) */
}

extern "C" void mapedit_window_closed(void)
{
    longjmp(s_out, 3);
}

/* what the editor's exit_value says could not be had (mapedit.c's viceroy_game, assets.c,
 * mapfile.c) */
static void describe(int v)
{
    const char *file = nullptr;
    switch (v) {
    case 0x13: file = "VICEROY.PAL"; break;
    case 0x15: file = "FONTINTR"; break;
    case 0x16: file = "FONTTINY"; break;
    case 0x17: file = "CURSOR"; break;
    case 0x18: file = "PHYS0"; break;
    case 0x19: file = "ICONS"; break;
    case 0x1b: file = "WOODTILE"; break;
    case 0x322: file = tr("editor.fail.terrain_art"); break;
    }
    if (file)
        trf(s_failure, sizeof s_failure, "editor.fail.file", file);
    else if (v == 0x14 || v == 0x1a || v == 0x321)
        trf(s_failure, sizeof s_failure, "editor.fail.memory");
    else
        trf(s_failure, sizeof s_failure, "editor.fail.open", map_error_text());
}

extern "C" int mapedit_run(const char *dir, const char *save_dir, const char *open, char *play, int size)
{
    if (s_running)
        return 1;
    static char name[] = "MAPEDIT.EXE";
    static char flag[8 + MAP_NAME_MAX]; /* -M:NAME.MP */
    static char *argv[] = {name, flag, nullptr};
    snprintf(flag, sizeof flag, "-M:%s", open ? open : ""); /* open: the editor's own M:file flag */
    HostOptions opt = {};
    int r = 0;
    s_running = true;
    s_failure[0] = 0;
    editor_options.undo_levels = 64;
    editor_options.save_checks = 1;
    editor_options.export_png = 1;
    editor_options.export_dir = nullptr;    /* the current folder: where opencol was started */
    editor_options.export_fallback = save_dir && *save_dir ? save_dir : nullptr;
    editor_options.play = 1;
    editor_options.new_map_menu = 1;
    editor_options.generate_map = map_generate_for_editor;
    editor_options.exit_choice = 1;
    editor_options.map_size = 1;
    editor_options.wheel_zoom = settings_wheel_zoom(); /* the game's Settings > Input */
    editor_options.middle_drag = settings_middle_drag();
    editor_options.edge_scroll = settings_edge_scroll();
    editor_options.click_paint = settings_editor_click_paint();
    editor_options.long_names = 1;
    exit_value = 0;
    host_init(&opt);
    msc_set_root(dir);
    msc_set_write_root(save_dir);
    switch (setjmp(s_out)) {
    case 0:
        editor_main(open && *open ? 2 : 1, argv);
        if (exit_value) {
            describe(exit_value);
            r = 1;
        } else if (editor_options.exit_game)
            r = 2; /* Exit Game: as the window closed */
        else if (editor_options.play_map[0] && play && size > 0) {
            snprintf(play, (size_t)size, "%s", editor_options.play_map);
            r = 3;
        }
        break;
    case 3:
        r = 2;
        break;
    default:
        trf(s_failure, sizeof s_failure, "editor.fail.error");
        r = 1;
        break;
    }
    settings_set_editor_click_paint(editor_options.click_paint != 0); /* (kept in OPENCOL.INI) */
    s_running = false;
    return r;
}

extern "C" const char *mapedit_failure(void)
{
    return s_failure;
}

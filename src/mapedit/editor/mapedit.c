/* mapedit.c -- the editor: startup, the command line, the menu bar's commands, the file menu. */
/*
 * editor_main reads the command line and calls viceroy_game, which sets up the screen, the
 * clock, the mouse, the palette, the fonts and the art, gets a map ready (start_new_game) and
 * runs the editor (turn_control_loop, input.c) until it is left, then puts the screen back in
 * text mode. A failure on the way sets exit_value, which editor_main prints.
 *
 * The menu bar comes from MAPMENU.TXT, one section per title (game, view, cup, help), each
 * listing the title and then its items in order; construct_mapedit_menu gives every item its
 * command id and execute_menu_event carries the commands out. The popups' texts come from
 * MAPEDIT.TXT by section name (SAVE, EXIT, HELP1 ...).
 *
 * mapfile.c reads and writes the map files (.MP); this file only chooses them: map_name is
 * the current one, and file_menu offers the ones in the game folder.
 */
#include <stdlib.h>

#include "msc.h"
#pragma pack(2)   /* records packed on 2-byte boundaries, as the 1994 compiler did */
#include "editstate.h"
#include "assets.h"
#include "checks.h"
#include "edit.h"
#include "error.h"
#include "game.h"
#include "infopanel.h"
#include "input.h"
#include "mapview.h"
#include "theme.h"
#include "tilepicker.h"
#include "buffer.h"
#include "fileio.h"
#include "font.h"
#include "hspot.h"
#include "keys.h"
#include "loader.h"
#include "machine.h"
#include "map.h"
#include "mapedit.h"
#include "mapimage.h"
#include "mcga.h"
#include "mem.h"
#include "menu.h"
#include "mouse.h"
#include "options.h"
#include "pack.h"
#include "pal.h"
#include "popup.h"
#include "screen.h"
#include "sprite.h"
#include "text.h"
#include "timer.h"
#include "units.h"
#include "video.h"
#include "records.h"
#include "layers.h" /* opencol */
#include "shape.h"
#include "pointer.h"
#include "scenario.h"
#include "../../port/i18n.h"

/* Settings of the game's engine that the editor keeps but does not use: editor_main clears
 * mads_mode and file_set, and nothing reads either. */
i16 mads_mode = 0;
i16 file_set = 0;

/* The port's menu items (options.h), which MAPMENU.TXT does not have. The menu code may
 * shift an item's text in place, so each is an array, not a string literal.
 * opencol: their words from the catalogue (i18n.h), copied in by menu_text. */
static char item_export[48];
static char item_play[48];
static char item_redo[48];
static char item_exit_menu[48];
static char item_exit_game[48];
/* opencol: the Place menu's (layers.h, docs/proposals/mpx-editor.md), the layers on F5-F9 as the
 * zoom levels are on F1-F4 */
static char place_title[24];
static char place_items[MXL_LAYERS][48];
static char place_seed[48];
static char place_clear[48];
static char place_all[48];
static char place_year[48];
static char place_nations[48];
static const char *layer_key[MXL_LAYERS] = {"editor.layer.terrain", "editor.layer.resources", "editor.layer.rumours",
                                            "editor.layer.villages", "editor.layer.starts", "editor.layer.roads",
                                            "editor.layer.units"};
/* the layers' keys: F5-F9, F10 for Roads; Units has none (F11 is the window's full screen) */
static const char *layer_hotkey[MXL_LAYERS] = {"~F~5  ", "~F~6  ", "~F~7  ", "~F~8  ", "~F~9  ", "~F1~0 ", "      "};
/* opencol: an item's text from the catalogue (i18n.h), into its own array */
static char item_resize[48];
static char item_click[48];

static char *menu_text(char *buf, i16 size, const char *key)
{
    msc_strncpy(buf, (char *)tr(key), size - 1);
    buf[size - 1] = 0;
    return buf;
}

/* opencol: View's zoom levels on a screen larger than 320 x 200, whose view holds more squares
 * than MAPMENU.TXT's 120 x 96 to 15 x 12 */
static char zoom_items[4][32];

static char *zoom_item(i16 k, char *text)
{
    i16 w = (SCREEN_RIGHT(0xf0) & ~15) >> 4, h = ((SCREEN_H - 8) & ~15) >> 4;

    if (w == 15 && h == 12)
        return text;
    msc_sprintf(zoom_items[k], "~F~%d  ", k + 1);
    trf(zoom_items[k] + msc_strlen(zoom_items[k]), sizeof zoom_items[k] - msc_strlen(zoom_items[k]),
        "editor.menu.zoom", w << (3 - k), h << (3 - k));
    return zoom_items[k];
}

/* Builds the menu bar from MAPMENU.TXT: the titles Editor (bar id 1), View (2), Map (6) and
 * Help (7, placed at the right), their items in the file's order with the command ids
 * execute_menu_event takes, and "" items as separators. Sets menu_bar. Returns 0, or 1 when
 * a section of MAPMENU.TXT is missing (the bar is then left half built).
 * Port: the options add Export Map as PNG (0x70) and Play This Map (0x71) after Create Map,
 * and Redo (0x72) after Undo; with exit_choice, Exit to DOS is Exit to Main Menu (0x1f) and
 * Exit Game (0x73). */
i16 construct_mapedit_menu(void)
{
    i16 result;
    i16 r;

    result = 1;
    menu_bar = menu_create(0x800, menu_font);
    if (menu_bar != 0) {
        if (text_open("mapmenu", "game"))
            goto out;
        menu_add_bar_item(menu_bar, text_get(), 1, 0);
        menu_add_item(menu_bar, 1, text_get(), 0x1a);
        menu_add_item(menu_bar, 1, text_get(), 0x13);
        menu_add_item(menu_bar, 1, text_get(), 0x1b);
        menu_add_item(menu_bar, 1, text_get(), 0x14);
        if (editor_options.export_png)
            menu_add_item(menu_bar, 1, menu_text(item_export, sizeof item_export, "editor.menu.export"), 0x70);
        if (editor_options.play)
            menu_add_item(menu_bar, 1, menu_text(item_play, sizeof item_play, "editor.menu.play"), 0x71);
        menu_add_item(menu_bar, 1, "", 0);
        if (editor_options.exit_choice) {
            text_get();
            menu_add_item(menu_bar, 1, menu_text(item_exit_menu, sizeof item_exit_menu, "editor.menu.exit_menu"), 0x1f);
            menu_add_item(menu_bar, 1, menu_text(item_exit_game, sizeof item_exit_game, "editor.menu.exit_game"), 0x73);
        } else
            menu_add_item(menu_bar, 1, text_get(), 0x1f);
        if (text_open("mapmenu", "view"))
            goto out;
        menu_add_bar_item(menu_bar, text_get(), 2, 0);
        menu_add_item(menu_bar, 2, text_get(), 0x24);
        menu_add_item(menu_bar, 2, text_get(), 0x25);
        menu_add_item(menu_bar, 2, "", 0);
        for (r = 0; r < 4; r++)
            menu_add_item(menu_bar, 2, zoom_item(r, text_get()), (i16)(0x26 + r));
        menu_add_item(menu_bar, 2, "", 0);
        menu_add_item(menu_bar, 2, text_get(), 0x2b);
        if (text_open("mapmenu", "cup"))
            goto out;
        menu_add_bar_item(menu_bar, text_get(), 6, 0);
        menu_add_item(menu_bar, 6, text_get(), 0x4b);
        menu_add_item(menu_bar, 6, text_get(), 0x4c);
        menu_add_item(menu_bar, 6, "", 0);
        menu_add_item(menu_bar, 6, text_get(), 0x4d);
        menu_add_item(menu_bar, 6, text_get(), 0x4a);
        if (editor_options.map_size) /* opencol: shape.h */
            menu_add_item(menu_bar, 6, menu_text(item_resize, sizeof item_resize, "editor.menu.resize"), 0x74);
        menu_add_item(menu_bar, 6, menu_text(item_click, sizeof item_click, "editor.menu.click_paint"), 0x75); /* pointer.h */
        menu_add_item(menu_bar, 6, "", 0);
        menu_add_item(menu_bar, 6, text_get(), 0x4e);
        if (editor_options.undo_levels)
            menu_add_item(menu_bar, 6, menu_text(item_redo, sizeof item_redo, "editor.menu.redo"), 0x72);
        menu_add_item(menu_bar, 2, "", 0); /* opencol: View's Show All Layers, and the Place menu */
        menu_add_item(menu_bar, 2, menu_text(place_all, sizeof place_all, "editor.menu.show_all"), 0x87);
        menu_add_bar_item(menu_bar, menu_text(place_title, sizeof place_title, "editor.menu.place"), 3, 0);
        for (r = 0; r < MXL_LAYERS; r++) {
            msc_strcpy(place_items[r], (char *)layer_hotkey[r]);
            msc_strncpy(place_items[r] + 6, (char *)tr(layer_key[r]), sizeof place_items[r] - 7);
            menu_add_item(menu_bar, 3, place_items[r], (i16)(r < 5 ? 0x80 + r : 0x88 + r - 5));
        }
        menu_add_item(menu_bar, 3, "", 0);
        menu_add_item(menu_bar, 3, menu_text(place_seed, sizeof place_seed, "editor.menu.from_seed"), 0x85);
        menu_add_item(menu_bar, 3, menu_text(place_clear, sizeof place_clear, "editor.menu.clear_layer"), 0x86);
        menu_add_item(menu_bar, 3, "", 0); /* opencol: the scenario's start (scenario.h) */
        menu_add_item(menu_bar, 3, menu_text(place_year, sizeof place_year, "editor.menu.start_year"), 0x8a);
        menu_add_item(menu_bar, 3, menu_text(place_nations, sizeof place_nations, "editor.menu.nations"), 0x8b);
        if (text_open("mapmenu", "help"))
            goto out;
        menu_add_bar_item(menu_bar, text_get(), 7, 1);
        menu_add_item(menu_bar, 7, text_get(), 0x51);
        menu_add_item(menu_bar, 7, text_get(), 0x52);
        menu_add_item(menu_bar, 7, text_get(), 0x53);
        menu_add_item(menu_bar, 7, text_get(), 0x54);
        menu_add_item(menu_bar, 7, "", 0);
        menu_add_item(menu_bar, 7, text_get(), 0x5f);
        result = 0;
    }
out:
    return result;
}
/* A file picker: a popup (section key of the text file `file`) listing the files that match
 * the DOS wildcard pattern in the game folder, ten to a page, with "(More)" items to step to
 * the previous and the next page. Counts the files into num_names and the pages into
 * num_screens; the chosen name is copied into file_names and file_select points at it.
 * Returns the chosen file's index on its page (0-9), or a negative value when there are no
 * files or the popup is cancelled. */
/* opencol: the names file_menu lists: pattern's matches, and for "*.MP" each map's .MPX as the
 * .MP the editor names it (mpx_files.h), once; sorted as the game folder's listing is. With
 * long_names (options.h), names past 8.3 too */
static char menu_names[200][MAP_NAME_MAX];
static i16 menu_count;

static void menu_add(char *name)
{
    i16 i;
    for (i = 0; i < menu_count; i++)
        if (msc_strnicmp(menu_names[i], name, MAP_NAME_MAX) == 0)
            return;
    if (menu_count < 200)
        msc_strcpy(menu_names[menu_count++], name);
}

/* the search's find: its whole name with long_names, else DOS's */
static void menu_found(struct find_t *info, char *name)
{
    msc_strcpy(name, editor_options.long_names ? msc_dos_found_name(info) : info->name);
}

static void menu_list(char *pattern)
{
    struct find_t info;
    char mpx[MAP_NAME_MAX], *dot;
    u16 attrib = editor_options.long_names ? _A_LONGNAME : 0;
    i16 i, j;

    menu_count = 0;
    if (msc__dos_findfirst(pattern, attrib, &info) == 0) {
        do {
            menu_found(&info, mpx);
            menu_add(mpx);
        } while (msc__dos_findnext(&info) == 0);
    }
    dot = msc__fstrrchr(pattern, '.');
    if (dot && msc_strnicmp(dot, ".MP", 4) == 0) {
        msc_strcpy(mpx, pattern);
        msc_strcat(mpx, "X");
        if (msc__dos_findfirst(mpx, attrib, &info) == 0) {
            do {
                menu_found(&info, mpx);
                mpx[msc_strlen(mpx) - 1] = 0; /* NAME.MPX: NAME.MP */
                menu_add(mpx);
            } while (msc__dos_findnext(&info) == 0);
        }
    }
    for (i = 1; i < menu_count; i++)
        for (j = i; j > 0 && msc_strnicmp(menu_names[j - 1], menu_names[j], MAP_NAME_MAX) > 0; j--) {
            msc_strcpy(mpx, menu_names[j]);
            msc_strcpy(menu_names[j], menu_names[j - 1]);
            msc_strcpy(menu_names[j - 1], mpx);
        }
}

/* A file picker: a popup (section key of the text file `file`) listing the files that match
 * the DOS wildcard pattern in the game folder, ten to a page, with "(More)" items to step to
 * the previous and the next page. Counts the files into num_names and the pages into
 * num_screens; the chosen name is copied into file_names and file_select points at it.
 * Returns the chosen file's index on its page (0-9), or a negative value when there are no
 * files or the popup is cancelled.
 * opencol: the names are menu_list's, so a map saved as NAME.MPX is listed as NAME.MP. */
i16 file_menu(char *file, char *key, char *pattern)
{
    i16 screen;
    i16 nfiles;
    void *popup;
    i16 keep;
    i16 j;
    i16 base;
    i16 choice;

    choice = -1;
    keep = 1;
    popup = 0;
    screen = 0;
    menu_list(pattern);
    num_names = menu_count;
    if (num_names == 0)
        goto out;
    num_screens = (num_names + 9) / 10;
    do {
        base = screen * 10;
        nfiles = 0;
        while (nfiles < 10 && base + nfiles < menu_count) {
            msc_strcpy(file_names[nfiles], menu_names[base + nfiles]);
            nfiles++;
        }
        if (nfiles == 0)
            keep = 0;
        else {
            popup = popup_start_box(file, key, 0);
            if (popup == 0)
                goto out;
            if (screen)
                popup_add_item(popup, "(More)", 0x62);
            for (j = 0; j < nfiles; j++)
                popup_add_item(popup, file_names[j], j + 1);
            if (screen < num_screens - 1)
                popup_add_item(popup, "(More)", 0x63);
            keep = 0;
            choice = popup_exec(popup) - 1;
            if (choice == 0x61) {
                screen--;
                keep = 1;
            } else if (choice == 0x62) {
                screen++;
                keep = 1;
            } else if (choice >= 0)
                file_select = file_names[choice];
            mem_free(popup);
            popup = 0;
        }
    } while (keep);
out:
    if (popup)
        mem_free(popup);
    return choice;
}

/* The menu bar's record as memory_check reads it: the free count of the menu's arena, at
 * the position it had in 1994. */
typedef struct { char pad[0x4a]; i32 avail; } MenuArena;

/* Shows the free memory and the menu arena's free count in DEBUG.TXT's MEMORY popup.
 * Reached only through command 0x6a, which no menu item carries.
 * Port: MenuArena describes the 1994 layout of the Menu record. The port's Menu has wider
 * pointers, so on a 64-bit build `avail` falls on other bytes (part of the arena's base
 * pointer) and the number shown is meaningless. */
void memory_check(void)
{
    popup_subst_number[0] = mem_get_avail();
    popup_subst_number[1] = ((MenuArena *)menu_bar)->avail;
    popup_box("DEBUG", "MEMORY", 0);
}

/* Port: saves the map after the checks before saving (options.h, save_checks): -1 when the
 * player chose not to save, else write_map_file's result (0 saved, 1 failed). */
/* opencol: a map that did not load or save, and why (map_error_text), where the 1994 editor
 * said only "An error has occurred." (MAPEDIT.TXT's ERROR) */
void map_error_box(void)
{
    char *text[2];

    text[0] = (char *)map_error_text();
    text[1] = 0;
    popup_lines(200, text, 0, 0);
}

i16 checked_write_map(void)
{
    if (!save_checks_pass())
        return -1;
    return write_map_file();
}

/* Port: Export Map as PNG (options.h, export_png): writes the picture, redraws the screen and
 * says where the file went, the path broken after a slash wherever a line would be long. */
static void export_command(void)
{
    static char where[512], parts[12][40], title[64], in[80];
    char *text[16];
    i16 n = 0, k = 0, i = 0, len;

    if (export_map_png(where, sizeof where)) {
        main_screen_refresh();
        text[0] = (char *)tr("editor.export.failed");
        text[1] = 0;
        popup_lines(190, text, 0, 0);
        return;
    }
    main_screen_refresh();
    msc_sprintf(title, "^^{%s}", tr("editor.export.title"));
    msc_sprintf(in, "^%s", tr("editor.export.where"));
    text[n++] = title;
    text[n++] = in;
    while (where[i] && k < 12) {
        len = 0;
        parts[k][len++] = '^';
        while (where[i] && len < 39) {
            parts[k][len++] = where[i++];
            if ((where[i - 1] == '/' || where[i - 1] == '\\') && len > 26)
                break;
        }
        parts[k][len] = 0;
        text[n++] = parts[k++];
    }
    text[n] = 0;
    popup_lines(220, text, 0, 0);
}

/* Port: Play This Map (options.h, play). The game reads map names of up to eight letters, or
 * with long_names of up to MAP_NAME_MAX - 1 characters, as its own menus give them. A
 * map with changes is saved first, after a question and the checks. Returns 1 with the map's
 * file name in editor_options.play_map, for the editor to be left; 0 to stay. */
static i16 play_command(void)
{
    static char ask[0x60];
    static char *ask_text[] = {ask, "", 0};
    static char *ask_items[] = {0, 0, 0};
    static char *long_text[] = {0, 0};
    char *dot;
    i16 r;

    ask_items[0] = (char *)tr("editor.play.save");
    ask_items[1] = (char *)tr("editor.cancel");
    long_text[0] = (char *)tr("editor.play.long_name");

    fileio_new_ext(map_name, map_name, "MP");
    dot = msc_strchr(map_name, '.');
    if (dot == 0 || dot == map_name /* opencol: with long_names, as long as the game's menus give them */
        || (editor_options.long_names ? msc_strlen(map_name) >= MAP_NAME_MAX : dot - map_name > 8)) {
        popup_lines(190, long_text, 0, 0);
        return 0;
    }
    if (map_changes) {
        msc_strcpy(popup_subst_string[0], map_name);
        msc_strupr(popup_subst_string[0]);
        trf(ask, sizeof ask, "editor.play.ask", popup_subst_string[0]);
        if (popup_lines(190, ask_text, ask_items, 1) != 1)
            return 0;
        r = checked_write_map();
        if (r < 0)
            return 0;
        if (r) {
            map_error_box();
            return 0;
        }
        map_changes = 0;
    }
    msc_strcpy(editor_options.play_map, map_name);
    msc_strupr(editor_options.play_map);
    return 1;
}

/* Port: Generate random map (options.h, generate_map). The four rows of the game's CUSTOMIZE
 * New World screen, each choice remembered from the last map made; choosing a row (or its key:
 * M, F, T, C) steps its choice. Then the new map's name (NEWNAME, as Create Map asks it), and the program around
 * the editor makes the map; it replaces the one being edited only when that worked. Returns 0
 * with the new map in the planes (map_changes set), 1 when cancelled or failed.
 * opencol: with map_size (options.h) a fifth row, Size (S), steps through the sizes the game's
 * generator is proven at (shape.h). */
static i16 generate_command(void)
{
    static i16 size = 0;
    static char size_item[0x30];
    static i16 choice[4] = {1, 1, 1, 1};
    static const char *row[4] = {"editor.generate.mass", "editor.generate.form", "editor.generate.temperature",
                                 "editor.generate.climate"};
    static const char *word[4][3] = {{"editor.generate.small", "editor.generate.moderate", "editor.generate.large"},
                                     {"editor.generate.archipelago", "editor.generate.normal", "editor.generate.continents"},
                                     {"editor.generate.cool", "editor.generate.temperate", "editor.generate.warm"},
                                     {"editor.generate.arid", "editor.generate.normal", "editor.generate.wet"}};
    static char title[64], subtitle[80];
    static char *text[] = {title, subtitle, "", 0};
    static char items[4][0x30];
    static char *list[] = {items[0], items[1], items[2], items[3], "", 0, 0, 0, 0};
    static char *failed[] = {0, 0};
    u8 *terrain;
    u8 *cont;
    char name[0x50];
    i16 r = 1;
    i16 sel = 6;
    i16 i;

    i16 rows = editor_options.map_size ? 5 : 4, w, h;

    msc_sprintf(title, "^^{%s}", tr("editor.generate.title"));
    msc_sprintf(subtitle, "^^%s", tr("editor.generate.subtitle"));
    failed[0] = (char *)tr("editor.generate.failed");
    list[5] = (char *)tr("editor.generate.go");
    list[6] = (char *)tr("editor.cancel");
    if (rows == 5) { /* opencol: the Size row before the separator */
        list[4] = size_item;
        list[5] = "";
        list[6] = (char *)tr("editor.generate.go");
        list[7] = (char *)tr("editor.cancel");
        list[8] = 0;
        if (sel == 6)
            sel = 7;
    }
    for (;;) {
        for (i = 0; i < 4; i++)
            msc_sprintf(items[i], "%s:|%s", tr(row[i]), tr(word[i][choice[i]]));
        msc_sprintf(size_item, "%s:|%d x %d", tr("editor.generate.size"), shape_preset[size][0], shape_preset[size][1]);
        sel = popup_lines(190, text, list, sel);
        if (sel >= 1 && sel <= 4)
            choice[sel - 1] = (choice[sel - 1] + 1) % 3;
        else if (sel == 5 && rows == 5)
            size = (i16)((size + 1) % SHAPE_PRESETS);
        else if (sel == rows + 2)
            break;
        else
            return 1;
    }
    w = rows == 5 ? shape_preset[size][0] : 0x3a;
    h = rows == 5 ? shape_preset[size][1] : 0x48;
    if (popup_ask("MAPEDIT", "NEWNAME", "UNTITLED.MP", MAP_NAME_ROOM(0x14)) != 0)
        return 1;
    msc_strcpy(name, popup_text_buffer);
    fileio_new_ext(name, name, "MP");
    terrain = malloc(2 * (size_t)w * h);
    if (terrain == 0)
        return 1;
    cont = terrain + (i32)w * h;
    if (editor_options.generate_map(choice, terrain, cont, w, h) == 0
        && create_blank_map(w, h) == 0) {
        msc__fmemcpy(map, terrain, (u16)((i32)w * h));
        msc__fmemcpy(continent, cont, (u16)((i32)w * h));
        set_plane_ports();
        forest_fix();
        msc_strcpy(map_name, name);
        map_changes = 1;
        r = 0;
    } else
        popup_lines(190, failed, 0, 0);
    free(terrain);
    return r;
}

/* Port: the new-map menu (options.h, new_map_menu): New empty map (Create Map's name and blank
 * ocean map), Load existing map (MAPTOLOAD's file list; a map that does not load shows
 * ERROR), Generate random map (generate_command, when the program around the editor makes
 * maps). The choice is asked again after a step is cancelled or fails. at_start: the editor is
 * starting, so the title is shown. Returns 0 with a map ready (the caller centres the view),
 * 1 when the menu is cancelled. */
static i16 new_map_menu(i16 at_start)
{
    static char title[64], question[80], create[64];
    static char *start_text[] = {title, "^^Copyright (C) 1994 by Microprose Software", "", question, 0};
    static char *create_text[] = {create, "", 0};
    static char *items[] = {0, 0, 0, 0};
    static char *items2[] = {0, 0, 0};
    i16 r;

    msc_sprintf(title, "^^{%s}", tr("editor.start.title"));
    msc_sprintf(question, "^^%s", tr("editor.start.question"));
    msc_sprintf(create, "^^{%s}", tr("editor.start.create"));
    items[0] = items2[0] = (char *)tr("editor.start.new");
    items[1] = items2[1] = (char *)tr("editor.start.load");
    items[2] = (char *)tr("editor.start.generate");

    for (;;) {
        r = popup_lines(220, at_start ? start_text : create_text, editor_options.generate_map ? items : items2, 1);
        if (r == 1) {
            if (create_me() == 0)
                return 0;
        } else if (r == 2) {
            if (file_menu("MAPEDIT", "MAPTOLOAD", "*.MP") >= 0) {
                msc_strcpy(map_name, file_select);
                if (load_map_file() == 0) {
                    forest_fix();
                    return 0;
                }
                map_error_box();
            }
        } else if (r == 3) {
            if (generate_command() == 0)
                return 0;
        } else
            return 1;
    }
}

/* Carries out the menu command with item id `id`:
 *   Editor  0x1a Save (after the SAVE popup's first choice), 0x13 Save As (asks for a name of
 *           up to 14 characters; the extension becomes .MP, and map_name changes even when
 *           the write then fails), 0x14 Create, 0x1b Load, 0x1f Exit;
 *   View    0x24 and 0x25 zoom in and out, 0x26-0x29 zoom levels 3 to 0, 0x2b centre the view
 *           on the cursor;
 *   Map     0x4a Find Continents, 0x4b Map Tile Select, 0x4c the brush size (cycles 1, 3, 5
 *           squares), 0x4d coastline protection on or off, 0x4e Undo;
 *   Help    0x51-0x54 the four help pages, 0x5f About.
 * 0x21 (view mode) and 0x6a (memory check) are handled but no menu item carries them.
 *
 * Create and Load ask first when the map has unsaved changes and go ahead on the popup's
 * first choice. Create then re-centres the cursor and the view and redraws the screen even
 * when no map was created. Load picks a file (MAPTOLOAD), loads it, converts its old forest
 * codes (forest_fix) and re-centres; a failed load shows ERROR. Exit leaves at once when the
 * map is unchanged, else after the EXIT popup (its second choice saves first, its first
 * leaves without saving). Undo restores the snapshot, if one was taken, and redraws; it does
 * nothing when there is no undo buffer. A failed save shows ERROR and keeps map_changes.
 * Port: the saves go through the checks before saving (checked_write_map); with the undo
 * history, Undo and Redo (0x72) step through it and mark the map changed, and Load and Create
 * forget it; 0x70 exports the map as a PNG and 0x71 plays it; with the new-map menu, Create
 * offers New empty map, Load existing map and Generate random map (options.h); 0x73, Exit
 * Game, is Exit with editor_options.exit_game set when the editor is left. */
void execute_menu_event(i16 id)
{
    register i16 r;
    char old_name[80];

    switch (id) {
    case 0x1a:
        msc_strcpy(popup_subst_string[0], map_name);
        msc_strupr(popup_subst_string[0]);
        if (popup_box("MAPEDIT", "SAVE", 0) != 1)
            goto out;
        r = checked_write_map();
        if (r < 0)
            goto out;
        if (r) {
            map_error_box();
            goto out;
        }
        map_changes = 0;
        goto out;
    case 0x13:
        msc_strcpy(popup_subst_string[0], map_name);
        msc_strupr(popup_subst_string[0]);
        if (popup_ask("MAPEDIT", "SAVEAS", popup_subst_string[0], MAP_NAME_ROOM(0xe)))
            goto out;
        msc_strcpy(old_name, map_name);
        msc_strcpy(map_name, popup_text_buffer);
        fileio_new_ext(map_name, map_name, "MP");
        r = checked_write_map();
        if (r < 0)
            msc_strcpy(map_name, old_name);
        else if (r)
            map_error_box();
        else
            map_changes = 0;
        goto out;
    case 0x14:
        msc_strcpy(popup_subst_string[0], map_name);
        msc_strupr(popup_subst_string[0]);
        r = !map_changes;
        if (!r)
            r = popup_box("MAPEDIT", "CREATENOW", 0) == 1 ? 1 : 0;
        if (r && (editor_options.new_map_menu ? new_map_menu(0) : create_me()) == 0)
            undo_reset();
        cursor_x = map_center_x = map_file.w >> 1;
        cursor_y = map_center_y = map_file.h >> 1;
        new_mini();
        main_screen_refresh();
        goto out;
    case 0x1b:
        msc_strcpy(popup_subst_string[0], map_name);
        msc_strupr(popup_subst_string[0]);
        r = !map_changes;
        if (!r)
            r = popup_box("MAPEDIT", "LOAD", 0) == 1 ? 1 : 0;
        if (!r)
            goto out;
        if (file_menu("MAPEDIT", "MAPTOLOAD", "*.MP") < 0)
            goto out;
        msc_strcpy(map_name, file_select);
        if (load_map_file()) {
            map_error_box();
            goto out;
        }
        forest_fix();
        undo_reset();
        cursor_x = map_center_x = map_file.w >> 1;
        cursor_y = map_center_y = map_file.h >> 1;
        new_mini();
        main_screen_refresh();
        goto out;
    case 0x1f:
        msc_strcpy(popup_subst_string[0], map_name);
        msc_strupr(popup_subst_string[0]);
        if (map_changes == 0) {
            game.game_in_progress = 0;
            goto out;
        }
        r = popup_box("MAPEDIT", "EXIT", 0);
        if (r == 2) {
            r = checked_write_map();
            if (r < 0)
                goto out;
            if (r) {
                map_error_box();
                goto out;
            }
            game.game_in_progress = 0;
        } else if (r == 1)
            game.game_in_progress = 0;
        goto out;
    case 0x21:
        set_view_mode();
        goto out;
    case 0x24:
        set_zoom_level(map_scale - 1);
        break;
    case 0x25:
        set_zoom_level(map_scale + 1);
        break;
    case 0x26:
    case 0x27:
    case 0x28:
    case 0x29:
        set_zoom_level(0x29 - id);
        break;
    case 0x2b:
        set_center(cursor_x, cursor_y, 1);
        break;
    case 0x4a:
        continent_check();
        break;
    case 0x4b:
        selection_screen();
        break;
    case 0x4c:
        fill_radius = (fill_radius + 1) % 3;
        info_window_draw();
        break;
    case 0x4d:
        coastline_protect = !coastline_protect;
        info_window_draw();
        break;
    case 0x4e:
        if (editor_options.undo_levels) {
            if (undo_step(0)) {
                map_changes = 1;
                if (undo_resized()) /* opencol: back across a resize (shape.h) */
                    shape_changed();
                else
                    main_screen_refresh();
            }
            break;
        }
        if (undo_available) {
            if (undo_active)
                perform_undo();
            main_screen_refresh();
        }
        break;
    case 0x51:
        popup_box("MAPEDIT", "HELP1", 0);
        break;
    case 0x52:
        popup_box("MAPEDIT", "HELP2", 0);
        break;
    case 0x53:
        popup_box("MAPEDIT", "HELP3", 0);
        break;
    case 0x54:
        popup_box("MAPEDIT", "HELP4", 0);
        break;
    case 0x5f:
        popup_box("MAPEDIT", "ABOUT", 0);
        break;
    case 0x6a:
        memory_check();
        break;
    case 0x70:
        export_command();
        break;
    case 0x71:
        if (play_command())
            game.game_in_progress = 0;
        break;
    case 0x73:
        execute_menu_event(0x1f);
        if (game.game_in_progress == 0)
            editor_options.exit_game = 1;
        break;
    case 0x72:
        if (undo_step(1)) {
            map_changes = 1;
            if (undo_resized())
                shape_changed();
            else
                main_screen_refresh();
        }
        break;
    case 0x74: /* opencol: Map > Resize Map... (shape.h) */
        shape_resize_command();
        break;
    case 0x75: /* opencol: Map > Paint Without Shift (pointer.h) */
        pointer_toggle_paint();
        break;
    case 0x80: /* opencol: the Place menu (layers.h) */
    case 0x81:
    case 0x82:
    case 0x83:
    case 0x84:
        mxl_choose((i16)(id - 0x80));
        break;
    case 0x88: /* opencol: the scenario's layers, Roads and Units (scenario.h) */
    case 0x89:
        mxl_choose((i16)(MXL_ROADS + id - 0x88));
        break;
    case 0x8a:
        sc_year_command();
        break;
    case 0x8b:
        sc_nations_command();
        break;
    case 0x85:
        make_undo();
        mxl_from_seed();
        break;
    case 0x86:
        make_undo();
        mxl_clear();
        break;
    case 0x87:
        mxl_toggle_all();
        break;
    }
out:;
}

#include "msc.h"

/* Unused here: the same layout as map.h's TerrainInfo. */
typedef struct { i16 name; char f2; char f3; char f4; char pad[2]; char v[9]; } TerrainRow;

/* Gets a map ready to edit. Unless the command line named one (-m) or asked for a new one
 * (-c), the MAPTOEDIT file picker chooses it; cancelling there creates a new map. The planes
 * are allocated at their full size: map_force is set, so map_startup does not read the
 * file's header (the test of (u16)map_force < 0 is never true). Then the map is loaded, its
 * old forest codes converted (forest_fix), or created (create_me), and the cursor and the
 * view go to its centre. Returns 0 when ready, 1 to quit; a failed load leaves map_error in
 * exit_value. Port: the undo history of an earlier session is forgotten; with the new-map
 * menu (options.h) it chooses, instead of the file list, after the planes are allocated. */
i16 start_new_game(void)
{
    register i16 result;

    result = 1;
    if (editor_options.new_map_menu && map_selected == 0 && create_me_now == 0) {
        map_file.w = 0x3a;
        map_file.h = 0x48;
        map_force = result;
        if (map_startup(result) || new_map_menu(1))
            return result;
        undo_reset();
        cursor_x = map_center_x = map_file.w >> 1;
        cursor_y = map_center_y = map_file.h >> 1;
        return 0;
    }
    if (map_selected == 0 && create_me_now == 0) {
        if (file_menu("MAPEDIT", "MAPTOEDIT", "*.MP") < 0)
            create_me_now = result;
        else
            msc_strcpy(map_name, file_select);
    }
    map_file.w = 0x3a;
    map_file.h = 0x48;
    map_force = result;
    if ((u16)map_force < 0)
        result = map_force;
    if (map_startup(result) == 0) {
        if (create_me_now != 0) {
            if (create_me())
                return result;
        } else {
            if (load_map_file()) {
                exit_value = map_error;
                return result;
            }
            forest_fix();
        }
        undo_reset();
        cursor_x = map_center_x = map_file.w >> 1;
        cursor_y = map_center_y = map_file.h >> 1;
        result = 0;
    }
    return result;
}
/* The editor from start to finish: the string store, the clock, mode 13h, the mouse, the
 * palette (VICEROY.PAL, kept past the visible screen in video memory, as in 1994), the work
 * and original screens, the fonts, the terrain tiles, the cursor, terrain-icon and icon
 * sheets, the backdrop tile (WOODTILE) that windows and menus are filled with, the terrain
 * table and colours (NAMES.TXT) and the undo buffer (12,000 bytes; Undo
 * is off without it). Then the map (start_new_game) and the editor (turn_control_loop).
 * Whatever happened, it hides the mouse, resets it for text mode and returns to video mode
 * 3, clearing the screen unless it was already in mode 3.
 *
 * exit_value says what could not be loaded: 0x13 the palette, 0x14 a screen buffer, 0x15
 * FONTINTR, 0x16 FONTTINY, 0x17 CURSOR, 0x18 PHYS0, 0x19 ICONS, 0x1a the backdrop buffer,
 * 0x1b WOODTILE; load_terrain_tiles sets its own (0x321, 0x322). */
void viceroy_game(void)
{
    void *wood;
    i16 mode;

    strings_init(0x7d0L);
    timer_install();
    screen_dominant_mode(0x13);
    video_init(0x13, 1);
    mouse_init(1, 0x13);
    mouse_show();
    mcga_compute_retrace_parameters();
    if (pal_load_2("viceroy.pal", (char *)msc_vga_pal)) {
        exit_value = 0x13;
        goto out;
    }
    buffer_init(&scr_work, SCREEN_W, SCREEN_H);   /* opencol: the screen's size, 320 x 200 in 1994 */
    if (scr_work.bits == 0) {
        exit_value = 0x14;
        goto out;
    }
    buffer_init(&scr_orig, SCREEN_W, SCREEN_H);
    if (scr_orig.bits == 0) {
        exit_value = 0x14;
        goto out;
    }
    mouse_video_init();
    buffer_fill(0, scr_work);
    video_update(&scr_work, 0, 0, 0, 0, SCREEN_W, SCREEN_H);
    font_inter = font_load("fontintr");
    if (font_inter == 0) {
        exit_value = 0x15;
        goto out;
    }
    menu_font = font_load("fonttiny");
    if (menu_font == 0) {
        exit_value = 0x16;
        goto out;
    }
    popup_init(font_inter, 0x800);
    mcga_setpal((char *)msc_vga_pal);
    if (load_terrain_tiles())
        goto out;
    cursor = sprite_series_load("cursor", 0x4000);
    if (cursor == 0) {
        exit_value = 0x17;
        goto out;
    }
    tiles = sprite_series_load("phys0", 0x4000);
    tiles2 = 0;
    if (tiles == 0) {
        exit_value = 0x18;
        goto out;
    }
    tiles2 = tiles;
    icons = sprite_series_load("icons", 0x4000);
    if (icons == 0) {
        exit_value = 0x19;
        goto out;
    }
    buffer_init(&scr_back, 0x20, 0x18);
    if (scr_back.bits == 0) {
        exit_value = 0x1a;
        goto out;
    }
    wood = sprite_series_load("woodtile", 0x4000);
    if (wood == 0) {
        exit_value = 0x1b;
        goto out;
    }
    sprite_draw(1, wood, &scr_back, 0, 0);
    mem_free(wood);
    main_tile = menu_tile = popup_tile = &scr_back;
    load_data();
    theme_load();
    menu_select_color_0 = menu_bar_select_color_0 = select_color;
    menu_font_main_color = menu_bar_font_main_color = basic_color;
    menu_font_grey_color = menu_bar_font_grey_color = grey_color;
    menu_font_hilite_color = menu_bar_font_hilite_color = hilite_color;
    initialize_map_memory();
    map_undo_memory = mem_get(MAP_CELLS_ROOM);   /* opencol: 0x2ee0 in 1994 (map.h) */
    if (map_undo_memory != 0)
        undo_available = 1;
    if (start_new_game() == 0) {
        mcga_setpal((char *)msc_vga_pal);
        game.game_in_progress = 1;
        turn_control_loop();
    }
out:
    mouse_hide();
    mode = video_mode;
    mouse_init(0, 3);
    video_init(3, mode != 3 ? 1 : 0);
    timer_remove();
}
/* Prints the program's name and copyright. */
void show_logo(void)
{
    msc_printf("Colonization Map Editor\n");
    msc_printf("Copyright (C) 1994 by Microprose Software\n\n");
}
/* Prints the name and the command-line options (for a "?" argument). */
void show_flags(void)
{
    show_logo();
    msc_printf("Options:\n");
    msc_printf("  mapedit           = Starts editor normally\n");
    msc_printf("  mapedit -c        = Force creation of new map\n");
    msc_printf("  mapedit -m:file   = Edits specified file\n");
}
/* Advances *p past the next c in the string; returns 1 when c was found, else 0. When the
 * string ends, *p is left on its last character rather than on the terminator, so the
 * caller's own step lands on the terminator. scan_past(p, 0) moves to the end. */
i16 scan_past(char **p, char c)
{
    i16 r;

    r = 0;
    if (**p != 0) {
        while (**p != c) {
            (*p)++;
            if (**p == 0)
                break;
        }
    }
    if (c != 0 && **p == c) {
        (*p)++;
        r = 1;
    }
    if (**p == 0)
        (*p)--;
    return r;
}
/* One command-line flag letter at *p, either case: C creates a new map; M:file names the map
 * to edit (sets map_name, and skips *p to the end of the argument). An M without ":file"
 * still marks the map as chosen, leaving map_name as it was. Other letters are ignored. */
void flag_parse(char **p)
{
    i16 c;

    c = **p;
    switch (islower(c) ? c - 0x20 : c) {
    case 'C':
        create_me_now = 1;
        break;
    case 'M':
        if (scan_past(p, ':')) {
            msc_strcpy(map_name, *p);
            scan_past(p, 0);
        }
        map_selected = 1;
        break;
    }
}
/* The program's main, called from port/main.c. Each argument starting with - or / is a run
 * of flags, every letter of it passed to flag_parse (so flags may be run together: -cm:FILE);
 * an argument starting with ? prints the options and quits without editing (-? does not).
 * Other arguments are ignored. Enables the FAB codec for the art, runs the editor, and
 * prints "Exit value: n" when it failed. Port: clears editor_options.play_map and exit_game
 * first. */
void editor_main(i16 argc, char **argv)
{
    register i16 i;
    char *s;

    pack_enable_pfab();
    editor_options.play_map[0] = 0;
    editor_options.exit_game = 0;
    mads_mode = 0;
    file_set = 0;
    for (i = 1; i < argc; i++) {
        if (msc_strchr("-/", argv[i][0])) {
            s = argv[i];
            while (*s != 0) {
                flag_parse(&s);
                s++;
            }
        } else if (argv[i][0] == '?') {
            show_flags();
            goto done;
        }
    }
    viceroy_game();
done:
    if (exit_value)
        msc_printf("Exit value: %d\n", exit_value);
}

char *file_select;                        /* the name file_menu chose (into file_names) */
char file_names[10][MSC_LONG_NAME];       /* file_menu's page: up to ten names (options.h, long_names) */


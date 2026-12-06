/* start/main_menu.cpp -- the main menu; the load and save dialogs.
 *
 * From decomp/src/ovl26_72090. */
#include "port.h"
#include "start/start.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "lib/lib.h"
#include "politics/politics.h"
#include "ui/ui.h"
#include "view/view.h"
#include "canvas.h"       /* opencol: settings_offered, settings_tell */
#include "svx.h"          /* opencol: a slot's .SVX */
#include "i18n.h"         /* opencol: its own words */
#include "save_browser.h" /* opencol: the slots with a picture and facts each */

/* Fills create_main_menu's menu from the MENU text's sections: 1 when the menu or a section
 * cannot be had, else 0. */
static int16_t main_menu_items(void)
{
    MenuItemHead *p;

    if ((g_menu = menu_create(4000, (DosFont *)(g_font__far_void))) == 0)
        return 1;
    if (text_open(LIT("menu"), LIT("game")))
        return 1;
    menu_add_submenu((Menu *)(g_menu), text_get(), MENU_GAME, 0);
    if (settings_offered()) {
        /* opencol: Settings (canvas.h, settings.cpp) holds Game Options, Colony Report Options
         * and Sound Options, whose lines are read and left out here; Pick Music stays */
        static char settings_name[] = "Settings";
        menu_add_item((Menu *)(g_menu), MENU_GAME, settings_name, CMD_SETTINGS);
        text_get();
        text_get();
        text_get();
        menu_add_item((Menu *)(g_menu), MENU_GAME, text_get(), CMD_PICK_MUSIC);
    } else {
        menu_add_item((Menu *)(g_menu), MENU_GAME, text_get(), CMD_GAME_OPTIONS);
        menu_add_item((Menu *)(g_menu), MENU_GAME, text_get(), CMD_COLONY_REPORT_OPTIONS);
        menu_add_item((Menu *)(g_menu), MENU_GAME, LIT_AT("", 0x2097), 0);
        menu_add_item((Menu *)(g_menu), MENU_GAME, text_get(), CMD_SOUND_OPTIONS);
        menu_add_item((Menu *)(g_menu), MENU_GAME, text_get(), CMD_PICK_MUSIC);
    }
    menu_add_item((Menu *)(g_menu), MENU_GAME, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_GAME, text_get(), CMD_SAVE_GAME);
    menu_add_item((Menu *)(g_menu), MENU_GAME, text_get(), CMD_LOAD_GAME);
    menu_add_item((Menu *)(g_menu), MENU_GAME, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_GAME, text_get(), CMD_DECLARE_INDEPENDENCE);
    menu_add_item((Menu *)(g_menu), MENU_GAME, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_GAME, text_get(), CMD_RETIRE);
    if (settings_offered()) {
        /* opencol: Exit to Main Menu, and Exit Game for Exit to DOS (human_input.cpp) */
        static char to_menu_name[] = "Exit to Main Menu";
        static char exit_name[] = "Exit Game";
        static char to_editor_name[] = "Return to Map Editor";
        text_get();
        if (port_editor_map()) /* opencol: a game from the editor's Play This Map (load.h) */
            menu_add_item((Menu *)(g_menu), MENU_GAME, to_editor_name, CMD_RETURN_TO_EDITOR);
        menu_add_item((Menu *)(g_menu), MENU_GAME, to_menu_name, CMD_EXIT_TO_MAIN_MENU);
        menu_add_item((Menu *)(g_menu), MENU_GAME, exit_name, CMD_EXIT_TO_DOS);
    } else
        menu_add_item((Menu *)(g_menu), MENU_GAME, text_get(), CMD_EXIT_TO_DOS);
    if (text_open(0, LIT("view")))
        return 1;
    menu_add_submenu((Menu *)(g_menu), text_get(), MENU_VIEW, 0);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_MOVE_PIECES);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_VIEW_PIECES);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_EUROPEAN_STATUS);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_FIND_COLONY);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_ZOOM_IN);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_ZOOM_OUT);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_ZOOM_120);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_ZOOM_60);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_ZOOM_30);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_ZOOM_15);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_HIDDEN_TERRAIN);
    menu_add_item((Menu *)(g_menu), MENU_VIEW, text_get(), CMD_CENTER_VIEW);
    if (text_open(0, LIT("orders")))
        return 1;
    menu_add_submenu((Menu *)(g_menu), text_get(), MENU_ORDERS, 0);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_ACTIVATE);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_WAIT);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_FORTIFY);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_FORTIFY_SHIP);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_SENTRY);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_BUILD_COLONY);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_JOIN_COLONY);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_CLEAR_FOREST);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_PLOW);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_ROAD);
    if (settings_offered()) {
        /* opencol: Plant Forest, N: hidden unless the rule option pioneers-plant-forest is on
         * (MainWin_CheckMenuItems, units/planting.cpp) */
        static char plant_name[80];
        strcpy(plant_name, "  "); /* the original's items' indent */
        strcat(plant_name, tr("menu.plant_forest"));
        menu_add_item((Menu *)(g_menu), MENU_ORDERS, plant_name, CMD_PLANT_FOREST);
    }
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_LOAD_CARGO);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_UNLOAD_CARGO);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_PILLAGE);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, LIT_AT("", 0x2097), CMD_SEPARATOR_GOTO);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_GO_TO_PORT);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_GO_TO_PLACE);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_TRADE_ROUTE);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_RETURN_TO_EUROPE);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, LIT_AT("", 0x2097), CMD_SEPARATOR_NO_ORDERS);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_NO_ORDERS);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_OVERBOARD);
    menu_add_item((Menu *)(g_menu), MENU_ORDERS, text_get(), CMD_DISBAND);
    if (text_open(0, LIT("reports")))
        return 1;
    menu_add_submenu((Menu *)(g_menu), text_get(), MENU_REPORTS, 0);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, text_get(), CMD_TERRAIN_INFO);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, text_get(), CMD_RELIGIOUS_REPORT);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, text_get(), CMD_CONGRESS_REPORT);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, text_get(), CMD_LABOR_REPORT);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, text_get(), CMD_ECONOMIC_REPORT);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, text_get(), CMD_COLONY_REPORT);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, text_get(), CMD_NAVAL_REPORT);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, text_get(), CMD_FOREIGN_REPORT);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, text_get(), CMD_INDIAN_REPORT);
    if (settings_offered()) {
        /* opencol: the Village Adviser, Shift+F9 (village_advisor.cpp) */
        static char villages_name[80];
        strcpy(villages_name, "  "); /* the original's items' indent */
        strcat(villages_name, tr("menu.village_advisor"));
        menu_add_item((Menu *)(g_menu), MENU_REPORTS, villages_name, CMD_VILLAGE_REPORT);
        /* opencol: the Turn Report, Shift+F10 (turn_report.cpp) */
        static char turn_name[80];
        strcpy(turn_name, "  ");
        strcat(turn_name, tr("menu.turn_report"));
        menu_add_item((Menu *)(g_menu), MENU_REPORTS, turn_name, CMD_TURN_REPORT);
    }
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_REPORTS, text_get(), CMD_SCORE_REPORT);
    if (text_open(0, LIT("trade")))
        return 1;
    menu_add_submenu((Menu *)(g_menu), text_get(), MENU_TRADE, 0);
    menu_add_item((Menu *)(g_menu), MENU_TRADE, text_get(), CMD_EDIT_ROUTE);
    menu_add_item((Menu *)(g_menu), MENU_TRADE, text_get(), CMD_CREATE_ROUTE);
    menu_add_item((Menu *)(g_menu), MENU_TRADE, text_get(), CMD_DELETE_ROUTE);
    if (text_open(0, LIT("cup")))
        return 1;
    menu_add_submenu((Menu *)(g_menu), text_get(), MENU_CHEAT, 0);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, text_get(), CMD_CREATE_UNIT);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, text_get(), CMD_DEBUG_FLAGS);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, text_get(), CMD_REVEAL_MAP);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, text_get(), CMD_SET_HUMAN);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, text_get(), CMD_KILL_INDIANS);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, text_get(), CMD_ADVANCE_REVOLUTION);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, LIT_AT("", 0x2097), 0);
    p = (MenuItemHead *)(menu_add_item((Menu *)(g_menu), MENU_CHEAT, text_get(), CMD_SOUND_TEST));
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, text_get(), CMD_MEMORY_CHECK);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, text_get(), CMD_SHOW_STRATEGY);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, text_get(), CMD_SHOW_SITES);
    menu_add_item((Menu *)(g_menu), MENU_CHEAT, text_get(), CMD_TEST_ROUTINE);
    p->kind = 19;
    if (!(g_game.game_flags & 0x2000))
        menu_hide_item((Menu *)(g_menu), MENU_CHEAT, 1);
    if (text_open(0, LIT("pedia")))
        return 1;
    menu_add_submenu((Menu *)(g_menu), text_get(), MENU_PEDIA, 1);
    menu_add_item((Menu *)(g_menu), MENU_PEDIA, text_get(), CMD_PEDIA_CARGO);
    menu_add_item((Menu *)(g_menu), MENU_PEDIA, text_get(), CMD_PEDIA_UNITS);
    menu_add_item((Menu *)(g_menu), MENU_PEDIA, text_get(), CMD_PEDIA_TERRAIN);
    menu_add_item((Menu *)(g_menu), MENU_PEDIA, LIT_AT("", 0x2097), 0);
    menu_add_item((Menu *)(g_menu), MENU_PEDIA, text_get(), CMD_PEDIA_SKILLS);
    menu_add_item((Menu *)(g_menu), MENU_PEDIA, text_get(), CMD_PEDIA_BUILDINGS);
    menu_add_item((Menu *)(g_menu), MENU_PEDIA, text_get(), CMD_PEDIA_FATHERS);
    return 0;
}

int16_t create_main_menu(void)
{
    int16_t r;

    r = main_menu_items();
    text_close();
    return r;
}

void *tiles_load(char *name)
{
    DOS_LOCAL(DosPort, port, );
    char *tiles;
    void *sheet;
    void *r;
    int16_t n;
    int16_t i;

    r = 0;
    n = 12;
    tiles = tiles_alloc(n);
    if (tiles == 0) {
        g_exit_value = EXIT_NO_TILE_MEMORY;
        return r;
    }
    sheet = sheet_load(name, 16384);
    if (sheet == 0) {
        g_exit_value = EXIT_NO_TERRAIN_TILES;
        return r;
    }
    port.h = port.w = 16;
    for (i = 0; i < n; i++) {
        port.bits = tiles + i * 0x100;
        draw_icon(i + 1, (IconSheet__v2 *)(sheet), &port, 0, 0);
    }
    POPUP_DTOR(sheet);
    r = tiles;
    return r;
}

int16_t load_terrain_tiles(void)
{
    int16_t r;

    r = 1;
    if ((g_terrain_tiles = tiles_load(LIT("terrain"))) != 0)
        r = 0;
    return r;
}

void save_name(char *s, int16_t slot)
{
    strcpy(s, LIT_AT("COLONY", 0x20e2));
    append_number_padded(s, slot, 2);
    strcat(s, LIT(".SAV"));
}

void demo_stop(int16_t n)
{
    DOS_LOCAL(char, buf, [0x50]);

    save_name(buf, n);
    save_game(buf);
}

DosPopup__v1 *build_slot_menu(char *title, int16_t count)
{
    DOS_LOCAL(GameState, hdr, );
    DOS_LOCAL(int16_t, jk, );
    DosPopup__v1 *popup;
    DOS_LOCAL(char, text, [0x84]);
    DOS_LOCAL(NationText, names, [4]);
    DOS_LOCAL(char, name, [0x84]);
    int16_t stop;
    DOS_LOCAL(int16_t, pass2, );
    DOS_LOCAL(int16_t, i, );
    int16_t nation;
    const char *refused; /* opencol: why a slot's .SVX does not load (svx_slot) */
    int16_t old_save;    /* opencol: the slot loads a .SAV, which the player's program marks */

    pass2 = 0;
    popup = 0;
    popup_font((DosFont *)(g_font__far_void), g_popup_heap_size);
    do {
        stop = 0;
        popup = (DosPopup__v1 *)(text_dialog_plain(g_popup_game_txt, title, 0));
        if (popup == 0)
            break;
        popup->flags |= 1;
        for (i = 0; stop == 0 && i < count; i++) {
            save_name(name, i);
            if (read_save_header(name, &hdr, names) != 0) {
                strcpy(text, LIT("(EMPTY)"));
                if (svx_slot(name, &refused, 0, 0) > SVX_OK) /* opencol: "(DAMAGED)", ... */
                    strcpy(text, refused);
                g_slot_ok[i] = 0;
            } else {
                old_save = settings_offered() && svx_slot_is_sav(name);
                g_slot_ok[i] = 1;
                nation = -1;
                for (jk = 0; nation < 0 && jk < 4; jk++)
                    if (names[jk].control == CONTROL_HUMAN)
                        nation = jk;
                if (nation < 0)
                    nation = NATION_ENGLAND;
                text[0] = 0;
                say_string(text, g_difficulty_words[hdr.difficulty]);
                space_string(text);
                strcpy(name, names[nation].leader);
                while (strlen(name)) {
                    if (text_width(0, g_font__far_void, name) > 100)
                        name[strlen(name) - 1] = 0;
                    else
                        break;
                }
                strcat(text, name);
                space_string(text);
                say_string(text, g_misc_words[19]);
                space_string(text);
                say_string(text, g_nation_adjective[nation]);
                comma_string(text);
                _fstrcat(text, strings(g_season_word[hdr.season]));
                space_string(text);
                say_number(text, hdr.year);
                if (old_save)
                    strcat(text, " (1994)"); /* opencol: saved again, it becomes an .SVX */
            }
            Popup_item((DosPopup *)(popup), text, i + 1);
            if (text_width(1, g_popup_cur_font__far_void, text) > 304)
                stop = 1;
        }
        if (stop) {
            POPUP_DTOR(popup);
            popup = 0;
        }
        pass2++;
    } while (stop && pass2 <= 1);
    popup_font((DosFont *)(g_popup_font__far_void), g_popup_heap_size);
    return popup;
}

/* opencol: 1 when the game was saved, for Exit to Main Menu (human_input.cpp) */
int16_t save_game_dialog(void)
{
    DOS_LOCAL(char, buf, [0x50]);
    int16_t slot;
    DOS_LOCAL(int16_t, jj, );
    DosPopup__v1 *popup;
    int16_t nation;
    int16_t err;

    popup = build_slot_menu(LIT("SAVEGAME"), 8);
    if (popup == 0)
        return 0;
    if (save_browser_shown()) /* opencol: the slots as a page, answered as the popup would */
        slot = save_browser_choose(1, 8, 0) - 1;
    else
        slot = POPUP_EXEC((DosPopup *)(popup)) - 1;
    if (slot < 0) {
        POPUP_DTOR(popup);
        return 0;
    }
    POPUP_DTOR(popup);
    popup = 0;
    save_name(buf, slot);
    err = save_game(buf);
    _fstrcpy(g_name_slots__char, buf);
    if (err == 0) {
        nation = -1;
        for (jj = 0; nation < 0 && jj < 4; jj++)
            if (nation_is_human(jj))
                nation = jj;
        if (nation < 0)
            nation = NATION_ENGLAND;
        buf[0] = 0;
        say_string(buf, g_difficulty_words[g_game.difficulty]);
        space_string(buf);
        _fstrcat(buf, g_nation_text[nation].leader);
        space_string(buf);
        say_string(buf, g_misc_words[19]);
        space_string(buf);
        say_string(buf, g_nation_adjective[nation]);
        space_string(buf);
        open_string(buf);
        _fstrcat(buf, strings(g_season_word[g_game.season]));
        space_string(buf);
        say_number(buf, g_game.year);
        close_string(buf);
        set_name_slot(1, buf);
        ask_text_resource(g_popup_game_txt, LIT("SAVEGOOD"), 0);
    } else if (err == 2)
        ask_text_resource(g_popup_game_txt, LIT("SAVEMEM"), 0);
    else
        ask_text_resource(g_popup_game_txt, LIT("SAVEERROR"), 0);
    return err == 0;
}

static int16_t load_failed(int16_t err);

/* opencol: a saved game of any name loaded, as load_game_dialog loads a slot: 0, or load_failed's
 * answer; tell: the original's "loaded" message after it (Import 1994 save..., the autosaves; not
 * Quick Load, which says it on the message line) */
int16_t load_saved_game(char *name, int16_t tell)
{
    DOS_LOCAL(char, buf, [0x50]);
    int16_t err;

    strcpy(buf, name);
    err = load_game_file(buf);
    _fstrcpy(g_name_slots__char, buf);
    if (err == 0) {
        if (tell)
            ask_text_resource(g_popup_game_txt, LIT("LOADGOOD"), 0);
        return 0;
    }
    return load_failed(err);
}

int16_t load_game_dialog(void)
{
    DOS_LOCAL(char, buf, [0x50]);
    int16_t r;
    int16_t slot;
    DosPopup__v1 *popup;
    int16_t err;
    int extras = 0; /* opencol: the items after the slots, for the save browser */

    r = 1;
    popup = build_slot_menu(LIT("LOADGAME"), 10);
    if (popup == 0)
        return r;
    if (settings_offered()) { /* opencol: a 1994 save of any name, or one beside an .SVX */
        Popup_item((DosPopup *)(popup), (char *)"Import 1994 save...", 11);
        extras |= SAVE_BROWSER_IMPORT;
        if (settings_has_more_saves()) { /* opencol: Quick Save's and the autosaves kept (saves.cpp) */
            Popup_item((DosPopup *)(popup), (char *)"Quick save and autosaves...", 12);
            extras |= SAVE_BROWSER_MORE;
        }
    }
    if (save_browser_shown()) /* opencol: the slots as a page, answered as the popup would */
        slot = save_browser_choose(0, 10, extras) - 1;
    else
        slot = POPUP_EXEC((DosPopup *)(popup)) - 1;
    if (slot == 10) {
        POPUP_DTOR(popup);
        if (!settings_choose_file("Import a 1994 save", "*.SAV", buf))
            return r;
        svx_prefer_sav(1);
        err = load_saved_game(buf, 1);
        svx_prefer_sav(0);
        return err;
    }
    if (slot == 11) {
        POPUP_DTOR(popup);
        if (!settings_choose_more_saves(buf))
            return r;
        return load_saved_game(buf, 1);
    }
    if (slot >= 0 && g_slot_ok[slot] == 0) { /* opencol: an .SVX it cannot load says why */
        const char *label;
        char why[200], file[16];
        save_name(file, slot); /* (not buf: an empty slot chosen leaves the game's memory as it was) */
        if (svx_slot(file, &label, why, sizeof why) > SVX_OK) {
            POPUP_DTOR(popup);
            settings_tell(why);
            return r;
        }
    }
    if (slot < 0 || g_slot_ok[slot] == 0) {
        POPUP_DTOR(popup);
        return r;
    }
    POPUP_DTOR(popup);
    popup = 0;
    save_name(buf, slot);
    err = load_game_file(buf);
    _fstrcpy(g_name_slots__char, buf);
    if (err == 0) {
        ask_text_resource(g_popup_game_txt, LIT("LOADGOOD"), 0);
        r = 0;
        return r;
    }
    return load_failed(err);
}

/* load_game_dialog's message for a load that failed: 1, or 2 after an I/O error */
static int16_t load_failed(int16_t err)
{
    int16_t r = 1;

    switch (err) {
    case 2:
        ask_text_resource(g_popup_game_txt, LIT("LOADNOT"), 0);
        break;
    case 3:
        ask_text_resource(g_popup_game_txt, LIT("LOADOLD"), 0);
        break;
    case 4:
        ask_text_resource(g_popup_game_txt, LIT("LOADSIZE"), 0);
        break;
    case 5:
        ask_text_resource(g_popup_game_txt, LIT_AT("SAVEMEM", 0x2145), 0);
        break;
    default:
        ask_text_resource(g_popup_game_txt, LIT("LOADERROR"), 0);
        r = 2;
    }
    return r;
}

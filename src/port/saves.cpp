/* saves.cpp -- opencol's own saves (docs/settings-plan.md, SAVES): Quick Save and Quick Load on the
 * map (Ctrl+S, Ctrl+L), and the autosaves kept turn by turn.
 *
 * Quick Save writes the game's save into slot 11 (COLONY11.SAV, an .SVX like every save), which
 * none of the original's paths touch: slots 0-7 are the player's, 8 and 9 the original's autosaves
 * (demo_turn_check), 10 the save the game reloads after independence, 5 also the debug demo's. It is
 * the GAME menu's Save Game without its dialogs, and says so on the message line. Quick Load is its
 * Load Game on that slot: the map drawn again after it, as menu_command's 27 does.
 *
 * The original's Autosave writes slot 9 at the start of every turn, over the last (slot 8 instead in
 * the spring of a year ending in 0). Each of those is kept as AUTOnnnn.SVX besides (nnnn the turn),
 * the last s_keep of them; a turn written again (an
 * earlier save loaded and played on) drops the turns after it, which that game no longer has.
 * Load Game lists them, with the quick save, under "Quick save and autosaves...".
 *
 * Only opencol has any of it (settings_offered): the tests' program saves and loads as the
 * original. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include "port.h"
#include "data/data.h"
#include "start/start.h"
#include "ui/ui.h"
#include "view/view.h"
#include "svx.h"
#include "saves.h"
#include "crash.h"
#include "log.h"

enum { QUICK_SLOT = 11, KEY_CTRL_S = 0x13, KEY_CTRL_L = 0x0c };

static int s_keep = 10; /* the autosaves kept; 0: none (OPENCOL.INI autosave-turns=) */

void saves_set_keep(int n)
{
    s_keep = n < 0 ? 0 : n > 99 ? 99 : n;
}

int saves_keep(void)
{
    return s_keep;
}

static bool describe(const char *file, std::string &out);

/* a line on the message line (the menu bar's), gone by itself after a few seconds */
static void notice(const char *text)
{
    g_msg_text[0] = 0;
    AddStringToMessage((char *)text);
    ActivateAnyMessage(1, 60L);
}

static void quick_save(void)
{
    char buf[16];
    save_name(buf, QUICK_SLOT);
    int16_t err = save_game(buf);
    _fstrcpy(g_name_slots__char, buf);
    if (err == 0)
        notice("Game saved (Quick Save; Ctrl+L loads it)");
    else if (err == 2)
        ask_text_resource(g_popup_game_txt, LIT("SAVEMEM"), 0);
    else
        ask_text_resource(g_popup_game_txt, LIT("SAVEERROR"), 0);
}

static void quick_load(void)
{
    char buf[16];
    save_name(buf, QUICK_SLOT);
    std::string what;
    if (!describe(buf, what)) {
        notice("No quick save yet (Ctrl+S saves one)");
        return;
    }
    switch (load_saved_game(buf, 0)) {
    case 0: /* (the game draws its screen again as it goes on: no line would stay) */
        main_screen_redraw();
        break;
    case 2: /* (an I/O error: menu_command's 27) */
        g_game.game_in_progress = 0;
        break;
    }
}

bool saves_map_key(int16_t key)
{
    if (!settings_offered())
        return false;
    if (key == KEY_CTRL_S)
        quick_save();
    else if (key == KEY_CTRL_L)
        quick_load();
    else
        return false;
    return true;
}

/* AUTOnnnn.SVX: the turns kept, in order */
static std::vector<int> autosaves(void)
{
    std::vector<int> turns;
    char name[13];
    uint32_t size;
    for (int i = 0; dos_find("AUTO????.SVX", &i, name, &size) == 0;) {
        char *end;
        long t = strtol(name + 4, &end, 10);
        if (end == name + 8)
            turns.push_back((int)t);
    }
    std::sort(turns.begin(), turns.end());
    return turns;
}

static void auto_name(char out[16], int turn, const char *ext)
{
    snprintf(out, 16, "AUTO%04u.%.3s", (unsigned)turn % 10000u, ext);
}

/* the file's bytes copied to another name, both in the game's folders (dos.cpp: written to
 * opencol's) */
static bool copy_file(const char *from, const char *to)
{
    int16_t in, out;
    if (dos_open(from, 0, &in) != 0)
        return false;
    if (dos_create(to, &out) != 0) {
        dos_close(in);
        return false;
    }
    static char chunk[0x8000];
    uint16_t got = 0, done;
    bool ok = true;
    while (ok && dos_read(in, chunk, sizeof chunk, &got) == 0 && got > 0)
        ok = dos_write(out, chunk, got, &done) == 0 && done == got;
    dos_close(in);
    dos_close(out);
    if (!ok)
        dos_delete(to);
    return ok;
}

void saves_autosaved(int slot)
{
    if (!settings_offered() || s_keep <= 0)
        return;
    int turn = g_game.turn_counter;
    char name[16];
    for (int t : autosaves()) /* this turn again: the later ones belong to another game */
        if (t >= turn)
            auto_name(name, t, "SVX"), dos_delete(name);
    auto_name(name, turn, "SVX");
    char from[16];
    snprintf(from, sizeof from, "COLONY%02d.SVX", slot);
    if (!copy_file(from, name))
        return;
    log_msg(LOG_PORT, "kept as %s", name);
    crash_note_save(name);
    std::vector<int> kept = autosaves();
    for (size_t i = 0; i + (size_t)s_keep < kept.size(); i++)
        auto_name(name, kept[i], "SVX"), dos_delete(name);
}

/* a save's season, year and nation, as the slot menu words them (build_slot_menu); false when it
 * does not load */
static bool describe(const char *file, std::string &out)
{
    DOS_LOCAL(GameState, hdr, );
    DOS_LOCAL(NationText, names, [4]);
    DOS_LOCAL(char, text, [0x84]);
    strcpy(text, file);
    if (read_save_header(text, &hdr, names) != 0)
        return false;
    int nation = -1;
    for (int j = 0; nation < 0 && j < 4; j++)
        if (names[j].control == 0)
            nation = j;
    if (nation < 0)
        nation = NATION_ENGLAND;
    text[0] = 0;
    _fstrcat(text, strings(g_season_word[hdr.season]));
    space_string(text);
    say_number(text, hdr.year);
    comma_string(text);
    say_string(text, g_nation_adjective[nation]);
    out = text;
    return true;
}

int saves_list(std::vector<std::string> &files, std::vector<std::string> &labels)
{
    files.clear();
    labels.clear();
    char name[16];
    std::string what;
    save_name(name, QUICK_SLOT);
    if (describe(name, what)) {
        files.push_back(name);
        labels.push_back("Quick save: " + what);
    }
    std::vector<int> turns = autosaves();
    for (size_t i = turns.size(); i-- > 0;) { /* the latest first */
        auto_name(name, turns[i], "SAV");
        if (describe(name, what)) {
            files.push_back(name);
            labels.push_back("Autosave: " + what);
        }
    }
    return (int)files.size();
}

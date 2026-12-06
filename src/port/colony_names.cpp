/* colony_names.cpp -- the die in the founding name box (colony_names.h). */
#define MSC_IMPL /* the native C library, not the game's */
#include <string.h>
#include <strings.h>
#include <string>
#include <vector>
#include "port.h"
#include "debug_env.h"
#include "colony_names.h"
#include "random_streams.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "units/units.h"

namespace {

enum { NAME_LEN = 23 }; /* get_colony_name's, and the box's */

int s_shown = -1; /* opencol's switch; -1: the tests' variable decides */
/* the human's suggestion, counted when the colony is founded with it */
int16_t s_suggest_nation = -1, s_suggest_index = -1;
std::string s_suggest;
/* the die's box: its nation's list, and where the die was last drawn */
bool s_die = false;
std::vector<std::string> s_die_names;
int16_t s_die_x, s_die_y, s_die_size;

/* nation's list in COLONY.TXT, as get_colony_name reads it */
std::vector<std::string> names_of(int16_t nation)
{
    std::vector<std::string> names;
    const char *section = nation == NATION_ENGLAND ? "ENGLISH"
        : nation == NATION_FRANCE                  ? "FRENCH"
        : nation == NATION_SPAIN                   ? "SPANISH"
        : nation == NATION_NETHERLANDS             ? "DUTCH"
                                                   : nullptr;
    if (!section || text_open(LIT("COLONY"), LIT(section)) != 0)
        return names;
    while (text_get()) {
        const char *name = text_item_get();
        if (!name || name[0] == '@')
            break;
        names.push_back(std::string(name).substr(0, NAME_LEN));
    }
    text_close();
    return names;
}

/* no colony has the name */
bool name_free(const std::string &name)
{
    for (int16_t c = 0; c < g_game.colony_count; c++)
        if (!strncasecmp(g_colonies[c].name, name.c_str(), sizeof g_colonies[c].name))
            return false;
    return true;
}

/* a random free name of names, not `shown`; empty when there is none */
std::string random_free(const std::vector<std::string> &names, const char *shown)
{
    std::vector<const std::string *> free;
    for (const std::string &n : names)
        if (name_free(n) && strcasecmp(n.c_str(), shown))
            free.push_back(&n);
    if (free.empty())
        return std::string();
    return *free[random_stream_range(STREAM_COLONY_NAMES, 0, (int16_t)(free.size() - 1))];
}

} // namespace

extern "C" void colony_name_die_show(int on)
{
    s_shown = on != 0;
}

extern "C" int colony_name_die_shown(void)
{
    return s_shown >= 0 ? s_shown : debug_env_on(ENV_OPENCOL_COLONY_NAME_DIE);
}

extern "C" void colony_name_pick(int16_t nation, int human, char *out)
{
    std::vector<std::string> names = names_of(nation);
    std::string name;
    s_suggest_nation = s_suggest_index = -1;
    if (human) {
        for (int16_t i = g_nation_text[nation].colony_names_used; i >= 0 && i < (int16_t)names.size(); i++)
            if (name_free(names[i])) {
                name = names[i];
                s_suggest_nation = nation;
                s_suggest_index = i;
                s_suggest = name;
                break;
            }
    } else
        name = random_free(names, "");
    if (name.empty()) { /* every name taken: the original's */
        get_colony_name(nation, out);
        return;
    }
    strcpy(out, name.c_str());
}

extern "C" void colony_name_founded(int16_t nation, const char *name)
{
    if (nation == s_suggest_nation && s_suggest_index >= 0 && !strcmp(name, s_suggest.c_str()))
        g_nation_text[nation].colony_names_used = (int16_t)(s_suggest_index + 1);
    s_suggest_nation = s_suggest_index = -1;
}

extern "C" void colony_name_die_begin(int16_t nation)
{
    s_die = colony_name_die_shown() != 0;
    s_die_names = s_die ? names_of(nation) : std::vector<std::string>();
    s_die_size = 0;
}

extern "C" void colony_name_die_end(void)
{
    s_die = false;
    s_die_names.clear();
    s_die_size = 0;
}

extern "C" int16_t colony_name_die_room(int16_t field_h)
{
    return s_die ? (int16_t)(field_h + 3) : 0;
}

extern "C" void colony_name_die_draw(int16_t x, int16_t y, int16_t field_h, int16_t colour)
{
    if (!s_die)
        return;
    int16_t s = field_h, pip = (int16_t)((s - 2) / 5 > 1 ? (s - 2) / 5 : 1);
    s_die_x = x, s_die_y = y, s_die_size = s;
    frame_rect(x, y, (int16_t)(x + s - 1), g_screen_port, (int16_t)(y + s - 1), (char)colour);
    /* five pips, as a die's five: the corners and the middle, on no face */
    int16_t lo = 2, hi = (int16_t)(s - 2 - pip), mid = (int16_t)((s - pip) / 2);
    const int16_t at[5][2] = {{lo, lo}, {hi, lo}, {mid, mid}, {lo, hi}, {hi, hi}};
    for (const auto &p : at)
        fill_rect((int16_t)(x + p[0]), (int16_t)(y + p[1]), pip, g_screen_port, pip, (char)colour);
}

extern "C" int colony_name_die_hit(int16_t x, int16_t y)
{
    return s_die && s_die_size > 0 && x >= s_die_x && x < s_die_x + s_die_size && y >= s_die_y
        && y < s_die_y + s_die_size;
}

extern "C" int colony_name_die_roll(char *buf, int16_t len)
{
    if (!s_die)
        return 0;
    std::string name = random_free(s_die_names, buf);
    if (name.empty())
        return 0;
    strncpy(buf, name.c_str(), (size_t)len);
    buf[len] = 0;
    return 1;
}

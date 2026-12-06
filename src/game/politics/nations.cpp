/* politics/nations.cpp -- nations' names and treaties.
 *
 * From decomp/src/root_05b3. */
#include "port.h"
#include "politics/politics.h"
#include "lib/lib.h"
#include "ui/ui.h"

int16_t get_treaty(int16_t nation_a, int16_t nation_b)
{
    int16_t treaty;

    if (nation_a >= 4)
        treaty = g_tribes__u8[(int16_t)((nation_a * 78) + nation_b) - 254];
    else
        treaty = g_nations[nation_a].rel[nation_b];
    return treaty;
}

int16_t set_treaty(int16_t nation_a, int16_t nation_b, int16_t flags)
{
    if (nation_a >= 4)
        g_tribes__u8[(int16_t)((nation_a * 78) + nation_b) - 254] = (uint8_t)flags;
    else
        g_nations[nation_a].rel[nation_b] = (uint8_t)flags;
    return flags;
}

int16_t treaty_on(int16_t nation, int16_t other, int16_t mask)
{
    DOS_LOCAL(int16_t, r1, );
    int16_t r2;

    r1 = set_treaty(nation, other, get_treaty(nation, other) | mask);
    r2 = set_treaty(other, nation, get_treaty(other, nation) | mask);
    if ((r2 & mask) != (mask & r1))
        bad_defense((char *)mem_near(0x202), r1, r2, mask);
    return r1;
}

int16_t treaty_off(int16_t nation, int16_t other, int16_t mask)
{
    int16_t r1;
    int16_t r2;

    r1 = set_treaty(nation, other, get_treaty(nation, other) & ~mask);
    r2 = set_treaty(other, nation, get_treaty(other, nation) & ~mask);
    if ((r2 & mask) != (r1 & mask))
        bad_defense((char *)mem_near(0x212), r1, r2, mask);
    return r1;
}

void say_country(int16_t nation, int16_t flag, char *s)
{
    if (nation == NATION_NETHERLANDS) {
        say_string(s, g_misc_words[MISC_THE]);
        space_string(s);
        if (flag == 0 && ((_ctype + 1)[*s] & 1))
            *s += 32;
    }
    say_string(s, g_nation_name[nation]);
}

int16_t get_name(int16_t nation)
{
    if (nation >= 4)
        return g_tribe[nation - 4].name;
    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
        if (g_game.player_nation == nation)
            return g_misc_words[MISC_REBELS];
        if (g_game.mother_country_idx == nation)
            return g_misc_words[MISC_TORIES];
    }
    return g_nation_adjective[nation];
}

int16_t get_adjective(int16_t nation)
{
    if (nation >= 4)
        return g_tribe[nation - 4].adjective;
    if (g_game.game_flags & GAMEFLAG_INDEPENDENCE) {
        if (g_game.player_nation == nation)
            return g_misc_words[MISC_REBEL];
        if (g_game.mother_country_idx == nation)
            return g_misc_words[MISC_TORY];
    }
    return g_nation_adjective[nation];
}

int16_t get_true_name(int16_t n)
{
    if (n >= 4)
        return g_tribe[n - 4].name;
    return g_nation_adjective[n];
}

int16_t get_true_adjective(int16_t n)
{
    if (n >= 4)
        return g_tribe[n - 4].adjective;
    return g_nation_adjective[n];
}

char *get_america_name(int16_t n)
{
    if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) && g_game.mother_country_idx == n)
        return g_nation_text[g_game.player_nation].country;
    return g_nation_text[n].country;
}

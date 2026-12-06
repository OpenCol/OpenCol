/* founding.cpp -- when each colony was founded (founding.h).
 *
 * A side table on the colonies (OC_SIDE_TABLE, api.h): a row is made when the game founds a
 * colony, and its `made` writes the game's year and season into it; the game's hooks keep the row
 * beside its colony when an earlier one is destroyed, and the saved game keeps it (a STAT chunk,
 * FOUNDED). It reads the game and writes only its own rows: the Classic game is unchanged. */
#include "api.h"
#include "founding.h"

struct Founding {
    int16_t year; /* 0: not known */
    int16_t season;

    static void made(Founding &row, int)
    {
        row.year = (int16_t)oc::game().year();
        row.season = (int16_t)oc::game().season();
    }
};
OC_SIDE_TABLE(Founding, "FOUNDED", 1, SIDE_COLONIES, 0)

extern "C" int16_t colony_founded_year(int16_t c)
{
    oc::ColonyRef colony = oc::colony(c);
    return colony.valid() ? colony.side<Founding>().year : (int16_t)-1;
}

extern "C" int16_t colony_founded_season(int16_t c)
{
    oc::ColonyRef colony = oc::colony(c);
    return colony.valid() ? colony.side<Founding>().season : (int16_t)-1;
}

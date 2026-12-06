/* founding.h -- when each colony was founded: the year and season, kept in a side table beside the
 * colonies (founding.cpp), a feature written on api.h alone. Nothing in the game shows it yet; the
 * rules tests read it (tests/rules/test_api.py). */
#ifndef FEATURES_FOUNDING_H
#define FEATURES_FOUNDING_H
#include <stdint.h>

extern "C" {
/* the year colony c (an index) was founded in, 0 when not known (a game loaded from a save made
 * without this table: an original's .SAV, an older OpenCol's), -1 for no such colony */
int16_t colony_founded_year(int16_t c);
/* the season of that year: 0 spring, 1 autumn (as the game record's season) */
int16_t colony_founded_season(int16_t c);
}
#endif

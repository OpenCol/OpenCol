/* natives/anger.cpp -- the natives' anger.
 *
 * From decomp/src/root_05dc. */
#include "port.h"
#include "natives/natives.h"

void set_tribe(int16_t tribe)
{
    g_cur_tribe = tribe;
    if (tribe < 0 || tribe >= 8)
        tribe = TRIBE_INCAS;
    g_cur_tribe_nation = tribe + 4;
    g_cur_tribe_rec = &g_tribes[tribe];
}

void set_village(int16_t s)
{
    g_cur_settlement = s;
    if (s < 0)
        return;
    if (s < 0 || g_game.settlement_count <= s)
        s = 0;
    g_cur_settlement_rec = &g_settlements[s];
    set_tribe(g_cur_settlement_rec->owner - 4);
}

int16_t tribe_radius(int16_t tribe)
{
    int16_t radius;

    switch (g_tribes[tribe].level) {
    case LEVEL_SEMI_NOMADIC:
        radius = 1;
        break;
    case LEVEL_AGRARIAN:
        radius = 1;
        break;
    case LEVEL_ADVANCED:
        radius = 2;
        break;
    case LEVEL_CIVILIZED:
    default:
        radius = 3;
        break;
    }
    return radius;
}

int16_t piss_factor(int16_t tension)
{
    int16_t r;

    if (tension < 25)
        r = 0;
    else if (tension < 50)
        r = 1;
    else if (tension < 75)
        r = 2;
    else
        r = 3;
    return r;
}

int16_t pissed(int16_t tribe, int16_t i)
{
    return g_tribes[tribe].anger[i];
}

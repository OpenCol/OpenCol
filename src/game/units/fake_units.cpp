/* units/fake_units.cpp -- the units the game makes for a moment.
 *
 * From decomp/src/ovl07_40002. */
#include "port.h"
#include "units/units.h"

void make_fake_type(int16_t icon, int16_t strength)
{
    g_unit_types[UNIT_TEMPORARY].name = 0;
    g_unit_types[UNIT_TEMPORARY].icon = icon;
    g_unit_types[UNIT_TEMPORARY].defence = strength;
    g_unit_types[UNIT_TEMPORARY].attack = strength;
    g_unit_types[UNIT_TEMPORARY].holds = 0;
    g_unit_types[UNIT_TEMPORARY].moves = 0;
    g_unit_types[UNIT_TEMPORARY].guns = 0;
    g_unit_types[UNIT_TEMPORARY].hammers = 1;
}

int16_t make_fake_unit(int16_t icon, int16_t x, int16_t y, int16_t owner, int16_t strength)
{
    int16_t u;

    make_fake_type(icon, strength);
    u = g_game.unit_count;
    g_game.unit_count++;
    side_tables_created(SIDE_UNITS, u); /* opencol (tables.h) */
    set_owner(u, owner);
    g_units[u].type = UNIT_TEMPORARY;
    unit_home(u) = -1;
    g_units[u].mission = AIM_TEMPORARY;
    g_units[u].cargo_count = 0;
    put_down_unit(u, x, y);
    return u;
}

int16_t make_fake_unit_2(int16_t kind, int16_t tile_x, int16_t tile_y, int16_t owner)
{
    int16_t u;

    u = g_game.unit_count;
    g_game.unit_count++;
    side_tables_created(SIDE_UNITS, u); /* opencol (tables.h) */
    set_owner(u, owner);
    unit_set_xy(u, 255, 255);
    g_units[u].type = kind != 0 ? 13 : 0;
    unit_home(u) = -1;
    g_units[u].cargo_count = 0;
    put_down_unit(u, tile_x, tile_y);
    return u;
}

void blow_fake_unit(void)
{
    if (g_units[g_game.unit_count - 1].type == UNIT_TEMPORARY)
        delete_unit(g_game.unit_count - 1);
}

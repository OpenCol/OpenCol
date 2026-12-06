/* combat/defense.cpp -- defence strengths.
 *
 * From decomp/src/root_057e. */
#include "port.h"
#include "combat/combat.h"
#include "colony/colony.h"
#include "map/map.h"
#include "natives/natives.h"
#include "politics/politics.h"
#include "units/units.h"
#include "combat_detail.h" /* opencol: the full combat analysis */

int16_t get_colony_defense(void)
{
    int16_t n;

    n = 0;
    if (has_building(BUILDING_STOCKADE))
        n = 1;
    if (has_building(BUILDING_FORT))
        n++;
    if (has_building(BUILDING_FORTRESS))
        n++;
    return n;
}

int16_t get_combat(int16_t unit, int16_t attacking)
{
    int16_t side;
    int16_t str;
    int16_t r;

    side = attacking ? 0 : 1;
    g_combat_flags[side] |= attacking ? 1 : 0;
    str = attacking ? unit_type_of(unit).attack : unit_type_of(unit).defence;
    /* opencol: the unit's own strength, a colonist's without Paul Revere's muskets */
    combat_note_base(side, (str - ((g_combat_flags[side] & 0x400) ? 1 : 0)) << 3);
    combat_note(side, NOTE_MUSKETS, (str - ((g_combat_flags[side] & 0x400) ? 1 : 0)) << 3,
                (int16_t)(str << 3));
    if (g_units[unit].type == UNIT_ARTILLERY && (g_units[unit].flags2 & 0x80))
        str -= 2;
    combat_note(side, NOTE_DAMAGED, (attacking ? unit_type_of(unit).attack : unit_type_of(unit).defence) << 3,
                (int16_t)(str << 3)); /* opencol */
    g_combat_str[side] = str;
    r = str << 3;
    if ((g_units[unit].type == UNIT_SOLDIERS || g_units[unit].type == UNIT_DRAGOONS)
        && (int16_t)g_units[unit].spec == JOB_SOLDIER) {
        combat_note(side, NOTE_VETERAN, r, (int16_t)(r + (r >> 1))); /* opencol */
        r += r >> 1;
        g_combat_flags[side] |= 2;
    }
    if (g_units[unit].type == UNIT_PRIVATEER && has_father(unit_nation(unit), FATHER_FRANCIS_DRAKE)) {
        combat_note(side, NOTE_DRAKE, r, (int16_t)(r + (r >> 1))); /* opencol */
        r += r >> 1;
        g_combat_flags[side] |= 0x4000;
    }
    if (unit_is_ship(unit)) {
        combat_note(side, NOTE_CARGO, r, (int16_t)(r - g_units[unit].cargo_count)); /* opencol */
        r -= g_units[unit].cargo_count;
        if (g_units[unit].cargo_count != 0)
            g_combat_flags[side] |= 4;
    }
    return r;
}

int16_t get_defense(int16_t u, int16_t attacker)
{
    int16_t an1;
    int16_t open;
    int16_t tribe;
    int16_t str;
    int16_t x1;
    int16_t y1;
    int16_t village;
    int16_t terr;
    DOS_LOCAL(int16_t, bonus, );

    x1 = g_units[u].x;
    y1 = g_units[u].y;
    an1 = unit_nation(attacker);
    str = get_combat(u, 0);
    bonus = 0;
    g_terrain_defence = 0;
    if (is_village(x1, y1) >= 0) {
        bonus = 2;
        g_defence_village = village = find_village(x1, y1);
        tribe = g_settlements[village].owner - 4;
        if (g_tribes[tribe].level >= LEVEL_ADVANCED) {
            bonus = 4;
            g_combat_flags[1] |= 0x10;
        }
        if (g_settlements[village].flags & SETTLEMENT_CAPITAL) {
            bonus <<= 1;
            g_combat_flags[1] |= 0x20;
        }
        g_combat_flags[1] |= 8;
    } else if (is_colony(x1, y1) >= 0) {
        g_defence_colony = find_colony(x1, y1);
        set_colony(g_defence_colony);
        bonus += (int16_t)((get_colony_defense() + 1) * 2);
        g_combat_flags[1] |= 0x40;
    } else {
        terr = terrain_at(x1, y1);
        if (unit_nation(u) >= 4
            || (an1 < 4
                && ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0 || an1 >= 4 || !nation_is_human(an1)))) {
            bonus += g_terrain_rows[terr].defence;
            g_combat_flags[1] |= 0x80;
        } else {
            open = 1;
            if (an1 < 4 && nation_is_human(an1)) {
                if (is_colony(x1, y1) >= 0 || is_colony(g_units[attacker].x, g_units[attacker].y) >= 0) {
                    open = 0;
                    bonus += g_terrain_rows[terr].defence;
                    g_combat_flags[1] |= 0x80;
                }
            } else if (g_units[u].orders == ORDERS_FORTIFIED)
                open = 0;
            if (open != 0) {
                g_terrain_defence = g_terrain_rows[terr].defence;
                g_combat_flags[0] |= 0x80;
            }
        }
    }
    if (g_units[u].orders == ORDERS_FORTIFIED && !unit_is_ship(u) && bonus < 5) {
        bonus += 2;
        g_combat_flags[1] |= 0x2000;
    }
    combat_note_defence(str, bonus); /* opencol: the place's and the fortification's steps */
    str = (int16_t)((bonus + 4) * str) >> 2;
    return str;
}

/* units/units.cpp -- units: stacks, creating and deleting, the active unit.
 *
 * From decomp/src/root_0427. */
#include "port.h"
#include "units/units.h"
#include "colony/colony.h"
#include "combat/combat.h"
#include "map/map.h"
#include "politics/politics.h"
#include "ui/ui.h"
#include "view/view.h"

int16_t top_unit(int16_t u)
{
    if (u >= 0)
        while (g_units[u].link >= 0)
            u = g_units[u].link;
    return u;
}

int16_t bottom_unit(int16_t u)
{
    if (u >= 0)
        while (g_units[u].link2 >= 0)
            u = g_units[u].link2;
    return u;
}

int16_t next_unit(int16_t u)
{
    if (u >= 0)
        u = g_units[u].link2;
    return u;
}

int16_t top_unit_in_square(int16_t x, int16_t y)
{
    int16_t u = -1;
    int16_t onmap;

    onmap = on_map(x, y);
    if (onmap != 0 && is_unit(x, y) < 0)
        return u;
    u = unit_first_at(x, y); /* the original's scan of every unit, indexed (tables.h) */
    u = top_unit(u);
    if (u < 0 && onmap != 0 && draw_may_ask()) { /* (a pure draw asks nothing, draw_check.h) */
        set_text_arg_l(0, (int32_t)x);
        set_text_arg_l(1, (int32_t)y);
        popup_say(0, get_adjective(is_unit(x, y)));
        ask_text_resource(g_popup_game_txt, LIT("UNITFLAG"), 0);
    }
    return u;
}

int16_t nth_in_chain(int16_t u, int16_t n)
{
    int16_t index = -1;
    int16_t found = -1;
    int16_t unit;

    for (unit = top_unit(u); found < 0 && unit >= 0; unit = next_unit(unit)) {
        index++;
        if (n == index)
            found = unit;
    }
    return found;
}

int16_t place_in_stack(int16_t u)
{
    int16_t n = -1;

    for (; u >= 0; u = g_units[u].link)
        n++;
    return n;
}

int16_t nth_noncarrier_in_chain(int16_t u, int16_t n)
{
    int16_t k = -1;
    int16_t found = -1;
    int16_t unit;

    for (unit = top_unit(u); found < 0 && unit >= 0; unit = next_unit(unit)) {
        if (unit_type_of(unit).holds != 0)
            continue;
        k++;
        if (n == k)
            found = unit;
    }
    return found;
}

int16_t unit_chain_count(int16_t u)
{
    int16_t n = 0;

    for (u = top_unit(u); u >= 0; u = next_unit(u))
        n++;
    return n;
}

int16_t count_units_of_type(int16_t u, uint8_t type)
{
    int16_t n = 0;

    for (u = top_unit(u); u >= 0; u = next_unit(u))
        if (g_units[u].type == type)
            n++;
    return n;
}

void pick_up_unit(int16_t u)
{
    int16_t linked = 0;

    if (g_units[u].link >= 0) {
        g_units[g_units[u].link].link2 = g_units[u].link2;
        linked = 1;
    }
    if (g_units[u].link2 >= 0) {
        g_units[g_units[u].link2].link = g_units[u].link;
        linked = 1;
    }
    if (linked == 0 && on_map(g_units[u].x, g_units[u].y) != 0)
        feature_set(g_units[u].x, g_units[u].y, MAP1_UNIT, 0);
    unit_set_xy(u, -1, -1);
}

void put_down_unit(int16_t u, int16_t x, int16_t y)
{
    int16_t unit;

    unit = top_unit_in_square(x, y);
    unit_set_xy(u, x, y);
    g_units[u].link = -1;
    g_units[u].link2 = unit;
    if (unit >= 0) {
        g_units[unit].link = u;
    } else if (on_map(x, y) != 0) {
        feature_set(x, y, MAP1_UNIT, 1);
        if (unit_nation(u) < 4 || lost_city_at(x, y) == 0)
            owner_set(x, y, unit_nation(u));
    }
}

void relocate_unit(int16_t u, int16_t x, int16_t y)
{
    pick_up_unit(u);
    put_down_unit(u, x, y);
}

void move_to_top(int16_t u)
{
    relocate_unit(u, g_units[u].x, g_units[u].y);
}

void move_to_bottom(int16_t u)
{
    int16_t p;
    int16_t x;
    int16_t y;
    int16_t bottom;

    if (g_units[u].link2 >= 0) {
        x = g_units[u].x;
        y = g_units[u].y;
        p = top_unit(u);
        if (p == u)
            p = next_unit(u);
        pick_up_unit(u);
        bottom = bottom_unit(p);
        g_units[bottom].link2 = u;
        g_units[u].link = bottom;
        g_units[u].link2 = -1;
        unit_set_xy(u, x, y);
    }
}

void relocate_stacked_units(int16_t u, int16_t x, int16_t y)
{
    int16_t unit;
    int16_t next;

    if (rule(RULE_PASSENGERS_STAY_ABOARD)) /* opencol: a ship's stack sails: its passengers its own */
        passengers_moving(u, x, y);
    unit = top_unit(u);
    while (unit >= 0) {
        next = next_unit(unit);
        relocate_unit(unit, x, y);
        unit = next;
    }
}

void unit_swap_links(int16_t unit_a, int16_t unit_b)
{
    int16_t u;

    for (u = unit_b; u >= 0; u = next_unit(u)) {
        if (u == unit_a) {
            swap(&unit_a, &unit_b);
            u = -1;
        }
    }
    if (g_units[unit_a].link2 == unit_b) {
        g_units[unit_a].link2 = g_units[unit_b].link2;
        g_units[unit_b].link = g_units[unit_a].link;
        g_units[unit_b].link2 = unit_a;
        g_units[unit_a].link = unit_b;
    } else {
        swap(&g_units[unit_a].link, &g_units[unit_b].link);
        swap(&g_units[unit_a].link2, &g_units[unit_b].link2);
    }
}

void sort_stack_by_class(int16_t u, int16_t by_role)
{
    int16_t next;
    int16_t x;
    int16_t y;
    int16_t unit_size;
    int16_t last;
    int16_t type;
    int16_t cls;

    last = -1;
    if (u < 0)
        return;
    x = g_units[u].x;
    y = g_units[u].y;
    for (u = top_unit(u); u >= 0; u = next) {
        next = next_unit(u);
        if (unit_type_of(u).holds != 0) {
            last = u;
            relocate_unit(u, -3, -3);
        }
    }
    for (u = top_unit_in_square(x, y); u >= 0; u = next) {
        next = next_unit(u);
        if (g_units[u].type == UNIT_TREASURE_TRAIN) {
            last = u;
            relocate_unit(u, -3, -3);
        }
    }
    for (unit_size = 6; unit_size >= 1; unit_size--) {
        for (u = top_unit_in_square(x, y); u >= 0; u = next) {
            next = next_unit(u);
            cls = unit_type_of(u).size;
            type = g_units[u].type;
            if (by_role != 0) {
                if (type == UNIT_SCOUTS || type == UNIT_DRAGOONS || type == UNIT_CONTINENTAL_CAVALRY)
                    cls = 2;
                if (type == UNIT_ARTILLERY)
                    cls = 3;
            }
            if (cls == unit_size) {
                last = u;
                relocate_unit(u, -3, -3);
            }
        }
    }
    if (last >= 0)
        for (u = top_unit(last); u >= 0; u = next) {
            next = next_unit(u);
            relocate_unit(u, x, y);
        }
}

int16_t master_unit_in_stack(int16_t u)
{
    sort_stack_by_class(u, 0);
    return top_unit(u);
}

uint8_t move_rate(int16_t u)
{
    uint8_t r;

    r = unit_type_of(u).moves;
    if (has_father(unit_nation(u), FATHER_FERDINAND_MAGELLAN) && unit_is_ship(u))
        r += 3;
    return r;
}

int16_t create_unit(int16_t type, int16_t nation, int16_t x, int16_t y)
{
    int16_t colony;
    int16_t u;

    u = -1;
    if ((nation >= NATION_EUROPEAN_COUNT || !nation_is_human(nation))
        && g_game.unit_count >= g_limits.units_computer)
        return u;
    if (g_game.unit_count >= g_limits.units
        || (nation < NATION_EUROPEAN_COUNT && g_nation_unit_count[nation] > g_limits.units_per_nation)) {
        if (nation < NATION_EUROPEAN_COUNT && nation_is_human(nation))
            show_text_dialog(LIT("TOOMANYUNITS"));
        return u;
    }
    u = g_game.unit_count;
    g_game.unit_count++;
    side_tables_created(SIDE_UNITS, u); /* opencol: OpenCol's own rows follow (tables.h) */
    g_units[u].type = (uint8_t)type;
    g_units[u].flags = (uint8_t)nation;
    g_units[u].moves_used = 0;
    g_units[u].mission = AIM_CREATED;
    g_units[u].flags2 = 0;
    g_units[u].orders = ORDERS_NONE;
    g_units[u].cargo_count = 0;
    g_units[u].counter = 0;
    g_units[u].hold.amount[0] = 0;
    g_units[u].hold.amount[1] = 0;
    g_units[u].hold.amount[2] = 255;
    if (nation >= NATION_EUROPEAN_COUNT)
        *(int16_t *)&g_units[u].hold.amount[2] = g_game.turn_counter;
    unit_home(u) = -1;
    colony = find_colony(x, y);
    if (colony >= 0)
        unit_home(u) = colony;
    if (unit_type_of(u).holds != 0) {
        g_units[u].spec = JOB_FARMER;
        if (g_units[u].type == UNIT_WAGON_TRAIN)
            g_units[u].hold.amount[4] = 0;
    } else {
        g_units[u].spec = JOB_COLONIST_ALT;
        if (g_units[u].type == UNIT_CONTINENTAL_CAVALRY || g_units[u].type == UNIT_CONTINENTAL_ARMY)
            g_units[u].spec = JOB_SOLDIER;
    }
    if (g_units[u].type == UNIT_PIONEERS)
        g_units[u].hold.amount[5] = 100;
    g_units[u].link = -1;
    g_units[u].link2 = -1;
    unit_set_xy(u, 255, 255);
    put_down_unit(u, x, y);
    explore_square(u);
    return u;
}

void delete_unit(int16_t u)
{
    DOS_LOCAL(int16_t, owner, );
    int16_t i;

    if (u < 0)
        return;
    owner = unit_nation(u);
    if (owner >= 0 && owner < NATION_EUROPEAN_COUNT && g_nation_unit_count[owner] != 0)
        g_nation_unit_count[owner]--;
    if (owner >= NATION_EUROPEAN_COUNT && unit_home(u) >= 0)
        g_settlements[unit_home(u)].flags |= 1;
    pick_up_unit(u);
    for (i = u; (int16_t)(g_game.unit_count - 1) > i; i++)
        g_units[i] = g_units[i + 1];
    units_moved();
    side_tables_deleted(SIDE_UNITS, u, g_game.unit_count);
    g_game.unit_count--;
    for (i = 0; g_game.unit_count > i; i++) {
        if (g_units[i].link > u)
            g_units[i].link--;
        if (g_units[i].link2 > u)
            g_units[i].link2--;
    }
    if (g_game.selected_unit != 0 && u <= g_game.selected_unit)
        g_game.selected_unit--;
}

void unit_activate(int16_t u)
{
    int16_t x;
    int16_t y;

    if (u >= 0) {
        x = g_units[u].x;
        y = g_units[u].y;
        relocate_unit(u, x, y);
        explore_square(u);
        if (possibly_center(x, y, x, y, 0) == 0)
            DrawMapRegion(x - 3, y - 3, 7, 7, 1);
    }
    g_game.selected_unit = u;
}

void unspot_unit(int16_t u)
{
    if (u >= 0)
        g_units[u].flags &= UNIT_NATION_MASK;
}

void unspot_stack(int16_t u)
{
    u = top_unit(u);
    if (u < 0)
        return;
    do {
        unspot_unit(u);
        u = next_unit(u);
    } while (u >= 0);
}

void spot_unit(int16_t u, int16_t n)
{
    if (u >= 0)
        g_units[u].flags |= (uint8_t)UNIT_SEEN_BY(n);
}

void spot_stack(int16_t u, int16_t nation)
{
    u = top_unit(u);
    if (u < 0)
        return;
    do {
        spot_unit(u, nation);
        u = next_unit(u);
    } while (u >= 0);
}

int16_t zoc_4(int16_t x, int16_t y, int16_t nation)
{
    DOS_LOCAL(int16_t, o, );
    DOS_LOCAL(int16_t, i, );
    int16_t nx;
    int16_t ny;
    int16_t oc;
    DOS_LOCAL(int16_t, kind, );
    int16_t in_settlement;

    oc = terrain_is_ocean(x, y);
    in_settlement = is_city(x, y) >= 0;
    g_foreign_owner = -1;
    for (i = 0; g_foreign_owner < 0 && i < 8; i++) {
        nx = g_dir_dx[i] + x;
        ny = g_dir_dy[i] + y;
        kind = in_settlement != 0 ? oc : terrain_is_ocean(nx, ny);
        o = is_city(nx, ny);
        if (o < 0)
            o = is_unit(nx, ny);
        else
            oc = kind;
        if (o >= 0 && o != nation && kind == oc)
            g_foreign_owner = o;
    }
    return g_foreign_owner >= 0;
}

int16_t zoc_1(int16_t x, int16_t y, int16_t nation)
{
    DOS_LOCAL(int16_t, o, );
    DOS_LOCAL(int16_t, i, );

    g_foreign_owner = -1;
    for (i = 0; g_foreign_owner < 0 && i < 8; i++) {
        o = is_unit(g_dir_dx[i] + x, g_dir_dy[i] + y);
        if (o >= 0 && o != nation)
            g_foreign_owner = o;
    }
    return g_foreign_owner >= 0;
}

int16_t zoc_2(int16_t x, int16_t y, int16_t nation)
{
    DOS_LOCAL(int16_t, o, );
    DOS_LOCAL(int16_t, i, );
    int16_t nx;
    int16_t ny;
    int16_t oc;

    g_foreign_owner = -1;
    oc = terrain_is_ocean(x, y);
    for (i = 0; g_foreign_owner < 0 && i < 8; i++) {
        nx = g_dir_dx[i] + x;
        ny = g_dir_dy[i] + y;
        o = is_unit(nx, ny);
        if (o >= 0 && o != nation && terrain_is_ocean(nx, ny) == oc)
            g_foreign_owner = o;
        o = is_city(nx, ny);
        if (o >= 0 && o != nation && terrain_is_ocean(nx, ny) == oc)
            g_foreign_owner = o;
    }
    return g_foreign_owner >= 0;
}

int16_t zoc(int16_t x, int16_t y, int16_t n)
{
    int16_t r = 0;

    if (is_city(x, y) < 0)
        r = zoc_2(x, y, n);
    return r;
}

int16_t in_view(int16_t x, int16_t y, int16_t nation)
{
    int16_t r = 0;
    int16_t i;
    int16_t nx;
    int16_t ny;

    if (on_map(x, y) == 0)
        return r;
    for (i = 0; r == 0 && i < 8; i++) {
        nx = g_dir_dx[i] + x;
        ny = g_dir_dy[i] + y;
        r = is_unit(nx, ny) == nation;
        r |= is_colony(nx, ny) == nation;
    }
    return r;
}

void additional_spotting(int16_t u, int16_t bits)
{
    while (u >= 0) {
        g_units[u].flags |= bits;
        u = next_unit(u);
    }
}

int16_t get_spotting(int16_t x, int16_t y, int16_t nation)
{
    int16_t bits = 0;
    int16_t i;

    if (nation < 4) {
        i = owner_of(x, y);
        if (i >= 0) /* no owner (-1): the original's shl by FFh left 0 (a shift by -1 is undefined in C) */
            bits |= UNIT_SEEN_BY(i);
    }
    for (i = 0; i < 4; i++)
        if (in_view(x, y, i) != 0)
            bits |= UNIT_SEEN_BY(i);
    return bits;
}

void possibly_spot_stack(int16_t u)
{
    int16_t i;

    for (i = 0; i < 4; i++)
        if (in_view(g_units[u].x, g_units[u].y, i) != 0)
            spot_stack(u, i);
}

void set_owner(int16_t u, int16_t owner)
{
    g_units[u].flags ^= (g_units[u].flags ^ owner) & UNIT_NATION_MASK;
}

int16_t stack_check(int16_t u, int16_t kind)
{
    int16_t n = 0;
    int16_t type;

    for (u = top_unit(u); u >= 0; u = next_unit(u)) {
        type = g_units[u].type;
        switch (kind) {
        case 0:
            n += unit_type_of(u).hammers;
            break;
        case 2:
            n++;
            break;
        case 3:
            if (type == UNIT_PIONEERS)
                n++;
            break;
        case 4:
            if (type == UNIT_SOLDIERS || type == UNIT_DRAGOONS)
                n++;
            if (type == UNIT_REGULARS || type == UNIT_CONTINENTAL_CAVALRY || type == UNIT_CAVALRY
                || type == UNIT_CONTINENTAL_ARMY)
                n++;
            break;
        case 5:
            if (type == UNIT_SCOUTS)
                n++;
            break;
        case 6:
            if (type == UNIT_DRAGOONS || type == UNIT_SOLDIERS || g_units[u].spec == JOB_SOLDIER)
                n++;
            if (type == UNIT_REGULARS || type == UNIT_CONTINENTAL_CAVALRY || type == UNIT_CAVALRY
                || type == UNIT_CONTINENTAL_ARMY)
                n++;
            break;
        case 10:
            if (!unit_is_ship(u))
                if (unit_type_of(u).attack > 1)
                    n++;
            break;
        case 11:
            if (terrain_is_ocean(g_units[u].x, g_units[u].y) == unit_is_ship(u))
                n += get_combat(u, 1);
            break;
        case 12:
            if (type == UNIT_ARTILLERY)
                n++;
            break;
        case 13:
            if (unit_is_ship(u))
                n += unit_type_of(u).holds;
            break;
        case 14:
            if (unit_is_ship(u))
                if ((g_units[u].flags2 & 0x80) == 0 || g_units[u].type == UNIT_ARTILLERY)
                    n = max(n, unit_type_of(u).holds);
            break;
        }
    }
    return n;
}

int16_t get_unit_region(int16_t u)
{
    return land_region_at(g_units[u].x, g_units[u].y);
}

void kill_stack(int16_t u)
{
    int16_t nx;

    u = top_unit(u);
    while (u >= 0) {
        nx = next_unit(u);
        delete_unit(u);
        if (nx > u)
            nx--;
        u = nx;
    }
}

/* a unit's trade route: 4 bits in its spec, as the original kept it, and the bits past them in
 * its native fields (tables.h), 0 for the original's 16 routes */
int16_t get_unit_route(int16_t u)
{
    return (g_units[u].spec & 0xf) | g_unit_ext[u].route_hi << 4;
}

void set_unit_route(int16_t u, int16_t n)
{
    g_units[u].spec ^= (g_units[u].spec ^ n) & 0xf;
    g_unit_ext[u].route_hi = (uint8_t)(n >> 4);
}

int16_t get_unit_dest(int16_t u)
{
    return g_units[u].spec >> 4;
}

void set_unit_dest(int16_t u, int16_t n)
{
    g_units[u].spec = (g_units[u].spec & 0xf) | (n << 4);
}

int16_t is_horse(int16_t u)
{
    int16_t t = g_units[u].type;

    if (t == UNIT_DRAGOONS || t == UNIT_SCOUTS || t == UNIT_MOUNTED_BRAVES || t == UNIT_MOUNTED_WARRIORS)
        return 1;
    return 0;
}

int16_t is_armed(int16_t u)
{
    int16_t t = g_units[u].type;

    if (t == UNIT_SOLDIERS || t == UNIT_DRAGOONS || t == UNIT_ARTILLERY || t == UNIT_ARMED_BRAVES
        || t == UNIT_MOUNTED_WARRIORS)
        return 1;
    return 0;
}

int16_t find_orphan_cargo_units(int16_t u)
{
    DOS_LOCAL(int16_t, unit, );
    int16_t found;
    int16_t x;
    int16_t y;
    int16_t r;
    int16_t ship = -1;

    sort_stack_by_class(u, 0);
    unit = top_unit(u);
    x = g_units[unit].x;
    y = g_units[unit].y;
    do {
        found = 0;
        for (unit = top_unit_in_square(x, y); found == 0 && unit >= 0; unit = next_unit(unit)) {
            if (unit_is_ship(unit)) {
                ship = unit;
                stack_ship(unit);
                found = 1;
            }
        }
    } while (found != 0);
    r = top_unit_in_square(x, y);
    relocate_stacked_units(ship, x, y);
    return r;
}

/* opencol: whether stack_ship takes unit u, by the original's test: a sentried unit; off the
 * map, any but a unit waiting on Europe's docks; at sea, any */
static int16_t boards(int16_t u)
{
    int16_t take;
    int16_t idle;

    take = g_units[u].orders == ORDERS_SENTRY;
    idle = !take;
    if (take == 0 && g_units[u].x >= UNIT_OFF_MAP_X) {
        idle = 0;
        if (g_units[u].x != (uint8_t)(unit_nation(u) + UNIT_EUROPE_X))
            take = 1;
    }
    if (idle != 0 && terrain_is_ocean(g_units[u].x, g_units[u].y) != 0)
        take = 1;
    return take;
}

/* opencol: stack_ship by the rule option passengers-stay-aboard (units/passengers.cpp): ship s takes
 * its own passengers, then the units of no ship (never another ship's on the square), each as the
 * original's test and its holds allow. Its own fill holds it has whatever its orders (a ship on a
 * trade route keeps the passengers it has); the others take its room only when ok. top: the
 * ship's own gathering, not find_orphan_cargo_units' question */
static void stack_own_passengers(int16_t s, int16_t ok, int16_t top)
{
    int16_t x = g_units[s].x;
    int16_t y = g_units[s].y;
    int16_t room = unit_type_of(s).holds - g_units[s].cargo_count;
    static int16_t list[UNITS_MAX]; /* the units on its square, in their order */
    static int16_t taken[UNITS_MAX];
    int16_t n = 0;
    int16_t u;
    int16_t k;
    int16_t pass;
    int16_t size;

    for (u = top_unit(s); u >= 0 && n < UNITS_MAX; u = next_unit(u))
        if (u != s) {
            taken[n] = 0;
            list[n++] = u;
        }
    relocate_unit(s, -2, -2);
    for (pass = 0; pass < (ok != 0 ? 2 : 1); pass++)
        for (k = 0; k < n; k++) {
            u = list[k];
            if (taken[k] || !passenger_of_pass(u, s, x, y, pass) || !boards(u))
                continue;
            size = unit_type_of(u).size;
            if (size <= room) {
                room -= size;
                g_units[u].orders = ORDERS_SENTRY;
                relocate_unit(u, -2, -2);
                taken[k] = 1;
            }
        }
    if (top)
        passengers_gathered(s, x, y);
}

void stack_ship(int16_t s)
{
    int16_t u;
    int16_t next;
    int16_t room;
    int16_t size;
    DOS_LOCAL(int16_t, take, );
    int16_t idle;
    int16_t ok;
    int16_t saved;
    int16_t r;
    int16_t sx;
    int16_t sy;

    room = 0;
    ok = 1;
    saved = g_boarding_in_progress;
    g_boarding_in_progress = 1;
    if (saved == 0) {
        sort_stack_by_class(s, 0);
        if (g_units[s].orders == ORDERS_TRADE_ROUTE) {
            ok = 0;
            if (g_units[s].x != (uint8_t)(unit_nation(s) + UNIT_EUROPE_X)) {
                if (is_city(g_units[s].x, g_units[s].y) < 0) {
                    sx = g_units[s].x;
                    sy = g_units[s].y;
                    relocate_unit(s, -4, -4);
                    u = top_unit_in_square(sx, sy);
                    r = find_orphan_cargo_units(u);
                    relocate_unit(s, sx, sy);
                    if (r >= 0)
                        ok = 1;
                }
            }
        }
    }
    if (rule(RULE_PASSENGERS_STAY_ABOARD)) { /* opencol: each takes its own (passengers.cpp) */
        stack_own_passengers(s, ok, saved == 0);
        g_boarding_in_progress = saved;
        return;
    }
    if (ok != 0)
        room = unit_type_of(s).holds - g_units[s].cargo_count;
    u = top_unit(s);
    if (u == s)
        u = next_unit(u);
    relocate_unit(s, -2, -2);
    s = u;
    while (s >= 0) {
        next = next_unit(s);
        take = 0;
        if (g_units[s].orders == ORDERS_SENTRY)
            take = 1;
        idle = !take;
        if (take == 0 && g_units[s].x >= UNIT_OFF_MAP_X) {
            idle = 0;
            if (g_units[s].x == (uint8_t)(unit_nation(s) + UNIT_EUROPE_X)) {
                if (g_units[s].orders == ORDERS_SENTRY)
                    take = 1;
            } else
                take = 1;
        }
        if (idle != 0 && terrain_is_ocean(g_units[s].x, g_units[s].y) != 0)
            take = 1;
        size = unit_type_of(s).size;
        if (size <= room && take != 0) {
            room -= size;
            g_units[s].orders = ORDERS_SENTRY;
            relocate_unit(s, -2, -2);
        }
        s = next;
    }
    g_boarding_in_progress = saved;
}

int16_t any_ship_in_stack(int16_t u)
{
    int16_t r = 0;

    for (u = top_unit(u); u >= 0 && r == 0; u = next_unit(u))
        r |= unit_is_ship(u);
    return r;
}

void issue_stack_orders(int16_t u, int16_t orders)
{
    for (u = top_unit(u); u >= 0; u = next_unit(u))
        g_units[u].orders = orders;
}

void stack_units(int16_t u)
{
    if (u < 0)
        return;
    if (unit_is_ship(u))
        stack_ship(u);
    else
        relocate_unit(u, -2, -2);
}

int16_t unit_is_active(int16_t u)
{
    int16_t r = 0;

    if (u < 0 || g_game.unit_count <= u)
        return r;
    if (!on_map(g_units[u].x, g_units[u].y))
        return r;
    r = unit_nation(u) == (uint8_t)g_game.turn_nation && g_units[u].orders != ORDERS_SENTRY
        && g_units[u].orders != ORDERS_FORTIFIED
        && ((g_units[u].flags2 & 0x80) == 0 || g_units[u].type == UNIT_ARTILLERY)
        && move_rate(u) > g_units[u].moves_used;
    return r;
}

int16_t enemy_is_active(int16_t u)
{
    int16_t r = 0;

    if (u < 0 || g_game.unit_count <= u)
        return r;
    if (g_units[u].x >= UNIT_OFF_MAP_X)
        return r;
    r = unit_nation(u) == (uint8_t)g_game.turn_nation
        && ((g_units[u].flags2 & 0x80) == 0 || g_units[u].type == UNIT_ARTILLERY)
        && move_rate(u) > g_units[u].moves_used;
    return r;
}

int16_t unit_special_active(int16_t u)
{
    int16_t r = 0;

    if (u < 0 || g_game.unit_count <= u)
        return r;
    if (!on_map(g_units[u].x, g_units[u].y)) {
        if (g_units[u].orders != ORDERS_TRADE_ROUTE)
            return r;
        if (g_units[u].x != (uint8_t)(unit_nation(u) - 20))
            return r;
    }
    r = unit_nation(u) == (uint8_t)g_game.turn_nation && g_units[u].orders != ORDERS_SENTRY
        && g_units[u].orders != ORDERS_FORTIFIED
        && ((g_units[u].flags2 & 0x80) == 0 || g_units[u].type == UNIT_ARTILLERY)
        && move_rate(u) > g_units[u].moves_used;
    return r;
}

int16_t get_next_active_unit(int16_t unit)
{
    int16_t r;
    int16_t last;

    if ((*(int16_t *)&g_game.unit_count) > unit && unit >= 0) {
        last = unit;
    } else {
        unit = -1;
        last = g_game.unit_count - 1;
        if (g_game.unit_count == 0)
            return unit;
    }
    do {
        unit++;
        if (g_game.unit_count <= unit)
            unit = 0;
        r = unit_special_active(unit);
    } while (r == 0 && unit != last);
    if (r == 0)
        unit = -1;
    return unit;
}

int16_t find_my_close_unit(uint8_t nation, int16_t skip, int16_t x, int16_t y)
{
    int16_t best;
    int16_t bestd;
    int16_t u;
    int16_t dist;

    best = -1;
    bestd = 9999;
    for (u = 0; (*(int16_t *)&g_game.unit_count) > u; u++) {
        if (unit_nation(u) != nation)
            continue;
        if (u == skip)
            continue;
        dist = xy_dist(x - g_units[u].x, y - g_units[u].y);
        if (dist <= bestd) {
            best = u;
            bestd = dist;
        }
    }
    g_nearest_unit_dist = bestd;
    return best;
}

void end_unit_turn(int16_t u)
{
    g_units[u].moves_used = move_rate(u);
}

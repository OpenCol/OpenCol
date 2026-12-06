/* route_notice.cpp -- a unit that leaves its trade route says so, and why (route_notice.h). */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "port.h"
#include "debug_env.h"
#include "log.h"
#include "route_notice.h"
#include "i18n.h"
#include "data/data.h"
#include "gfx/gfx.h"
#include "ui/ui.h"
#include "view/view.h"
#include "units/units.h"
#include "politics/politics.h"

namespace {

enum {
    PLACE_RANGE = 8, /* the farthest a colony is "near" the unit, in squares */
    NOTICE_TICKS = 180
};

int s_shown = -1; /* opencol's switch; -1: the tests' variable decides */
int s_reason = ROUTE_STOP_UNKNOWN;

/* the unit's nation's colony on its square ("at"), else the nearest within PLACE_RANGE ("near");
 * -1 for none. Read only: find_close_colony would set the game's g_cur_colony_rec */
int16_t place_of(int16_t u, bool *at)
{
    int16_t best = -1, best_d = PLACE_RANGE + 1;
    for (int16_t c = 0; c < g_game.colony_count; c++) {
        if (g_colonies[c].nation != unit_nation(u))
            continue;
        int dx = abs(g_colonies[c].x - g_units[u].x), dy = abs(g_colonies[c].y - g_units[u].y);
        int16_t d = (int16_t)(dx > dy ? dx : dy);
        if (d < best_d)
            best = c, best_d = d;
    }
    *at = best >= 0 && best_d == 0;
    return best;
}

/* the name of the route's stop the unit was making for; "" when it is gone */
const char *next_stop(int16_t u)
{
    int16_t r = get_unit_route(u), dest = get_unit_dest(u);
    if (r < 0 || r >= g_game.trade_route_count || dest >= g_routes[r].count)
        return "";
    int16_t c = g_routes[r].stops[dest].colony;
    if (c == 999)
        return tr("route.europe");
    if (c < 0 || c >= g_game.colony_count)
        return "";
    return g_colonies[c].name;
}

} // namespace

extern "C" void route_notice_show(int on)
{
    s_shown = on != 0;
}

extern "C" int route_notice_shown(void)
{
    return s_shown >= 0 ? s_shown : debug_env_on(ENV_OPENCOL_ROUTE_NOTICE);
}

extern "C" void route_notice_begin(void)
{
    s_reason = ROUTE_STOP_UNKNOWN;
}

extern "C" void route_notice_reason(int reason)
{
    if (s_reason == ROUTE_STOP_UNKNOWN)
        s_reason = reason;
}

extern "C" void route_notice_left(int16_t u)
{
    if (!route_notice_shown() || u < 0 || u >= g_game.unit_count)
        return;
    if (unit_nation(u) >= NATION_EUROPEAN_COUNT || !nation_is_human(unit_nation(u))
        || unit_nation(u) != (uint8_t)g_game.view_nation)
        return;
    char unit[40], place[64] = "", why[96], line[200];
    snprintf(unit, sizeof unit, "%s", strings(unit_type_of(u).name));
    bool at = false;
    int16_t c = g_units[u].x < UNIT_OFF_MAP_X ? place_of(u, &at) : -1;
    if (c >= 0)
        trf(place, sizeof place, at ? "route.at" : "route.near", g_colonies[c].name);
    const char *stop = next_stop(u);
    int reason = s_reason;
    if (!*stop)
        reason = ROUTE_STOP_GONE;
    switch (reason) {
    case ROUTE_STOP_NO_WAY:
        trf(why, sizeof why, "route.no_way", stop);
        break;
    case ROUTE_STOP_BLOCKED:
        trf(why, sizeof why, "route.blocked", stop);
        break;
    case ROUTE_STOP_GONE:
        trf(why, sizeof why, "route.gone");
        break;
    default:
        trf(why, sizeof why, "route.stopped", stop);
        break;
    }
    /* the message line is g_msg_text's 79 characters and the line's width: the place goes first */
    int16_t room = (int16_t)(g_msg_w - 4);
    trf(line, sizeof line, "route.ended", unit, place, why);
    if (*place && (strlen(line) > 78 || text_width_far(line) > room))
        trf(line, sizeof line, "route.ended", unit, "", why);
    while (strlen(line) > 78 || (strlen(line) > 1 && text_width_far(line) > room))
        line[strlen(line) - 1] = 0;
    log_msg(LOG_GAME, "%s", line);
    CancelMessage(1);
    AddStringToMessage(line);
    viceroy_activate_message(1, NOTICE_TICKS);
    menu_bar_redraw(1);
}

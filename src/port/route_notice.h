/* route_notice.h -- a unit that leaves its trade route says so, and why (issue #32,
 * docs/proposals/32-trade-route-stop-notice.md). In the port's memory, outside the 1994's; plain
 * C, for the game's files.
 *
 * The original drops a route without a word: when move_to finds no way to the next stop, when
 * every square beside the unit is blocked (a brave on the road), when the stop is gone, or when a
 * human's step is refused, the unit's orders go back to none (perform_orders_move_to). The rule
 * stays as it is; with the notice on, a human's unit that left its route says so on the message
 * line: "Route ended: Wagon Train near Jamestown, no way to Plymouth".
 *
 * move_to notes which of its ways out it took (route_notice_reason), and perform_orders_move_to
 * hands the unit over when its orders went from a route to none (route_notice_left). Nothing the
 * game reads is changed but the message line's text, which the original's own messages use too.
 * opencol has the notice when Settings > Interface says so (route-notice=on, the default); the
 * tests' program does not, unless OPENCOL_ROUTE_NOTICE=1. */
#ifndef PORT_ROUTE_NOTICE_H
#define PORT_ROUTE_NOTICE_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
/* why a unit could go no farther, as move_to and perform_orders_move_to found it */
enum RouteStopReason {
    ROUTE_STOP_UNKNOWN = 0, /* (none noted) */
    ROUTE_STOP_NO_WAY,      /* no way to the stop: the path ends, or it would turn back */
    ROUTE_STOP_BLOCKED,     /* every square beside the unit is blocked, or the step was refused */
    ROUTE_STOP_GONE,        /* the unit's destination is not the stop's: the stop is gone */
};

/* opencol's switch (settings.cpp), and whether the notice is on (OPENCOL_ROUTE_NOTICE for the
 * tests) */
void route_notice_show(int on);
int route_notice_shown(void);

/* perform_orders_move_to starts: no reason yet */
void route_notice_begin(void);
/* move_to (or the refused step) notes why the unit stops; the first one noted stays */
void route_notice_reason(int reason);
/* unit u, a human's, left its trade route: the message line says so, with the reason noted */
void route_notice_left(int16_t u);
#ifdef __cplusplus
}
#endif
#endif

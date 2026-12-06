"""A unit that leaves its trade route says so, and why (issue #32; src/port/route_notice.h).

The original drops a route without a word when the unit can go no farther: its orders go back to
none in perform_orders_move_to (src/game/units/orders.cpp). The rule is the same with the notice
on; only the message line tells the human player which unit stopped and why.

Each test takes the seeded demo at turn 20, makes a nation with two colonies human, and sends a
wagon train on a route between them from a square the braves box in.
"""
from game import C, Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')


def message(g):
    """the message line's text (g_msg_text)"""
    out = bytearray()
    for b in g.dg.g_msg_text:
        if not b:
            break
        out.append(b)
    return out.decode('latin-1').strip()


def name(g, c):
    out = bytearray()
    for b in g.colony(c).name:
        if not b:
            break
        out.append(b)
    return out.decode('latin-1')


def boxed_in(g, on):
    """a human's wagon train on a route to its nation's second colony, every land square beside it
    held by a brave, sent one step: (the unit's bytes after, its orders, the message line)"""
    g.lib.route_notice_show(1 if on else 0)
    assert g.run_to(turn=20, kind=2)
    cols = {}
    for i in range(g.game_record().colony_count):
        if g.colony(i).nation < 4:
            cols.setdefault(g.colony(i).nation, []).append(i)
    n, (i, j) = next((n, c[:2]) for n, c in sorted(cols.items()) if len(c) >= 2)
    g.nation_text(n).control = C.CONTROL_HUMAN
    rec = g.game_record()
    rec.turn_nation = rec.view_nation = rec.player_nation = n
    # a land square two or more from both colonies, with no unit on it
    a, b = g.colony(i), g.colony(j)
    spot = None
    for d in range(2, 6):
        for dx, dy in ((d, 0), (-d, 0), (0, d), (0, -d), (d, d), (-d, -d), (d, -d), (-d, d)):
            x, y = a.x + dx, a.y + dy
            if max(abs(x - b.x), abs(y - b.y)) >= 2 and not g.call('terrain_is_ocean', x, y) \
                    and g.call('is_anything', x, y) < 0:
                spot = (x, y)
                break
        if spot:
            break
    assert spot, 'a free land square near the colony'
    x, y = spot
    u = g.call('create_unit', C.UNIT_WAGON_TRAIN, n, x, y)
    assert u >= 0
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            if (dx or dy) and not g.call('terrain_is_ocean', x + dx, y + dy):
                if g.call('is_anything', x + dx, y + dy) < 0:
                    assert g.call('create_unit', C.UNIT_BRAVES, 4, x + dx, y + dy) >= 0
    r = g.route(0)
    r.name[0] = ord('W')
    r.name[1] = 0
    r.sea, r.count = 0, 2
    r.stops[0].colony, r.stops[1].colony = i, j
    for s in (r.stops[0], r.stops[1]):
        for k in range(8):
            s.rest[k] = 0
    rec.trade_route_count = 1
    g.unit(u).orders = C.ORDERS_TRADE_ROUTE
    g.call('set_unit_route', u, 0)
    g.call('set_unit_dest', u, 1)
    g.unit(u).dest_x, g.unit(u).dest_y = b.x, b.y
    rec.selected_unit = u
    g.call('perform_orders_move_to', u)
    return bytes(g.unit_bytes(u)), g.unit(u).orders, message(g), name(g, j)


def test_a_boxed_in_wagon_train_says_why_it_left_its_route():
    with Game(**DEMO) as g:
        _, orders, msg, stop = boxed_in(g, on=True)
    assert orders == C.ORDERS_NONE, 'the route is dropped, as in the original'
    assert msg.startswith('Route ended: Wagon Train'), msg
    assert ('no way to ' + stop) in msg or ('way to %s blocked' % stop) in msg, msg


def test_the_notice_changes_nothing_but_the_message_line():
    with Game(**DEMO) as g:
        on = boxed_in(g, on=True)
    with Game(**DEMO) as g:
        off = boxed_in(g, on=False)
    assert on[:2] == off[:2], 'the unit is the same with the notice on and off'
    assert off[2] == '', 'off: the original\'s silence (%r)' % off[2]

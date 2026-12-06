"""The go-to route the map shows (src/port/path_preview.cpp): worked out by the game's own move_to
inside a pure draw, it changes nothing (OPENCOL_DRAW_CHECK=1 stops the run at a draw that changes
the game's state), and the squares it gives this turn are the ones the game's goto then steps
through (perform_orders_move_to, as the turn runs it): a step that needs more moves than are left
is the next turn's, unless the game's roll lets it through, which the preview marks.

The game is tests/scenarios/_DECLARE.SAV (England, 1716, the human's), loaded as human_g's
recording loads it; Return answers the popups a goto meets. Each goto runs from the game's state
kept and is given back after it; half of them from another empty square of land nearby."""
import ctypes
import json
import os
import random
import shutil

os.environ['OPENCOL_DRAW_CHECK'] = '1'          # before the port is loaded (Game)

from game import C, Game, records                   # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..', '..')


def declare_game():
    """_DECLARE.SAV loaded, at the human's turn: (game, the human's nation)"""
    rec = json.load(open(os.path.join(ROOT, 'tests', 'golden', 'human_g.json')))['start']
    load = ' '.join(rec['script'].split()[:8])
    g = Game(seed=rec['seed'], args=rec['args'], script=load + ' c c c c' + ' enter' * 400, psp=rec['psp'])
    shutil.copy(os.path.join(ROOT, 'tests', 'scenarios', '_DECLARE.SAV'), os.path.join(g.write, 'COLONY00.SAV'))
    seen = [0]

    def seventh(g):
        seen[0] += 1
        return seen[0] >= 7
    g.run_to(kind=3, until=seventh, timeout=300)
    return g, g.game_record().view_nation


def land_units(g, n):
    """nation n's land units on land, outside its colonies (not aboard a ship)"""
    return [u for u in range(g.game_record().unit_count) if (g.unit(u).flags & 0xf) == n and g.unit(u).x < 0xec
            and not C.UNIT_SHIP_FIRST <= g.unit(u).type <= C.UNIT_SHIP_LAST
            and g.call('find_colony', g.unit(u).x, g.unit(u).y) < 0
            and not g.call('terrain_is_ocean', g.unit(u).x, g.unit(u).y)]


def route(g, u, tx, ty):
    """the preview's route: ([(x, y, turn, roll, known, action)], the target's mark: 1 arrives /
    2 something happens there, yellow (meets another nation, boards, lands, a rumour) / 0 stops
    short / 3 "?", the fog hides the answer)"""
    f = g.lib.port_path_preview
    f.restype = ctypes.c_int
    f.argtypes = [ctypes.c_int16] * 3 + [ctypes.POINTER(ctypes.c_int16), ctypes.c_int, ctypes.POINTER(ctypes.c_int)]
    out = (ctypes.c_int16 * (6 * 256))()
    arrives = ctypes.c_int()
    k = f(u, tx, ty, out, 256, ctypes.byref(arrives))
    return [tuple(out[6 * i:6 * i + 6]) for i in range(k)], arrives.value


def known(g, n, x, y):
    """nation n has seen x, y: plane 3's nation bit (terrain.h's MAP3_NATION_BIT), no fog there"""
    return bool(g.call('site_get', x, y) & (0x10 << n))


def unit_rows(g):
    """the native block of the terrain rows and every unit's row (docs/memory-plan.md), as bytes"""
    size = records()['TerrainRec'].size * 29 + records()['Unit'].size * 4000
    return bytes((ctypes.c_uint8 * size).in_dll(g.lib, 'g_terrain_and_units'))


class Kept:
    """the game's state kept, and given back at the end (draw_check.h's GiveBack)"""
    def __init__(self, g):
        self.keep = g.lib['_Z15game_state_keepv']
        self.keep.restype = ctypes.c_void_p
        self.give = g.lib['_Z20game_state_give_backPv']
        self.give.argtypes = [ctypes.c_void_p]

    def __enter__(self):
        self.kept = self.keep()

    def __exit__(self, *exc):
        self.give(self.kept)


def goto_this_turn(g, u, tx, ty):
    """the squares unit u's goto to tx, ty steps through this turn, as the turn runs it"""
    un = g.unit(u)
    un.orders, un.dest_x, un.dest_y = C.ORDERS_GOTO, tx, ty
    g.game_record().selected_unit = u
    squares = []
    for _ in range(64):
        if un.orders != C.ORDERS_GOTO or un.moves_used >= g.call('move_rate', u):
            break
        before = (un.x, un.y)
        g.call('perform_orders_move_to', u)
        if (un.x, un.y) == before:
            break
        squares.append((un.x, un.y))
    return squares


def trials(g, n, count, seed, move=True):
    """count goto trials: one of nation n's land units, half the time (move) moved first to another
    empty square of land within 12, and a target on land 3 to 9 squares away that no other nation
    holds (a goto onto one ends in a popup); each yields the unit and the target with the game's
    state kept, and given back after the trial"""
    rnd = random.Random(seed)
    units = land_units(g, n)
    assert units, 'units to move'
    done = 0
    for k in range(100 * count):
        if done == count:
            break
        u = rnd.choice(units)
        x, y = g.unit(u).x, g.unit(u).y
        if move and k % 2:
            sx, sy = x + rnd.randint(-12, 12), y + rnd.randint(-12, 12)
            if g.call('on_map', sx, sy) and not g.call('terrain_is_ocean', sx, sy) and g.call('is_anything', sx, sy) < 0:
                x, y = sx, sy
        tx, ty = x + rnd.randint(-9, 9), y + rnd.randint(-9, 9)
        if not g.call('on_map', tx, ty) or g.call('terrain_is_ocean', tx, ty) or max(abs(tx - x), abs(ty - y)) < 3:
            continue
        if g.call('is_anything', tx, ty) not in (-1, n):
            continue
        with Kept(g):
            if (x, y) != (g.unit(u).x, g.unit(u).y):
                g.call('relocate_unit', u, x, y)
            g.unit(u).moves_used = 0
            yield u, tx, ty
        done += 1
    assert done == count, 'targets on land near the units'


def test_working_out_routes_leaves_the_memory_and_the_units_as_they_were():
    g, n = declare_game()
    with g:
        before, rows = bytes(g.mem), unit_rows(g)
        routes = [route(g, u, tx, ty) for u, tx, ty in trials(g, n, 60, 1, move=False)]
        assert bytes(g.mem) == before, 'the 1 MB as it was'
        assert unit_rows(g) == rows, 'the units\' native rows as they were'
        assert sum(1 for steps, arrives in routes if arrives in (1, 2) and steps) >= 20, 'routes that get there'
        assert any(len({s[2] for s in steps}) > 1 for steps, _ in routes), 'a route of more than a turn'


def test_the_routes_first_turn_is_what_the_goto_steps_through():
    g, n = declare_game()
    with g:
        compared = lucky = 0
        for u, tx, ty in trials(g, n, 60, 2):
            steps, _ = route(g, u, tx, ty)
            real = goto_this_turn(g, u, tx, ty)
            now = [(s[0], s[1]) for s in steps if s[2] == 1]
            rolled = now + [(s[0], s[1]) for s in steps[len(now):len(now) + 1] if s[3]]
            assert real in (now, rolled), (u, tx, ty, steps, real)
            compared += bool(real)
            lucky += real != now
        assert compared >= 30, compared


def test_a_target_on_water_is_not_reached():
    g, n = declare_game()
    with g:
        tried = 0
        for u in land_units(g, n):
            x, y = g.unit(u).x, g.unit(u).y
            sea = [(x + dx, y + dy) for dx in range(-6, 7) for dy in range(-6, 7)
                   if max(abs(dx), abs(dy)) >= 3 and g.call('on_map', x + dx, y + dy)
                   and g.call('terrain_is_ocean', x + dx, y + dy) and known(g, n, x + dx, y + dy)]
            if not sea:
                continue
            steps, arrives = route(g, u, *sea[0])
            assert arrives == (0 if all(s[4] for s in steps) else 3), (u, sea[0], steps)
            assert all(not g.call('terrain_is_ocean', s[0], s[1]) for s in steps), steps
            tried += 1
        assert tried, 'a land unit near the sea'


def fog(g, n, x0, y0, r):
    """the fog over the whole map for nation n but within r squares of x0, y0: its seen bit cleared
    (inside a Kept, which gives the planes back)"""
    loc = g.lib.site_loc
    loc.restype = ctypes.c_void_p
    loc.argtypes = [ctypes.c_int16, ctypes.c_int16]
    d = g.dg
    for y in range(d.g_map_size.h):
        for x in range(d.g_map_size.w):
            if max(abs(x - x0), abs(y - y0)) > r:
                cell = ctypes.c_uint8.from_address(loc(x, y))
                cell.value &= ~(0x10 << n) & 0xff


def test_the_fog_ends_the_goto_route_where_the_seen_squares_end():
    """A target the nation has not seen gets "?", on land and on water. The route drawn is the
    goto's as far as it runs on seen squares (the same as with the fog lifted), and on from there
    the player's own plan; nowhere does it step onto another nation's unit or settlement but at the
    target. _DECLARE.SAV's England has seen the whole map, so the test lays the fog itself: all but
    4 squares round the unit."""
    g, n = declare_game()
    with g:
        rnd = random.Random(4)
        d = g.dg
        kinds, tried = set(), 0
        for u in land_units(g, n)[:6]:
            x, y = g.unit(u).x, g.unit(u).y
            for _ in range(30):
                tx, ty = x + rnd.randint(-12, 12), y + rnd.randint(-12, 12)
                if not g.call('on_map', tx, ty) or max(abs(tx - x), abs(ty - y)) <= 4:
                    continue
                clear, _ = route(g, u, tx, ty)
                with Kept(g):
                    fog(g, n, x, y, 4)
                    steps, mark = route(g, u, tx, ty)
                    seen = next((i for i, st in enumerate(clear) if not known(g, n, st[0], st[1])), len(clear))
                    for st in steps[:-1]:
                        if known(g, n, st[0], st[1]):
                            assert g.call('is_anything', st[0], st[1]) in (-1, n), ((tx, ty), st, steps)
                assert mark == 3, (u, (tx, ty), mark, steps)
                assert [st[:2] for st in steps[:seen]] == [st[:2] for st in clear[:seen]], (seen, steps, clear)
                kinds.add(bool(g.call('terrain_is_ocean', tx, ty)))
                tried += 1
        assert tried >= 20 and kinds == {True, False}, (tried, kinds)


def test_no_route_steps_onto_another_nations_unit():
    """Every route drawn, the goto's or the player's plan through the fog, keeps off the seen squares
    where another nation's unit, colony or village stands (the goto cannot enter them), but the
    target, where it meets them. (Under the fog the player sees nothing in the way.)"""
    g, n = declare_game()
    with g:
        rnd = random.Random(7)
        d = g.dg
        checked = 0
        for u in land_units(g, n)[:8]:
            x, y = g.unit(u).x, g.unit(u).y
            for fogged in (False, True):
                with Kept(g):
                    if fogged:
                        fog(g, n, x, y, 6)
                    for _ in range(12):
                        tx, ty = x + rnd.randint(-10, 10), y + rnd.randint(-10, 10)
                        if not g.call('on_map', tx, ty):
                            continue
                        steps, _ = route(g, u, tx, ty)
                        for st in steps:
                            if (st[0], st[1]) != (tx, ty) and st[4]:
                                assert g.call('is_anything', st[0], st[1]) in (-1, n), (u, (tx, ty), st, steps)
                        checked += len(steps)
        assert checked >= 200, checked

def coast_sea(g, x, y, lo, hi):
    """an empty ocean square by the coast, lo to hi squares from x, y, or None"""
    for r in range(lo, hi + 1):
        for sx in range(x - r, x + r + 1):
            for sy in range(y - r, y + r + 1):
                if (max(abs(sx - x), abs(sy - y)) == r and g.call('on_map', sx, sy) and g.call('terrain_is_ocean', sx, sy)
                        and g.call('is_anything', sx, sy) < 0
                        and any(not g.call('terrain_is_ocean', sx + a, sy + b) for a in (-1, 0, 1) for b in (-1, 0, 1))):
                    return sx, sy
    return None


def test_boarding_landing_and_meeting_are_yellow():
    """Where the move ends in something happening, the target's mark is yellow (2), not a plain
    arrival nor a red cross: a land unit onto its nation's ship by the coast (it boards), a unit
    aboard onto the shore next to it (it lands), a unit next to a village onto it (it meets the
    village). The boarding or landing step is marked as an action."""
    g, n = declare_game()
    with g:
        d = g.dg
        ship = next(s for s in range(g.game_record().unit_count) if (g.unit(s).flags & 0xf) == n
                    and C.UNIT_SHIP_FIRST <= g.unit(s).type <= C.UNIT_SHIP_LAST)
        boards = lands = 0
        for u in land_units(g, n)[:6]:
            x, y = g.unit(u).x, g.unit(u).y
            sea = coast_sea(g, x, y, 2, 6)
            if not sea:
                continue
            with Kept(g):
                g.call('relocate_unit', ship, *sea)
                g.unit(u).moves_used = 0
                steps, mark = route(g, u, *sea)
                assert mark in (0, 2), (u, sea, mark, steps)       # never a plain arrival
                if mark == 2:
                    assert steps[-1][5], steps
                    boards += 1
                shore = next((sea[0] + a, sea[1] + b) for a in (-1, 0, 1) for b in (-1, 0, 1)
                             if not g.call('terrain_is_ocean', sea[0] + a, sea[1] + b)
                             and g.call('is_anything', sea[0] + a, sea[1] + b) < 0)
                g.call('relocate_unit', u, *sea)
                steps, mark = route(g, u, *shore)
                assert mark == 2 and len(steps) == 1 and steps[0][5], (u, sea, shore, mark, steps)
                lands += 1
        assert boards >= 3 and lands >= 3, (boards, lands)
        landfalls = 0
        for u in land_units(g, n)[:6]:
            x, y = g.unit(u).x, g.unit(u).y
            sea = coast_sea(g, x, y, 1, 6)
            if not sea:
                continue
            with Kept(g):
                g.call('relocate_unit', ship, *sea)
                g.call('relocate_unit', u, *sea)
                g.unit(ship).moves_used = 0
                for a in (-1, 0, 1):
                    for b in (-1, 0, 1):
                        sx, sy = sea[0] + a, sea[1] + b
                        if (a or b) and not g.call('terrain_is_ocean', sx, sy) and g.lib.action_cursor_classify(ship, sx, sy) == 3:
                            steps, mark = route(g, ship, sx, sy)   # a landfall: its passengers ashore
                            assert mark == 2 and steps == [], (sea, (sx, sy), mark, steps)
                            landfalls += 1
        assert landfalls >= 1, 'a ship with a passenger beside the shore'
        met = 0
        for u in land_units(g, n):
            x, y = g.unit(u).x, g.unit(u).y
            village = next(((x + a, y + b) for a in (-1, 0, 1) for b in (-1, 0, 1)
                            if (a or b) and g.call('is_village', x + a, y + b) >= 0), None)
            if village:
                steps, mark = route(g, u, *village)
                assert mark == 2 and steps == [], (u, village, mark, steps)
                met += 1
        assert met >= 1, 'a unit next to a village'

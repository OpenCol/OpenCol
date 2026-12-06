"""The village notes (src/port/village_notes.h): what a human nation is told at a village, kept.

A scout of the human nation speaks with the chief, as tribe_village runs it for a move into the
village; the note must hold what the chief said (the skill tribe_live picks, and the three goods
the village wants most), and the three goods the village sells (what a trade would offer), survive
a save and a load, and be gone after a 1994 .SAV loads.
"""
import ctypes
import os
import struct
import sys

from game import C, ROOT, Game

sys.path.insert(0, os.path.join(ROOT, 'tools'))
import ocf  # noqa: E402

DEMO = dict(seed=0x0101, args='-D -D -C:N')     # the debug demo: four computer players
ARAWAKS = 6                                     # their chief may kill a visitor whatever the alarm
KEYS = ' '.join(['enter'] * 12)                 # every popup of a visit: its first answer


def notes(g):
    """the notes, as the saved record has them: [(nation, x, y, tribe, year, season, skill, wants, how,
    sells)]"""
    L = g.lib
    L.village_notes_size.restype = ctypes.c_uint32
    n = L.village_notes_size()
    if not n:
        return []
    buf = (ctypes.c_uint8 * n)()
    L.village_notes_put(buf)
    raw = bytes(buf)
    version, rows, size = struct.unpack_from('<HHH', raw)
    assert version == 1 and size == 17 and len(raw) == 6 + rows * size
    out = []
    for r in range(rows):
        q = raw[6 + r * size:6 + (r + 1) * size]
        nation, x, y, tribe, year, season, skill = struct.unpack_from('<BBBBhBb', q)
        out.append((nation, x, y, tribe, year, season, skill, tuple(struct.unpack_from('<3b', q, 8)), q[11],
                    tuple(struct.unpack_from('<3b', q, 12))))
        assert struct.unpack_from('<h', q, 15)[0] <= year, 'first told no later than last told'
    return out


def visit(g, job):
    """nation 0, made human, sends a unit (a scout for JOB_SCOUT, else a colonist of that spec) into a
    village it has not met trouble in: the village's number and the unit's"""
    d = g.dg
    g.nation_text(0).control = C.CONTROL_HUMAN
    u = next(i for i in range(g.game_record().unit_count)
             if (g.unit(i).flags & 0xf) == 0 and g.unit(i).x < 0xec
             and not C.UNIT_SHIP_FIRST <= g.unit(i).type <= C.UNIT_SHIP_LAST)
    for v in range(g.game_record().settlement_count):
        s = d.g_settlements[v]
        if s.owner == ARAWAKS or s.flags & (C.SETTLEMENT_CHIEF_SPOKE | C.SETTLEMENT_TAUGHT):
            continue
        if g.call('pissed', s.owner - 4, 0) >= 25:
            continue
        if job != C.JOB_SCOUT and not g.call('get_treaty', 0, s.owner) & 0x40:
            continue                            # a colonist may live among a tribe it has met
        spot = next(((s.x + dx, s.y + dy) for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1))
                     if not g.call('terrain_is_ocean', s.x + dx, s.y + dy)
                     and g.call('find_colony', s.x + dx, s.y + dy) < 0
                     and g.call('find_village', s.x + dx, s.y + dy) < 0), None)
        if spot:
            break
    unit = g.unit(u)
    unit.type = C.UNIT_SCOUTS if job == C.JOB_SCOUT else C.UNIT_COLONISTS
    unit.spec, unit.orders = job, 0
    g.call('relocate_unit', u, spot[0], spot[1])
    g.keys(KEYS)
    g.call('tribe_village', u, s.x, s.y)
    return v, u


def test_the_chief_tells_a_scout_and_the_note_keeps_it():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert notes(g) == [], 'a game starts with no notes'
        v, u = visit(g, C.JOB_SCOUT)
        s = g.dg.g_settlements[v]
        [(nation, x, y, tribe, year, _, skill, wants, how, offered)] = notes(g)
        assert (nation, x, y, tribe, how) == (0, s.x, s.y, s.owner, 1), 'the chief spoke to nation 0 here'
        assert year == g.game_record().year
        # what the chief said, worked out again by the game's own code
        g.call('set_village', v)
        assert skill == g.call('tribe_live', u, 0, s.owner, 1), 'the skill tribe_live picks'
        g.call('tribe_trade', u, v, -1, s.owner)
        buy = list(g.dg.g_native_buy)
        for k in (s.sold, s.bought):
            if k >= 0:
                buy[k] = 0
        assert len(set(wants)) == 3 and all(0 <= w < 16 for w in wants)
        assert sorted(buy[w] for w in wants) == sorted(buy, reverse=True)[:3][::-1], \
            'the three goods the village pays most for'
        # what it sells: the dearest three of indian_supply_and_demand's prices, food at none, less
        # what choose_goods passes over (BUYWHICH)
        g.call('set_village', v)
        g.call('indian_supply_and_demand')
        sell = list(g.dg.g_native_sell)
        sell[C.GOODS_FOOD] = 0
        skip = {C.GOODS_MUSKETS, C.GOODS_FOOD, C.GOODS_TOOLS, C.GOODS_TRADE_GOODS}
        assert len(set(offered)) == 3 and not set(offered) & skip, offered
        assert sorted(sell[o] for o in offered) == sorted(sell[k] for k in range(16) if k not in skip)[-3:], \
            'the three goods the village sells dearest'


def test_a_colonist_hears_the_skill():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        v, u = visit(g, C.JOB_COLONIST_ALT)        # a free colonist's own spec
        [(nation, _, _, _, _, _, skill, wants, how, _)] = notes(g)
        assert (nation, how, wants) == (0, 2, (-1, -1, -1)), 'a colonist hears the skill, not the wants'
        if g.dg.g_settlements[v].flags & C.SETTLEMENT_TAUGHT:
            assert g.unit(u).spec == skill, 'the skill it then teaches'


def test_notes_are_saved_and_loaded_and_no_reader_needs_them():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        visit(g, C.JOB_SCOUT)
        kept = notes(g)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
        _, _, chunks = ocf.read(svx, b'OCSV')
        [vnot] = [c for c in chunks if c.id == b'VNOT']
        assert not vnot.flags & ocf.REQUIRED, 'a game without the notes plays the same'
        sav = ocf.to_sav(svx)
        assert b'OPENCOL\0' not in sav, 'the projection (the gate\'s .SAV) holds no notes'
        g.lib.village_notes_clear()
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert notes(g) == kept, 'the notes come back with the game'
        open(os.path.join(g.write, 'COLONY08.SAV'), 'wb').write(sav)
        assert g.call('load_game_file', 'COLONY08.SAV') == 0
        assert notes(g) == [], 'a 1994 .SAV has none'


def adviser(g, keys):
    """the Village Adviser (village_advisor.cpp) for nation 0, answered with keys: its village"""
    L = g.lib
    L.village_advisor.restype = ctypes.c_int16
    L.village_advisor.argtypes = [ctypes.c_int16]
    g.keys(keys)
    return L.village_advisor(0)


def test_the_adviser_lists_known_villages_and_returns_the_one_chosen():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        d = g.dg
        known = [v for v in range(g.game_record().settlement_count)
                 if g.call('site_get', d.g_settlements[v].x, d.g_settlements[v].y) & 0x10]
        assert known, 'nation 0 knows a village by turn 10'
        assert adviser(g, 'esc') == -1, 'Esc: none'
        first = adviser(g, 'enter')
        assert first in known, 'Return: the first row, a known village'
        mine = [(c.x, c.y) for c in (d.g_colonies[i] for i in range(g.game_record().colony_count)) if c.nation == 0]
        if mine:                                # sorted by the nearest colony: no known village nearer
            def dist(v):
                s = d.g_settlements[v]
                return min(max(abs(x - s.x), abs(y - s.y)) for x, y in mine)
            assert dist(first) == min(dist(v) for v in known)
        if len(known) > 1:
            assert adviser(g, 'down enter') in known
            assert adviser(g, 'click@60,45') in known, 'a click on the second row'


def test_a_village_refuses_what_it_last_traded_and_a_failed_haggle():
    """village_refuses reads the village's own record, as refuse_cargo and choose_goods do: the good
    it last bought (sold), last sold (bought) or refused in a haggle; -1: it sells nothing (-2)"""
    with Game(**DEMO) as g:
        assert g.run_to(kind=2)
        L = g.lib
        L.village_refuses.restype = ctypes.c_int
        L.village_refuses.argtypes = [ctypes.c_int16, ctypes.c_int16]
        s = g.settlement(0)
        s.sold, s.bought, s.refused = -1, -1, -1
        assert not any(L.village_refuses(0, k) for k in range(16)) and not L.village_refuses(0, -1)
        s.sold, s.bought, s.refused = C.GOODS_CLOTH, C.GOODS_FURS, C.GOODS_RUM
        assert [k for k in range(16) if L.village_refuses(0, k)] == sorted([C.GOODS_CLOTH, C.GOODS_FURS, C.GOODS_RUM])
        assert not L.village_refuses(0, -1), 'it still sells'
        s.refused = -2
        assert L.village_refuses(0, -1), 'a failed purchase haggle: it sells nothing'

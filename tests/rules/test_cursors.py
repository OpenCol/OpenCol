"""The action cursors (docs/proposals/cursors.md): a move dragged on the map, the button held over
a square next to the unit, and the pointer on the screen read back from video memory.

The original shows "TO" there. With the action cursors on, a scout over a village shows the
talk cursor, and so does a soldier over a unit of a nation at peace with the player (the game
first asks whether to break the treaty); a soldier over a unit of a nation at war shows the attack
cursor; a ship with a passenger who can still move, dragged onto land, the landfall cursor (the
game asks "make landfall?") (src/port/cursors/*.png); off, the pointer is the original's. The lockstep corpus run with OPENCOL_CURSOR_SELFTEST proves the
classifier against every move the recorded games make; these tests prove what the player sees.
"""
import ctypes
import os
import struct
import zlib

from game import C, Game

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
NEW_GAME = open(os.path.join(ROOT, 'tests', 'scenarios', 'human_newgame.keys')).read()
TALK, ATTACK, LANDFALL = 1, 2, 3
# the map screen's colours 0-15, which action_cursor.cpp maps a picture's colours to
BASE = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 72, 0), (170, 85, 0),
        (170, 170, 170), (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 0, 0),
        (255, 113, 0), (255, 255, 85), (255, 255, 255)]


def png_indices(name):
    """src/port/cursors/NAME as action_cursor.cpp draws it: 256 palette indices, FFh transparent.
    PNGs of 8 bits a sample or fewer, palette or RGB(A), as the cursors are saved"""
    data = open(os.path.join(ROOT, 'src', 'port', 'cursors', name), 'rb').read()
    at, idat, pal, trns = 8, b'', [], b''
    while at < len(data):
        n, kind = struct.unpack('>I4s', data[at:at + 8])
        body = data[at + 8:at + 8 + n]
        if kind == b'IHDR':
            w, h, depth, ctype = struct.unpack('>IIBB', body[:10])
        elif kind == b'PLTE':
            pal = [tuple(body[i:i + 3]) for i in range(0, n, 3)]
        elif kind == b'tRNS':
            trns = body
        elif kind == b'IDAT':
            idat += body
        at += 12 + n
    assert (w, h) == (16, 16), name
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    bpp, stride = max(1, ch * depth // 8), (16 * ch * depth + 7) // 8
    raw, prev, pixels = zlib.decompress(idat), bytearray(stride), []
    for y in range(16):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b, c = prev[i], prev[i - bpp] if i >= bpp else 0
            p = a + b - c
            pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
            line[i] = (line[i] + [0, a, b, (a + b) // 2, a if pa <= pb and pa <= pc else b if pb <= pc else c][f]) & 255
        for x in range(16):
            if depth < 8:
                per = 8 // depth
                v = line[x // per] >> ((per - 1 - x % per) * depth) & ((1 << depth) - 1)
                s = [v]
            else:
                s = list(line[x * ch:(x + 1) * ch])
            if ctype == 3:
                rgb, alpha = pal[s[0]], trns[s[0]] if s[0] < len(trns) else 255
            elif ctype in (0, 4):
                rgb, alpha = (s[0],) * 3, s[1] if ctype == 4 else 255
            else:
                rgb, alpha = tuple(s[:3]), s[3] if ctype == 6 else 255
            pixels.append(0xff if alpha < 128 else
                          min(range(16), key=lambda i: sum((rgb[k] - BASE[i][k]) ** 2 for k in range(3))))
        prev = line
    return pixels


def drag(kind, cursors, peace=False):
    """a new game as the human, a unit created next to a target -- 'talk': a scout west of a
    village; 'attack': a soldier west of a French soldier; 'landfall': a caravel on the sea west
    of free land, a colonist aboard -- and the button held over the target;
    returns (game, unit, target, pointer) with the game paused while the button is still down"""
    if cursors:
        os.environ['OPENCOL_ACTION_CURSORS'] = '1'
    else:
        os.environ.pop('OPENCOL_ACTION_CURSORS', None)
    g = Game(seed=0x0101, script=NEW_GAME)
    d = g.dg
    assert g.run_to(kind=2, until=lambda g: g.game_record().game_in_progress and g.nation == g.game_record().player_nation)
    me = g.game_record().player_nation

    def free_land(x, y):
        return (not g.call('terrain_is_ocean', x, y) and g.call('is_anything', x, y) < 0
                and not g.call('lost_city_at', x, y))

    target = None
    for y in range(8, d.g_map_size.h - 8):
        for x in range(9, d.g_map_size.w - 9):
            if kind == 'landfall':
                hit = (free_land(x, y) and g.call('terrain_is_ocean', x - 1, y)
                       and g.call('is_anything', x - 1, y) < 0 and g.call('continent_at', x - 1, y) == 1)
            else:
                hit = (g.call('is_village', x, y) >= 0 if kind == 'talk' else free_land(x, y)) and free_land(x - 1, y)
            if hit:
                target = (x, y)
                break
        if target:
            break
    assert target, 'the map has a %s target with free land west of it' % kind
    tx, ty = target
    for i in range(g.game_record().unit_count):        # nobody else of ours can move this turn
        if g.unit(i).flags & 0x0f == me:
            g.unit(i).moves_used = 255
    g.game_record().reveal_all = 1
    if kind == 'attack':
        g.call('create_unit', C.UNIT_SOLDIERS, C.NATION_FRANCE, tx, ty)
        treaty = g.call('get_treaty', me, C.NATION_FRANCE)
        g.call('set_treaty', me, C.NATION_FRANCE,
               treaty | C.TREATY_PEACE if peace else treaty & ~C.TREATY_PEACE)
    if kind == 'landfall':
        u = g.call('create_unit', C.UNIT_CARAVEL, me, tx - 1, ty)
        aboard = g.call('create_unit', C.UNIT_COLONISTS, me, tx - 1, ty)
        g.unit(aboard).orders = C.ORDERS_SENTRY  # a passenger, as boarding leaves it
    else:
        u = g.call('create_unit', C.UNIT_SCOUTS if kind == 'talk' else C.UNIT_SOLDIERS, me, tx - 1, ty)
    d.g_view_x0, d.g_view_y0 = tx - 8, ty - 6   # the view the game centres the unit in
    px = (tx - d.g_view_x0 + d.g_map_scr_x) * 16 + 8
    py = (ty - d.g_view_y0 + d.g_map_scr_y) * 16 + 16
    # the first turn's message, then the mouse over the target, pressed, and held well past
    # map_mouse's 20 ticks
    script = 'enter move@%d,%d,200 mouse@%d,%d,1,20 mouse@%d,%d,1,3000 mouse@%d,%d,1,3000' % ((px, py) * 4)
    import oracle
    keys = oracle.parse_script(script)
    g.lib.port_keys((ctypes.c_uint16 * (2 * len(keys)))(*[v for pk in keys for v in pk]), len(keys))
    g.lib.port_screens(1)
    for _ in range(5):                           # paused before the last step: still held
        assert g.run_to(kind=3)
    assert g.game_record().selected_unit == u, 'the new unit is the one selected'
    assert (d.g_mouse_x, d.g_mouse_y) == (px, py)
    assert d.g_map_drag == 1, 'the game shows its "TO" pointer: a move is being dragged'
    return g, u, target, (px, py)


def classify(g, u, x, y):
    """action_cursor_classify, called as Game.call calls the game's functions: the port told first
    that the test wrote the 1 MB, and the moved tables' projections written after"""
    g.lib.port_memory_changed()
    r = g.lib.action_cursor_classify(u, x, y)
    g.lib.port_memory_sync()
    return r


def pointer_matches(g, at, shape):
    """the 16 x 16 shape's opaque pixels on the screen (A000) at `at`, the hotspot being 0,0"""
    x0, y0 = at
    for r in range(16):
        for c in range(16):
            want = shape[r * 16 + c]
            if want != 0xff and g.mem[0xa0000 + (y0 + r) * 320 + x0 + c] != want:
                return False
    return True


def test_a_scout_dragged_over_a_village_shows_talk():
    g, u, (tx, ty), at = drag('talk', True)
    with g:
        assert pointer_matches(g, at, png_indices('cursor_talk.png')), 'the talk cursor is on the screen'
        assert classify(g, u, tx, ty) == TALK
        for other in (C.UNIT_COLONISTS, C.UNIT_SOLDIERS, C.UNIT_MISSIONARIES):
            g.unit(u).type = other               # a village's menu for them: no cursor
            assert classify(g, u, tx, ty) == 0, other
        g.unit(u).type = C.UNIT_SCOUTS


def test_a_soldier_dragged_over_a_foreign_unit_shows_attack():
    g, u, (tx, ty), at = drag('attack', True)
    with g:
        assert pointer_matches(g, at, png_indices('cursor_atk.png')), 'the attack cursor is on the screen'
        assert classify(g, u, tx, ty) == ATTACK
        g.unit(u).type = C.UNIT_COLONISTS        # no attack: "CANNOTATTACK", no cursor
        assert classify(g, u, tx, ty) == 0
        g.unit(u).type = C.UNIT_SCOUTS           # a scout fights a unit in the open
        assert classify(g, u, tx, ty) == ATTACK
        g.unit(u).type = C.UNIT_SOLDIERS


def test_a_soldier_dragged_over_an_allys_unit_shows_talk():
    """at peace with France the game first asks whether to break the treaty: words first"""
    g, u, (tx, ty), at = drag('attack', True, peace=True)
    with g:
        assert pointer_matches(g, at, png_indices('cursor_talk.png')), 'the talk cursor is on the screen'
        assert classify(g, u, tx, ty) == TALK


def test_natives_in_the_open_ask_first_until_attacked():
    """a brave in the open: "attack the natives?" is asked (talk), unless that tribe was attacked
    before (its treaty's bit 4) or is furious"""
    g, u, (tx, ty), at = drag('attack', True)
    with g:
        me = g.game_record().player_nation
        bx, by = tx - 1, ty - 1
        if not (not g.call('terrain_is_ocean', bx, by) and g.call('is_anything', bx, by) < 0):
            bx, by = tx - 1, ty + 1
        assert not g.call('terrain_is_ocean', bx, by) and g.call('is_anything', bx, by) < 0
        g.call('create_unit', C.UNIT_BRAVES, C.NATION_SIOUX, bx, by)
        tribe = C.NATION_SIOUX - C.NATION_INCAS
        g.tribe(tribe).anger[me] = 0             # the tribes' rows: a moved table (game.py)
        g.call('set_treaty', me, C.NATION_SIOUX, g.call('get_treaty', me, C.NATION_SIOUX) & ~4)
        assert classify(g, u, bx, by) == TALK
        g.call('set_treaty', me, C.NATION_SIOUX, g.call('get_treaty', me, C.NATION_SIOUX) | 4)
        assert classify(g, u, bx, by) == ATTACK
        g.call('set_treaty', me, C.NATION_SIOUX, g.call('get_treaty', me, C.NATION_SIOUX) & ~4)
        g.tribe(tribe).anger[me] = 75
        assert classify(g, u, bx, by) == ATTACK


def test_a_loaded_ship_dragged_onto_land_shows_landfall():
    """the game asks "make landfall?" (move_is_legal refuses with MOVE_REASON_LANDFALL) exactly when
    the cursor says landfall: a passenger who can still move, else no question and no cursor"""
    g, u, (tx, ty), at = drag('landfall', True)
    with g:
        d = g.dg
        assert pointer_matches(g, at, png_indices('cursor_landfall.png')), 'the landfall cursor is on the screen'
        aboard = [i for i in range(g.game_record().unit_count) if i != u and g.unit(i).x == tx - 1
                  and g.unit(i).y == ty]

        def game_asks():
            """move_is_legal's own answer (it restacks the units, which the next case sets again)"""
            legal = g.call('move_is_legal', u, tx, ty)
            return not legal and d.g_move_reason in (C.MOVE_REASON_LANDFALL, C.MOVE_REASON_LANDFALL_RIVER)

        assert classify(g, u, tx, ty) == LANDFALL and game_asks()
        for i in aboard:                            # the passenger has no moves left: no question
            g.unit(i).moves_used = 255
            g.unit(i).orders = C.ORDERS_SENTRY
        assert classify(g, u, tx, ty) == 0 and not game_asks()
        for i in aboard:                            # moves again: the question again
            g.unit(i).moves_used = 0
            g.unit(i).orders = C.ORDERS_SENTRY
        assert classify(g, u, tx, ty) == LANDFALL and game_asks()


def test_an_empty_ship_onto_land_shows_nothing():
    g, u, (tx, ty), at = drag('landfall', True)
    with g:
        d = g.dg
        for i in range(g.game_record().unit_count):        # the colonist ashore elsewhere: the ship empty
            if i != u and g.unit(i).x == tx - 1 and g.unit(i).y == ty:
                g.call('delete_unit', i)
                break
        assert classify(g, u, tx, ty) == 0
        legal = g.call('move_is_legal', u, tx, ty)
        assert not legal and d.g_move_reason not in (C.MOVE_REASON_LANDFALL, C.MOVE_REASON_LANDFALL_RIVER)


def test_with_the_cursors_off_the_pointer_is_the_originals():
    g, u, target, at = drag('talk', False)
    with g:
        ds = g._ds.value * 16
        to = list(g.mem[ds + 0x6d4:ds + 0x6d4 + 256])  # the game's own shape: "TO"
        assert pointer_matches(g, at, to), 'the original\'s "TO" is on the screen'
        assert not pointer_matches(g, at, png_indices('cursor_talk.png'))

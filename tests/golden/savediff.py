#!/usr/bin/env python3
"""Two saved games, compared by record and field.

    build/venv/bin/python tests/golden/savediff.py MINE.SAV THEIRS.SAV [--limit N]

A .SAV is save_game's stream (src/game/start/game.cpp, write_save): a header, the game record,
the record tables (colonies, units, nations, settlements, tribes), the globals the computer
players keep, the cursor, the four map planes, the blocks, the regions, the seeds and the trade
routes. STREAM below lists them in that order; a record's fields, and a global's type, are
clang's layout of records.h and dgroup.h (tests/rules/layout.py, as the rules tests read them),
so a difference is named as the code names it: "unit 17 .moves_used: 3, the original 2". The
names of the game's enumerations (goods, unit types, nations, ...) come from tools/constants.py.

Without clang (layout.py needs it once, then caches), a difference is named by its record and
byte instead.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tests', 'rules'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import layout                           # noqa: E402
import constants                        # noqa: E402

HEADER = 16                             # the magic (10 bytes), the version, the map's size
GAME_COUNTS = {'colonies': 30, 'units': 28, 'settlements': 26}     # the game record's counts (offsets)
# the stream after the header, in write_save's order: (what a difference is called, its type,
# rows): a record's name and a count (a number, or the game record's count of that name), or a
# global of the data segment (its type is the global's), or a part of the stream with no global
# (its own type)
STREAM = [('game', 'GameState', None), ('nation text', 'NationText', 4), ('view', 'MapView', 4),
          ('colony', 'Colony', 'colonies'), ('unit', 'Unit', 'units'), ('nation', 'Nation', 4),
          ('settlement', 'Settlement', 'settlements'), ('tribe', 'Tribe', 8)]
GLOBALS = ['g_leader_traits', 'g_nation_unit_count', 'g_nation_colony_count', 'g_nation_free_colonists',
           'g_pop_by_nation', 'g_nation_population', 'g_nation_land_strength', 'g_nation_cargo_capacity',
           'g_nation_ship_count', 'g_military_power', 'g_nation_armed_ships', 'g_ai_military_target',
           'g_nation_strength', 'g_unit_tally', 'g_region_settlements', 'g_region_flags',
           'g_region_unit_count', 'g_region_colony_count', 'g_nation_region_strength', 'g_region_population',
           'g_nation_region', 'g_region_attack', 'g_avg_colony_size', 'g_show_icon_counts', 'g_tribe_strength',
           'g_tribe_pop', 'g_tribe_settlement_count', 'g_tribe_region', 'g_cursor_x', 'g_cursor_y', 'g_zoom',
           'g_map_center_x', 'g_map_center_y']
# after the planes: the blocks (sea, then land), the regions, the seeds, the routes
TAIL = ['g_coarse_grid_sea', 'g_coarse_grid_land', 'g_region_farmland', 'g_region_size',
        ('seed p', 'int32_t'), 'g_seed_base', 'g_scenery_seed', ('route', 'RouteRec', 12)]
TAIL_SIZES = {'g_coarse_grid_sea': 270, 'g_coarse_grid_land': 270, 'g_region_farmland': 32,
              'g_region_size': 32, 'seed p': 4, 'g_seed_base': 4, 'g_scenery_seed': 2}
# the index of an array that is an enumeration's: (record, field) -> family (tools/constants.py)
INDEXES = {k: v[0] for k, v in constants.ARRAYS.items()}
INDEXES.update({('Nation', f): 'GOODS' for f in ('price', 'drift', 'trade_gold', 'trade_tons', 'sold')})
INDEXES.update({('GameState', 'base_sales'): 'GOODS', ('GameState', 'father_owner'): 'FATHER'})
# how a table's row is called by its index: (record) -> family
ROWS = {'Nation': 'NATION', 'NationText': 'NATION', 'MapView': 'NATION'}
# the field that says which row it is, shown after its index: a colony's name, a unit's type
LABELS = {'Colony': 'name', 'Unit': 'type', 'RouteRec': 'name'}
_RECORDS, _NAMES = None, None


def records():
    """clang's layouts (layout.py), or {} without clang"""
    global _RECORDS
    if _RECORDS is None:
        try:
            _RECORDS = layout.records()
        except (OSError, SystemExit):
            _RECORDS = {}
    return _RECORDS


def enum_names():
    global _NAMES
    if _NAMES is None:
        _NAMES = constants.names()
    return _NAMES


def size_of(t):
    base, dims = layout.array_dims(t)
    n = 1
    for d in dims:
        n *= d
    if base in layout.SCALARS:
        return n * layout.SCALARS[base][1]
    return n * records()[base].size


def leaves(t, record=None, field=None):
    """[(path, offset, size, struct format, or 's' for text)]: the values a type holds, in
    order, each once (a union's first member names its bytes)"""
    base, dims = layout.array_dims(t)
    if dims:
        if base == 'char' and len(dims) == 1:
            return [('', 0, dims[0], 's')]
        inner = '%s%s' % (base, ''.join('[%d]' % d for d in dims[1:]))
        step = size_of(inner)
        fam = INDEXES.get((record, field))
        out = []
        for i in range(dims[0]):
            name = enum_names().get(fam, {}).get(i) if fam else None
            for p, o, s, f in leaves(inner, record, field):
                out.append(('[%s]%s' % (name or i, p), i * step + o, s, f))
        return out
    if base in layout.SCALARS:
        return [('', 0, layout.SCALARS[base][1], layout.SCALARS[base][0])]
    out, covered = [], set()

    def walk(fields, prefix):
        for name, fld in fields.items():
            if fld.children:            # a named struct or union inside the record
                walk(fld.children, prefix + '.' + name)
                continue
            for p, o, s, f in leaves(fld.type, base, name):
                at = fld.offset + o
                if any(b in covered for b in range(at, at + s)):
                    continue
                covered.update(range(at, at + s))
                out.append(('%s.%s%s' % (prefix, name, p), at, s, f))
    walk(records()[base].fields, '')
    return sorted(out, key=lambda x: x[1])


SIZES = {'GameState': 142, 'NationText': 52, 'MapView': 6, 'Colony': 202, 'Unit': 28, 'Nation': 316,
         'Settlement': 18, 'Tribe': 78, 'RouteRec': 74}


def segments(data):
    """([(name, type or None, rows or None, start, a row's size)], (w, h)): a .SAV's stream after
    its header; rows None is one value (a record or a global), a type None is bytes (no clang)"""
    w, h = struct.unpack_from('<hh', data, 12)
    game = data[HEADER:HEADER + 142]
    dg = records().get('Dgroup')
    out, pos = [], HEADER

    def add(name, t, rows, step):
        nonlocal pos
        out.append((name, t, rows, pos, step))
        pos += step * (1 if rows is None else rows)
    for name, t, rows in STREAM:
        if isinstance(rows, str):
            rows = max(0, struct.unpack_from('<h', game, GAME_COUNTS[rows])[0])
        add(name, t if dg else None, rows, SIZES[t])
    if dg:
        for g in GLOBALS:
            add(g, dg.fields[g].type, None, size_of(dg.fields[g].type))
    else:                               # the globals' types are clang's: without it, one run of bytes
        add('the computer players\' globals and the cursor', None, None, 715)
    for p in range(4):
        add('map plane %d' % p, 'plane', None, w * h)
    for g in TAIL:
        if isinstance(g, str):
            add(g, dg.fields[g].type if dg else None, None, TAIL_SIZES[g])
        elif len(g) == 3:
            add(g[0], g[1] if dg else None, g[2], SIZES[g[1]])
        else:
            add(g[0], g[1] if dg else None, None, TAIL_SIZES[g[0]])
    return out, (w, h)


def value_text(v, f, record, field):
    if f == 's':
        return repr(v.split(b'\0')[0].decode('latin-1'))
    fam = constants.FIELDS.get((record, field))
    if fam and v in enum_names().get(fam, {}):
        return enum_names()[fam][v]
    return str(v)


def diff(mine, theirs, limit=20):
    """the differences between two saved games, as lines: the port's (mine) against the
    original's (theirs), at most `limit` of them, then how many more"""
    if mine[:HEADER] != theirs[:HEADER]:
        return ['the headers differ (magic, version or map size): %s, the original %s' % (
            mine[:HEADER].hex(), theirs[:HEADER].hex())]
    a, (w, h) = segments(mine)
    b, _ = segments(theirs)
    lines, more = [], 0

    def say(text):
        nonlocal more
        if len(lines) < limit:
            lines.append(text)
        else:
            more += 1
    for (name, t, rows, pa, step), (_, _, rows_b, pb, _) in zip(a, b):
        if rows is not None and rows != rows_b:
            lo, hi = min(rows, rows_b), max(rows, rows_b) - 1
            say('%s %s: only in the %s' % (name, lo if lo == hi else '%d-%d' % (lo, hi),
                                           'port\'s' if rows > rows_b else 'original\'s'))
        count = 1 if rows is None else min(rows, rows_b)
        x, y = mine[pa:pa + step * count], theirs[pb:pb + step * count]
        if x == y:
            continue
        if t == 'plane':
            for i in range(min(len(x), len(y))):
                if x[i] != y[i]:
                    say('%s at (%d, %d): %02x, the original %02x' % (name, i % w, i // w, x[i], y[i]))
            continue
        record = layout.array_dims(t)[0] if t else None
        fam = ROWS.get(record)
        for r in range(count):
            xr, yr = x[r * step:(r + 1) * step], y[r * step:(r + 1) * step]
            if xr == yr:
                continue
            who = name if rows is None else '%s %s' % (name, enum_names().get(fam, {}).get(r, r) if fam else r)
            if record in LABELS and t:
                lab = records()[record].fields[LABELS[record]]
                (p, o, s, f), = leaves(lab.type, record, lab.name)
                v = yr[lab.offset:lab.offset + s]
                who += ' (%s)' % value_text(v if f == 's' else struct.unpack('<' + f, v)[0], f, record, lab.name)
            if t is None:
                for i in range(min(len(xr), len(yr))):
                    if xr[i] != yr[i]:
                        say('%s +0x%x: %02x, the original %02x' % (who, i, xr[i], yr[i]))
                continue
            for p, o, s, f in leaves(t):
                u, v = xr[o:o + s], yr[o:o + s]
                if u == v:
                    continue
                if f != 's':
                    u, v = struct.unpack('<' + f, u)[0], struct.unpack('<' + f, v)[0]
                field = p.split('[')[0].split('.')[-1]
                say('%s%s: %s, the original %s' % (who, ' ' + p if p.startswith('.') else p,
                                                   value_text(u, f, record, field), value_text(v, f, record, field)))
    if len(mine) != len(theirs):
        say('%d bytes, the original %d' % (len(mine), len(theirs)))
    if more:
        lines.append('... and %d more' % more)
    return lines


def main(argv):
    import argparse
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('mine')
    p.add_argument('theirs')
    p.add_argument('--limit', type=int, default=20)
    a = p.parse_args(argv)
    lines = diff(open(a.mine, 'rb').read(), open(a.theirs, 'rb').read(), a.limit)
    print('\n'.join(lines) if lines else 'identical')
    return 1 if lines else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

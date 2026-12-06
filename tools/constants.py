#!/usr/bin/env python3
"""The game's named constants where the code still has numbers.

    python3 tools/constants.py [--check] [-v] [FILE...]      every src/game file by default

src/include/game/*.h names the values of the game's enumerations: unit types, goods, jobs,
buildings, nations, terrain, founding fathers, orders, sounds, woodcuts, who controls a nation,
the difficulty, a tribe's level, the Crown's four kinds of force, the village actions, the AI's
missions and plans, the Europe and colony screens' areas and modes, the advisor portraits, the
view mode, job_change_legal's refusals, the exit and map-file errors, the opening menu, the menu
bar's commands, the music's moods, map resources, rumours, tribes, move refusals, raids and treaty
bits and the Colonopedia's kinds. A variable named for nothing gets its family in LOCALS. A number is replaced
by its name only where what receives it says which enumeration it belongs to. The receivers:

  - a record's field (a unit's `type`, `orders` and `spec`, a colony's `jobs[]`), a global
    (g_cur_nation, g_new_building, ...) or an array's element (g_job_of_building[b]);
  - a function's result (get_job, terrain_at) and a parameter, by its callee's declaration in
    its subsystem's header (`goods`, `job`, `nation`, ...) or by PARAMS;
  - a variable whose uses say its enumeration and agree: assigned from a receiver, compared
    with one, passed for a parameter, used to index an array of the enumeration. A variable
    whose own name is an enumeration's (`goods`, `job`) must not be used as another.

and the places a number takes the family of its receiver: compared with it (== !=), assigned
to it, a `case` of a switch on it, an argument for the parameter, an index of the array.

Not an ordering (< >), nor where a for-loop starts: the ends of a range are bounds, not
members. Not a value with two names in its enumeration. Not a number spelled inside a macro's
body. The value and its type do not change: every name is a plain int constant.

WHAT IS LEFT. "Nothing to name" says only that no number has a receiver of a known family.
--check also counts the numbers that are compared (== !=) with a receiver of NO family, or are
a case of a switch on one: a mode, a kind, a code nobody has named yet. Not counted: 0, 1 and
-1 (mostly truth values and "none"), assignments, orderings. The count may not rise above
UNNAMED_FLOOR; when it falls, lower the floor. --unnamed lists them by receiver.
"""
import concurrent.futures
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gamesrc                          # noqa: E402
import wrap16                           # noqa: E402

ROOT = gamesrc.ROOT
HEADERS = os.path.join(ROOT, 'src', 'include', 'game')

# family: (prefixes, the values it covers); names that are bounds or counts are not members
FAMILIES = {
    'UNIT': (('UNIT_',), range(0, 24)),
    'ORDERS': (('ORDERS_',), range(0, 16)),
    'GOODS': (('GOODS_',), range(0, 16)),
    'PROD': (('GOODS_', 'PROD_'), range(0, 20)),       # goods, then hammers, crosses, bells
    'JOB': (('JOB_',), range(0, 29)),
    'BUILDING': (('BUILDING_',), range(0, 42)),
    'NATION': (('NATION_',), range(0, 12)),
    'TERRAIN': (('TERRAIN_',), range(0, 29)),
    'FATHER': (('FATHER_',), range(0, 25)),
    'SOUND': (('SOUND_',), range(0, 0x10000)),
    'WOODCUT': (('WOODCUT_',), range(0, 14)),
    'CONTROL': (('CONTROL_',), range(0, 3)),
    'DIFFICULTY': (('DIFFICULTY_',), range(0, 5)),
    'LEVEL': (('LEVEL_',), range(0, 4)),        # LEVEL_CAPITAL_WORDS (4) is a text row, not a level
    'ROYAL': (('ROYAL_',), range(0, 4)),
    'VACTION': (('VILLAGE_ACTION_',), range(1, 11)),
    'AIM': (('AIM_',), range(0x21, 0x80)),
    'PLAN': (('PLAN_',), range(0, 8)),
    'EAREA': (('EAREA_', 'EDRAG_'), range(0, 16)),     # an area, or what a press there drags
    'ESEL': (('ESEL_',), range(0, 3)),
    'CAREA': (('CAREA_', 'CDRAG_'), range(0, 21)),
    'CPANEL': (('CPANEL_',), range(0, 5)),
    'CMODE': (('CMODE_',), range(0, 3)),
    'DUDE': (('DUDE_',), range(0, 6)),
    'VIEWMODE': (('VIEWMODE_',), range(0, 2)),
    'JCHG': (('JCHG_',), range(0, 23)),
    'EXIT': (('EXIT_',), range(19, 803)),
    'MAPERR': (('MAPERR_',), range(1, 10000)),
    'BEGIN': (('BEGIN_',), range(1, 11)),
    'CMD': (('CMD_',), range(1, 2035)),
    'MENU': (('MENU_',), range(1, 8)),
    'MOOD': (('MOOD_',), range(1, 8)),
    'RESOURCE': (('RESOURCE_',), range(0, 14)),
    'RUMOUR': (('RUMOUR_',), range(1, 10)),
    'BURIAL': (('BURIAL_',), range(1, 4)),
    'TRIBE': (('TRIBE_',), range(0, 8)),               # TRIBE_ATTITUDE_* (25..75) are not ids
    'MOVE_REASON': (('MOVE_REASON_',), range(1, 10)),
    'RAID': (('RAID_',), range(0, 5)),
    'TREATY': (('TREATY_',), range(1, 256)),           # single bits: treaty_on/off's mask
    'PEDIA': (('PEDIA_',), range(0, 8)),
}
NOT_MEMBERS = re.compile(r'_(FIRST|LAST|COUNT|NONE|SIZE|MASK|X)$|^FATHER_CAT_')
# the goods are the first sixteen production indexes: either reading names them the same
SAME = {('GOODS', 'PROD')}

# (record, field): the family of the value a field holds
FIELDS = {('Unit', 'type'): 'UNIT', ('Unit', 'orders'): 'ORDERS', ('Unit', 'spec'): 'JOB',
          ('Colony', 'jobs'): 'JOB', ('Colony', 'spec'): 'JOB', ('GameState', 'view_nation'): 'NATION',
          ('GameState', 'player_nation'): 'NATION', ('GameState', 'turn_nation'): 'NATION',
          ('NationText', 'control'): 'CONTROL', ('GameState', 'difficulty'): 'DIFFICULTY',
          ('Tribe', 'level'): 'LEVEL', ('TribeTrade', 'goods'): 'GOODS', ('Colony', 'wanted_goods'): 'GOODS',
          ('ColonyPlan', 'job'): 'JOB', ('Fight', 'atype'): 'UNIT', ('Fight', 'dtype'): 'UNIT',
          ('ColonyPlan', 'spec'): 'JOB', ('ColonyPlan', 'spc_n'): 'JOB', ('Unit', 'mission'): 'AIM',
          ('Plan', 'kind'): 'PLAN', ('GameState', 'view_mode'): 'VIEWMODE'}
# a field holding another thing as well: compared, never assigned (a treasure's spec is its
# value in hundreds)
COMPARE_ONLY = {('Unit', 'spec')}
# globals holding a member of a family
GLOBALS = {'g_cur_nation': 'NATION', 'g_new_building': 'BUILDING', 'g_selected_goods': 'GOODS',
           'g_drag_mode': 'EAREA', 'g_hover_area': 'EAREA', 'g_drag_from': 'EAREA', 'g_selection_kind': 'ESEL',
           'g_colony_drag_mode': 'CAREA', 'g_panel_mode': 'CPANEL', 'g_colony_mode': 'CMODE',
           'g_prev_colony_mode': 'CMODE', 'g_hover_mode': 'CMODE', 'g_popup_dude': 'DUDE',
           'g_exit_value': 'EXIT', 'g_map_load_error': 'MAPERR', 'g_cur_track': 'SOUND',
           'g_pending_track': 'SOUND', 'g_mood': 'MOOD', 'g_next_mood': 'MOOD', 'g_prev_group': 'MOOD',
           'g_cur_tribe': 'TRIBE', 'g_popup_tribe': 'TRIBE', 'g_move_reason': 'MOVE_REASON'}
# arrays: (record or None for a global, name): (the family of the index, of the element)
ARRAYS = {('Colony', 'stock'): ('GOODS', None), (None, 'g_prod'): ('PROD', None),
          (None, 'g_consumption'): ('PROD', None), (None, 'g_goods_name_word'): ('PROD', None),
          (None, 'g_terrain_rows'): ('TERRAIN', None), (None, 'g_unit_types'): ('UNIT', None),
          (None, 'g_spec_recs'): ('JOB', None), (None, 'g_buildings'): ('BUILDING', None),
          (None, 'g_fathers'): ('FATHER', None), (None, 'g_nation_text'): ('NATION', None),
          (None, 'g_nations'): ('NATION', None), (None, 'g_nation_colour'): ('NATION', None),
          (None, 'g_job_of_building'): ('BUILDING', 'JOB'),
          (None, 'g_building_of_job'): ('JOB', 'BUILDING'), ('Nation', 'recruit'): (None, 'JOB'),
          ('GameState', 'royal_forces'): ('ROYAL', None), ('GameState', 'force'): ('ROYAL', None),
          (None, 'g_resource_name'): ('RESOURCE', None), (None, 'g_resource_value'): ('RESOURCE', None),
          (None, 'g_terrain_bonus'): ('TERRAIN', 'RESOURCE'), (None, 'g_tribes'): ('TRIBE', None),
          (None, 'g_tribe'): ('TRIBE', None), (None, 'g_tribe_colour'): ('TRIBE', None),
          (None, 'g_tribe_strength'): ('TRIBE', None), (None, 'g_tribe_region'): ('TRIBE', None),
          (None, 'g_tribe_pop'): ('TRIBE', None), (None, 'g_tribe_settlement_count'): ('TRIBE', None)}
# functions returning a member of a family
RESULTS = {'get_job': 'JOB', 'terrain_at': 'TERRAIN', 'terrain_type': 'TERRAIN', 'get_specialty': 'JOB',
           'base_building': 'BUILDING', 'europe_mouse_area': 'EAREA', 'colony_mouse_area': 'CAREA',
           'job_change_legal': 'JCHG', 'begin_menu': 'BEGIN', 'music_by_number': 'SOUND', 'resource_at': 'RESOURCE'}
# a parameter's or variable's family by its name
NAMED = {'goods': 'GOODS', 'job': 'JOB', 'father': 'FATHER', 'terr': 'TERRAIN', 'terrain': 'TERRAIN',
         'nation': 'NATION', 'dude': 'DUDE', 'outcome': 'RUMOUR', 'building': 'BUILDING'}
# a variable whose name says nothing: (function, name), its family whatever its other uses say
# (a value from a call of no family, or arithmetic, says nothing against it)
LOCALS = {('begin_game_choose', 'sel'): 'BEGIN', ('begin_menu', 'sel'): 'BEGIN', ('music_by_number', 'r'): 'SOUND',
          ('game_menu_music', 'tune'): 'SOUND', ('resource_bonus', 'resource'): 'RESOURCE',
          ('resolve_raid', 'what'): 'RAID', ('build_map', 'type'): 'TERRAIN',
          ('lost_city_exploration', 'kind'): 'BURIAL', ('menu_command', 'cmd'): 'CMD',
          ('pedia_menu', 'kind'): 'PEDIA', ('pedia_list_fill', 'kind'): 'PEDIA'}
# a parameter whose name does not say it: (function, index)
PARAMS = {('has_building', 0): 'BUILDING', ('building_level', 0): 'BUILDING', ('set_building', 0): 'BUILDING',
          ('pedia_building', 0): 'BUILDING', ('has_father', 1): 'FATHER', ('pedia_father', 0): 'FATHER',
          ('create_unit', 0): 'UNIT', ('pedia_unit', 0): 'UNIT', ('sound_play', 0): 'SOUND',
          ('woodcut_show', 0): 'WOODCUT', ('factory_cash_flow', 0): 'GOODS', ('type_of_army', 0): 'ROYAL',
          ('village_act', 0): 'VACTION', ('order_to', 1): 'AIM', ('add_plan', 3): 'PLAN', ('at_plan', 3): 'PLAN',
          ('add_strategy', 3): 'PLAN', ('kill_strategy', 1): 'PLAN', ('europe_mouse_transit', 0): 'EAREA',
          ('possible_popup', 2): 'CMODE', ('possible_popup', 5): 'DUDE', ('menu_command', 0): 'CMD',
          ('menu_add_item', 1): 'MENU', ('menu_add_item', 3): 'CMD', ('menu_item_disable', 1): 'CMD',
          ('menu_item_hide', 1): 'CMD', ('menu_find_item', 1): 'CMD', ('menu_add_submenu', 2): 'MENU',
          ('menu_hide_item', 1): 'MENU', ('menu_find_submenu', 1): 'MENU', ('force_music', 0): 'SOUND',
          ('set_mood', 0): 'MOOD', ('set_next_mood', 0): 'MOOD', ('force_mood', 0): 'MOOD', ('new_mood', 0): 'MOOD',
          ('resource_bonus', 0): 'RESOURCE', ('set_tribe', 0): 'TRIBE', ('tribe_radius', 0): 'TRIBE',
          ('pissed', 0): 'TRIBE', ('piss_off', 0): 'TRIBE', ('indian_turn', 0): 'TRIBE',
          ('tribe_burn_missions', 0): 'TRIBE', ('collect_indian_stats', 0): 'TRIBE', ('popi', 1): 'TRIBE',
          ('text_dialog_tribe', 2): 'TRIBE', ('treaty_on', 2): 'TREATY', ('treaty_off', 2): 'TREATY',
          ('pedia_menu', 0): 'PEDIA', ('pedia_list_fill', 0): 'PEDIA', ('pedia_list_add', 1): 'PEDIA'}


def names():
    """family: {value: name} for the values with exactly one name"""
    defs = []
    for f in sorted(os.listdir(HEADERS)):
        text = open(os.path.join(HEADERS, f)).read()
        for m in re.finditer(r'^#define\s+([A-Z][A-Z0-9_]*)\s+(0x[0-9a-fA-F]+|\d+)\b', text, re.M):
            defs.append((m.group(1), int(m.group(2), 0)))
    out = {}
    for fam, (prefixes, values) in FAMILIES.items():
        by = {}
        for n, v in defs:
            if n.startswith(prefixes) and not NOT_MEMBERS.search(n) and v in values:
                by.setdefault(v, []).append(n)
        out[fam] = {v: ns[0] for v, ns in by.items() if len(ns) == 1}
    return out


def params():
    """{function: [family or None, per parameter]} from the subsystems' headers and PARAMS"""
    out = {}
    for line in gamesrc.declarations():
        m = re.match(r'[\w\s\*]+?\b(\w+)\((.*)\);', line)
        if not m:
            continue
        fam = []
        for i, p in enumerate(m.group(2).split(',')):
            w = re.findall(r'\w+', p)
            fam.append(PARAMS.get((m.group(1), i)) or (NAMED.get(w[-1]) if len(w) > 1 else None))
        out[m.group(1)] = fam
    return out


UNNAMED_FLOOR = 741   # WHAT IS LEFT: may only fall
NOT_COUNTED = (-1, 0, 1)

NAMES = names()
PARAMFAM = params()
SKIP = ('ImplicitCastExpr', 'ParenExpr')
CASTS = SKIP + ('CStyleCastExpr', 'ConstantExpr')     # a case's value is a ConstantExpr
TAINT = '?'


def agree(a, b):
    return a == b or (a, b) in SAME or (b, a) in SAME


def strip(n):
    while n.get('kind') in CASTS and n.get('inner'):
        n = n['inner'][0]
    return n


def record(n):
    """the record a member's base is, by its type's name"""
    t = (n.get('type') or {}).get('qualType', '')
    m = re.search(r'\b([A-Z]\w*)\b', t.replace('struct ', ''))
    return m.group(1) if m else None


def callee(n):
    """the name of a called function"""
    if n.get('kind') != 'CallExpr' or not n.get('inner'):
        return None
    f = strip(n['inner'][0])
    if f.get('kind') == 'DeclRefExpr':
        return (f.get('referencedDecl') or {}).get('name')
    return None


def up(parents, node):
    """the first parent that is not a cast or parentheses, and its child on the way: (parent,
    child, the parent's index in parents)"""
    child, i = node, len(parents) - 1
    while i >= 0 and parents[i].get('kind') in CASTS:
        child, i = parents[i], i - 1
    return (parents[i] if i >= 0 else {}), child, i


class File(wrap16.File):
    def __init__(self, path):
        super().__init__(path)
        self.found = []                     # (lo, hi, name, family, value)
        self.unnamed = []                   # (line, value, receiver): see WHAT IS LEFT
        self.vars = {}                      # a variable's family, by its declaration's id
        self.fn = None

    def glob(self, n):
        """the global a macro use names (g_prod, g_prod__i16 -> g_prod), or None"""
        r = n.get('range', {})
        b, e = r.get('begin', {}), r.get('end', {})
        b, e = b.get('expansionLoc', b), e.get('expansionLoc', e)
        if b.get('_file') != self.rel or e.get('_file') != self.rel or 'offset' not in b or 'offset' not in e:
            return None
        text = self.data[b['offset']:e['offset'] + e.get('tokLen', 0)].decode(errors='replace')
        m = re.fullmatch(r'(g_[a-z0-9_]+?)(__\w+)?', text)
        return m.group(1) if m else None

    def array(self, n):
        """(index family, element family) of an array expression, or None"""
        n = strip(n)
        if n.get('kind') == 'MemberExpr' and n.get('inner') and record(n['inner'][0]) != 'Dgroup':
            return ARRAYS.get((record(n['inner'][0]), n.get('name')))
        g = self.glob(n)
        if g:
            return ARRAYS.get((None, g))
        return None

    def family(self, n, assigned=False):
        """the family of the value an expression holds, or None. assigned: as the target of an
        assignment"""
        n = strip(n)
        k = n.get('kind')
        g = self.glob(n)
        if g:
            return GLOBALS.get(g)
        if k == 'MemberExpr' and n.get('inner'):
            key = (record(n['inner'][0]), n.get('name'))
            return None if assigned and key in COMPARE_ONLY else FIELDS.get(key)
        if k == 'ArraySubscriptExpr' and n.get('inner'):
            b = strip(n['inner'][0])
            if b.get('kind') == 'MemberExpr' and b.get('inner') and record(b['inner'][0]) != 'Dgroup':
                return FIELDS.get((record(b['inner'][0]), b.get('name')))
            a = self.array(b)
            return a[1] if a else None
        if k == 'CallExpr':
            return RESULTS.get(callee(n))
        if k == 'DeclRefExpr':
            d = n.get('referencedDecl') or {}
            if d.get('id') in self.vars:
                return self.vars[d['id']]
            if d.get('kind') == 'ParmVarDecl':
                return NAMED.get(d.get('name'))
        return None

    def told(self, parents, node):
        """the family the place an expression is used in gives it, or None"""
        p, child, i = up(parents, node)
        k, inner = p.get('kind'), p.get('inner') or []
        if k == 'BinaryOperator' and p.get('opcode') in ('==', '!=', '=') and len(inner) == 2:
            if p.get('opcode') == '=':
                if inner[0] is child:
                    return None
                if self.loop_start(parents[:i], p):
                    return None
                return self.family(inner[0], assigned=True)
            return self.family(inner[1] if inner[0] is child else inner[0])
        if k == 'CallExpr' and inner and child is not inner[0]:
            fam = PARAMFAM.get(callee(p)) or []
            j = next(j for j, c in enumerate(inner) if c is child) - 1
            return fam[j] if j < len(fam) else None
        if k == 'ArraySubscriptExpr' and len(inner) == 2 and child is inner[1]:
            a = self.array(inner[0])
            return a[0] if a else None
        if k == 'CaseStmt' and inner and child is inner[0]:
            for q in reversed(parents[:i]):
                if q.get('kind') == 'SwitchStmt':
                    return self.family((q.get('inner') or [{}])[0])
        return None

    @staticmethod
    def loop_start(parents, assign):
        """is an assignment a for-loop's start (alone or in a comma list)?"""
        child = assign
        for q in reversed(parents):
            if q.get('kind') == 'BinaryOperator' and q.get('opcode') == ',':
                child = q
                continue
            return q.get('kind') == 'ForStmt' and (q.get('inner') or [None])[0] is child
        return False

    def evidence(self, node, parents, out):
        """what each variable's uses say its family is: {id: set of families}"""
        k = node.get('kind')
        inner = node.get('inner') or []
        if k == 'VarDecl' and inner and '&' not in (node.get('type') or {}).get('qualType', ''):
            out.setdefault(node.get('id'), set()).add(self.source(inner[0]))   # DOS_LOCAL binds a reference
        if k == 'DeclRefExpr' and (node.get('referencedDecl') or {}).get('kind') in ('VarDecl', 'ParmVarDecl'):
            ident = node['referencedDecl'].get('id')
            p, child, i = up(parents, node)
            pin = p.get('inner') or []
            if p.get('kind') == 'BinaryOperator' and p.get('opcode') == '=' and len(pin) == 2 and pin[0] is child:
                f = self.source(pin[1])                 # assigned from
            elif p.get('kind') == 'CompoundAssignOperator' and pin and pin[0] is child:
                f = TAINT                               # computed
            elif p.get('kind') == 'UnaryOperator' and p.get('opcode') == '&':
                f = TAINT                               # written through a pointer
            elif p.get('kind') == 'BinaryOperator' and p.get('opcode') == '=' and len(pin) == 2:
                f = self.family(pin[0], assigned=True)  # assigned to
            else:
                f = self.told(parents, node)
            if f:
                out.setdefault(ident, set()).add(f)
        for c in inner:
            self.evidence(c, parents + (node,), out)

    def source(self, n):
        """what a value stored in a variable says of it: nothing (None) for a number, its
        family, or TAINT: the variable holds something else as well"""
        n = strip(n)
        if n.get('kind') == 'IntegerLiteral' or (n.get('kind') == 'UnaryOperator' and n.get('opcode') == '-'
                                                 and strip((n.get('inner') or [{}])[0]).get('kind') == 'IntegerLiteral'):
            return None
        if n.get('kind') == 'ConditionalOperator':
            fs = {self.source(c) for c in (n.get('inner') or [])[1:]} - {None}
            return fs.pop() if len(fs) == 1 else TAINT if fs else None
        return self.family(n) or TAINT

    def names_of(self, node, out):
        """{id: name} of the variables and parameters declared in a function"""
        if node.get('kind') in ('VarDecl', 'ParmVarDecl') and 'id' in node:
            out[node['id']] = node.get('name')
        for c in node.get('inner', []) or []:
            self.names_of(c, out)
        return out

    def infer(self, decl):
        """the families of a function's variables: those every telling use agrees on, and that
        a variable's own name does not contradict"""
        named = self.names_of(decl, {})
        self.vars = {}
        for _ in range(5):
            out = {}
            self.evidence(decl, (), out)
            new = {}
            for i in set(out) | set(named):
                if (self.fn, named.get(i)) in LOCALS:
                    new[i] = LOCALS[(self.fn, named[i])]
                    continue
                fs = set(out.get(i, ())) - {None}
                if fs >= {'GOODS', 'PROD'}:
                    fs.discard('GOODS')
                own = NAMED.get(re.sub(r'_?\d*$', '', named.get(i) or ''))
                if own:                 # named for it: so unless a use says otherwise
                    if all(f == TAINT or agree(own, f) for f in fs):
                        new[i] = own
                elif len(fs) == 1 and TAINT not in fs:
                    new[i] = next(iter(fs))
            if new == self.vars:
                break
            self.vars = new

    def receiver(self, n):
        """a receiver in words: a field (Record.name), a global, a call's result, a variable"""
        n = strip(n)
        k = n.get('kind')
        g = self.glob(n)
        if g:
            return g
        if k == 'MemberExpr' and n.get('inner'):
            return '%s.%s' % (record(n['inner'][0]), n.get('name'))
        if k == 'ArraySubscriptExpr' and n.get('inner'):
            return self.receiver(n['inner'][0]) + '[]'
        if k == 'CallExpr':
            return '%s()' % callee(n)
        if k == 'DeclRefExpr':
            return '%s: %s' % (self.fn, (n.get('referencedDecl') or {}).get('name'))
        if k == 'UnaryOperator' and n.get('opcode') == '*':
            return '*' + self.receiver((n.get('inner') or [{}])[0])
        return '(%s)' % (n.get('opcode') or k)

    def note_unnamed(self, parents, node):
        """a number compared with, or a case of, a receiver of no family (WHAT IS LEFT)"""
        v = int(node.get('value', '0'))
        p, child, i = up(parents, node)
        if v in NOT_COUNTED or (p.get('kind') == 'UnaryOperator' and p.get('opcode') == '-' and -v in NOT_COUNTED):
            return
        if p.get('kind') == 'UnaryOperator' and p.get('opcode') == '-':
            p, child, i = up(parents[:i], p)
        k, inner = p.get('kind'), p.get('inner') or []
        other = None
        if k == 'BinaryOperator' and p.get('opcode') in ('==', '!=') and len(inner) == 2:
            other = inner[1] if inner[0] is child else inner[0]
        elif k == 'CaseStmt' and inner and child is inner[0]:
            other = next((q.get('inner') or [{}])[0] for q in reversed(parents[:i]) if q.get('kind') == 'SwitchStmt')
        sp = self.span(node)
        if other is None or not sp or self.family(other) or not re.fullmatch(
                r'0[xX][0-9a-fA-F]+|\d+', self.data[sp[0]:sp[1]].decode()):
            return
        self.unnamed.append((self.data[:sp[0]].count(b'\n') + 1, v, self.receiver(other)))

    def visit(self, node, depth=0, parents=()):
        if node.get('kind') == 'IntegerLiteral':
            fam = self.told(parents, node)
            if not fam:
                self.note_unnamed(parents, node)
            if fam:
                v = int(node.get('value', '0'))
                sp = self.span(node)
                if sp and v in NAMES[fam]:
                    text = self.data[sp[0]:sp[1]].decode()
                    if re.fullmatch(r'0[xX][0-9a-fA-F]+|\d+', text):
                        self.found.append((sp[0], sp[1], NAMES[fam][v], fam, v))
            return
        for c in node.get('inner', []) or []:
            self.visit(c, depth + 1, parents + (node,))

    def result(self):
        data = self.data
        for lo, hi, name, _, _ in sorted(set(self.found), reverse=True):
            data = data[:lo] + name.encode() + data[hi:]
        return data.decode()


def one(path):
    f = File(path)
    for fn, _, _ in gamesrc.functions(path, f.text):
        for d in wrap16.ast(path, fn):
            if d.get('kind') != 'FunctionDecl' or d.get('name') != fn or \
                    not any(c.get('kind') == 'CompoundStmt' for c in d.get('inner', []) or []):
                continue
            f.resolve(d, [None])
            r = d.get('range', {})
            b, e = r.get('begin', {}), r.get('end', {})
            if b.get('_file') == f.rel and e.get('_file') == f.rel and 'offset' in b and 'offset' in e:
                f.body = (b['offset'], e['offset'] + e.get('tokLen', 0))
            f.fn = fn
            f.infer(d)
            f.visit(d)
    found = sorted(set(f.found))
    return path, f.result() if found else None, found, sorted(set(f.unnamed)), f.data


def main(argv):
    check = '--check' in argv
    verbose = '-v' in argv
    files = [a for a in argv if not a.startswith('-')] or gamesrc.files()
    total, by = 0, {}
    cache = wrap16.ResultCache('constants')     # a file's findings while its inputs are as they were
    known = {p: cache.get(p) for p in files}

    unnamed_list = '--unnamed' in argv
    unnamed = []

    def found_in(p):
        k = known[p]
        if k is not None and (check or not k['found']):  # (a file to rewrite is read again)
            return p, None, [tuple(x) for x in k['found']], [tuple(x) for x in k['unnamed']], open(p, 'rb').read()
        return one(p)
    with concurrent.futures.ThreadPoolExecutor(wrap16.JOBS) as ex:
        for path, text, found, left, data in ex.map(found_in, files):
            unnamed += [(os.path.relpath(path, ROOT),) + tuple(x) for x in left]
            if text is None or check:
                cache.put(path, {'found': [list(x) for x in found], 'unnamed': [list(x) for x in left]})
            total += len(found)
            for lo, hi, name, fam, v in found:
                by[fam] = by.get(fam, 0) + 1
                if verbose or check:
                    print('%s:%d: %s -> %s' % (os.path.relpath(path, ROOT), data[:lo].count(b'\n') + 1, hex(v), name))
            if text is not None and not check:
                open(path, 'w').write(text)
    cache.save()
    if unnamed_list:
        by_rec = {}
        for f, line, v, rec in unnamed:
            by_rec.setdefault(re.sub(r'^\w+: ', 'local ', rec) if verbose else rec, []).append((f, line, v))
        for rec, uses in sorted(by_rec.items(), key=lambda kv: (-len(kv[1]), kv[0])):
            print('%5d  %-40s %s' % (len(uses), rec, ' '.join(sorted({str(v) for _, _, v in uses}, key=int)[:12])))
            if verbose:
                for f, line, v in uses:
                    print('         %s:%d: %d' % (f, line, v))
    print('%d numbers %s: %s' % (total, 'to name' if check else 'named',
                                  ', '.join('%s %d' % kv for kv in sorted(by.items())) or 'none'))
    whole = not [a for a in argv if not a.startswith('-')]
    risen = whole and len(unnamed) > UNNAMED_FLOOR
    print('%d numbers compared with a receiver of no family (floor %d)%s' % (
        len(unnamed), UNNAMED_FLOOR, ': more than the floor, name them (--unnamed lists them)' if risen else
        ': lower UNNAMED_FLOOR to %d' % len(unnamed) if whole and len(unnamed) < UNNAMED_FLOOR else ''))
    return 1 if check and (total or risen) else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

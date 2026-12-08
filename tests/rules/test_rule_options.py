"""The rule options' frame (src/port/rules.h, docs/proposals/rule-options.md): how a game gets its
options and keeps them.

A new game takes OPENCOL.INI's [Rules] (a NAME = VALUE line each; 0.7's rules= line is made
those lines, and an option without a line gains one at its default); it keeps those options to its end, through its saves
and loads (an .SVX's RULE chunk), whatever OPENCOL.INI says later. A 1994 .SAV, and an .SVX
without a RULE chunk, load with every original rule. A saved game with an option this OpenCol
does not have is refused when the option changes the simulation, and loaded by the original's
rule when it only takes away a choice. The options themselves have their own tests
(test_custom_house.py, test_ai_loads.py).
"""
import ctypes
import os
import struct

from game import Game
from test_sound import enable
from test_svx import c_from, c_to, lib, ocf

DEMO = dict(seed=0x0101, args='-D -D -C:N')
CUSTOM = 'custom-house-obeys-boycotts'           # RULE_CHOICE: removes a player's choice only
LOADS = 'ai-loads-what-it-plans'                 # RULE_SIMULATION
CARRY = 'hammers-and-bells-carry-over'           # RULE_SIMULATION, 1 by default
RAISED = 'raised-limits'                         # RULE_SIMULATION, 1 by default (OPCOL-85)
SVX_NEWER = 3                                    # svx.h
LOG_TAIL = '_Z8log_tailPcji'                     # log_tail(char *, unsigned, int), log.h: C++


def rule(g, name):
    g.lib.port_rule.argtypes = [ctypes.c_char_p]
    return g.lib.port_rule(name.encode())


def set_rule(g, name, value):
    g.lib.port_set_rule.argtypes = [ctypes.c_char_p, ctypes.c_int]
    return g.lib.port_set_rule(name.encode(), value)


def log(g):
    out = ctypes.create_string_buffer(1 << 16)
    fn = getattr(g.lib, LOG_TAIL)
    fn.argtypes = [ctypes.c_char_p, ctypes.c_uint, ctypes.c_int]
    fn(out, len(out), 400)
    return out.value.decode('latin-1')


def chunks(g, slot):
    return ocf.read(open(os.path.join(g.write, slot + '.SVX'), 'rb').read(), b'OCSV')[2]


def entry(number, value, flags, name):
    """a RULE record's entry (rules.h)"""
    return struct.pack('<HhHB', number, value, flags, len(name)) + name.encode()


def test_a_new_game_takes_opencol_inis_rules():
    with Game(**DEMO) as g:
        enable(g, ['[Rules]', '%s = 1' % CUSTOM, '  %s=1' % LOADS])
        assert rule(g, CUSTOM) == 0 and rule(g, LOADS) == 0, 'OPENCOL.INI chooses for a new game, no other'
        assert g.run_to(turn=2, kind=2)
        assert rule(g, CUSTOM) == 1 and rule(g, LOADS) == 1, 'the new game took them'
        assert 'rules (a new game): %s:1,%s:1' % (CUSTOM, LOADS) in log(g), 'and says so in the log'


def test_an_old_rules_line_becomes_a_line_each():
    with Game(**DEMO) as g:
        enable(g, ['music-volume=50', 'rules=%s, no-such-rule:1' % CUSTOM])
        lines = open(os.path.join(g.write, 'OPENCOL.INI')).read().split('\n')
        assert not [l for l in lines if l.startswith('rules')], 'the old line is gone'
        rules = lines[lines.index('[Rules]'):]
        assert '%s = 1' % CUSTOM in rules and '%s = 0' % LOADS in rules, rules
        assert 'no-such-rule = 1' in rules, 'an option this OpenCol lacks stays, for a later one'
        above = rules[rules.index('%s = 0' % LOADS) - 1]
        assert above.startswith('; ') and 'warehouse' in lines[lines.index('%s = 0' % LOADS) - 2] + above, \
            'each option explained above its line'
        assert g.run_to(turn=2, kind=2)
        assert rule(g, CUSTOM) == 1 and rule(g, LOADS) == 0, 'and the new game takes them'


def test_without_a_rules_line_an_option_takes_its_default():
    """a file without an option's line gains it at the option's default (rules.cpp's table,
    decided with the community: docs/VISION.md), and a new game takes it"""
    with Game(**DEMO) as g:
        enable(g, ['music-volume=50'])
        lines = open(os.path.join(g.write, 'OPENCOL.INI')).read().split('\n')
        assert '%s = 1' % CUSTOM in lines and '%s = 0' % LOADS in lines and '%s = 1' % CARRY in lines, lines
        assert '%s = 1' % RAISED in lines, lines
        assert g.run_to(turn=2, kind=2)
        assert rule(g, CUSTOM) == 1 and rule(g, LOADS) == 0 and rule(g, CARRY) == 1 and rule(g, RAISED) == 1
        assert 'rules (a new game): %s:1,%s:1,%s:1\n' % (CUSTOM, CARRY, RAISED) in log(g)


def test_a_players_line_is_kept_over_the_default():
    with Game(**DEMO) as g:
        enable(g, ['[Rules]', '%s = 0' % CUSTOM, '%s = 0' % CARRY, '%s = 0' % RAISED])
        lines = open(os.path.join(g.write, 'OPENCOL.INI')).read().split('\n')
        assert '%s = 0' % CUSTOM in lines and '%s = 1' % CUSTOM not in lines, lines
        assert g.run_to(turn=2, kind=2)
        assert rule(g, CUSTOM) == 0 and rule(g, LOADS) == 0
        assert "rules (a new game): the original's" in log(g), 'every option at 0: Classic'


def test_a_rule_opencol_does_not_have_is_left_out():
    with Game(**DEMO) as g:
        enable(g, ['[Rules]', 'no-such-rule = 1', '%s = 7' % LOADS, '%s = 1' % CUSTOM])
        assert g.run_to(turn=2, kind=2), 'the game starts'
        assert rule(g, CUSTOM) == 1, 'the rule it has is taken'
        assert rule(g, LOADS) == 0, 'a value the rule does not have is left out'
        text = log(g)
        assert 'no-such-rule:1 is not a rule option of this OpenCol' in text, text[-2000:]
        assert '%s:7 is not a rule option of this OpenCol at that value' % LOADS in text


def test_a_saved_game_keeps_its_rules_not_opencol_cfgs():
    with Game(**DEMO) as g:
        enable(g, ['[Rules]', '%s = 1' % CUSTOM, '%s = 1' % LOADS, '%s = 0' % CARRY])
        assert g.run_to(turn=10, kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        rec = [c for c in chunks(g, 'COLONY07') if c.id == b'RULE']
        assert len(rec) == 1 and rec[0].flags == ocf.REQUIRED, 'a RULE chunk, REQUIRED: one option changes the game'
        assert ocf.rules_of(rec[0].data) == [(1, 1, 0, CUSTOM), (2, 1, 1, LOADS)], ocf.rules_of(rec[0].data)
        info = chunks(g, 'COLONY07')[-1].data.decode()
        assert 'features=rule:%s\n' % LOADS in info and 'rules=%s:1,%s:1\n' % (CUSTOM, LOADS) in info, info
        enable(g, [])                           # the player changes OPENCOL.INI...
        assert rule(g, CUSTOM) == 1, '...which changes nothing of the game being played'
        set_rule(g, CUSTOM, 0)
        set_rule(g, LOADS, 0)
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert rule(g, CUSTOM) == 1 and rule(g, LOADS) == 1, 'the saved game\'s rules, not OPENCOL.INI\'s'
        assert 'rules (a loaded game): %s:1,%s:1' % (CUSTOM, LOADS) in log(g)
        assert g.call('save_game', 'COLONY08.SAV') == 0
        again = open(os.path.join(g.write, 'COLONY08.SVX'), 'rb').read()
        assert again == open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read(), 'loaded and saved: the same file'
        enable(g, ['[Rules]', '%s = 0' % CUSTOM])
        assert g.call('load_game_file', 'COLONY07.SAV') == 0
        assert rule(g, CUSTOM) == 1, 'whatever OPENCOL.INI says'
        assert g.run_to(turn=12, kind=2), 'and the game plays on'


def test_a_choice_only_rule_needs_no_reader():
    """an option that only takes away a choice: its RULE chunk is not REQUIRED, and the game
    projects onto the original's .SAV (the original could have played it)"""
    with Game(**DEMO) as g:
        assert set_rule(g, CUSTOM, 1) == 1
        assert g.run_to(turn=10, kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        cs = chunks(g, 'COLONY07')
        rec = [c for c in cs if c.id == b'RULE']
        assert len(rec) == 1 and rec[0].flags == 0, rec
        assert 'features=\n' in cs[-1].data.decode(), cs[-1].data
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
        open(os.path.join(g.write, 'COLONY06.SAV'), 'wb').write(ocf.to_sav(svx))
        assert g.call('load_game_file', 'COLONY06.SAV') == 0
        assert rule(g, CUSTOM) == 0, 'the 1994 file: the original\'s rules'


def test_a_classic_game_writes_no_rule_chunk():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        assert not [c for c in chunks(g, 'COLONY07') if c.id == b'RULE']
        assert b'rules=' not in chunks(g, 'COLONY07')[-1].data


def test_a_1994_save_loads_with_the_original_rules():
    with Game(**DEMO) as g:
        assert g.run_to(turn=10, kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
        open(os.path.join(g.write, 'COLONY06.SAV'), 'wb').write(ocf.to_sav(svx))
        set_rule(g, CUSTOM, 1)
        set_rule(g, LOADS, 1)
        assert g.call('load_game_file', 'COLONY06.SAV') == 0
        assert rule(g, CUSTOM) == 0 and rule(g, LOADS) == 0
        set_rule(g, LOADS, 1)
        assert g.call('load_game_file', 'COLONY07.SAV') == 0, 'an .SVX without a RULE chunk'
        assert rule(g, LOADS) == 0, 'the same'


def test_a_save_with_a_rule_this_opencol_lacks():
    """a REQUIRED entry (an option that changes the simulation) this OpenCol does not have, or at
    a value it does not have, refuses the game, and the load menu says which; one that only takes
    away a choice loads, played by the original's rule"""
    with Game(**DEMO) as g:
        assert set_rule(g, CUSTOM, 1) == 1
        assert g.run_to(turn=10, kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        cs = chunks(g, 'COLONY07')
        body, info = [c for c in cs if c.id not in (b'RULE', b'INFO')], cs[-1]

        def save(entries, needs):
            rec = struct.pack('<H', len(entries)) + b''.join(entries)
            flags = ocf.REQUIRED if any(struct.unpack_from('<H', e, 4)[0] & 1 for e in entries) else 0
            text = b'writer=OpenCol 9.9.9\nfeatures=' + needs + b'\n'
            return ocf.write(b'OCSV', body + [(b'RULE', 1, flags, rec), (b'INFO', 1, ocf.KEEP, text)])

        refused = {
            'COLONY01': save([entry(1, 1, 0, CUSTOM), entry(999, 1, 1, 'future-rule')], b'rule:future-rule'),
            'COLONY02': save([entry(2, 5, 1, LOADS)], b'rule:' + LOADS.encode()),
        }
        for slot, data in refused.items():
            open(os.path.join(g.write, slot + '.SVX'), 'wb').write(data)
            assert g.call('load_game_file', slot + '.SAV') == 2, slot
        L = g.lib
        L.svx_slot.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_char_p), ctypes.c_char_p, ctypes.c_int]
        lab, why = ctypes.c_char_p(), ctypes.create_string_buffer(200)
        assert L.svx_slot(b'COLONY01.SAV', ctypes.byref(lab), why, 200) == SVX_NEWER
        assert lab.value == b'(NEWER OPENCOL)' and why.value == (
            b'COLONY01.SVX was saved by OpenCol 9.9.9 (it needs: rule:future-rule). This OpenCol cannot load it.'), why.value
        set_rule(g, CUSTOM, 0)
        open(os.path.join(g.write, 'COLONY03.SVX'), 'wb').write(
            save([entry(1, 1, 0, CUSTOM), entry(998, 1, 0, 'future-choice')], b''))
        assert g.call('load_game_file', 'COLONY03.SAV') == 0, 'an option that only takes away a choice'
        assert rule(g, CUSTOM) == 1, 'the options it has are set'
        assert 'future-choice:1, which this OpenCol does not have' in log(g)


def test_both_cuts_of_a_saved_game_with_rules_agree():
    """svx.cpp and tools/ocf.py cut a stream with a RULE record alike, INFO included"""
    with Game(**DEMO) as g:
        assert set_rule(g, CUSTOM, 1) == 1 and set_rule(g, LOADS, 1) == 1
        assert g.run_to(turn=10, kind=2)
        assert g.call('save_game', 'COLONY07.SAV') == 0
        svx = open(os.path.join(g.write, 'COLONY07.SVX'), 'rb').read()
        L = lib()
        err, stream = c_to(L, svx)
        assert err == 0
        writer = b'OpenCol ' + L.opencol_version()
        cut = ocf.without(svx, ocf.PICTURE)   # (the map's picture is drawn, not cut: save_browser.h)
        assert c_from(L, stream, writer) == (0, cut), 'the stream cut again is the file'
        assert ocf.from_sav(stream, writer.decode()) == cut, 'tools/ocf.py cuts it alike'
        try:
            ocf.to_sav(svx)
            assert False, 'the original cannot play it'
        except ocf.Refused:
            pass

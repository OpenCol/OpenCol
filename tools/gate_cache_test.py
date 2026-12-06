#!/usr/bin/env python3
"""The gate's result cache gives no false green: what it reuses, and what it must not.

    build/venv/bin/python tools/gate_cache_test.py --game DIR [--full] [--gcc] [--affected]

Runs tools/gate.py (--quick, unless --full) again and again on this tree, changing one thing at
a time and putting it back, and checks each run's lines: "(cached)" on a check that must have
run again is a false green, and fails the test.

  warm-up       a gate, whatever it reuses
  unchanged     every check that can be cached is
  docs only     a line added to docs/port.md: every check still cached
  source line   a function added to src/port/opencol_version.cpp: no check cached (the source
                and the build both changed)
  build flags   the same source built otherwise (CMAKE_CXX_FLAGS=-fno-unroll-loops): every check
                that runs the clang build runs again; those that read only the source (format,
                literals) and GCC's build's stay cached
  flags back    the build as it was, its files new: everything cached again (a build is known by
                its content, not its time)
  comment only  a comment added to a game function's file: the library is the same, so every
                check that runs a build stays cached; those that read the source run again
  test file     a comment added to tests/lockstep/lockstep.py: every check whose scripts import
                it runs again (the replays, icons), and those that read the source; the others
                (unit, unit-auto, rules, the golden files' own replays, ...) stay cached
  rules test    a comment added to a rules test: rules, golden-raised and editor (which import
                tests/rules) run again, and those that read the source; the replays stay cached
  affected      with --affected (the impact maps made: tools/gate.py --impact-map): a store to a
                static of its own put into a game function that some replays execute and some do
                not, and a gate --affected: the replays whose map has the function run again, the
                others are "(unaffected)" (without --affected every check on a changed build runs:
                "source line")
  put back      everything cached again

Every change is put back, also when the test fails or is stopped. It ends with
`gate cache test: ok` or `gate cache test: FAILED`.
"""
import argparse
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PY = os.path.join(ROOT, 'build', 'venv', 'bin', 'python')
LINE = re.compile(r'^(\S+(?: \S+)?)\s+(ok|FAILED|skipped)\s')
# the checks the gate never caches: their own caches (wrap16, constants), the folders' READMEs
# (docs: the .md files are not in the key), the builds
NEVER = re.compile(r'^(build|wrap16|constants|docs|api|gcc build|harness)$')
# what runs the clang build (build/cmake): every check but the source's and GCC's
CLANG_BUILD = re.compile(r'^(lockstep|wide|switch|cursors|golden|unit|unit-auto|sorts|icons|rules|golden-raised|editor|canvas)\b')
# what reads the source itself: its key is the whole tree
SOURCE = re.compile(r'^(format|literals)$')
# whose scripts import tests/lockstep/lockstep.py: the replays (GCC's too, not its raised games), icons
LOCKSTEP = re.compile(r'^(lockstep|wide|switch|cursors|icons)\b|^gcc (?!golden-raised)')
# whose scripts import tests/rules
RULES = re.compile(r'^(rules|golden-raised|editor|gcc golden-raised)$')
# the checks with an impact map: one replay each (a golden file's own replay has its lockstep's)
REPLAY = re.compile(r'^(lockstep|wide|switch|cursors|gcc|golden) (?!golden-raised)')


def gate(a, affected=False):
    cmd = [PY if os.path.exists(PY) else sys.executable, 'tools/gate.py', '--game', a.game]
    cmd += [] if a.full else ['--quick']
    cmd += ['--gcc'] if a.gcc else []
    cmd += ['--affected'] if affected else []
    out = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True).stdout
    lines = {}
    for line in out.splitlines():
        m = LINE.match(line)
        if m:
            end = line.rstrip()
            lines[m.group(1)] = (m.group(2), 'cached' if end.endswith('(cached)') else
                                 'unaffected' if end.endswith('(unaffected)') else False)
    return lines, out.strip().splitlines()[-1] if out.strip() else ''


def planted(maps):
    """a game function some replays' maps have and some not (a third to two thirds of them), its
    file and the text with a store to a static of its own put first in its body: the same game,
    other code; or None"""
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import gamesrc
    count = {}
    for fns in maps.values():
        for f in set(fns):
            count[f] = count.get(f, 0) + 1
    for path in gamesrc.files():
        text = open(path).read()
        for name, start, end in gamesrc.functions(path, text):
            if not len(maps) // 3 <= count.get(name, 0) <= 2 * len(maps) // 3:
                continue
            brace = text.index('{', start)
            body = '\n    {\n        static volatile int gate_cache_test;\n        gate_cache_test = 1;\n    }'
            return name, os.path.relpath(path, ROOT), text[:brace + 1] + body + text[brace + 1:]
    return None


class Change:
    """a file's text changed, put back on leaving"""

    def __init__(self, path, edit):
        self.path, self.edit = os.path.join(ROOT, path), edit

    def __enter__(self):
        self.old = open(self.path).read()
        open(self.path, 'w').write(self.edit(self.old))

    def __exit__(self, *exc):
        open(self.path, 'w').write(self.old)


class Flags:
    """build/cmake configured with CMAKE_CXX_FLAGS, as it was on leaving"""

    def __init__(self, flags):
        self.flags = flags

    def configure(self, flags):
        subprocess.run(['cmake', '-S', ROOT, '-B', os.path.join(ROOT, 'build', 'cmake'), '-DCMAKE_CXX_FLAGS=' + flags],
                       cwd=ROOT, capture_output=True, check=True)

    def __enter__(self):
        self.configure(self.flags)

    def __exit__(self, *exc):
        self.configure('')


def main(argv):
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('--game', default=os.environ.get('COLONIZE_DIR'), required=not os.environ.get('COLONIZE_DIR'))
    p.add_argument('--full', action='store_true', help='full gates, not --quick')
    p.add_argument('--gcc', action='store_true', help='with GCC\'s build too')
    p.add_argument('--affected', action='store_true', help='and --affected\'s step (the impact maps made first)')
    a = p.parse_args(argv)
    bad = []

    def step(what, expect, affected=False):
        """expect(name) -> 'cached' / True: must be cached, 'unaffected': taken by its impact
        map, False: must have run, None: either"""
        lines, last = gate(a, affected)
        cacheable = {n: c for n, (s, c) in lines.items() if not NEVER.match(n) and s == 'ok'}
        want = {n: {True: 'cached'}.get(expect(n), expect(n)) for n in cacheable}
        wrong = [n for n, c in cacheable.items() if want[n] is not None and c != want[n]]
        wrong += [n for n, (s, c) in lines.items() if s == 'FAILED' and c]     # a failure is never kept
        cached = sum(1 for c in cacheable.values() if c == 'cached')
        unaffected = sum(1 for c in cacheable.values() if c == 'unaffected')
        print('%-14s %3d checks cached, %3d unaffected, %3d run  %s%s' % (
            what, cached, unaffected, len(cacheable) - cached - unaffected, 'ok' if not wrong else 'WRONG: ' + ', '.join(
                '%s %s' % (n, lines[n][1] or 'run') for n in sorted(wrong)),
            '' if last in ('GATE: ok',) or last.startswith('GATE: affected-ok') else '  (%s)' % last), flush=True)
        if wrong:
            bad.append(what)
        return lines

    step('warm-up', lambda n: None)
    step('unchanged', lambda n: True)
    with Change('docs/port.md', lambda t: t + '\nA line for tools/gate_cache_test.py.\n'):
        step('docs only', lambda n: True)
    with Change('src/port/opencol_version.cpp',
                lambda t: t + '\nextern "C" int gate_cache_test(void)\n{\n    return 7;\n}\n'):
        step('source line', lambda n: False)
    with Flags('-fno-unroll-loops'):
        step('build flags', lambda n: not CLANG_BUILD.match(n))
    lines = step('flags back', lambda n: True)
    with Change('src/game/colony/colony.cpp', lambda t: t + '\n// a line for tools/gate_cache_test.py\n'):
        step('comment only', lambda n: not SOURCE.match(n))
    with Change('tests/lockstep/lockstep.py', lambda t: t + '# a line for tools/gate_cache_test.py\n'):
        step('test file', lambda n: not (LOCKSTEP.match(n) or SOURCE.match(n)))
    with Change('tests/rules/test_api.py', lambda t: t + '# a line for tools/gate_cache_test.py\n'):
        step('rules test', lambda n: not (RULES.match(n) or SOURCE.match(n)))
    if a.affected:
        sys.path.insert(0, os.path.join(ROOT, 'tools'))
        import gatecache
        def map_of(n):                          # a wide replay's cursors line is its run's; GCC's, a golden's, the classic replay's
            kind, rec = n.split(' ', 1)
            if kind == 'cursors' and 'wide ' + rec in lines:
                return 'wide ' + rec
            return 'lockstep ' + rec if kind in ('gcc', 'golden') else n
        maps = {n: gatecache.impact_map(map_of(n)) for n in lines if REPLAY.match(n)}
        maps = {n: m for n, m in maps.items() if m}
        plant = planted(maps) if maps else None
        if plant is None:
            print('%-14s no impact maps to plant a change by (tools/gate.py --impact-map)' % 'affected')
            bad.append('affected')
        else:
            name, path, text = plant
            print('%-14s %s (%s), in %d of %d replays\' maps' % ('', name, path, sum(name in m for m in maps.values()),
                                                              len(maps)), flush=True)
            with Change(path, lambda t: text):
                # the replays whose map has it run, the others are unaffected; the rest of the
                # checks on the build run (no map), and so do those that read the source
                step('affected', lambda n: (False if name in maps[n] else 'unaffected') if n in maps else
                     None if n == 'unit-auto' else False, affected=True)
    step('put back', lambda n: True)
    print('gate cache test: ok' if not bad else 'gate cache test: FAILED (%s)' % ', '.join(bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

#!/usr/bin/env python3
"""The rules tests: the game set up, played or called into, and its state asserted.

    build/venv/bin/python tests/rules/run.py --game DIR [NAME...]    every test_* by default

The lockstep proves that the port plays exactly like the original; it cannot test a rule that
differs from the original on purpose, since there is nothing to compare with. A rules test
says what should happen instead: tests/rules/test_*.py hold functions test_NAME(), each of
which starts a Game (game.py) from a seeded new game, runs it to a checkpoint, sets up what it
needs, calls into the game or lets it play on, and asserts the outcome. Each test runs in a
process of its own (the port is one per process). It needs the player's game and nothing else.

NAME is a test's name (test_veteran_soldier_attacks_half_again) or its file's (test_combat). It
ends with `rules: ok` or `rules: FAILED (names)`.
"""
import concurrent.futures
import importlib
import os
import subprocess
import sys
import traceback

HERE = os.path.dirname(os.path.abspath(__file__))
JOBS = int(os.environ.get('OPENCOL_GATE_JOBS') or 4)     # tests at once: under the gate, the slots it holds


def tests():
    """[(module, function)] for every test_* function of every test_*.py here"""
    sys.path.insert(0, HERE)
    out = []
    for f in sorted(os.listdir(HERE)):
        if f.startswith('test_') and f.endswith('.py'):
            mod = importlib.import_module(f[:-3])
            out += [(f[:-3], n) for n in sorted(vars(mod)) if n.startswith('test_') and callable(getattr(mod, n))]
    return out


def run_one(module, name):
    sys.path.insert(0, HERE)
    fn = getattr(importlib.import_module(module), name)
    try:
        fn()
    except AssertionError as e:
        tb = traceback.extract_tb(e.__traceback__)[-1]
        print('FAILED: %s (%s:%d)' % (e or 'assertion', os.path.basename(tb.filename), tb.lineno))
        return 1
    except Exception as e:
        print('FAILED: %s: %s' % (type(e).__name__, e))
        return 1
    print('ok')
    return 0


def main(argv):
    import argparse
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('names', nargs='*')
    p.add_argument('--game', default=os.environ.get('COLONIZE_DIR'))
    p.add_argument('--one', help=argparse.SUPPRESS)
    a = p.parse_args(argv)
    if not a.game:
        sys.exit('rules: --game DIR (your copy of the game)')
    os.environ['COLONIZE_DIR'] = a.game
    if a.one:
        return run_one(*a.one.split(':'))
    todo = [(m, n) for m, n in tests() if not a.names or n in a.names or m in a.names]
    if not todo:
        print('rules: no tests')
        return 1

    def one(t):
        cmd = [sys.executable, os.path.abspath(__file__), '--one', '%s:%s' % t, '--game', a.game]
        try:
            r = subprocess.run(cmd, capture_output=True, text=True, timeout=900)
            out = (r.stdout + r.stderr).strip().split('\n')
            return t, r.returncode, out[-1] if out else ''
        except subprocess.TimeoutExpired:
            return t, 124, 'FAILED: no end after 900s'
    bad = []
    with concurrent.futures.ThreadPoolExecutor(JOBS) as ex:
        for (m, n), rc, out in ex.map(one, todo):
            print('%-56s %s' % ('%s.%s' % (m, n), out), flush=True)
            if rc:
                bad.append(n)
    print('rules: ok' if not bad else 'rules: FAILED (%s)' % ', '.join(bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

#!/usr/bin/env python3
"""The gate: does the port still play exactly as the original?

    python3 tools/gate.py --game DIR [--exe VICEROY.EXE] [--quick] [--status] [--coverage] [--gcc [G++]]
                          [--asan] [--write-golden] [--full] [--jobs N] [--no-cache] [--affected]
                          [--fail-fast]
    python3 tools/gate.py --game DIR --impact-map

One line per check, then `GATE: ok` or `GATE: FAILED (names)`. After the build, every check runs
in one pool: those that failed lately first (in any checkout: gate-failures.json, below), then
the longest first; the lines come in the order below whatever order the checks end in. With
--fail-fast the first check that fails is said at once, the others stop (`GATE: FAILED`).

  build      the port compiles (CMake, build/cmake)
  wrap16     tools/wrap16.py has nothing left to write (Microsoft C's 16-bit arithmetic)
  literals   tools/literals.py has nothing left to place (each literal at its function's copy)
  constants  tools/constants.py has nothing left to name (the game's enumerations, by receiver),
             and no more numbers compared with an unnamed receiver than its floor
  format     tools/format.py: the code is in clang-format's layout (.clang-format; skipped without
             the clang-format version it names)
  docs       tools/subsystem_docs.py --check: every source folder's README.md lists its files and
             the functions its headers declare, and nothing that is gone
  api        tools/api_check.py: the features (src/features) reach the game through api.h alone
  unit       tests/unit/diff.py: the per-function differential against the original
  unit-auto  tests/unit/auto.py: the same for every function it can call (tests/unit/auto.txt),
             each function's result kept on its own (below)
  sorts      tests/unit/sorts.py: the sorts that were assembly
  icons      tests/unit/icons.py: every icon of the game's three sheets drawn by both
  lockstep   tests/lockstep/lockstep.py on every recording in build/oracle that has a
             meta.json and checkpoints (--quick: the first 100 checkpoints of each), but those
             tests/oracle/differ_on_purpose.txt names: there OpenCol fixes the original for everyone
  editor     tests/editor/test_editor.py: the map editor's functions, in a library with the game's
  rules      tests/rules/run.py: the rules tests, each a seeded game set up, played or called into,
             and its state asserted (the test a rule option needs: there is no original to match)
  golden-raised  tests/golden/raised.py check: seeded games past the original's limits, hashed
             turn by turn (with --gcc, on GCC's build too)
  asan       with --asan, tools/soak.py --quick: those games on a build with AddressSanitizer and
             UndefinedBehaviorSanitizer (build/asan), no report allowed
  golden     tests/golden/golden.py's check: every golden file's hashes the same at every
             checkpoint. A recording the lockstep replays is checked in the lockstep's own replay
             (lockstep.py --golden: "in the lockstep's replay"); the others, and all with --quick,
             are replayed on their own (the check for those without the recordings; with
             --write-golden, after an identical lockstep, the files are written first)
  canvas     the wide view's canvases draw what the original's DOS ports draw: the port's
             selftest (OPENCOL_CANVAS_SELFTEST, src/port/canvas.cpp) on the game's icons and fonts
  wide       tests/lockstep/lockstep.py --wide 800x600: the map on a larger screen changes no rule
             (every recording with a key script and every third of the others, but
             tests/oracle/wide_classic_only.txt's; --full: every one; --quick: every sixth, 100
             checkpoints)
  switch     tests/lockstep/lockstep.py --wide-switch: the screen's size changed after every
             checkpoint, as the Settings menus change it, changes no rule (every third recording
             with no key script; --full: every one; --quick: every twelfth, 100 checkpoints)
  cursors    tests/lockstep/lockstep.py with the action cursors on (OPENCOL_ACTION_CURSORS,
             src/port/action_cursor.cpp) and their selftest (OPENCOL_CURSOR_SELFTEST): every move a
             recording makes classified before it is made, the memory unchanged by it, the move's
             result the predicted one, and the recording still identical. They are on in every wide
             replay, whose run is both lines; a recording the wide view skips gets a classic replay
             of its own (every third; --full: every one; --quick: every sixth, 100 checkpoints)
  gcc        with --gcc [G++]: the port built with GCC at -O3 (build/gcc; the Linux release's compiler and level,
             which optimizes the 1994 code differently: it once made the Colonopedia hang on Windows, when
             the Windows releases were GCC's too), and
             the lockstep corpus on it. A run that does not end in 15 minutes hangs, and fails.
  world      the world view (src/port/world_view.cpp) in every wide replay, its selftest
             (OPENCOL_WORLD_SELFTEST): the picture it keeps up to date is the one drawn whole, its
             background is its picture where no unit is, and a unit's slide shows and keeps to the
             game's own steps; the replay still identical (it changes no rule)
  harness    every file the checks' scripts read of the tree is in their keys (READS, below)

The unit checks need build/flat (tests/unit/flat.py) and unicorn; the lockstep needs the
recordings (tests/oracle/oracle.py) and the player's game. A check whose inputs are missing is
reported as skipped, not passed.

The machine's cores are one budget for every gate on it (tools/gatecache.py): a check runs while
it holds a slot per core it uses, of $OPENCOL_GATE_SLOTS (the cores but two) shared by all gates
in all checkouts; a gate that has to wait for other gates' checks says so, once.

A check that passed is not run again while nothing it depends on has changed: its line says
`(cached)` where the time was. What it depends on: the build it ran on, by the content of the
library or program (tools/gatecache.py, binary_id: not its time, not the version string), the
recording it replays (every file of it), its scripts' harness (harness(): each script, the
modules it imports of tests/ and tools/, a test's folder, the folders of tests/ it names, what
READS says a module reads of src/ or decomp/), the game's files, build/flat, the Python and its
packages, the system, the environment's switches (OPENCOL_*, PORT_*, LOCKSTEP_*, ...) and the
check's own command. So a change to src/ that leaves the library as it was (a comment, a feature
of another program), or to a test, a tool, the docs, reuses every replay. The checks that read
the source itself (wrap16, constants, format, docs, api, literals) depend on all of src/, tests/,
tools/, third_party/, cmake/, decomp/ and CMakeLists.txt (but the .md files). unit-auto keeps
each function's result: its key is auto.py's harness without auto.txt and the subsystems'
headers, but the function's own line of each. Only results that passed are kept, in a folder of
the user's that every checkout shares; --no-cache runs every check again.

--affected also reuses a passed result whose run executed nothing that changed: its line says
`(unaffected)`. What a run executed is its impact map (`--impact-map`: every replay a --full gate
makes, and every unit-auto function alone, on build/cov, a build with clang's profiling; the
functions each counted, kept in the cache folder). Its key has, instead of the whole build,
tools/impact.py's hash of those functions' own code in this build (each from its object file,
by its relocations' names, so the rest of the library moving does not change it), of the data
and the compiler's fragments they reach, and of the static constructors. A map says what a run
executed when it was made: a change that makes the run execute other code is unseen by it,
until the map is made again (run --impact-map after a merge, or nightly). So --affected is for
while you work: its end is `GATE: affected-ok (...)`, never `GATE: ok`, which is a merge's.
Every gate keeps its passes under both keys, so --affected after any gate reuses them.
"""
import ast
import glob
import hashlib
import json
import os
import re
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gatecache                        # noqa: E402
import impact                           # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
JOBS = gatecache.default_slots()        # checks at once (each a process, most one core): --jobs
PY = os.path.join(ROOT, 'build', 'venv', 'bin', 'python')
LIBNAME = 'libport.dylib' if sys.platform == 'darwin' else 'libport.so'
GOLDEN = 'golden| '                     # golden.py's and lockstep.py --golden's lines of the golden check
SLOTS = None                            # the machine's CPU budget (main)


# What a check's scripts read of the tree besides their Python modules and their own folders
# (harness()): a module named here, the paths after it (glob patterns). A module that names src/,
# decomp/, cmake/ or third_party/ and is not here fails the gate's "harness" line, since its
# checks' keys would not see those files change.
# the recordings in which OpenCol differs from the original on purpose, a fix for everyone: none
# is replayed (tests/oracle/differ_on_purpose.txt, a line each with the reason)
DIFFER_ON_PURPOSE = {l.split()[0] for l in open(os.path.join(ROOT, 'tests', 'oracle', 'differ_on_purpose.txt'))
                     if l.strip() and not l.startswith('#')}

READS = {
    'tests/oracle/oracle.py': ['decomp'],
    'tests/unit/flat.py': ['decomp'],
    'tests/lockstep/randdiff.py': ['decomp'],
    'tests/golden/golden.py': ['src/include/dgroup.h', 'src/include/records.h'],
    'tests/rules/game.py': ['src/port/questions.h', 'src/include/game'],
    'tests/rules/test_cursors.py': ['src/port/cursors'],
    'tests/rules/test_combat_detail.py': ['src/port/combat_detail.h'],
    'tools/gamesrc.py': ['src/game/*/*.h'],     # declarations(): the subsystems' headers
    'tools/wrap16.py': ['src/include/**/*.h', 'src/port/**/*.h'],
    'tools/constants.py': ['src/include/game'],
    'tests/rules/layout.py': ['src/include/records.h', 'src/include/dgroup.h', 'src/port/mem.h'],
}
# Modules that only name a difference once a check has failed (a save's fields, by the headers):
# what they import and read cannot make a check pass or fail, so it is not followed
DESCRIBE = {'tests/golden/savediff.py'}
TREE_WORD = re.compile(r"""['"](?:src|decomp|third_party)(?:['"]\s*[,)]|/[\w./*]*['"])""")   # 'src', or 'src/x.h'
TESTS_DIR = re.compile(r"""['"]tests['"],\s*['"](\w+)['"]""")   # os.path.join(ROOT, 'tests', 'scenarios')
HARNESS_PROBLEMS = set()                # modules that read the tree where READS does not say


def modules():
    """{module name: [its files]}: the tests' and the tools' Python modules, as the scripts import them"""
    out = {}
    for f in glob.glob(os.path.join(ROOT, 'tests', '**', '*.py'), recursive=True) + \
            glob.glob(os.path.join(ROOT, 'tools', '*.py')):
        out.setdefault(os.path.basename(f)[:-3], []).append(os.path.relpath(f, ROOT))
    return out


def harness(scripts, skip=()):
    """the files a check's scripts depend on, besides what the build is: each script and every
    module it imports (of tests/ and tools/), a test's whole folder (its data, the modules it
    imports by name), the folders of tests/ it names, and what READS says each module reads;
    the files in skip left out"""
    mods = modules()
    seen, todo, paths = set(), list(scripts), set()
    while todo:
        rel = todo.pop()
        if rel in seen:
            continue
        seen.add(rel)
        parts = rel.split('/')
        if not rel.endswith('.py'):             # a file it reads (canvas's key script)
            paths.add(rel)
            continue
        text = open(os.path.join(ROOT, rel)).read()
        if parts[0] == 'tests':                 # the folder; with a script that imports by name
            paths.add('/'.join(parts[:2]))      # (tests/rules/run.py its tests), every module in it too
            if rel in scripts and 'importlib' in text:
                todo += [os.path.relpath(f, ROOT) for f in glob.glob(os.path.join(ROOT, *parts[:2], '**', '*.py'),
                                                                     recursive=True)]
        else:
            paths.add(rel)
        if rel in DESCRIBE:
            continue
        if rel in READS:
            for pat in READS[rel]:
                paths.update(os.path.relpath(f, ROOT) for f in glob.glob(os.path.join(ROOT, pat), recursive=True))
        elif TREE_WORD.search(text):
            HARNESS_PROBLEMS.add(rel)
        paths.update('tests/' + d for line in text.split('\n') if 'sys.path' not in line
                     for d in TESTS_DIR.findall(line) if os.path.isdir(os.path.join(ROOT, 'tests', d)))
        for node in ast.walk(ast.parse(text)):
            if isinstance(node, ast.Import):
                names = [x.name for x in node.names]
            elif isinstance(node, ast.ImportFrom) and node.module and not node.level:
                names = [node.module]
            else:
                continue
            for n in names:
                todo += mods.get(n.split('.')[0], [])
    files = []
    for p in sorted(paths):
        full = os.path.join(ROOT, p)
        if os.path.isfile(full):
            files.append(p)
            continue
        for d, dirs, names in os.walk(full):       # as gatecache.Hashes.tree walks
            dirs[:] = sorted(x for x in dirs if x not in ('__pycache__', '.git', 'build'))
            files += [os.path.relpath(os.path.join(d, n), ROOT) for n in sorted(names)
                      if not n.endswith(('.md', '.pyc')) and n != '.DS_Store']
    return [f for f in files if f not in set(skip)]


STOP = threading.Event()                # --fail-fast: a check failed, the others stop
STOPPED = ('not run: another check failed first (--fail-fast)',)    # their result: no line
PROCS = set()                           # the checks' processes that run, for STOP to end
PROCS_LOCK = threading.Lock()


class Stopped(Exception):
    """a check ended, or never began, because another failed first (--fail-fast)"""


def run(cmd, timeout=7200, env=None):
    """(exit code, the output's last line, seconds, the whole output); Stopped after --fail-fast's stop"""
    if STOP.is_set():
        raise Stopped()
    t = time.time()
    p = subprocess.Popen(cmd, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env)
    with PROCS_LOCK:
        PROCS.add(p)
    try:
        out, err = p.communicate(timeout=timeout)
    except subprocess.TimeoutExpired:
        p.kill()
        p.communicate()
        return 124, 'no end after %ds: it hangs' % timeout, time.time() - t, ''
    finally:
        with PROCS_LOCK:
            PROCS.discard(p)
    if STOP.is_set() and p.returncode < 0:
        raise Stopped()
    out = (out + err).strip()
    return p.returncode, out.split('\n')[-1] if out else '', time.time() - t, out


def stop_all():
    STOP.set()
    with PROCS_LOCK:
        for p in PROCS:
            p.kill()


# The checks that failed lately, by their lines' names: they run first (the change that broke
# them is most likely still being fixed), in every checkout (the cache folder's gate-failures.json)
FAILURES = os.path.join(gatecache.cache_dir(), 'gate-failures.json')
LATELY = 7 * gatecache.DAY


def failures():
    """{check's name: when it last failed}"""
    try:
        with open(FAILURES) as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def failed_now(names):
    """add to the ledger (merged with what other gates wrote meanwhile; older ones forgotten)"""
    if not names:
        return
    with gatecache.locked(FAILURES + '.lock'):
        cur = failures()
        now = time.time()
        cur = {k: v for k, v in cur.items() if now - v < gatecache.KEEP_DAYS * gatecache.DAY}
        cur.update({n: now for n in names})
        gatecache.write_json(FAILURES, cur)


def find_gcc():
    """a GCC to build the port with (g++-15 .. g++-12, or g++ when it is GCC), or None"""
    import shutil
    for c in ('g++-15', 'g++-14', 'g++-13', 'g++-12', 'g++'):
        if shutil.which(c):
            v = subprocess.run([c, '--version'], capture_output=True, text=True).stdout
            if 'Free Software Foundation' in v:
                return c
    return None


def golden_out(out):
    """the golden check's lines in a process's output (golden.py --one, lockstep.py --golden), or None"""
    lines = [x[len(GOLDEN):] for x in out.split('\n') if x.startswith(GOLDEN)]
    return lines or None


def main(argv):
    global SLOTS
    import argparse
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('--game', default=os.environ.get('COLONIZE_DIR'))
    p.add_argument('--exe')
    p.add_argument('--quick', action='store_true')
    p.add_argument('--full', action='store_true',
                   help='the wide and switch replays on every recording, not a sample (before a merge)')
    p.add_argument('--status', action='store_true', help='write STATUS.md')
    p.add_argument('--coverage', action='store_true', help='count the functions the lockstep corpus executes')
    p.add_argument('--write-golden', action='store_true',
                   help='after an identical lockstep, write the golden hashes (tests/golden) from this tree')
    p.add_argument('--gcc', nargs='?', const='', metavar='G++',
                   help="also build the port with GCC (the Linux release's compiler) and run the lockstep corpus on it")
    p.add_argument('--asan', action='store_true',
                   help='also play the raised games on a build with AddressSanitizer and UBSan (tools/soak.py --quick)')
    p.add_argument('--jobs', type=int, default=JOBS,
                   help='checks run at once, at most (default: %d, the machine\'s slots, OPENCOL_GATE_SLOTS)' % JOBS)
    p.add_argument('--no-cache', action='store_true', help='run every check, none taken from an earlier pass')
    p.add_argument('--affected', action='store_true',
                   help='also take a passed result whose run executed no code that changed (its impact map): '
                        'quick while you work, never a merge\'s gate')
    p.add_argument('--fail-fast', action='store_true', help='stop at the first check that fails')
    p.add_argument('--impact-map', action='store_true',
                   help='run every replay and unit-auto function on a profiling build (build/cov) and keep what '
                        'each executed, for --affected')
    a = p.parse_args(argv)
    if a.impact_map:                            # every recording a gate can replay, the default build only
        a.full, a.quick, a.gcc, a.asan, a.write_golden = True, False, None, False, False
    py = PY if os.path.exists(PY) else sys.executable
    results = []
    details = {}
    SLOTS = slots = gatecache.Slots()
    store = gatecache.Results(use=not a.no_cache)
    hashes = gatecache.Hashes()
    exe = a.exe or (os.path.join(a.game, 'VICEROY.EXE') if a.game else None)

    reused = {'cached': 0, 'unaffected': 0}

    def report(name, ok, detail, secs=0.0, cached=False):
        """a check's line; cached: False (it ran), 'cached' (its key's pass) or 'unaffected' (--affected)"""
        results.append((name, ok))
        details[name] = detail
        how = 'cached' if cached is True else cached
        if how:
            reused[how] += 1
        print('%-28s %-7s %s%s' % (name, {True: 'ok', False: 'FAILED', None: 'skipped'}[ok], detail,
                                   '  (%s)' % how if how else '  (%.0fs)' % secs if secs else ''), flush=True)

    def build(bdir, configure, target=(), weight=4):
        """configure and build bdir with as many jobs as slots it holds: (exit code, last line, seconds)"""
        with slots.take(weight) as w:
            rc, last, secs, _ = run(['cmake', '-S', ROOT, '-B', bdir] + configure)
            if rc == 0:
                rc, last, secs2, _ = run(['cmake', '--build', bdir] + list(target) + ['-j', str(w)])
                secs += secs2
        return rc, last, secs

    rc, last, secs = build(os.path.join(ROOT, 'build', 'cmake'), ['-DCMAKE_BUILD_TYPE=RelWithDebInfo'])
    report('build', rc == 0, '' if rc == 0 else last, secs)
    if rc != 0:
        print('GATE: FAILED (build)')
        return 1
    os.environ['OPENCOL_PREBUILT'] = '1'        # the checks run beside each other: none builds again

    # What every check's result depends on (the module's docstring), hashed once here; then each
    # check's key adds its builds, its recording or all of them, and its command.
    oracle = os.path.join(ROOT, 'build', 'oracle')
    names = sorted(n for n in (os.listdir(oracle) if os.path.isdir(oracle) else [])
                   if os.path.exists(os.path.join(oracle, n, 'meta.json'))
                   and os.path.exists(os.path.join(oracle, n, 'CKPT.BIN.gz'))
                   and n not in DIFFER_ON_PURPOSE)
    flat = os.path.join(ROOT, 'build', 'flat')
    base = {'gate': 1,
            'source': hashes.tree(ROOT, ['src', 'tests', 'tools', 'third_party', 'cmake', 'CMakeLists.txt',
                                         '.clang-format', 'decomp']),
            'game': hashes.tree(a.game) if a.game and os.path.isdir(a.game) else None,
            'exe': hashes.file(exe) if exe and os.path.exists(exe) else None,
            'flat': hashes.tree(flat) if os.path.isdir(flat) else None,
            'python': gatecache.python_id(py), 'platform': gatecache.platform_id(),
            'env': gatecache.environment()}
    recording = {n: hashes.tree(os.path.join(oracle, n)) for n in os.listdir(oracle)
                 if os.path.isdir(os.path.join(oracle, n))} if os.path.isdir(oracle) else {}
    all_recordings = gatecache.Results.key(sorted(recording.items()))
    # A check that runs a build (the unit checks, the replays, the rules) depends on the tree only
    # through that build, by its content, and through its own scripts (harness()): not on the rest
    # of src/ and tests/, so a change to a test, a tool or a feature another build has, reuses it
    base_run = {k: v for k, v in base.items() if k != 'source'}
    harness_keys = {}

    def harness_key(scripts, skip=()):
        k = (tuple(scripts), tuple(skip))
        if k not in harness_keys:
            harness_keys[k] = hashes.tree(ROOT, harness(scripts, skip)) if scripts or skip else None
        return harness_keys[k]
    harness_key(['tests/lockstep/lockstep.py'])     # hashed here, before the checks' threads
    hashes.save()
    bins = {}                                   # what was built, by content (gatecache.binary_id)
    cmake_dir = os.path.join(ROOT, 'build', 'cmake')
    bins['port'] = gatecache.binary_id(os.path.join(cmake_dir, LIBNAME))
    bins['headless'] = gatecache.binary_id(os.path.join(cmake_dir, 'opencol-headless'))
    bins['mapedit_test'] = gatecache.binary_id(os.path.join(cmake_dir, LIBNAME.replace('port', 'mapedit_test')))
    import shutil
    fmt = os.environ.get('CLANG_FORMAT') or shutil.which('clang-format')     # tools/format.py's
    bins['clang-format'] = gatecache.Results.key([os.path.realpath(fmt), subprocess.run(
        [fmt, '--version'], capture_output=True, text=True).stdout]) if fmt else None

    def shown(x):                               # a command's word, the same in every checkout
        return {py: '<python>', sys.executable: '<python3>', a.game: '<game>', exe: '<exe>'}.get(
            x, x.replace(ROOT, '.'))

    builds = {'port': os.path.join(ROOT, 'build', 'cmake'), 'gcc': os.path.join(ROOT, 'build', 'gcc')}
    parsed = {}                                 # a build's atoms (tools/impact.py), read once
    parsed_lock = threading.Lock()

    def executed(name, binary):
        """the key of what the check's impact map says it executed, in this build; or None"""
        functions = gatecache.impact_map(name)
        if not functions or binary not in builds:
            return None
        with parsed_lock:
            if binary not in parsed:
                parsed[binary] = impact.Build(builds[binary])
            b = parsed[binary]
            return b.executed_key(functions) if b.ok else None

    def key_of(cmd, deps, scripts=None, imap=None, skip=()):
        """a function giving the check's key once its builds are made, or None (not cached): its
        command, its dependencies' identities (bins' names, 'recording NAME', 'recordings'), and
        the whole tree, or with scripts, only those scripts' harness (harness()). Its .impact is the
        key of --affected: the same but for the build imap = (map name, build) names, which is
        there by what the map says the check executed of it (tools/impact.py)"""
        if deps is None:
            return None
        hk = harness_key(scripts, skip) if scripts is not None else None

        def ids():
            out = []
            for d in deps:
                v = (recording.get(d.split(' ', 1)[1]) if d.startswith('recording ') else
                     all_recordings if d == 'recordings' else bins.get(d))
                if v is None:
                    return None                 # something it reads is not there: run it
                out.append([d, v])
            return out

        def key():
            i = ids()
            if i is None:
                return None
            if scripts is None:
                return gatecache.Results.key([base, [shown(x) for x in cmd], i])
            return gatecache.Results.key([base_run, hk, [shown(x) for x in cmd], i])

        def impact_key():
            i = ids()
            if imap is None or i is None:
                return None
            ek = executed(*imap)
            if ek is None:
                return None
            return gatecache.Results.key(['impact', base_run, hk, [shown(x) for x in cmd],
                                          [x for x in i if x[0] != imap[1]], imap[0], ek])
        key.impact = impact_key
        return key

    say = threading.Lock()

    def job(fn, weight=1, key=None, after=None, keep=lambda r: r[0] == 0, failed=lambda r: r[0] != 0, name=None):
        """a check's work: wait for what it needs (after: False = no line), then its passed result
        if one is cached under its key (or with --affected, under its impact key), else the slots
        it uses and its run (fn(slots held)). A pass is kept under both keys. A failure (failed(r))
        with --fail-fast stops every other check: theirs is STOPPED"""
        def work():
            if after is not None and not after():
                return None
            k = key() if key else None
            impact_key = getattr(key, 'impact', None)
            hit, how = (store.get(k) if k else None), 'cached'
            if not hit and a.affected and impact_key:
                ik = impact_key()
                hit, how = (store.get(ik) if ik else None), 'unaffected'
            if hit and how == 'cached' and impact_key:     # a pass from before its impact map was made
                ik = impact_key()
                if ik and not store.get(ik):
                    store.put(ik, hit)
            if hit:
                return tuple(hit['result']) + (how,)
            try:
                with slots.take(weight) as w:
                    if STOP.is_set():
                        return STOPPED
                    r = fn(w)
            except Stopped:
                return STOPPED
            if keep(r):
                value = {'result': list(r), 'when': time.strftime('%Y-%m-%d %H:%M:%S'), 'root': ROOT}
                if k:
                    store.put(k, value)
                ik = impact_key() if impact_key else None
                if ik:
                    store.put(ik, value)
            elif a.fail_fast and failed(r) and not STOP.is_set():
                stop_all()
                with say:
                    print('%-28s %-7s %s  (--fail-fast: the other checks stop)' % (name or 'a check', 'FAILED', r[1]),
                          flush=True)
            return tuple(r) + (False,)
        return work

    def env_jobs(env, w):
        """the environment a check runs in: the slots it holds, which its own pool uses (OPENCOL_GATE_JOBS)"""
        return dict(env or os.environ, OPENCOL_GATE_JOBS=str(w))

    import concurrent.futures
    # Every check is queued first, each with what it costs (seconds, roughly), in the order its
    # lines are printed; then they run in one pool, the longest first, and the lines come in order.
    checks = []                                 # [cost, work or None, its lines (from work's result)]
    check_name = {}                             # id(check) -> its line's name: the failures ledger's
    replays = []                                # (impact map name, command, env): --impact-map's runs

    def check(cost, work, lines, name=None):
        checks.append([cost, work, lines])
        check_name[id(checks[-1])] = name

    def command(name, cost, cmd, ok=lambda rc: rc == 0, weight=1, deps=None, timeout=7200, env=None, after=None,
                scripts=None, imap=None):
        work = job(lambda w: run(cmd, timeout=timeout, env=env_jobs(env, w)), weight,
                   key_of(cmd, deps, scripts, imap), after, failed=lambda r: ok(r[0]) is False, name=name)
        check(cost, work, lambda r: r is not None and report(name, ok(r[0]), r[1], r[2], r[4]), name)
        if imap:
            replays.append((imap[0], cmd, env))

    def skipped(name, why):
        check(0, None, lambda r: report(name, None, why))

    clangs = max(1, slots.n // 2)               # wrap16 and constants run a clang per slot they hold
    command('wrap16', 20, [sys.executable, 'tools/wrap16.py', '--check'], weight=clangs)
    # the map editor's code beside the game's (tests/editor; skipped where SDL3 is not)
    command('editor', 2, [py, 'tests/editor/test_editor.py'] + (['--game', a.game] if a.game else []),
            deps=['mapedit_test', 'port', 'recordings'], scripts=['tests/editor/test_editor.py'])
    command('constants', 20, [sys.executable, 'tools/constants.py', '--check'], weight=clangs)
    command('format', 1, [sys.executable, 'tools/format.py', '--check'], ok=lambda rc: {0: True, 2: None}.get(rc, False),
            deps=['clang-format'])
    command('docs', 1, [sys.executable, 'tools/subsystem_docs.py', '--check'])
    command('api', 1, [sys.executable, 'tools/api_check.py'])
    if exe and os.path.exists(exe):
        command('literals', 1, [sys.executable, 'tools/literals.py', '--exe', exe, '--check'], deps=[])
    else:
        skipped('literals', 'no VICEROY.EXE (--game or --exe)')

    have_flat = os.path.exists(os.path.join(ROOT, 'build', 'flat', 'FLAT.EXE'))
    units = [('unit', [py, 'tests/unit/diff.py'], 13), ('sorts', [py, 'tests/unit/sorts.py'], 1)]
    for name, cmd, cost in units:
        if not have_flat:
            skipped(name, 'no build/flat/FLAT.EXE (tests/unit/flat.py)')
        else:
            command(name, cost, cmd, deps=['port', 'recordings'], scripts=[cmd[1]])
    # unit-auto: about 500 functions, each in the emulator. Each function's pass is kept on its own,
    # by its key: auto.py's harness, the function's own lines of auto.txt and of its header (not the
    # whole files), the states' recordings and the build; with --affected, what its impact map says
    # it executed of the build. The others run, in slices run at once (auto.py NAME..., --json)
    auto_names = []
    if not have_flat:
        skipped('unit-auto', 'no build/flat/FLAT.EXE (tests/unit/flat.py)')
    else:
        sys.path.insert(0, os.path.join(ROOT, 'tests', 'unit'))
        import auto
        import gamesrc
        auto_names = auto.listed()
        auto_lines = {l.split('\t')[0]: l.rstrip('\n') for l in open(auto.LIST) if '\t' in l and not l.startswith('#')}
        declared = {}
        for line in gamesrc.declarations():
            m = re.match(r'.*?\b(\w+)\(.*\);\s*$', line)
            if m:
                declared.setdefault(m.group(1), line.strip())
        auto_harness = harness_key(['tests/unit/auto.py'], ['tests/unit/auto.txt'] +
                                   [os.path.relpath(h, ROOT) for h in gamesrc.headers()])
        auto_states = [n for n, _ in auto.STATES]

        def auto_key(f, affected=False):
            ids = [recording.get(n) for n in auto_states]
            if None in ids or not bins.get('port'):
                return None
            parts = ['unit-auto', base_run, auto_harness, f, auto_lines.get(f), declared.get(f), ids]
            if not affected:
                return gatecache.Results.key(parts + [bins['port']])
            ek = executed('unit-auto ' + f, 'port')
            return gatecache.Results.key(['impact'] + parts + [ek]) if ek else None

        verdicts, reuse, todo = {}, {'cached': 0, 'unaffected': 0}, []
        for f in auto_names:
            k = auto_key(f)
            hit, how = (store.get(k) if k else None), 'cached'
            if not hit and a.affected:
                k = auto_key(f, True)
                hit, how = (store.get(k) if k else None), 'unaffected'
            elif hit:                           # a pass from before its impact map was made
                ik = auto_key(f, True)
                if ik and not store.get(ik):
                    store.put(ik, hit)
            if hit:
                verdicts[f] = hit['result']
                reuse[how] += 1
            else:
                todo.append(f)
        nshards = max(1, min(a.jobs, 8, (len(todo) + 19) // 20))
        auto_shards = []
        for k in range(nshards):
            part = todo[k::nshards]
            if not part:
                continue
            cmd = [py, 'tests/unit/auto.py', '--json'] + part

            def shard(w, cmd=cmd):
                rc, last, secs, out = run(cmd, env=env_jobs(None, w))
                got = next((json.loads(x[len('json| '):]) for x in out.split('\n') if x.startswith('json| ')), {})
                for f, v in got.items():
                    if v.startswith('agrees'):
                        value = {'result': v, 'when': time.strftime('%Y-%m-%d %H:%M:%S'), 'root': ROOT}
                        for kk in (auto_key(f), auto_key(f, True)):
                            if kk:
                                store.put(kk, value)
                return rc, last, secs, got
            check(len(part) * 95 / 489 + 1, job(shard, keep=lambda r: False, name='unit-auto'), lambda r: None,
                  'unit-auto')
            auto_shards.append(checks[-1])

        def auto_report(r):
            res, secs, crashed = dict(verdicts), 0.0, None
            for c in auto_shards:
                g = c[3].result()
                if g is STOPPED:
                    return
                res.update(g[3])
                secs += g[2]
                if g[0] != 0 and all(v.startswith('agrees') for v in g[3].values()):
                    crashed = g[1]              # it ended without the verdict that failed it
            bad = sorted(f for f, v in res.items() if not v.startswith('agrees'))
            missing = [f for f in auto_names if f not in res]
            detail = '%d function(s) checked, %d differ' % (len(res), len(bad))
            if missing or crashed:
                detail += '; %d with no verdict: %s' % (len(missing), crashed or 'no result')
            if todo and (reuse['cached'] or reuse['unaffected']):
                detail += ' (%d ran; %d cached, %d unaffected)' % (len(todo), reuse['cached'], reuse['unaffected'])
            how = False if todo else 'unaffected' if reuse['unaffected'] else 'cached'
            report('unit-auto', not bad and not missing and not crashed, detail, secs, how)
            for f in bad:
                print('%-28s %s %s' % ('', f, res[f]), flush=True)
        check(0, None, auto_report)
    if not have_flat or not a.game:
        skipped('icons', 'no build/flat/FLAT.EXE or no game directory (--game)')
    else:
        command('icons', 2, [py, 'tests/unit/icons.py', '--game', a.game] + (['--exe', a.exe] if a.exe else []),
                deps=['port', 'recordings'], scripts=['tests/unit/icons.py'])

    if not a.game or not names:
        skipped('lockstep', 'no game directory (--game) or no recordings in build/oracle')

    def length(n):
        """a recording's replay time, roughly: its checkpoints' size (MB) is about a second's run"""
        return os.path.getsize(os.path.join(oracle, n, 'CKPT.BIN.gz')) / 1e6

    def lockstep_cmd(n, extra=()):
        cmd = [py, 'tests/lockstep/lockstep.py', n, '--game', a.game, '--no-build'] + list(extra)
        if a.exe:
            cmd += ['--exe', a.exe]
        if a.quick:
            cmd += ['--limit', '100']
        return cmd

    def lockstep(kind, n, factor, extra=(), timeout=7200, env=None):
        command('%s %s' % (kind, n), factor * length(n), lockstep_cmd(n, extra), timeout=timeout, env=env,
                deps=['port', 'recording ' + n], scripts=LOCKSTEP, imap=('%s %s' % (kind, n), 'port'))
    LOCKSTEP = ['tests/lockstep/lockstep.py']
    corpus = [n for n in (names if a.game else [])
              if not (lambda m: m.get('randlog') or m.get('trace'))(json.load(open(os.path.join(oracle, n, 'meta.json'))))
              and not n.endswith(('_r', '_t'))]   # recordings made for tracing are not the corpus

    # the golden hashes (tests/golden): the port's own state at every checkpoint, which anyone
    # with the game can check, recordings or not; --write-golden makes them after a green lockstep
    golden_cmd = [py, 'tests/golden/golden.py', '--game', a.game or ''] + (['--exe', a.exe] if a.exe else [])
    golden_names = sorted(f[:-5] for f in os.listdir(os.path.join(ROOT, 'tests', 'golden'))
                          if f.endswith('.json') and f[:-5] not in DIFFER_ON_PURPOSE)

    def golden_alone(n):
        """golden.py's check of one recording, in a replay of its own: (exit code, its lines)"""
        rc, last, secs, out = run(golden_cmd[:2] + ['check', n, '--one'] + golden_cmd[2:], timeout=1800)
        return rc, golden_out(out) or ['no result: %s' % (last or 'exit %d' % rc)], secs

    def golden_ok(lines):
        return None if lines[0].startswith('skipped') else lines[0].startswith('identical')

    # A recording with a golden file is checked against it in the lockstep's own replay
    # (lockstep.py --golden: the same hashes, golden.py's own functions), not replayed again; with
    # --quick the lockstep replays only the start, and --write-golden checks after writing.
    merge = bool(a.game) and not a.quick and not a.write_golden
    golden_of = {}                              # recording -> the check whose result has its golden lines
    plain = []                                  # the lockstep's checks: --write-golden waits for them
    for n in corpus:
        if merge and n in golden_names:
            cmd = lockstep_cmd(n, ['--golden'])

            def both(w, cmd=cmd, n=n):
                rc, last, secs, out = run(cmd)
                lines, alone = golden_out(out), False
                if lines is None or lines[0].startswith('apart:'):
                    # not checked in this replay (its start is not the recording's, or the run
                    # ended before): golden.py's own replay
                    _, lines, gsecs = golden_alone(n)
                    secs, alone = secs + gsecs, True
                return rc, last, secs, {'golden': lines, 'alone': alone}
            check(length(n), job(both, key=key_of(cmd, ['port', 'recording ' + n], LOCKSTEP, ('lockstep ' + n, 'port')),
                                 keep=lambda r: r[0] == 0 and golden_ok(r[3]['golden']) is True,
                                 failed=lambda r: r[0] != 0 or golden_ok(r[3]['golden']) is False,
                                 name='lockstep ' + n),
                  lambda r, n=n: report('lockstep %s' % n, r[0] == 0, r[1], r[2], r[4]), 'lockstep ' + n)
            golden_of[n] = checks[-1]
            replays.append(('lockstep ' + n, lockstep_cmd(n), None))
        else:
            lockstep('lockstep', n, 1)
        plain.append(checks[-1])

    # the rules tests (tests/rules): a game set up, played or called into, and its state asserted
    if not a.game:
        skipped('rules', 'no game directory (--game)')
    else:
        command('rules', 4, [py, 'tests/rules/run.py', '--game', a.game], weight=4, deps=['port', 'recordings'],
                scripts=['tests/rules/run.py'])
        # games past the original's limits, hashed turn by turn (tests/golden/raised.py): no
        # original to compare with, so their own hashes keep them from changing unnoticed
        command('golden-raised', 2, [py, 'tests/golden/raised.py', 'check', '--game', a.game],
                deps=['port', 'recordings'], scripts=['tests/golden/raised.py'])
        if a.asan:                              # the raised games on a sanitized build (its own)
            asan_built = {}

            def asan_build():
                with slots.take(4) as w:
                    asan_built['result'] = run([py, 'tools/soak.py', '--build-only'], env=env_jobs(None, w))
                asan_built['id'] = gatecache.binary_id(os.path.join(ROOT, 'build', 'asan', LIBNAME)) \
                    if asan_built['result'][0] == 0 else None
            asan_builder = threading.Thread(target=asan_build)
            asan_builder.start()

            def asan_ok():
                asan_builder.join()
                return True
            asan_cmd = [py, 'tools/soak.py', '--game', a.game, '--quick', '--no-build']

            def asan(w):
                if asan_built['result'][0] != 0:
                    return asan_built['result']
                return run(asan_cmd, timeout=3600, env=env_jobs(None, w))
            key = key_of(asan_cmd, ['asan', 'recordings'], ['tools/soak.py'])
            check(5, job(asan, key=lambda: (bins.update(asan=asan_built['id']), key())[1], after=asan_ok, name='asan'),
                  lambda r: report('asan', r[0] == 0, r[1], r[2], r[4]), 'asan')

    def golden_lines(out):
        for line in out.strip().split('\n'):
            if line.startswith('golden:'):
                continue
            if line.startswith(' '):            # what a differing recording found: its parts, saves
                print('%-28s %s' % ('', line[25:]), flush=True)   # golden.py's indent, kept
                continue
            n, _, msg = line.partition(' ')
            msg = msg.strip()
            report('golden %s' % n, None if msg.startswith('skipped') else msg.startswith('identical'), msg)

    def golden_check():
        with slots.take(4) as w:
            return subprocess.run(golden_cmd[:2] + ['check'] + golden_cmd[2:], cwd=ROOT, capture_output=True,
                                  text=True, timeout=7200, env=env_jobs(None, w)).stdout
    if a.write_golden and a.quick:
        check(0, None, lambda r: report('golden write', False, 'not written: --quick proves only the first checkpoints', 0))
    elif a.write_golden and a.game and corpus:
        def golden_write():                     # after the lockstep, and only when it is identical
            if not all(c[3].result()[0] == 0 for c in plain):
                return None, golden_check() if golden_names else None
            with slots.take(4) as w:
                written = run(golden_cmd[:2] + ['write'] + golden_cmd[2:], env=env_jobs(None, w))
            have = any(f.endswith('.json') for f in os.listdir(os.path.join(ROOT, 'tests', 'golden')))
            return written, golden_check() if have else None

        def golden_write_lines(r):
            if r[0] is None:
                report('golden write', False, 'not written: the lockstep is not identical everywhere', 0)
            else:
                report('golden write', r[0][0] == 0, r[0][1], r[0][2])
            if r[1] is None:
                report('golden', None, 'no golden files in tests/golden (--write-golden makes them)')
            else:
                golden_lines(r[1])
        check(-1, golden_write, golden_write_lines)   # queued last: it waits for the lockstep
    if a.write_golden and a.game and corpus and not a.quick:
        pass                                    # golden_write checks them after writing
    elif not a.game:
        skipped('golden', 'no game directory (--game)')
    elif not golden_names:
        skipped('golden', 'no golden files in tests/golden (--write-golden makes them)')
    else:
        for n in golden_names:
            if n not in golden_of:              # no recording here, or --quick: a replay of its own
                gcmd = golden_cmd[:2] + ['check', n, '--one'] + golden_cmd[2:]
                check(0.5 * length(n) if n in names else 1,
                      job(lambda w, n=n: (lambda rc, lines, secs: (rc, lines[0], secs, {'golden': lines, 'alone': True}))(
                          *golden_alone(n)), key=key_of(gcmd, ['port'] + (['recording ' + n] if n in names else []),
                                                        ['tests/golden/golden.py'],
                                                        ('lockstep ' + n, 'port') if n in names else None),
                          keep=lambda r: golden_ok(r[3]['golden']) is True,
                          failed=lambda r: golden_ok(r[3]['golden']) is False, name='golden ' + n), lambda r: None,
                      'golden ' + n)
                golden_of[n] = checks[-1]

        def golden_report(r):                   # every golden file's line, in the order of their names
            for n in golden_names:
                g = golden_of[n][3].result()
                if g is None or g is STOPPED:
                    continue
                lines = g[3]['golden'] if isinstance(g[3], dict) else ['no result: %s' % g[1]]
                alone = not isinstance(g[3], dict) or g[3]['alone']
                report('golden %s' % n, golden_ok(lines), lines[0] + ('' if alone else ' (in the lockstep\'s replay)'),
                       0, g[4])
                for x in lines[1:]:
                    print('%-28s %s' % ('', x), flush=True)
        check(0, None, golden_report)

    # the wide view (docs/resolution-plan.md)
    headless = os.path.join(ROOT, 'build', 'cmake', 'opencol-headless')
    if not a.game:
        skipped('canvas', 'no game directory (--game)')
    else:
        def canvas(w):
            import tempfile
            import shutil
            save = tempfile.mkdtemp(prefix='opencol-canvas-')
            keys = open(os.path.join(ROOT, 'tests', 'scenarios', 'human_newgame.keys')).read().strip()
            env = dict(os.environ, OPENCOL_CANVAS_SELFTEST='20000' if a.quick else '200000', OPENCOL_CANVAS_TRAP='1')
            t = time.time()
            r = subprocess.run([headless, '--exe', a.exe or os.path.join(a.game, 'VICEROY.EXE'), '--game', a.game,
                                '--save', save, '--seed', '7', '--resolution', '800x600', '-C:N', '--keys', keys],
                               cwd=ROOT, env=env, capture_output=True, text=True, timeout=3600)
            shutil.rmtree(save, ignore_errors=True)
            return r.returncode, (r.stdout + r.stderr).strip().split('\n')[-1], time.time() - t, ''
        canvas_ok = (lambda r: r[0] == 0 and 'agree' in r[1])
        check(9, job(canvas, key=key_of(['canvas', '--quick' if a.quick else ''], ['headless'],
                                        ['tests/scenarios/human_newgame.keys']),
                     keep=canvas_ok, failed=lambda r: not canvas_ok(r), name='canvas'),
              lambda r: report('canvas', canvas_ok(r), r[1].replace('canvas selftest: ', ''), r[2], r[4]), 'canvas')
    skip = {l.split()[0] for l in open(os.path.join(ROOT, 'tests', 'oracle', 'wide_classic_only.txt'))
            if l.strip() and not l.startswith('#')}
    # A regular gate replays the wide views on a sample, the costliest replays (a wider map draws
    # several times the tiles): every recording with a key script (a player at the map screen,
    # where the display reaches the rules most) and every third of the others. --full replays
    # them all: run it before a merge (CONTRIBUTING.md).
    def scripted(n):
        return bool(json.load(open(os.path.join(oracle, n, 'meta.json'))).get('script'))
    wide = [n for n in corpus if n not in skip]
    unscripted = [n for n in corpus if not scripted(n)]
    if a.quick:
        wide = wide[::6]
        unscripted = unscripted[::12]
    elif not a.full:
        every_third = set(unscripted[::3])
        wide = [n for n in wide if scripted(n) or n in every_third]
        unscripted = unscripted[::3]
    # the action cursors (src/port/action_cursor.cpp): on, they change nothing the lockstep sees, and
    # their classifier agrees with every move made. They are on in every wide replay, which is then
    # both checks (the classifier asks the rules, never the screen: its counts are a classic
    # replay's); the recordings the wide view skips get a classic replay of their own (every third;
    # --full: every one; --quick: every sixth). The switches are in the command, so that its result
    # is cached apart from the plain lockstep's; a mismatch ends the run with exit code 3
    CURSORS = ['env', 'OPENCOL_ACTION_CURSORS=1', 'OPENCOL_CURSOR_SELFTEST=1']
    SELFTEST = 'action cursor selftest:'
    # the world view (src/port/world_view.cpp) in every wide replay too: compared with a picture drawn
    # whole each time it drew, the game's data changed, or the 1000th time the loop came by. Its
    # summary is its verdict (it leaves the exit code to the cursors')
    WORLD = ['OPENCOL_WORLD_SELFTEST=1000']
    WORLD_SELFTEST = 'world view selftest:'
    for n in wide:
        cmd = CURSORS + WORLD + lockstep_cmd(n, ['--wide', '800x600'])

        def wide_cursors(w, cmd=cmd):
            rc, last, secs, out = run(cmd, env=env_jobs(None, w))
            lines = out.split('\n')
            selftest = next((x for x in reversed(lines) if x.startswith(SELFTEST)), None)
            world = next((x for x in reversed(lines) if x.startswith(WORLD_SELFTEST) and 'FAILED' not in x), None)
            failed = next((x for x in lines if x.startswith(WORLD_SELFTEST) and 'FAILED' in x), None)
            verdict = next((x for x in reversed(lines) if x and not x.startswith((SELFTEST, WORLD_SELFTEST))), last)
            return rc, verdict, secs, {'cursors': selftest, 'world': world, 'world_failed': failed}

        def wide_lines(r, n=n):
            if r is None:
                return
            report('wide %s' % n, r[0] in (0, 3) and r[1].startswith('identical'), r[1], r[2], r[4])
            extra = r[3] if isinstance(r[3], dict) else {}
            selftest = extra.get('cursors')
            report('cursors %s' % n, r[0] == 0 and selftest is not None,
                   selftest if r[0] in (0, 3) and selftest else 'in the wide replay: ' + r[1], 0, r[4])
            world, failed = extra.get('world'), extra.get('world_failed')
            ok = world is not None and world.endswith('failures 0')
            report('world %s' % n, ok,
                   (world or '').replace(WORLD_SELFTEST + ' ', '') if ok
                   else failed or world or 'in the wide replay: ' + r[1], 0, r[4])
        check(2.4 * length(n), job(wide_cursors, key=key_of(cmd, ['port', 'recording ' + n], LOCKSTEP, ('wide ' + n, 'port')),
                                   name='wide ' + n), wide_lines, 'wide ' + n)
        replays.append(('wide ' + n, cmd, None))
    for n in unscripted:
        lockstep('switch', n, 2.5, ['--wide-switch', '800x600,original,1067x600,640x480,1001x563'])
    cursor_runs = corpus if a.full else corpus[::6] if a.quick else corpus[::3]
    for n in cursor_runs:
        if n in skip:                           # not in a wide replay
            command('cursors %s' % n, 1.2 * length(n), CURSORS + lockstep_cmd(n),
                    deps=['port', 'recording ' + n], scripts=LOCKSTEP, imap=('cursors ' + n, 'port'))

    # GCC: the releases for Windows are built with it, and it optimizes the 1994 code differently.
    # Its warnings are tools/ci.py's to check (-O2, OPENCOL_WERROR): at -O3 GCC follows the 1994 code's
    # deliberate overruns further and warns about them (-Wstringop-overflow), which is no failure.
    # Its build runs beside the other checks; its lockstep runs wait for it (before they take a slot).
    if a.gcc is not None:
        gxx = a.gcc or find_gcc()
        if not gxx:
            skipped('gcc', 'no GCC found (g++-15 .. g++-12, or --gcc G++)')
        else:
            gbuild = os.path.join(ROOT, 'build', 'gcc')
            gcc = re.sub(r'g\+\+', 'gcc', os.path.basename(gxx))
            built = {}

            def gcc_build():
                built['result'] = build(gbuild, ['-DCMAKE_CXX_COMPILER=' + gxx, '-DCMAKE_C_COMPILER=' + gcc,
                                                 '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON',
                                                 '-DOPENCOL_WERROR=OFF'], ['--target', 'port'])
                bins['gcc'] = gatecache.binary_id(os.path.join(gbuild, LIBNAME)) if built['result'][0] == 0 else None
            builder = threading.Thread(target=gcc_build)
            builder.start()

            def gcc_built():
                builder.join()
                return built['result']
            check(0, gcc_built, lambda r: report('gcc build', r[0] == 0, '%s%s' % (gxx, '' if r[0] == 0 else ': ' + r[1]),
                                                 r[2]))
            glib = os.path.join(gbuild, LIBNAME)
            genv = dict(os.environ, LOCKSTEP_LIB=glib)
            for n in corpus:                    # no build: no lines, as the build's line says
                cmd = lockstep_cmd(n)           # (what it executes: the classic replay's map, in GCC's objects)
                check(1.5 * length(n), job(lambda w, cmd=cmd: run(cmd, timeout=900, env=env_jobs(genv, w)),
                                           key=key_of(cmd, ['gcc', 'recording ' + n], LOCKSTEP, ('lockstep ' + n, 'gcc')),
                                           after=lambda: gcc_built()[0] == 0, name='gcc ' + n),
                      lambda r, n=n: r is not None and report('gcc %s' % n, r[0] == 0, r[1], r[2], r[4]), 'gcc ' + n)

            if a.game:                          # the raised games: the same on GCC's build
                cmd = [py, 'tests/golden/raised.py', 'check', '--game', a.game]
                check(3, job(lambda w: run(cmd, timeout=1800, env=env_jobs(genv, w)),
                             key=key_of(cmd, ['gcc', 'recordings'], ['tests/golden/raised.py']),
                             after=lambda: gcc_built()[0] == 0, name='gcc golden-raised'),
                      lambda r: r is not None and report('gcc golden-raised', r[0] == 0, r[1], r[2], r[4]),
                      'gcc golden-raised')

    # the tree a check's scripts read that its key does not see (READS): no check is trusted then
    check(0, None, lambda r: report('harness', not HARNESS_PROBLEMS, 'every file the checks\' scripts read is in '
                                    'their keys' if not HARNESS_PROBLEMS else 'read the tree, not in READS: ' +
                                    ', '.join(sorted(HARNESS_PROBLEMS))))
    if a.impact_map:
        return impact_maps(py, replays, auto_names, a.jobs)

    # the checks that failed lately first (the change that broke them is likely not fixed yet),
    # then the longest first
    lately = failures()
    now = time.time()

    def first(c):
        t = lately.get(check_name.get(id(c)) or '', 0)
        return (-t if now - t < LATELY else 0, -c[0])
    stopped = 0
    with concurrent.futures.ThreadPoolExecutor(max(1, a.jobs)) as pool:
        for c in sorted((c for c in checks if c[1]), key=first):
            c.append(pool.submit(c[1]))
        for c in checks:
            r = c[3].result() if c[1] else None
            if r is STOPPED:
                stopped += 1
                continue
            c[2](r)
    store.prune()
    failed_now([n for n, ok in results if ok is False])

    if a.coverage and a.game and names:
        n_exec, secs = coverage(py, names, a.game)
        dead = uncalled()
        details['coverage'] = '%d of 1181 functions executed by the lockstep corpus (of the %d the game can call; ' \
            '%d have no caller: build/cov/uncalled.txt)' % (n_exec, 1181 - len(dead), len(dead))
        print('%-28s %-7s %s  (%.0fs)' % ('coverage', 'ok', details['coverage'], secs), flush=True)
    failed = [n for n, ok in results if ok is False]
    print('reused: %d cached, %d unaffected%s' % (reused['cached'], reused['unaffected'],
                                                  '; %d not run (--fail-fast)' % stopped if stopped else ''))
    if failed:
        print('GATE: FAILED (%s)' % ', '.join(failed))
    elif stopped:
        print('GATE: FAILED (%d checks not run: --fail-fast)' % stopped)
    elif reused['unaffected']:
        # not "GATE: ok": what the impact maps say was not run, which a merge's gate never takes
        print('GATE: affected-ok (%d checks taken by what they executed: --affected; a merge needs GATE: ok)'
              % reused['unaffected'])
    else:
        print('GATE: ok')
    if a.status:
        write_status(results, details, names if a.game else [], a.quick)
    return 1 if failed or stopped else 0


def cov_build():
    """the port's library built with clang's profiling and coverage (build/cov), C and C++: its
    path, or None when it did not build"""
    cov = os.path.join(ROOT, 'build', 'cov')
    flags = '-fprofile-instr-generate -fcoverage-mapping'
    rc, _, _, _ = run(['cmake', '-S', ROOT, '-B', cov, '-DCMAKE_BUILD_TYPE=RelWithDebInfo',
                       '-DCMAKE_CXX_FLAGS=' + flags, '-DCMAKE_C_FLAGS=' + flags])
    if rc == 0:
        with SLOTS.take(4) as w:
            rc, _, _, _ = run(['cmake', '--build', cov, '--target', 'port', '-j', str(w)])
    lib = os.path.join(cov, LIBNAME)
    return lib if rc == 0 and os.path.exists(lib) else None


def profile_functions(raw):
    """the functions a profile counted at least once, by the profile's names ('name', or
    'file.cpp:name' for a static one: tools/impact.py's executed_key reads them)"""
    tool = ['xcrun', 'llvm-profdata'] if sys.platform == 'darwin' else ['llvm-profdata']
    out = subprocess.run(tool + ['show', '--all-functions', raw], capture_output=True, text=True).stdout
    names, cur = [], None
    for line in out.split('\n'):
        if line.startswith('  ') and not line.startswith('   ') and line.endswith(':'):
            cur = line.strip()[:-1]
        elif cur and line.strip().startswith('Function count:') and int(line.split(':')[-1]) > 0:
            names.append(cur)
    return names


def impact_maps(py, replays, auto_names, jobs):
    """--impact-map: every replay a gate can run (--full's), and every unit-auto function alone
    (auto.py --impact), on the profiling build; what each executed is kept as its impact map
    (gatecache.write_impact_map), which --affected's keys read. A map is what that run executed
    of the code as it is now: when a change makes a run execute other functions, the map is
    stale until it is made again; that is why --affected is never a merge's gate"""
    import concurrent.futures
    import shutil
    import tempfile
    t = time.time()
    lib = cov_build()
    if lib is None:
        print('%-28s %-7s %s' % ('impact-map', 'FAILED', 'the profiling build (build/cov) did not build'))
        return 1
    tmp = tempfile.mkdtemp(prefix='impact-', dir=os.path.join(ROOT, 'build'))

    def replay(name, cmd, env):
        raw = os.path.join(tmp, hashlib.sha256(name.encode()).hexdigest()[:16] + '.profraw')
        e = dict(env or os.environ, LOCKSTEP_LIB=lib, LLVM_PROFILE_FILE=raw, OPENCOL_GATE_JOBS='1')
        with SLOTS.take(1):
            rc, last, _, _ = run(cmd, env=e)
        return [(name, profile_functions(raw) if os.path.exists(raw) else [], rc, last)]

    def functions(k, part):
        d = os.path.join(tmp, 'auto%d' % k)
        os.makedirs(d)
        e = dict(os.environ, LOCKSTEP_LIB=lib, LLVM_PROFILE_FILE=os.path.join(d, '%p.profraw'))
        with SLOTS.take(1):
            rc, last, _, _ = run([py, 'tests/unit/auto.py', '--impact', d] + part, env=e)
        return [('unit-auto ' + f, profile_functions(os.path.join(d, f + '.profraw'))
                 if os.path.exists(os.path.join(d, f + '.profraw')) else [], rc, last) for f in part]
    n = max(1, min(jobs, 8))
    work = [lambda r=r: replay(*r) for r in replays]
    work += [lambda k=k: functions(k, auto_names[k::n]) for k in range(n) if auto_names[k::n]]
    written, none, differ = 0, [], []
    with concurrent.futures.ThreadPoolExecutor(max(1, jobs)) as pool:
        for fut in [pool.submit(w) for w in work]:
            for name, fns, rc, last in fut.result():
                if fns:
                    gatecache.write_impact_map(name, fns)
                    written += 1
                else:
                    none.append(name)
                if rc != 0 and not name.startswith('unit-auto '):
                    differ.append(name)
    shutil.rmtree(tmp, ignore_errors=True)
    print('%-28s %-7s %d maps written of %d runs%s%s  (%.0fs)' % (
        'impact-map', 'ok' if not none else 'FAILED', written, written + len(none),
        '; no profile: %s' % ', '.join(none[:8]) if none else '',
        '; did not pass on the profiling build (their maps are kept): %s' % ', '.join(differ[:8]) if differ else '',
        time.time() - t), flush=True)
    return 1 if none else 0


def coverage(py, names, game):
    """the game's functions the lockstep corpus executes: a build with clang's coverage
    (build/cov), the corpus run through it, the functions with a count"""
    t = time.time()
    cov = os.path.join(ROOT, 'build', 'cov')
    cov_build()
    for f in os.listdir(cov):
        if f.endswith('.profraw'):
            os.remove(os.path.join(cov, f))
    lib = os.path.join(cov, 'libport.dylib' if sys.platform == 'darwin' else 'libport.so')
    def one(n):
        env = dict(os.environ, LOCKSTEP_LIB=lib, LLVM_PROFILE_FILE=os.path.join(cov, n + '.profraw'))
        with SLOTS.take(1):
            subprocess.run([py, 'tests/lockstep/lockstep.py', n, '--game', game, '--no-build'], cwd=ROOT, env=env,
                           capture_output=True)
    import concurrent.futures
    with concurrent.futures.ThreadPoolExecutor(JOBS) as ex:
        list(ex.map(one, names))
    tool = (lambda x: ['xcrun', x]) if sys.platform == 'darwin' else (lambda x: [x])
    raws = [os.path.join(cov, f) for f in os.listdir(cov) if f.endswith('.profraw')]
    prof = os.path.join(cov, 'all.profdata')
    subprocess.run(tool('llvm-profdata') + ['merge', '-o', prof] + raws, check=True)
    out = subprocess.run(tool('llvm-cov') + ['export', '-format=text', '-instr-profile', prof, lib],
                         capture_output=True, text=True).stdout
    import json
    where = game_functions()
    seen = {}
    for f in json.loads(out)['data'][0]['functions']:
        name = f['name'].split(':')[-1]                 # a static function's name is file:name
        if name in where:
            seen[name] = max(seen.get(name, 0), f['count'])
    for r in raws:
        os.remove(r)
    with open(os.path.join(cov, 'never.txt'), 'w') as f:      # what the corpus does not reach yet
        for name in sorted(where, key=lambda n: (where[n], n)):
            if not seen.get(name):
                f.write('%s: %s\n' % (where[name], name))
    return sum(1 for c in seen.values() if c > 0), time.time() - t


def game_functions():
    """{function: its file, relative} for the game's functions (the ones the subsystems' headers
    declare)"""
    import re
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import gamesrc
    declared = set()
    for line in gamesrc.declarations():
        m = re.match(r'.*?\b(\w+)\(.*\);\s*$', line)
        if m:
            declared.add(m.group(1))
    return {n: os.path.relpath(p, ROOT) for p in gamesrc.files() for n, _, _ in gamesrc.functions(p)
            if n in declared}


def uncalled():
    """the functions nothing calls: no other function names them and no stored code address is
    theirs (src/port/code_table.cpp). No scenario can run them."""
    import re
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import gamesrc
    where = game_functions()
    words = {}                          # a word -> the functions (or files, outside one) it is in
    for p in gamesrc.files():
        text = open(p).read()
        spans = gamesrc.functions(p, text)
        for n, a, b in spans:
            for w in set(re.findall(r'\b[A-Za-z_]\w*\b', text[a:b])):
                words.setdefault(w, set()).add(n)
        rest = ''.join(text[b:a] for (_, _, b), (_, a, _) in zip([('', 0, 0)] + spans, spans + [('', len(text), 0)]))
        for w in set(re.findall(r'\b[A-Za-z_]\w*\b', rest)):
            words.setdefault(w, set()).add(p)
    table = open(os.path.join(ROOT, 'src', 'port', 'code_table.cpp')).read()
    named = set(re.findall(r'\b[A-Za-z_]\w*\b', table))
    dead = sorted(n for n in where if not (words.get(n, set()) - {n}) and n not in named)
    with open(os.path.join(ROOT, 'build', 'cov', 'uncalled.txt'), 'w') as f:
        f.write(''.join(n + '\n' for n in dead))
    return dead


def write_status(results, details, names, quick):
    """STATUS.md: what the gate measured, never written by hand"""
    import gzip
    import struct
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import gamesrc
    where = game_functions()
    funcs = len(where)
    asm = 0
    for p in gamesrc.files():
        text = open(p).read()
        asm += sum(1 for n, a, b in gamesrc.functions(p, text) if n in where and 'PORT_ASM()' in text[a:b])
    lines = ['# Status', '',
             'Generated by `tools/gate.py --status`%s on %s. Do not edit.' % (' --quick' if quick else '',
                                                                          time.strftime('%Y-%m-%d')), '',
             '| | |', '|---|---|',
             '| functions in the port | %d of 1181, %d still with assembly to port |' % (funcs, asm)]
    for name, ok in results:
        lines.append('| %s | %s %s |' % (name, {True: 'ok', False: 'FAILED', None: 'skipped'}[ok], details.get(name, '')))
    total_ck = total_turns = 0
    for n in names:
        rec = os.path.join(ROOT, 'build', 'oracle', n, 'CKPT.BIN.gz')
        b = gzip.open(rec, 'rb').read()
        kinds = b.count(b'CKPT')
        total_ck += kinds
    if 'coverage' in details:
        lines.append('| coverage | %s |' % details['coverage'])
    lines += ['', 'Lockstep corpus: %d recordings, %d checkpoints.' % (len(names), total_ck), '',
              'The gate fails when the port differs from the original at any checkpoint of any recording:',
              'the data segment outside tests/oracle/mask.txt, the map planes, the far data segment, the',
              'count of rand() calls, and in scripted sessions the screen before every key and mouse step;',
              'or in any saved game the original wrote. The "wide" lines replay the same recordings (a sample',
              'of them, every one with --full) with the map screen at 800 x 600 (docs/resolution-plan.md),',
              'skipping only tests/oracle/mask_wide.txt; the "switch" lines change its size after every',
              'checkpoint (docs/settings-plan.md).']
    open(os.path.join(ROOT, 'STATUS.md'), 'w').write('\n'.join(lines) + '\n')


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

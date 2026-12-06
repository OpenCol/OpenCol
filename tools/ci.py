#!/usr/bin/env python3
"""The checks that need no copy of the game, run on this machine before a push.

    python3 tools/ci.py [--cxx clang++,g++-13] [--quick]

What .github/workflows/ci.yml ran on GitHub, which OpenCol no longer uses (its Actions minutes
ran out):
  check      the Python compiles, the code's layout (tools/format.py --check), the 16-bit
             arithmetic (tools/wrap16.py --check), OpenCol's own text (tools/text.py check), the
             folders' READMEs, their lists of files and functions current
             (tools/subsystem_docs.py --check), and the features written on api.h alone
             (tools/api_check.py)
  build CXX  the port built with warnings as errors (-DOPENCOL_WERROR=ON), with clang and with
             every GCC installed (g++-15 .. g++-12; else g++ when it is GCC), the Linux
             release's compiler, whose versions warn differently; --cxx names others. SDL3, when
             installed, builds opencol too.
  script CXX the Lua scripts' sandbox, limits and rng (tests/rules/test_script.py) on that
             build's library: the same numbers from the same seed under every compiler
  mapgen     the first build's Classic (Lua), MAPGEN/classic/generator.lua, against the original's
             C++ for every CUSTOMIZE choice (tests/rules/test_mapgen_lua.py; about 2 minutes)
--quick builds with clang only. It ends with `CI: ok` or `CI: FAILED (names)`.

These are the checks a change must pass before anything else. Whether it still plays exactly like
the original is tools/gate.py's question, which needs the game: run both.
"""
import os
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import gate                             # noqa: E402  (find_gcc)


def run(cmd, timeout=3600):
    t = time.time()
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)
    out = (r.stdout + r.stderr).strip().split('\n')
    errors = [l for l in out if ' error' in l or 'error:' in l]
    return r.returncode, (errors[0] if r.returncode and errors else out[-1] if out else ''), time.time() - t


def main(argv):
    quick = '--quick' in argv
    cxxs = None
    for i, a in enumerate(argv):
        if a == '--cxx' and i + 1 < len(argv):
            cxxs = argv[i + 1].split(',')
    if cxxs is None:
        gccs = [c for c in ('g++-15', 'g++-14', 'g++-13', 'g++-12') if shutil.which(c)] or \
            [c for c in (gate.find_gcc(),) if c]
        cxxs = ([c for c in ('clang++',) if shutil.which(c)] + gccs)[:1 if quick else None]
    results = []

    def report(name, ok, detail, secs):
        results.append((name, ok))
        print('%-28s %-7s %s  (%.0fs)' % (name, 'ok' if ok else 'FAILED', detail, secs), flush=True)

    py = sys.executable
    for name, cmd in (('python', [py, '-m', 'compileall', '-q', 'tests', 'tools']),
                      ('format', [py, 'tools/format.py', '--check']),
                      ('wrap16', [py, 'tools/wrap16.py', '--check']),
                      ('text', [py, 'tools/text.py', 'check']),
                      ('subsystem docs', [py, 'tools/subsystem_docs.py', '--check']),
                      ('api', [py, 'tools/api_check.py'])):
        rc, last, secs = run(cmd)
        report(name, rc == 0, last, secs)
    mapgen_done = False
    for cxx in cxxs:
        b = os.path.join(ROOT, 'build', 'ci-' + os.path.basename(cxx))
        cc = cxx.replace('clang++', 'clang').replace('g++', 'gcc')
        cmd = ['cmake', '-S', ROOT, '-B', b, '-DCMAKE_BUILD_TYPE=RelWithDebInfo', '-DOPENCOL_WERROR=ON',
               '-DCMAKE_CXX_COMPILER=' + cxx, '-DCMAKE_C_COMPILER=' + cc]
        if 'clang' not in cxx:
            cmd.append('-DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON')    # Homebrew's SDL3 is clang's
        rc, last, secs = run(cmd)
        if rc == 0:
            rc, last, secs2 = run(['cmake', '--build', b, '-j', '4'])
            secs += secs2
        report('build %s' % cxx, rc == 0, 'built, no warnings' if rc == 0 else last, secs)
        if rc == 0:     # the scripts' sandbox and their rng on this compiler's build (no game needed)
            lib = os.path.join(b, 'libport.dylib' if sys.platform == 'darwin' else 'libport.so')
            rc, last, secs = run([py, 'tests/rules/test_script.py', lib])
            report('script %s' % cxx, rc == 0, last, secs)
            if not mapgen_done:     # Classic (Lua) against the C++ (no game needed): once, it is slow
                mapgen_done = True
                rc, last, secs = run([py, 'tests/rules/test_mapgen_lua.py', lib])
                report('mapgen lua %s' % cxx, rc == 0, last, secs)
    failed = [n for n, ok in results if not ok]
    print('CI: ok' if not failed else 'CI: FAILED (%s)' % ', '.join(failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

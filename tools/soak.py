#!/usr/bin/env python3
"""Games past the limits under AddressSanitizer and UndefinedBehaviorSanitizer.

    python3 tools/soak.py --game PATH/TO/COLONIZE [--quick] [--turns N] [--no-build]
    python3 tools/soak.py --build-only

Builds the port sanitized (build/asan: OPENCOL_SANITIZE, CMakeLists.txt), then plays on it the
raised games (tests/golden/raised.py's scenarios, on to --turns, 60 by default) and the limits'
rules tests (tests/rules/test_limits.py; not with --quick). The original's memory is one array,
whose deliberate overruns stay inside it; what the sanitizers watch is the port's own: the
native tables' rows, the native regions, the indexes, the C library's calls. Any report fails
the soak, with its first lines. It ends with `soak: ok` or `soak: FAILED`.

The library is loaded by Python (ctypes), so the sanitizer's runtime is preloaded into it
(DYLD_INSERT_LIBRARIES, LD_PRELOAD); on macOS into the interpreter's own binary, as a
launcher that starts another one loses the preload.
"""
import argparse
import os
import platform
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, 'build', 'asan')
LIB = os.path.join(BUILD, 'libport.dylib' if sys.platform == 'darwin' else 'libport.so')
REPORT = re.compile(r'ERROR: AddressSanitizer|runtime error:|ERROR: LeakSanitizer')


def build():
    r = subprocess.run(['cmake', '-S', ROOT, '-B', BUILD, '-DOPENCOL_SANITIZE=ON', '-DCMAKE_BUILD_TYPE=RelWithDebInfo',
                        '-DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON'], capture_output=True, text=True)
    if r.returncode == 0:
        jobs = os.environ.get('OPENCOL_GATE_JOBS') or '8'     # the gate's slots (tools/gatecache.py)
        r = subprocess.run(['cmake', '--build', BUILD, '--target', 'port', '-j', jobs], capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit('soak: the sanitized build failed\n' + (r.stdout + r.stderr)[-2000:])


def compiler():
    for line in open(os.path.join(BUILD, 'CMakeCache.txt')):
        if line.startswith('CMAKE_CXX_COMPILER:'):
            return line.split('=', 1)[1].strip()
    return 'c++'


def runtime():
    """the sanitizer's runtime library of the compiler the build used"""
    cxx = compiler()
    if sys.platform == 'darwin':
        name = 'libclang_rt.asan_osx_dynamic.dylib'
    elif 'clang' in os.path.basename(cxx):
        name = 'libclang_rt.asan-%s.so' % platform.machine()
    else:
        name = 'libasan.so'
    path = subprocess.run([cxx, '-print-file-name=' + name], capture_output=True, text=True).stdout.strip()
    if not os.path.isabs(path) or not os.path.exists(path):
        sys.exit('soak: no %s beside %s' % (name, cxx))
    return path


def python():
    """the interpreter's own binary: on macOS a framework Python's launcher starts another one"""
    app = os.path.join(sys.base_prefix, 'Resources', 'Python.app', 'Contents', 'MacOS', 'Python')
    return app if sys.platform == 'darwin' and os.path.exists(app) else sys.executable


def env(game):
    e = dict(os.environ, LOCKSTEP_LIB=LIB, COLONIZE_DIR=game,
             ASAN_OPTIONS='detect_leaks=0:halt_on_error=0:strip_env=0',  # strip_env: on macOS the
             UBSAN_OPTIONS='print_stacktrace=1:halt_on_error=0')  # runtime drops its preload, for children too
    e['DYLD_INSERT_LIBRARIES' if sys.platform == 'darwin' else 'LD_PRELOAD'] = runtime()
    if sys.platform == 'darwin':                             # and the tests' own children (run.py)
        e['PYTHONEXECUTABLE'] = python()                     # start that binary, not the launcher
    venv = os.path.join(ROOT, 'build', 'venv', 'lib')        # the tests' packages, for the bare binary
    if os.path.isdir(venv):
        site = [os.path.join(venv, d, 'site-packages') for d in os.listdir(venv)]
        e['PYTHONPATH'] = os.pathsep.join(site + [e.get('PYTHONPATH', '')])
    return e


def run(name, cmd, e):
    r = subprocess.run(cmd, cwd=ROOT, env=e, capture_output=True, text=True, timeout=7200)
    out = r.stdout + r.stderr
    reports = [line for line in out.splitlines() if REPORT.search(line)]
    if reports or r.returncode != 0:
        first = reports[0] if reports else (out.strip().splitlines() or ['exit %d' % r.returncode])[-1]
        print('%-22s FAILED  %d report(s): %s' % (name, len(reports), first.strip()[:200]), flush=True)
        return False
    print('%-22s ok' % name, flush=True)
    return True


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--game', default=os.environ.get('COLONIZE_DIR'))
    p.add_argument('--quick', action='store_true', help="the raised games only, to their hashed turns")
    p.add_argument('--turns', type=int, default=60, help='play the raised games on to this turn (60)')
    p.add_argument('--build-only', action='store_true', help='the sanitized build, nothing played (the gate)')
    p.add_argument('--no-build', action='store_true', help='play on build/asan as it is (the gate built it)')
    a = p.parse_args()
    if a.build_only:
        build()
        print('soak: built')
        return 0
    if not a.game:
        sys.exit('soak: --game DIR (your copy of the game)')
    if not a.no_build:
        build()
    e, py, ok = env(a.game), python(), True
    sys.path.insert(0, os.path.join(ROOT, 'tests', 'golden'))
    os.environ['OPENCOL_CLASSIC_CHECK'] = '0'
    import raised                                            # noqa: E402  (its scenarios' names)
    for name in raised.SCENARIOS:
        cmd = [py, 'tests/golden/raised.py', '--one', name] + ([] if a.quick else ['--to', str(a.turns)])
        ok &= run('raised %s' % name, cmd, e)
    if not a.quick:
        ok &= run('rules test_limits', [py, 'tests/rules/run.py', '--game', a.game, 'test_limits'], e)
    print('soak: ok' if ok else 'soak: FAILED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())

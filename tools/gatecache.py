"""The gate's machine-wide CPU budget and its caches (tools/gate.py, tools/wrap16.py).

All of it lives in one folder per user, outside the repository, so that every checkout and
worktree on the machine shares it: ~/Library/Caches/OpenCol on macOS, $XDG_CACHE_HOME/opencol
(~/.cache/opencol) elsewhere, or $OPENCOL_GATE_CACHE.

  gate-slots/    the CPU budget: N slot files (N = $OPENCOL_GATE_SLOTS, by default the cores but
                 two). A check runs while it holds as many as it uses cores, each with an
                 exclusive flock, which the system releases when the process ends, however it
                 ends. Every gate on the machine takes from the same N, so several gates at once
                 share the cores instead of each starting cores-2 processes.
  gate-results/  a check's result, by a key of everything it depends on (tools/gate.py): only
                 results that passed, so a failure always runs again.
  static/        tools/wrap16.py's and tools/constants.py's results per file (ResultCache).
  gate-impact/   each check's impact map: the functions its run executed (tools/gate.py
                 --impact-map), by the check's name; --affected's keys read them.
  gate-failures.json  when each check last failed, by its name: those that failed lately run first.
  file-hashes.json  each file's sha256 by its size, inode and times: the recordings (1.1 GB)
                 and the game are read once, not at every gate.

No deadlock: a holder of slots never waits for another slot. Slots are taken all at once for a
check, behind one turnstile (a lock file): the gate at the turnstile is the only one waiting
for slots, and every slot it waits for is held by a check that is running and will end. A
check that waits for another (GCC's replays for its build) waits before it takes its slots.
`python3 tools/gatecache.py --selftest` starts gates' worth of processes at once on a small
budget and checks that no moment had more slots held than there are, and that all ended.
"""
import contextlib
import fcntl
import hashlib
import json
import os
import platform
import random
import subprocess
import sys
import tempfile
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DAY = 86400
KEEP_DAYS = 30                          # a cached result or hash not used for this long goes


def cache_dir():
    d = os.environ.get('OPENCOL_GATE_CACHE')
    if not d:
        if sys.platform == 'darwin':
            d = os.path.join(os.path.expanduser('~'), 'Library', 'Caches', 'OpenCol')
        else:
            d = os.path.join(os.environ.get('XDG_CACHE_HOME') or os.path.join(os.path.expanduser('~'), '.cache'),
                             'opencol')
    os.makedirs(d, exist_ok=True)
    return d


def default_slots():
    return max(1, int(os.environ.get('OPENCOL_GATE_SLOTS') or (os.cpu_count() or 4) - 2))


@contextlib.contextmanager
def locked(path):
    """an exclusive lock on path (a lock file beside a shared file), for a read-merge-write"""
    fd = os.open(path, os.O_RDWR | os.O_CREAT, 0o644)
    try:
        fcntl.flock(fd, fcntl.LOCK_EX)
        yield
    finally:
        fcntl.flock(fd, fcntl.LOCK_UN)
        os.close(fd)


def write_json(path, data):
    fd, tmp = tempfile.mkstemp(dir=os.path.dirname(path), prefix='.tmp-')
    with os.fdopen(fd, 'w') as f:
        json.dump(data, f)
    os.replace(tmp, path)


# ---------------------------------------------------------------------------- the CPU budget

class Slots:
    """the machine's N job slots (see above): `with slots.take(w) as got:` runs a check that
    uses w cores (at most N) once it holds them; `got` is how many it holds"""

    def __init__(self, n=None, say=None):
        self.n = n or default_slots()
        self.dir = os.path.join(cache_dir(), 'gate-slots')
        os.makedirs(self.dir, exist_ok=True)
        self.say = say or (lambda msg: print(msg, flush=True))
        self.said = False

    def _open(self, name):
        return os.open(os.path.join(self.dir, name), os.O_RDWR | os.O_CREAT, 0o644)

    def holders(self):
        """the processes holding slots (their pids, as each wrote it on taking the slot)"""
        out = set()
        for i in range(self.n):
            fd = self._open('slot-%d' % i)
            try:
                fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
                fcntl.flock(fd, fcntl.LOCK_UN)
            except BlockingIOError:
                try:
                    out.add(int(os.pread(fd, 16, 0).split()[0]))
                except (ValueError, IndexError):
                    pass
            finally:
                os.close(fd)
        return out

    def acquire(self, w):
        w = max(1, min(w, self.n))
        gate = self._open('turnstile')
        got = {}
        t0 = time.time()
        try:
            fcntl.flock(gate, fcntl.LOCK_EX)       # one taker at a time: no two half-served
            while True:
                order = list(range(self.n))
                random.shuffle(order)
                for i in order:
                    if len(got) == w:
                        break
                    if i in got:
                        continue
                    fd = self._open('slot-%d' % i)
                    try:
                        fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
                    except BlockingIOError:
                        os.close(fd)
                        continue
                    os.ftruncate(fd, 0)
                    os.pwrite(fd, b'%d\n' % os.getpid(), 0)
                    got[i] = fd
                if len(got) == w:
                    return list(got.values())
                if not self.said and time.time() - t0 > 2:
                    others = self.holders() - {os.getpid()}
                    if others:
                        self.said = True
                        self.say('gate: waiting for CPU slots: the machine has %d (OPENCOL_GATE_SLOTS), other gates '
                                 'hold some (pid %s)' % (self.n, ', '.join(map(str, sorted(others)))))
                time.sleep(0.05)
        except BaseException:
            self.release(list(got.values()))
            raise
        finally:
            fcntl.flock(gate, fcntl.LOCK_UN)
            os.close(gate)

    @staticmethod
    def release(fds):
        for fd in fds:
            fcntl.flock(fd, fcntl.LOCK_UN)
            os.close(fd)

    @contextlib.contextmanager
    def take(self, w=1):
        fds = self.acquire(w)
        try:
            yield len(fds)
        finally:
            self.release(fds)


# ---------------------------------------------------------------------------- content hashes

class Hashes:
    """files' sha256, remembered by (size, inode, mtime, ctime): a file changed in any way has a
    new ctime, which no program can set back. A file changed in the last two seconds is hashed
    every time (two writes within the clock's step)."""

    def __init__(self):
        self.path = os.path.join(cache_dir(), 'file-hashes.json')
        try:
            with open(self.path) as f:
                self.old = json.load(f)
        except (OSError, ValueError):
            self.old = {}
        self.new = {}
        self.lock = threading.Lock()

    def file(self, path):
        st = os.stat(path)
        stamp = [st.st_size, st.st_ino, st.st_mtime_ns, st.st_ctime_ns]
        real = os.path.realpath(path)
        with self.lock:
            old = self.new.get(real) or self.old.get(real)
        if old and old[:4] == stamp:
            sha = old[4]
        else:
            h = hashlib.sha256()
            with open(path, 'rb') as f:
                for b in iter(lambda: f.read(1 << 20), b''):
                    h.update(b)
            sha = h.hexdigest()
            if time.time() - max(st.st_mtime_ns, st.st_ctime_ns) / 1e9 < 2:
                return sha                          # too new to remember
        with self.lock:
            self.new[real] = stamp + [sha, int(time.time() // DAY)]
        return sha

    def tree(self, top, paths=None, skip_suffix=('.md', '.pyc'), skip_dir=('__pycache__', '.git', 'build')):
        """one hash of every file under top (or of the paths below it), by their paths relative
        to top: the same tree hashes the same in any checkout"""
        h = hashlib.sha256()
        for p in paths or [top]:
            full = os.path.join(top, p) if paths else top
            if os.path.isfile(full):
                h.update(b'%s\0%s\n' % (os.path.relpath(full, top).encode(), self.file(full).encode()))
                continue
            for d, dirs, names in os.walk(full):
                dirs[:] = sorted(x for x in dirs if x not in skip_dir)
                for n in sorted(names):
                    if n.endswith(skip_suffix) or n == '.DS_Store':
                        continue
                    f = os.path.join(d, n)
                    if os.path.isfile(f):
                        h.update(b'%s\0%s\n' % (os.path.relpath(f, top).encode(), self.file(f).encode()))
        return h.hexdigest()

    def save(self):
        with locked(self.path + '.lock'):
            try:
                with open(self.path) as f:
                    cur = json.load(f)
            except (OSError, ValueError):
                cur = {}
            today = int(time.time() // DAY)
            cur = {k: v for k, v in cur.items() if v[5] >= today - KEEP_DAYS}
            cur.update(self.new)
            write_json(self.path, cur)


# ---------------------------------------------------------------------------- what was built

# src/port/opencol_version.cpp keeps the version (`git describe`, new at every commit) in a slot
# of fixed size after this marker: the build's identity is the same at every commit whose code is
VERSION_MARK = b'OPENCOL-VERSION-SLOT:'
VERSION_SLOT = 80


def binary_id(path):
    """the content hash of a built library or program, of what it runs: its debug information
    (the paths of the objects it was linked from, their times), its UUID and its code signature
    left out, and the version slot zeroed. The same code built in two checkouts hashes the same;
    any other change to the code or the data the program holds, does not. None when absent."""
    if not os.path.exists(path):
        return None
    with open(path, 'rb') as f:
        raw = f.read()
    data = None
    with tempfile.TemporaryDirectory(prefix='opencol-bin-') as t:
        out = os.path.join(t, 'stripped')
        if raw[:4] == b'\xcf\xfa\xed\xfe':          # Mach-O, 64-bit
            if subprocess.run(['strip', '-S', '-o', out, path], capture_output=True).returncode == 0:
                data = bytearray(open(out, 'rb').read())
                import struct
                ncmds = struct.unpack_from('<I', data, 16)[0]
                o = 32
                for _ in range(ncmds):
                    cmd, size = struct.unpack_from('<II', data, o)
                    if cmd == 0x1b:                 # LC_UUID
                        data[o + 8:o + 24] = bytes(16)
                    elif cmd == 0x1d:               # LC_CODE_SIGNATURE: its blob
                        off, n = struct.unpack_from('<II', data, o + 8)
                        data[off:off + n] = bytes(n)
                    o += size
        elif raw[:4] == b'\x7fELF':
            if subprocess.run(['objcopy', '--strip-debug', '--remove-section=.note.gnu.build-id', path, out],
                              capture_output=True).returncode == 0:
                data = bytearray(open(out, 'rb').read())
    if data is None:
        data = bytearray(raw)                       # as it is: never the same as another build
    if data.count(VERSION_MARK) == 1:
        at = data.index(VERSION_MARK) + len(VERSION_MARK)
        data[at:at + VERSION_SLOT - len(VERSION_MARK)] = bytes(VERSION_SLOT - len(VERSION_MARK))
    return hashlib.sha256(bytes(data)).hexdigest()


# ---------------------------------------------------------------------------- the results

def _impact_path(name):
    return os.path.join(cache_dir(), 'gate-impact', hashlib.sha256(name.encode()).hexdigest()[:24] + '.txt')


def impact_map(name):
    """the functions a check's impact map says it executed (tools/gate.py --impact-map), or None"""
    try:
        with open(_impact_path(name)) as f:
            return [x for x in f.read().split('\n') if x and not x.startswith('#')]
    except OSError:
        return None


def write_impact_map(name, functions):
    path = _impact_path(name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = '%s.%d.tmp' % (path, os.getpid())
    with open(tmp, 'w') as f:
        f.write('# %s\n# %s %s\n' % (name, time.strftime('%Y-%m-%d %H:%M:%S'), ROOT))
        f.write(''.join(x + '\n' for x in sorted(set(functions))))
    os.replace(tmp, path)


def environment():
    """the switches the checks or the port read from the environment, as they are"""
    pre = ('OPENCOL_', 'PORT_', 'LOCKSTEP_', 'ICON_', 'AUTO_', 'ASAN_', 'UBSAN_', 'DYLD_', 'LD_', 'PYTHON')
    names = ('COLONIZE_DIR', 'VICEROY_EXE', 'CLANGXX', 'CLANG_FORMAT', 'MSC6')
    return {k: v for k, v in os.environ.items()
            if (k.startswith(pre) or k in names) and not k.startswith('OPENCOL_GATE_')}


def python_id(py):
    """the interpreter the checks run in and its packages (unicorn's version among them)"""
    r = subprocess.run([py, '-c', 'import sys, importlib.metadata as m; print(sys.version); '
                        'print(sorted((d.metadata["Name"] or "", d.version) for d in m.distributions()))'],
                       capture_output=True, text=True)
    return hashlib.sha256((r.stdout + str(r.returncode)).encode()).hexdigest()


def platform_id():
    return '%s %s %s %s' % (sys.platform, platform.machine(), platform.release(), platform.mac_ver()[0])


class Results:
    """a check's passing result, by the hash of everything it depends on (tools/gate.py builds
    the key); a file per result, written whole, so gates at once never see half of one"""

    def __init__(self, use=True):
        self.use = use                              # --no-cache: run all, but keep what passed
        self.dir = os.path.join(cache_dir(), 'gate-results')
        os.makedirs(self.dir, exist_ok=True)

    @staticmethod
    def key(parts):
        return hashlib.sha256(json.dumps(parts, sort_keys=True).encode()).hexdigest()

    def _path(self, key):
        return os.path.join(self.dir, key[:2], key + '.json')

    def get(self, key):
        if not self.use:
            return None
        p = self._path(key)
        try:
            with open(p) as f:
                r = json.load(f)
            os.utime(p)                             # used: kept
            return r
        except (OSError, ValueError):
            return None

    def put(self, key, value):
        p = self._path(key)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        write_json(p, value)

    def prune(self):
        """the results not used for KEEP_DAYS go (at most once a day)"""
        mark = os.path.join(self.dir, '.pruned')
        try:
            if time.time() - os.path.getmtime(mark) < DAY:
                return
        except OSError:
            pass
        open(mark, 'w').close()
        old = time.time() - KEEP_DAYS * DAY
        for d in os.listdir(self.dir):
            sub = os.path.join(self.dir, d)
            if os.path.isdir(sub):
                for f in os.listdir(sub):
                    try:
                        if os.path.getmtime(os.path.join(sub, f)) < old:
                            os.remove(os.path.join(sub, f))
                    except OSError:
                        pass


# ---------------------------------------------------------------------------- the slots' own test

def selftest(gates=4, threads=6, rounds=12, n=5):
    """`python3 tools/gatecache.py --selftest`: `gates` processes started at the same moment, each
    with `threads` threads taking slots of random weights (1 to n) `rounds` times, on a budget of
    n slots in a folder of their own. Each holder writes when it held how many; then no moment may
    have had more than n held, and every process must have ended (no deadlock)."""
    import shutil
    d = tempfile.mkdtemp(prefix='opencol-slots-test-')
    log = os.path.join(d, 'log')
    os.makedirs(log)
    env = dict(os.environ, OPENCOL_GATE_CACHE=d, OPENCOL_GATE_SLOTS=str(n))
    start = time.time() + 1.0                       # all of them at once
    procs = [subprocess.Popen([sys.executable, os.path.abspath(__file__), '--selftest-child', log, str(start),
                               str(threads), str(rounds)], env=env) for _ in range(gates)]
    try:
        codes = [p.wait(timeout=300) for p in procs]
    except subprocess.TimeoutExpired:
        for p in procs:
            p.kill()
        shutil.rmtree(d, ignore_errors=True)
        return False, 'no end after 300 s: a deadlock'
    events = []
    for f in os.listdir(log):
        for line in open(os.path.join(log, f)):
            t0, t1, w = line.split()
            events += [(float(t0), int(w)), (float(t1), -int(w))]
    shutil.rmtree(d, ignore_errors=True)
    held = most = 0
    for _, w in sorted(events, key=lambda e: (e[0], e[1])):    # at one moment, the releases first
        held += w
        most = max(most, held)
    taken = len(events) // 2
    ok = not any(codes) and most <= n and taken == gates * threads * rounds
    return ok, '%d processes x %d threads x %d takes of 1-%d slots: %d taken, at most %d of %d held at once%s' % (
        gates, threads, rounds, n, taken, most, n, '' if not any(codes) else ', exit codes %s' % codes)


def selftest_child(log, start, threads, rounds):
    slots = Slots(say=lambda msg: None)
    out = open(os.path.join(log, str(os.getpid())), 'w')
    lock = threading.Lock()

    def worker():
        rnd = random.Random()
        for _ in range(rounds):
            w = rnd.randint(1, slots.n)
            with slots.take(w) as got:
                t0 = time.time()
                time.sleep(rnd.uniform(0.002, 0.02))
                t1 = time.time()
            with lock:
                out.write('%.6f %.6f %d\n' % (t0, t1, got))
    time.sleep(max(0, start - time.time()))
    ts = [threading.Thread(target=worker) for _ in range(threads)]
    for t in ts:
        t.start()
    for t in ts:
        t.join()
    out.close()


if __name__ == '__main__':
    if sys.argv[1:2] == ['--selftest-child']:
        selftest_child(sys.argv[2], float(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5]))
    elif sys.argv[1:2] == ['--selftest']:
        ok, msg = selftest()
        print('slots selftest: %s (%s)' % ('ok' if ok else 'FAILED', msg))
        sys.exit(0 if ok else 1)
    else:
        sys.exit(__doc__)

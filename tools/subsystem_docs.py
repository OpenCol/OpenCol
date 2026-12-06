#!/usr/bin/env python3
"""Each folder of the source has a README.md, and its lists stay current: this checks them.

    python3 tools/subsystem_docs.py --check            every README's lists against its folder
    python3 tools/subsystem_docs.py --list [FOLDER]    what a README must list, folder by folder

The folders: each subsystem of the game (src/game/SUB/, its header SUB/SUB.h), src/port (its
headers), src/platform (its headers, and src/port/platform.h, whose functions it defines: the
table MOVED_PATHS) and src/features (its headers). --check fails, one line for each, when
  - a function a header of the folder declares is not in the README's function list;
  - the function list names a function no header of the folder declares (gone, or renamed);
  - a .cpp or .h file of the folder is not in the README's file list;
  - the file list names a file the folder does not have.
It ends with `subsystem docs: ok` or `subsystem docs: N problems`.

The README's convention, the only part of it the check reads:

    ## Files

    - `colony.cpp`: what it holds.

    ## Functions

    ### A group, any name
    - `colony_create`: what it does.
    - `mouse_show`, `mouse_hide`: one line for a pair.

A list item ("- " or "* ") under the heading `## Files` or `## Functions`, up to the next `## `
heading, names what it starts with: one name in backticks, or several separated by commas
(`a`, `b`). Anything after them is prose: the check does not read it. Items that start with
anything else (no backticks) are prose too. A function may be listed more than once.

What a header declares: every function at its top level (inside `extern "C" { }` and namespaces,
not inside a struct or class), whether a declaration (`int16_t f(int16_t x);`) or a definition
(`static inline int f(void) { ... }`), templates too. Not macros, variables or types.

A change to a folder's functions or files updates its README in the same commit
(CONTRIBUTING.md): this check enforces the lists, the reviewer the prose.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'src')

# A header whose functions another folder defines: its functions are listed in that folder's
# README. platform.h is where the game's code finds the machine; src/platform implements it.
MOVED_PATHS = {'port/platform.h': 'platform'}
MOVED = {os.path.basename(h) for h in MOVED_PATHS}

KEYWORDS = {'if', 'for', 'while', 'switch', 'return', 'sizeof', 'void', 'int', 'char', 'short',
            'long', 'unsigned', 'signed', 'bool', 'float', 'double', 'static_assert', 'decltype',
            'alignof', 'defined', 'operator', 'typedef', 'using', 'struct', 'class', 'enum', 'union'}


def folders():
    """[(folder, [its headers])]: the game's subsystems (SUB/SUB.h), src/port, src/platform,
    src/features"""
    out = []
    game = os.path.join(SRC, 'game')
    for s in sorted(os.listdir(game)):
        h = os.path.join(game, s, s + '.h')
        if os.path.exists(h):
            out.append((os.path.join(game, s), [h]))
    for f in ('port', 'platform', 'features'):
        d = os.path.join(SRC, f)
        if not os.path.isdir(d):
            continue
        hs = [os.path.join(d, x) for x in os.listdir(d) if x.endswith('.h') and x not in MOVED]
        hs += [os.path.join(SRC, h) for h, owner in MOVED_PATHS.items() if owner == f]
        out.append((d, sorted(hs)))
    return out


def source_files(folder):
    """the .cpp and .h files of a folder (not its subfolders), sorted"""
    return sorted(f for f in os.listdir(folder) if f.endswith(('.cpp', '.h')))


def _code(text):
    """the text with comments, strings, character constants and preprocessor lines blanked"""
    out = []
    i, n = 0, len(text)
    line_start = True
    while i < n:
        c = text[i]
        if line_start and c == '#':                     # a preprocessor line, with its continuations
            j = i
            while True:
                k = text.find('\n', j)
                if k < 0:
                    k = n
                    break
                if text[k - 1] != '\\':
                    break
                j = k + 1
            out.append(' ' * (k - i))
            i = k
            continue
        if text.startswith('//', i):
            k = text.find('\n', i)
            k = n if k < 0 else k
            out.append(' ' * (k - i))
            i = k
            continue
        if text.startswith('/*', i):
            k = text.find('*/', i + 2)
            k = n if k < 0 else k + 2
            out.append(re.sub(r'[^\n]', ' ', text[i:k]))
            i = k
            continue
        if c in '"\'':
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == '\\' else 1
            out.append(c + ' ' * (j - i - 1) + c)
            i = j + 1
            continue
        if c == '\n':
            line_start = True
        elif not c.isspace():
            line_start = False
        out.append(c)
        i += 1
    return ''.join(out)


def _function_name(head):
    """the function a top-level declaration or definition's head declares, or None"""
    h = ' '.join(head.split())
    h = re.sub(r'^extern\s*"\s*"\s*', '', h)              # extern "C" on one declaration
    while h.startswith('template'):                     # template <...>, the brackets balanced
        m = re.match(r'template\s*<', h)
        if not m:
            break
        depth, j = 1, m.end()
        while j < len(h) and depth:
            depth += {'<': 1, '>': -1}.get(h[j], 0)
            j += 1
        h = h[j:].strip()
    if not h or re.match(r'(typedef|using|struct|class|enum|union|static_assert|friend|namespace)\b', h):
        return None
    k = h.find('(')
    if k < 0 or '=' in h[:k]:
        return None
    if h[k + 1:].lstrip().startswith(('*', '&', '^')):  # a pointer to a function: a variable
        return None
    m = re.search(r'([A-Za-z_]\w*)\s*$', h[:k])
    if not m or m.group(1) in KEYWORDS or 'operator' in h[:k]:
        return None
    return m.group(1)


def declared(header):
    """the functions a header declares or defines at its top level, in order, each once"""
    code = _code(open(header).read())
    names = []
    stack = []                  # one per open brace: True for extern "C" / namespace (see through)
    head = []
    skip_to_semicolon = False   # after a struct's body: its declarators, up to the ;
    body_head = None            # the head of a function or struct whose body is open
    for c in code:
        if not all(stack):       # inside a body
            if c == '{':
                stack.append(False)
            elif c == '}':
                stack.pop()
                if all(stack):  # back at the top level
                    name = _function_name(body_head)
                    if name:
                        names.append(name)
                    else:
                        skip_to_semicolon = True
                    head = []
            continue
        if c == '{':
            h = ' '.join(''.join(head).split())
            if re.fullmatch(r'(extern\s*"\s*"|namespace(\s+\w+)?)', h):
                stack.append(True)
            else:
                body_head = h
                stack.append(False)
            head = []
        elif c == '}':
            stack.pop()                                 # the end of an extern "C" or namespace
            head = []
        elif c == ';':
            if not skip_to_semicolon:
                name = _function_name(''.join(head))
                if name:
                    names.append(name)
            skip_to_semicolon = False
            head = []
        else:
            head.append(c)
    seen = set()
    return [n for n in names if not (n in seen or seen.add(n))]


def readme_lists(path):
    """{'Files': [(name, line)], 'Functions': [(name, line)]}: the names the README's lists start with"""
    out = {'Files': [], 'Functions': []}
    section = None
    for no, line in enumerate(open(path).read().split('\n'), 1):
        m = re.match(r'##\s+(.*?)\s*$', line)
        if m and not line.startswith('###'):
            section = m.group(1) if m.group(1) in out else None
            continue
        if section is None:
            continue
        m = re.match(r'\s*[-*]\s+((?:`[^`]+`\s*,\s*)*`[^`]+`)', line)
        if m:
            for name in re.findall(r'`([^`]+)`', m.group(1)):
                out[section].append((re.sub(r'\(.*\)$', '', name.strip()), no))
    return out


def rel(path):
    return os.path.relpath(path, ROOT)


def check():
    problems = []
    for folder, headers in folders():
        readme = os.path.join(folder, 'README.md')
        files = source_files(folder)
        want = {}                                       # function -> the header that declares it
        for h in headers:
            for name in declared(h):
                want.setdefault(name, rel(h))
        if not os.path.exists(readme):
            problems.append('%s: missing; it lists the folder\'s %d files under "## Files" and the %d '
                            'functions its headers declare under "## Functions" (tools/subsystem_docs.py '
                            'says the form)' % (rel(readme), len(files), len(want)))
            continue
        lists = readme_lists(readme)
        if not lists['Files'] and not lists['Functions']:
            problems.append('%s: no "## Files" or "## Functions" list (tools/subsystem_docs.py says the form)'
                            % rel(readme))
        listed_files = {n for n, _ in lists['Files']}
        for f in files:
            if f not in listed_files:
                problems.append('%s: %s is in the folder but not listed: add "- `%s`: what it holds." '
                                'under "## Files"' % (rel(readme), f, f))
        for f, no in lists['Files']:
            if f not in files:
                problems.append('%s:%d: lists the file %s, which the folder does not have: remove it, or '
                                'name the file that took its place' % (rel(readme), no, f))
        listed = {n for n, _ in lists['Functions']}
        for name, h in want.items():
            if name not in listed:
                problems.append('%s: %s is declared in %s but not listed: add "- `%s`: what it does." '
                                'under "## Functions"' % (rel(readme), name, h, name))
        for name, no in lists['Functions']:
            if name not in want:
                problems.append('%s:%d: lists %s, which no header of the folder declares (%s): remove it, '
                                'or rename it as the code did' % (rel(readme), no, name,
                                                                  ', '.join(os.path.basename(h) for h in headers)))
    for p in problems:
        print(p)
    print('subsystem docs: ok' if not problems else
          'subsystem docs: %d problems (each on a line above: python3 tools/subsystem_docs.py --check)'
          % len(problems))
    return 1 if problems else 0


def list_folders(only):
    for folder, headers in folders():
        if only and os.path.basename(folder.rstrip('/')) != only and rel(folder) != only.rstrip('/'):
            continue
        print('%s\n  files: %s' % (rel(folder), ' '.join(source_files(folder))))
        for h in headers:
            print('  %s: %s' % (os.path.basename(h), ' '.join(declared(h))))


def main(argv):
    if '--check' in argv:
        return check()
    if '--list' in argv:
        rest = [a for a in argv if a != '--list']
        list_folders(rest[0] if rest else None)
        return 0
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

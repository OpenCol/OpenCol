"""The game's source files (src/game) and the functions in them, for the tools.

    gamesrc.files()            every src/game/**/*.cpp, sorted
    gamesrc.headers()          every src/game/SUB/SUB.h (the subsystems' declarations), sorted
    gamesrc.declarations()     their lines: the game's function declarations, one per line (the
                               table up to `// clang-format on`; the accessors after it are not read)
    gamesrc.functions(path)    [(name, start, end)]: each function defined in the file, by byte offset

A file holds the functions of one module (or of a few small ones): definitions at the top level,
found by their braces. Comments, strings and character constants are skipped; a top-level brace
after `=` (an initialized table) is not a function.
"""
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = os.path.join(ROOT, 'src', 'game')


def files():
    return sorted(os.path.join(d, f) for d, _, fs in os.walk(GAME) for f in fs if f.endswith('.cpp'))


def headers():
    """src/game/SUB/SUB.h, sorted: each subsystem's declarations of the functions it defines"""
    return sorted(os.path.join(GAME, s, s + '.h') for s in os.listdir(GAME)
                  if os.path.exists(os.path.join(GAME, s, s + '.h')))


def declarations():
    """the lines of every subsystem header's table: the game's function declarations, one per line.
    The table ends at `// clang-format on`; the record accessors after it are inline code."""
    out = []
    for h in headers():
        lines = open(h).read().split('\n')
        out += lines[:lines.index('// clang-format on')]
    return out


def _skip(text, i):
    """the end of a comment, string or character constant starting at i, or i"""
    if text.startswith('//', i):
        j = text.find('\n', i)
        return len(text) if j < 0 else j
    if text.startswith('/*', i):
        j = text.find('*/', i + 2)
        return len(text) if j < 0 else j + 2
    if text[i] in '"\'':
        q, j = text[i], i + 1
        while j < len(text) and text[j] != q:
            j += 2 if text[j] == '\\' else 1
        return j + 1
    return i


def functions(path, text=None):
    """[(name, start, end)] of the functions defined in a file: start at the first character of
    the definition's line, end after its closing brace"""
    text = open(path).read() if text is None else text
    out = []
    i, depth, head_start, open_at = 0, 0, 0, None
    while i < len(text):
        j = _skip(text, i)
        if j != i:
            i = j
            continue
        c = text[i]
        if c == '{':
            if depth == 0:
                open_at = i
            depth += 1
        elif c == '}':
            depth -= 1
            if depth == 0 and open_at is not None:
                head = text[head_start:open_at]
                code = re.sub(r'/\*.*?\*/|//[^\n]*', '', head, flags=re.S)
                code = re.sub(r'^\s*#[^\n]*', '', code, flags=re.M)          # #include and the like
                m = None
                if '(' in code and '=' not in code.split('(')[0]:
                    for m in re.finditer(r'\b([A-Za-z_]\w*)\s*\(', code):
                        break
                if m and not code.strip().startswith(('#', 'struct', 'union', 'enum', 'typedef')):
                    # the definition starts at its first line of code (after a comment above it)
                    lines = head.split('\n')
                    k = 0
                    while k < len(lines) and (not lines[k].strip() or lines[k].lstrip().startswith(('/*', '*', '//', '#'))):
                        k += 1
                    start = head_start + sum(len(x) + 1 for x in lines[:k])
                    out.append((m.group(1), start, i + 1))
                head_start = i + 1
                open_at = None
        elif c == ';' and depth == 0:
            head_start = i + 1
        i += 1
    return out

#!/usr/bin/env python3
"""A feature reaches the game through src/port/api.h alone: this checks it.

    python3 tools/api_check.py [FILE...]      every file of src/features by default

A feature file is a .cpp or .h under src/features/ (CONTRIBUTING.md, "Writing a feature"): the
folder is the rule, so a new feature is checked by being where it belongs, and nothing else needs
marking. Such a file may not name the original's memory or its machinery, which api.h's handles
(oc::unit(i), oc::colony(i).side<Row>(), oc::game().year(), ...) stand in front of:

  far_ptr, near_ptr, code_ptr       the pointers the original stored (mem.h)
  DOS_LOCAL                         a local in the original's stack (mem.h)
  LIT, LIT_AT                       a literal copied into the data segment (mem.h)
  MK_FP, FP_SEG, FP_OFF, seg_byte   segment arithmetic
  mem_*                             the 1 MB's address functions (mem.h)
  g_*                               a 1994 global by its name (dgroup.h: g_units, g_game, ...), or
                                    the 1 MB itself (g_mem, g_dgroup, g_dg, g_ds); a feature's own
                                    statics are s_ names
  rand, srand                       a draw that is not the game's own to make: a feature draws
                                    from its random stream (random_streams.h)

Comments and the text of strings are not read; preprocessor lines are (a #define cannot hide a
name). The machine's own code (src/port's memory, DOS and C library layers, src/platform) and
the 1994 code (src/game) are not feature files: the check does not read them.

It ends with `api check: ok (N files)` or `api check: N problems`, one line above for each:
FILE:LINE: the name, and what to use instead.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FEATURES = os.path.join(ROOT, 'src', 'features')

REFUSED = [
    (r'\b(far_ptr|near_ptr|code_ptr)\b', 'a pointer the original stored: use api.h\'s handles'),
    (r'\bDOS_LOCAL\b', 'a local in the original\'s stack: a feature\'s locals are ordinary C++'),
    (r'\bLIT(_AT)?\b', 'a literal in the data segment: a feature\'s text is std::string, its words tr() (i18n.h)'),
    (r'\b(MK_FP|FP_SEG|FP_OFF|seg_byte)\b', 'segment arithmetic: use api.h\'s handles'),
    (r'\bmem_\w+', 'the 1 MB\'s addresses: use api.h\'s handles'),
    (r'\bg_\w+', 'a 1994 global or the 1 MB: use api.h (oc::game(), oc::unit(i), ...), or rec() of a handle; '
                 'a feature\'s own statics are s_ names'),
    (r'\b(rand|srand)\b', 'not the game\'s draw to make: draw from a random stream (random_streams.h)'),
]


def code(text):
    """the text with comments and the insides of strings and character constants blanked, its
    lines kept"""
    out = []
    i, n = 0, len(text)
    while i < n:
        if text.startswith('//', i):
            k = text.find('\n', i)
            k = n if k < 0 else k
            out.append(' ' * (k - i))
            i = k
        elif text.startswith('/*', i):
            k = text.find('*/', i + 2)
            k = n if k < 0 else k + 2
            out.append(re.sub(r'[^\n]', ' ', text[i:k]))
            i = k
        elif text[i] in '"\'':
            q = text[i]
            j = i + 1
            while j < n and text[j] != q and text[j] != '\n':
                j += 2 if text[j] == '\\' else 1
            out.append(q + re.sub(r'[^\n]', ' ', text[i + 1:j]) + (q if j < n else ''))
            i = j + 1
        else:
            out.append(text[i])
            i += 1
    return ''.join(out)


def feature_files():
    return sorted(os.path.join(d, f) for d, _, fs in os.walk(FEATURES) for f in fs
                  if f.endswith(('.cpp', '.h')))


def problems(path):
    out = []
    for no, line in enumerate(code(open(path, encoding='latin-1').read()).split('\n'), 1):
        for pattern, why in REFUSED:
            for m in re.finditer(pattern, line):
                out.append('%s:%d: %s: %s' % (os.path.relpath(path, ROOT), no, m.group(0), why))
    return out


def main(argv):
    files = [os.path.abspath(a) for a in argv] or feature_files()
    found = [p for f in files for p in problems(f)]
    for p in found:
        print(p)
    print('api check: ok (%d files)' % len(files) if not found else 'api check: %d problems' % len(found))
    return 1 if found else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

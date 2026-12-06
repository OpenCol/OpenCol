#!/usr/bin/env python3
"""OpenCol's own text (docs/text.md): the catalogue's checks, a new translation, its progress.

    python3 tools/text.py check          the catalogue and every translation (CI runs it)
    python3 tools/text.py new LANG       src/port/text/LANG.po from the English, to translate
    python3 tools/text.py stats          how much of each translation is done

The English is src/port/text/opencol.pot, each string under a key (msgctxt) the code names it
by: tr("key"), tr_n("key", n), trf(buf, size, "key", ...), trf_n(buf, size, "key", n, ...)
(src/port/i18n.h), or a <<key>> in the dialogs' layout src/port/text/OPENCOL.TXT. check fails on:
  - a key the code or OPENCOL.TXT names that the catalogue has not, or one the catalogue has
    that nothing names;
  - a translation whose conversions (%d, %2$s, ...) are not the English's, or whose plural forms
    are not as many as its Plural-Forms says;
  - a line of OPENCOL.TXT past 79 characters once its keys are replaced, in any language (the
    game reads 80 bytes a line);
  - a character the game's popup font cannot draw (\\ | `).
It reports, without failing: a translation's characters past ASCII (OpenCol writes them without
their accents: the game's fonts have 128 glyphs, docs/text.md), its strings not yet translated
or fuzzy, keys it has that the English no longer does, and an item that lost its "~" key letter.
Exit 1 when something fails.
"""
import os
import re
import sys
import unicodedata

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEXT = os.path.join(ROOT, 'src', 'port', 'text')
POT = os.path.join(TEXT, 'opencol.pot')
LAYOUT = os.path.join(TEXT, 'OPENCOL.TXT')
SOURCES = ('src/port', 'src/platform', 'src/main', 'src/game', 'src/features', 'src/mapedit')
NOT_DRAWN = '\\|`'                                  # FONTINTR's printable ASCII it has no glyph for
KEY = re.compile(r'^[a-z][a-z0-9_]*\.[a-z0-9_.]+$')
CONVERSION = re.compile(r'%(?:(\d+)\$)?[-+ #0-9.]*(l?[diuxXcs])|%%')


class Entry:
    def __init__(self):
        self.key, self.id, self.plural, self.forms, self.fuzzy, self.comments = None, '', None, {}, False, []


def unquote(s):
    s = s.strip()
    if not (s.startswith('"') and s.endswith('"')):
        raise ValueError('not a quoted string: %s' % s)
    out, i, body = [], 0, s[1:-1]
    while i < len(body):
        c = body[i]
        if c == '\\' and i + 1 < len(body):
            i += 1
            c = {'n': '\n', 't': '\t'}.get(body[i], body[i])
        out.append(c)
        i += 1
    return ''.join(out)


def quote(s):
    return '"%s"' % s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n')


def parse(path):
    """(header text, [Entry]) of a .po/.pot"""
    entries, e, field = [], Entry(), None
    header = ''

    def done():
        nonlocal e, header, field
        if e.key is not None:
            entries.append(e)
        elif e.id == '' and 0 in e.forms:
            header = e.forms[0]
        e, field = Entry(), None

    for n, raw in enumerate(open(path, encoding='utf-8').read().split('\n'), 1):
        line = raw.strip()
        try:
            if not line:
                done()
            elif line.startswith('#,'):
                e.fuzzy = 'fuzzy' in line
            elif line.startswith('#.'):
                e.comments.append(line[2:].strip())
            elif line.startswith('#'):
                pass
            elif line.startswith('msgctxt'):
                if e.key is not None or e.id or e.forms:
                    done()
                e.key, field = unquote(line[7:]), 'key'
            elif line.startswith('msgid_plural'):
                e.plural, field = unquote(line[12:]), 'plural'
            elif line.startswith('msgid'):
                e.id, field = unquote(line[5:]), 'id'
            elif line.startswith('msgstr['):
                k = int(line[7:line.index(']')])
                e.forms[k], field = unquote(line[line.index(']') + 1:]), ('form', k)
            elif line.startswith('msgstr'):
                e.forms[0], field = unquote(line[6:]), ('form', 0)
            elif line.startswith('"') and field:
                more = unquote(line)
                if field == 'key':
                    e.key += more
                elif field == 'id':
                    e.id += more
                elif field == 'plural':
                    e.plural += more
                else:
                    e.forms[field[1]] += more
            else:
                raise ValueError('cannot read: %s' % line)
        except ValueError as x:
            raise SystemExit('%s:%d: %s' % (os.path.relpath(path, ROOT), n, x))
    done()
    return header, entries


def nplurals(header):
    m = re.search(r'nplurals\s*=\s*(\d+)', header)
    return int(m.group(1)) if m else 2


def conversions(s):
    """the conversions of a format, each (argument, type), in the argument's order"""
    out, nxt = [], 0
    for m in CONVERSION.finditer(s):
        if m.group(0) == '%%':
            continue
        if m.group(1):
            out.append((int(m.group(1)) - 1, m.group(2)))
        else:
            out.append((nxt, m.group(2)))
            nxt += 1
    return sorted(set(out))


def used_keys():
    """{key: [where]} that the code names (a string literal that is a key) and OPENCOL.TXT's <<key>>"""
    used = {}
    for top in SOURCES:
        for d, _, files in os.walk(os.path.join(ROOT, top)):
            for f in files:
                if f.endswith(('.cpp', '.c', '.h')):
                    path = os.path.join(d, f)
                    for n, line in enumerate(open(path, encoding='utf-8', errors='replace'), 1):
                        if line.lstrip().startswith(('*', '/*', '//')):
                            continue                    # (a comment's example)
                        for lit in re.findall(r'"([a-z][a-z0-9_]*\.[a-z0-9_.]+)"', line):
                            if KEY.match(lit) and not lit.endswith(('.cpp', '.h', '.txt', '.po', '.pot')):
                                used.setdefault(lit, []).append('%s:%d' % (os.path.relpath(path, ROOT), n))
    for n, line in layout_lines():
        for k in re.findall(r'<<([^<>]*)>>', line):
            used.setdefault(k, []).append('src/port/text/OPENCOL.TXT:%d' % n)
    return used


def layout_lines():
    """OPENCOL.TXT's lines from its first section (n, line): the lines before it are its notes,
    which the game skips"""
    lines = open(LAYOUT, encoding='utf-8').read().split('\n')
    first = next((i for i, l in enumerate(lines) if l.startswith('@')), len(lines))
    return [(i + 1, l) for i, l in enumerate(lines) if i >= first]


def in_tr_call(where):
    """whether the line of a key's use calls tr/trf/tr_n/trf_n (else it may be another string)"""
    path, n = where.rsplit(':', 1)
    if path.endswith('OPENCOL.TXT'):
        return True
    line = open(os.path.join(ROOT, path), encoding='utf-8', errors='replace').read().split('\n')[int(n) - 1]
    return re.search(r'\btrf?(_n)?\s*\(', line) is not None


def ascii_of(s):
    """as OpenCol writes it in the game's characters (i18n.cpp: the letter without its accent)"""
    out = []
    for ch in s:
        if ord(ch) < 128:
            out.append(ch)
        else:
            base = unicodedata.normalize('NFD', ch)[0]
            out.append(base if ord(base) < 128 else '?')
    return ''.join(out)


def languages():
    return sorted(f[:-3] for f in os.listdir(TEXT) if f.endswith('.po'))


def expanded_layout(table):
    return [(n, re.sub(r'<<([^<>]*)>>', lambda m: table.get(m.group(1), m.group(1)), line))
            for n, line in layout_lines()]


def check():
    errors, notes = [], []
    _, english = parse(POT)
    keys = {e.key: e for e in english}
    dupes = [e.key for e in english if [x.key for x in english].count(e.key) > 1]
    for k in sorted(set(dupes)):
        errors.append('opencol.pot: the key %s twice' % k)
    used = used_keys()
    for k, where in sorted(used.items()):
        if k not in keys and any(in_tr_call(w) for w in where):
            errors.append('%s: the key %s is not in opencol.pot' % (where[0], k))
    for k in sorted(keys):
        if k not in used:
            errors.append('opencol.pot: the key %s, which nothing names' % k)
    for e in english:
        for s in [e.id] + ([e.plural] if e.plural else []):
            bad = sorted(set(c for c in s if c in NOT_DRAWN or ord(c) > 127))
            if bad:
                errors.append('opencol.pot: %s has %s, which the game cannot draw' % (e.key, ''.join(bad)))
    english_table = {e.key: e.id for e in english}
    for i, line in expanded_layout(english_table):
        if len(line) > 79:
            errors.append('OPENCOL.TXT:%d: %d characters in English (79 at most)' % (i, len(line)))
    for lang in languages():
        path = os.path.join(TEXT, lang + '.po')
        header, entries = parse(path)
        n = nplurals(header)
        table, missing, fuzzy, past = dict(english_table), 0, 0, set()
        for e in entries:
            name = '%s.po: %s' % (lang, e.key)
            if e.key not in keys:
                notes.append('%s: no longer in the English (obsolete)' % name)
                continue
            base = keys[e.key]
            if e.fuzzy:
                fuzzy += 1
                continue
            forms = [e.forms.get(k, '') for k in range(n)] if base.plural else [e.forms.get(0, '')]
            if not any(forms):
                missing += 1
                continue
            if base.plural and len(e.forms) != n:
                errors.append('%s: %d plural forms, the language has %d' % (name, len(e.forms), n))
            want = conversions(base.plural or base.id)
            for f in forms:
                if not f:
                    continue
                if conversions(f) != want and not (base.plural and conversions(f) == conversions(base.id)):
                    errors.append('%s: its conversions %s, the English %s' % (name, conversions(f), want))
                if '~' in base.id and '~' not in f:
                    notes.append('%s: no "~" key letter, as the English has' % name)
                bad = sorted(set(c for c in f if c in NOT_DRAWN))
                if bad:
                    errors.append('%s: %s, which the game cannot draw' % (name, ''.join(bad)))
                past |= set(c for c in f if ord(c) > 127)
            table[e.key] = ascii_of(forms[0])
        missing += sum(1 for k in keys if k not in {e.key for e in entries})
        for i, line in expanded_layout(table):
            if len(line) > 79:
                errors.append('%s.po: OPENCOL.TXT:%d is %d characters (79 at most)' % (lang, i, len(line)))
        if past:
            notes.append('%s.po: %s written without accents until OpenCol has fonts of its own (as %s)'
                         % (lang, ''.join(sorted(past)), ascii_of(''.join(sorted(past)))))
        if missing or fuzzy:
            notes.append('%s.po: %d of %d not translated, %d fuzzy (English shown)' % (lang, missing, len(keys), fuzzy))
    for n in notes:
        print('note: ' + n)
    for e in errors:
        print('error: ' + e)
    print('text: %d keys, %d translations (%s), %d errors' % (len(keys), len(languages()),
                                                            ', '.join(languages()) or 'none', len(errors)))
    return 1 if errors else 0


def new(lang):
    if not re.match(r'^[a-z]{2,3}(_[A-Z]{2})?$', lang):
        raise SystemExit('text: a language code, as de, pt_BR')
    path = os.path.join(TEXT, lang + '.po')
    if os.path.exists(path):
        raise SystemExit('text: %s is there already' % os.path.relpath(path, ROOT))
    _, english = parse(POT)
    out = ['# OpenCol\'s words in %s (docs/text.md). MIT, as OpenCol (LICENSE).' % lang,
           'msgid ""', 'msgstr ""',
           quote('Project-Id-Version: OpenCol\n'), quote('Language: %s\n' % lang),
           quote('MIME-Version: 1.0\n'), quote('Content-Type: text/plain; charset=UTF-8\n'),
           quote('Content-Transfer-Encoding: 8bit\n'),
           quote('Plural-Forms: nplurals=2; plural=(n != 1);\n'), '']
    for e in english:
        out += ['#. ' + c for c in e.comments]
        out += ['msgctxt ' + quote(e.key), 'msgid ' + quote(e.id)]
        if e.plural:
            out += ['msgid_plural ' + quote(e.plural), 'msgstr[0] ""', 'msgstr[1] ""']
        else:
            out.append('msgstr ""')
        out.append('')
    open(path, 'w', encoding='utf-8').write('\n'.join(out))
    print('text: %s made; set its Plural-Forms for the language (the GNU gettext manual lists them)'
          % os.path.relpath(path, ROOT))
    return 0


def stats():
    _, english = parse(POT)
    keys = {e.key for e in english}
    for lang in languages():
        _, entries = parse(os.path.join(TEXT, lang + '.po'))
        done = sum(1 for e in entries if e.key in keys and not e.fuzzy and any(e.forms.values()))
        print('%-6s %3d of %d (%d%%)' % (lang, done, len(keys), 100 * done // max(len(keys), 1)))
    return 0


def main(argv):
    if argv[:1] == ['check']:
        return check()
    if argv[:1] == ['new'] and len(argv) == 2:
        return new(argv[1])
    if argv[:1] == ['stats']:
        return stats()
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

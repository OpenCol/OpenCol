"""OpenCol's own text (src/port/i18n.h, docs/text.md): the English catalogue built in, a
translation (LANG.po) read from the folder the game writes to, its plural rule, its words in the
game's characters; and OPENCOL.TXT, the dialogs' layout, read by the game's own text code with its
keys replaced."""
import ctypes
import os

from game import Game

DEMO = dict(seed=0x0101, args='-D -D -C:N')

# a test language: three plural forms (Polish's rule), a reordered format, an accent, a fuzzy
# entry and an untranslated one
XX = r'''msgid ""
msgstr ""
"Language: xx\n"
"Content-Type: text/plain; charset=UTF-8\n"
"Plural-Forms: nplurals=3; plural=(n==1 ? 0 : n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2);\n"

msgctxt "settings.title"
msgid "SETTINGS"
msgstr "RÉGLAGES"

msgctxt "settings.display"
msgid "Display"
msgstr "Affichage"

msgctxt "screen_size.size"
msgid "%1$dx%2$d (%3$d x %4$d squares)"
msgstr "%3$d x %4$d cases (%1$dx%2$d)"

msgctxt "saves.keep"
msgid "Keep the last turn's autosave"
msgid_plural "Keep the last %d turns' autosaves"
msgstr[0] "one %d"
msgstr[1] "few %d"
msgstr[2] "many %d"

#, fuzzy
msgctxt "settings.sound"
msgid "Sound"
msgstr "Not yet"

msgctxt "settings.input"
msgid "Input"
msgstr ""
'''


def api(g):
    L = g.lib
    for f in ('tr', 'tr_n', 'i18n_language', 'text_get'):
        getattr(L, f).restype = ctypes.c_char_p
    L.tr.argtypes = [ctypes.c_char_p]
    L.tr_n.argtypes = [ctypes.c_char_p, ctypes.c_long]
    L.i18n_set_language.argtypes = [ctypes.c_char_p]
    return L


def trf(L, key, *ints):
    """trf, through port_trf_ints: ctypes cannot make a variadic call on Apple's arm64"""
    buf = ctypes.create_string_buffer(256)
    args = (list(ints) + [0, 0, 0, 0])[:4]
    L.port_trf_ints.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_char_p] + [ctypes.c_int] * 4
    L.port_trf_ints(buf, 256, key.encode(), *args)
    return buf.value


def section(g, L, key):
    """the lines of OPENCOL.TXT's section, as the game's text code reads them"""
    assert g.call('text_open', 'OPENCOL', key) == 0, key
    lines = []
    while True:
        line = L.text_get()
        if line is None or line.startswith(b'@'):
            break
        lines.append(line)
    g.call('text_close')
    return lines


def test_english_built_in():
    with Game(**DEMO) as g:
        assert g.run_to(turn=2, kind=2)
        L = api(g)
        assert L.i18n_language() == b'en'
        assert L.tr(b'settings.title') == b'SETTINGS'
        assert L.tr(b'no.such.key') == b'no.such.key', 'a key the catalogue lacks: itself'
        assert trf(L, 'screen_size.size', 800, 600, 45, 37) == b'800x600 (45 x 37 squares)'
        assert L.tr_n(b'saves.keep', 1) == b"Keep the last turn's autosave"
        assert L.tr_n(b'saves.keep', 10) == b"Keep the last %d turns' autosaves"
        assert section(g, L, 'SETTINGS')[:3] == [b'^SETTINGS', b'', b'Display'], 'the layout, its keys in English'
        assert g.call('text_open', 'OPENCOL', 'NOSUCHKEY') == 1
        assert g.call('text_open', 'GAME', 'SAVEGOOD') == 0, 'the game\'s own files as before'
        g.call('text_close')


def test_a_translation_in_the_write_folder():
    with Game(**DEMO) as g:
        assert g.run_to(turn=2, kind=2)
        L = api(g)
        open(os.path.join(g.write, 'xx.po'), 'w', encoding='utf-8').write(XX)
        assert L.i18n_set_language(b'xx') == 1 and L.i18n_language() == b'xx'
        assert L.tr(b'settings.title') == b'REGLAGES', 'its words, the accent dropped (the fonts are ASCII)'
        assert trf(L, 'screen_size.size', 800, 600, 45, 37) == b'45 x 37 cases (800x600)', 'reordered'
        forms = [L.tr_n(b'saves.keep', n) for n in (1, 2, 4, 5, 12, 22, 25)]
        assert forms == [b'one %d', b'few %d', b'few %d', b'many %d', b'many %d', b'few %d', b'many %d']
        assert L.tr(b'settings.sound') == b'Sound', 'a fuzzy entry: the English'
        assert L.tr(b'settings.input') == b'Input', 'an untranslated entry: the English'
        assert L.tr(b'menu.back') == b'Back', 'an entry it lacks: the English'
        assert section(g, L, 'SETTINGS')[:4] == [b'^REGLAGES', b'', b'Affichage', b'Sound']
        assert L.i18n_set_language(b'zz') == 0 and L.tr(b'settings.title') == b'SETTINGS', 'none: English'
        assert L.i18n_set_language(b'en') == 1 and L.tr(b'settings.display') == b'Display'

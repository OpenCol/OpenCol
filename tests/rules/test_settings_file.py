"""opencol's settings file (src/port/ini.h): OPENCOL.INI, sections and comments a person reads; the
settings Settings writes go into it in place, the lines it does not know and the comments kept,
and a bare key=value file (OpenCol 0.6's OPENCOL.CFG) reads the same."""
import ctypes
import os

from game import Game

# settings_enable(const char *, bool, bool, bool) and settings_save(void): C++, by their Itanium
# names (Clang's and GCC's alike)
SETTINGS_ENABLE = '_Z15settings_enablePKcbbb'
SETTINGS_SAVE = '_Z13settings_savev'


def enable_and_save(g, text):
    path = os.path.join(g.write, 'OPENCOL.INI')
    with open(path, 'w') as f:
        f.write(text)
    enable = getattr(g.lib, SETTINGS_ENABLE)
    enable.argtypes = [ctypes.c_char_p, ctypes.c_bool, ctypes.c_bool, ctypes.c_bool]
    enable(path.encode(), True, True, True)
    getattr(g.lib, SETTINGS_SAVE)()
    with open(path) as f:
        return f.read().split('\n')


def section_of(lines, key):
    section = None
    for l in lines:
        s = l.strip()
        if s.startswith('['):
            section = s[1:-1]
        elif s.split('=')[0].strip() == key and not s.startswith(';'):
            return section, s
    return None, None


def test_a_bare_files_lines_stay_and_new_ones_go_to_sections():
    with Game(seed=0x0101, args='-D -D -C:N') as g:
        lines = enable_and_save(g, 'music-volume=30\ngame=/somewhere/COLONIZE\nsomething-new=7\n')
        assert section_of(lines, 'music-volume') == (None, 'music-volume = 30'), \
            'a line already there keeps its place'
        assert section_of(lines, 'game') == (None, 'game = /somewhere/COLONIZE'), lines
        assert section_of(lines, 'something-new') == (None, 'something-new = 7'), \
            'a line opencol does not know is kept'
        assert section_of(lines, 'edge-scroll') == ('Input', 'edge-scroll = on'), \
            'a new one goes to its section'


def test_comments_and_spacing_and_case_are_the_files():
    text = ('; my own note\n[Sound]\n  MUSIC-VOLUME   =   40\n\n[Display]\n; stretch = off\n'
            '[Mine]\ncolour = blue\n')
    with Game(seed=0x0101, args='-D -D -C:N') as g:
        lines = enable_and_save(g, text)
        assert lines[0] == '; my own note', lines
        assert 'music-volume = 40' in lines, 'the value read whatever its case and spacing'
        assert section_of(lines, 'stretch') == ('Display', 'stretch = off'), \
            'a commented-out key takes its line'
        assert section_of(lines, 'colour') == ('Mine', 'colour = blue'), lines
        assert sum(1 for l in lines if l.strip().lower().startswith('music-volume')) == 1, lines

"""opencol's sound settings (docs/volume-plan.md): the volumes in the sound card's mix, and the
original's three switches following Settings' SOUND in a new game and in a loaded one."""
import ctypes
import os
import tempfile

from game import LIB, Game

# settings_enable(const char *path, bool screen_given, bool pixels_given, bool scale_given): C++,
# by its Itanium name (Clang's and GCC's alike)
SETTINGS_ENABLE = '_Z15settings_enablePKcbbb'


def sound_card():
    lib = ctypes.CDLL(LIB)
    lib.soundcard_set_volume.argtypes = [ctypes.c_int, ctypes.c_int]
    lib.soundcard_mix.argtypes = [ctypes.c_int32, ctypes.c_int32, ctypes.c_int]
    lib.soundcard_mix.restype = ctypes.c_int16
    return lib


def enable(g, lines):
    """OPENCOL.INI with these lines, read as opencol reads it at its start"""
    path = os.path.join(g.write, 'OPENCOL.INI')
    with open(path, 'w') as f:
        f.write(''.join(l + '\n' for l in lines))
    fn = getattr(g.lib, SETTINGS_ENABLE)
    fn.argtypes = [ctypes.c_char_p, ctypes.c_bool, ctypes.c_bool, ctypes.c_bool]
    fn(path.encode(), True, True, True)


def switches(g):
    d = g.dg
    return (bool(d.g_sound_music), bool(d.g_sound_event_music), bool(d.g_sound_effects),
            g.game_record().hint_flags & 0xe)


def test_at_full_volume_the_mix_is_the_cards():
    lib = sound_card()
    lib.soundcard_set_volume(100, 100)
    for opl in (-32768, -12345, -1, 0, 1, 777, 32767):
        for dsp in (-16384, -3, 0, 5, 16256):
            for tune in (0, 1):
                want = max(-32768, min(32767, opl + dsp))
                assert lib.soundcard_mix(opl, dsp, tune) == want, (opl, dsp, tune)


def test_each_volume_scales_its_own_sound():
    lib = sound_card()
    lib.soundcard_set_volume(0, 100)
    assert lib.soundcard_mix(20000, 0, 0) == 0, 'the music off: the OPL2 silent'
    assert lib.soundcard_mix(0, 9000, 1) == 0, 'the music off: a tune\'s samples on the DSP too'
    assert lib.soundcard_mix(20000, 9000, 0) == 9000, 'the music off: the effects as they were'
    lib.soundcard_set_volume(100, 0)
    assert lib.soundcard_mix(20000, 9000, 0) == 20000, 'the sound off: the effects silent, the music not'
    assert lib.soundcard_mix(20000, 9000, 1) == 29000, 'the sound off: a tune\'s samples still play'
    lib.soundcard_set_volume(50, 50)
    assert lib.soundcard_mix(8000, 4000, 0) == 3000, 'at 50% a quarter: the square of the share'


def test_a_new_game_takes_the_sound_of_settings():
    with Game(seed=0x0101, args='-D -D -C:N') as g:
        enable(g, ['music-volume=0', 'sound-volume=50', 'background-music=off'])
        assert g.run_to(kind=2), 'the game reaches its first turn'
        assert switches(g) == (False, False, True, 8), switches(g)


def test_a_loaded_game_takes_the_sound_of_settings_not_the_saves():
    with Game(seed=0x0101, args='-D -D -C:N') as g:
        enable(g, ['music-volume=100', 'sound-volume=100', 'background-music=on'])
        assert g.run_to(kind=2), 'the game reaches its first turn'
        assert switches(g) == (True, True, True, 0xe), switches(g)
        name = ctypes.create_string_buffer(b'COLONY07.SAV')
        g.lib.save_game.argtypes = g.lib.load_game_file.argtypes = [ctypes.c_char_p]
        assert g.lib.save_game(name) == 0, 'saved, with every switch on'
        enable(g, ['music-volume=0', 'sound-volume=30', 'background-music=off'])
        assert g.lib.load_game_file(name) == 0, 'loaded'
        assert switches(g) == (False, False, True, 8), switches(g)

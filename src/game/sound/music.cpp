/* sound/music.cpp -- music: moods and tracks.
 *
 * From decomp/src/root_029f. */
#include "port.h"
#include "sound/sound.h"
#include "lib/lib.h"

int16_t music_by_number(int16_t x)
{
    int16_t r = 0x25;
    switch (x) {
    case 0x01:
        r = SOUND_MUSIC_BIRD_SONG;
        break;
    case 0x02:
        r = SOUND_MUSIC_SMOKY_TUNE;
        break;
    case 0x03:
        r = SOUND_MUSIC_CORNWALL;
        break;
    case 0x04:
        r = SOUND_MUSIC_SHADY_GROVE;
        break;
    case 0x05:
        r = SOUND_MUSIC_HOLE_IN_THE_WALL;
        break;
    case 0x06:
        r = SOUND_MUSIC_NIGHTINGALE;
        break;
    case 0x07:
        r = SOUND_MUSIC_BONNY_MORN;
        break;
    case 0x08:
        r = SOUND_MUSIC_FIDDLERS_DANCE;
        break;
    case 0x09:
        r = SOUND_MUSIC_JINE_THE_CAVALRY;
        break;
    case 0x0a:
        r = SOUND_MUSIC_JOE_CLARK;
        break;
    case 0x0b:
        r = SOUND_MUSIC_LITTLE_FIDDLE;
        break;
    case 0x0c:
        r = SOUND_MUSIC_HORNPIPE;
        break;
    case 0x0d:
    case 0x0e:
    case 0x0f:
    case 0x10:
    case 0x11:
    case 0x12:
        r = x + 0x1b;
        break;
    case 0x13:
    case 0x14:
    case 0x15:
    case 0x16:
        r = x + 0x1b;
        break;
    case 0x17:
        r = SOUND_MUSIC_NATIVES;
        break;
    case 0x18:
        r = SOUND_MUSIC_INDIAN_VICTORY;
        break;
    case 0x19:
        r = SOUND_MUSIC_TENOCHTITLAN;
        break;
    case 0x1a:
        r = SOUND_MUSIC_PIZARRO_AT_CUZCO;
        break;
    }
    return r;
}

void check_music(void)
{
    int16_t tune;
    int16_t code;
    int16_t count;
    int16_t first;

    if (g_sound_music == 0 && g_music_change == 0)
        return;
    if (sound_control(8) != 0)
        return;
    g_music_change = 0;
    if (g_pending_track >= 0) {
        tune = g_pending_track;
        g_pending_track = -1;
    } else {
        random_activate(g_music_seed);
        if ((g_game.game_flags & GAMEFLAG_INDEPENDENCE) == 0) {
            first = 1;
            count = 12;
            if (rand_range(0, 8) == 0) {
                first = 13;
                count = 11;
            }
        } else {
            first = 13;
            count = 6;
            if (rand_range(0, 4) == 0) {
                first = 1;
                count = 12;
            }
        }
        if (g_debug_mode) {
            first = 1;
            count = 0x18;
        }
        switch (g_mood) {
        case 1:
            first = 1;
            count = 7;
            break;
        case 2:
            first = 8;
            count = 5;
            break;
        case MOOD_INDEPENDENCE:
            first = 0x0d;
            count = 6;
            break;
        case MOOD_MILITARY:
            first = 0x13;
            count = 4;
            break;
        case MOOD_NATIVES:
            if (g_cur_track != SOUND_MUSIC_NATIVES) {
                first = 0x17;
                count = 1;
            }
            break;
        case MOOD_TENOCHTITLAN:
            if (g_cur_track != SOUND_MUSIC_TENOCHTITLAN) {
                first = 0x19;
                count = 1;
            }
            break;
        case MOOD_PIZARRO_AT_CUZCO:
            if (g_cur_track != SOUND_MUSIC_PIZARRO_AT_CUZCO) {
                first = 0x1a;
                count = 1;
            }
            break;
        }
        do {
            code = rand_range(0, count - 1) + first;
            tune = music_by_number(code);
        } while (g_cur_track == tune);
        random_activate(g_random_seed);
        if (g_mood == 0) {
            g_mood = MOOD_PIZARRO_AT_CUZCO;
            if (code <= 0x19)
                g_mood = MOOD_TENOCHTITLAN;
            if (code <= 0x18)
                g_mood = MOOD_NATIVES;
            if (code <= 0x16)
                g_mood = MOOD_MILITARY;
            if (code <= 0x12)
                g_mood = MOOD_INDEPENDENCE;
            if (code <= 0x0c)
                g_mood = 2;
            if (code <= 6)
                g_mood = 1;
        }
        g_prev_group = g_mood;
        g_mood = g_next_mood;
        g_next_mood = 0;
    }
    g_cur_track = tune;
    sound_play(tune);
}

void force_music(int16_t track)
{
    if (track != g_cur_track) {
        g_pending_track = track;
        if (g_sound_event_music != 0 && g_sound_music == 0)
            g_music_change = 1;
        if (track >= 0)
            sound_play(SOUND_STOP_MUSIC);
    }
}

void set_mood(int16_t mood)
{
    g_mood = mood;
}

void set_next_mood(int16_t mood)
{
    g_next_mood = mood;
}

void force_mood(int16_t mood)
{
    set_mood(mood);
    if (g_prev_group != mood) {
        if (g_sound_event_music != 0 && g_sound_music == 0)
            g_music_change = 1;
        sound_play(SOUND_STOP_MUSIC);
    }
}

void new_mood(int16_t mood)
{
    if (g_sound_event_music != 0 && g_sound_music == 0)
        force_mood(mood);
    else
        set_mood(mood);
}

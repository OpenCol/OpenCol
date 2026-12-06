/* moods.h -- the music's moods: g_mood, g_next_mood and g_prev_group.
 *
 * check_music (music.cpp) turns a mood into a range of chooser codes, and music_by_number turns a
 * code into a tune id (sounds.h). The names are PICKMUSIC's groups: mood 3's codes are exactly the
 * Independence Tunes and mood 4's the Military Tunes; 5..7 each play one Indian tune. Moods 1 and
 * 2 split the twelve unlabelled jukebox tunes (codes 1-7 and 8-12), and no text names them, so
 * they stay numbers. 0 is no mood: check_music draws by era and sets the mood from the code drawn.
 */
#ifndef MOODS_H
#define MOODS_H

#define MOOD_INDEPENDENCE     3
#define MOOD_MILITARY         4
#define MOOD_NATIVES          5 /* SOUND_MUSIC_NATIVES */
#define MOOD_TENOCHTITLAN     6
#define MOOD_PIZARRO_AT_CUZCO 7

#endif

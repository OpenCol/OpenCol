/* sound/sound.h -- music and sound effects.
 *
 * The functions src/game/sound/ defines, by file, in the order of their definitions. C linkage:
 * the tests call the port's functions by their names. */
#ifndef GAME_SOUND_H
#define GAME_SOUND_H
// clang-format off: one declaration per line, the table the tools read
#include "records.h"
extern "C" {

/* sound/music.cpp */
int16_t music_by_number(int16_t x);
void check_music(void);
void force_music(int16_t track);
void set_mood(int16_t mood);
void set_next_mood(int16_t mood);
void force_mood(int16_t mood);
void new_mood(int16_t mood);

/* sound/sound.cpp */
void sound_play(int16_t n);
char snd_rec_letter(int16_t n);
int16_t snd_rec_index(int16_t n);
void sound_shutdown(void);
int16_t sound_load(char *name, char letter, int16_t port, int16_t a, int16_t b, int16_t c, int16_t d, int16_t e, int16_t f);
}
// clang-format on
#endif

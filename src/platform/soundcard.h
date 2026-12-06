/* soundcard.h -- the original's sound driver, run on an emulated Sound Blaster (soundcard.cpp). */
#ifndef PLATFORM_SOUNDCARD_H
#define PLATFORM_SOUNDCARD_H
#include <stdint.h>

extern "C" {
void soundcard_disable(void); /* --no-sound: as with no card */
/* the driver #SOUND.COL names (its letter: N is none, any other runs ASOUND.COL), loaded and
 * relocated in a DOS block: the block, or 0 (no audio, no driver, --no-sound) */
uint16_t soundcard_load(const char *path);
void soundcard_free(void);
int soundcard_active(void);
/* the driver's entry (0 init, 1 control, 2 stop, 3 poll, 4 tick) with C's arguments: its AX */
uint16_t soundcard_call(int entry, const uint16_t *args, int n);
void soundcard_start(void); /* after init: the samples flow, the timer's calls run */
/* opencol's volumes, 0 to 100 (Settings, SOUND): the music's (the OPL2, and the DSP while a tune's
 * samples play) and the effects' (the DSP); 100 is the card's own level */
void soundcard_set_volume(int music, int sound);
/* one sample as the card mixes it at the volumes set: the OPL2's, and the DSP's (a tune's when
 * dsp_music) -- the tests' view of the mix */
int16_t soundcard_mix(int32_t opl, int32_t dsp, int dsp_music);
}
#endif

/* sound/sound.cpp -- sound effects and the sound driver.
 *
 * From decomp/src/root_02d8, decomp/src/root_105f, decomp/src/root_1063, decomp/src/ovl30_78422. */
#include "port.h"
#include "sound/sound.h"
#include "lib/lib.h"

void sound_play(int16_t n)
{
    int16_t effect;
    int16_t sys;
    int16_t music;

    sys = 0;
    music = 0;
    effect = 0;
    if (n < 0x10)
        sys = 1;
    if (n & 0x40)
        effect = 1;
    if (n & 0x20)
        music = 1;
    if (sys || (music && g_sound_event_music != 0) || (effect && g_sound_effects != 0))
        sound_control(n);
}

char snd_rec_letter(int16_t n)
{
    SndRec *r;
    int16_t found;
    char v;

    v = 'N';
    found = 0;
    r = g_snd_recs;
    while (r < g_snd_recs + 16) {
        if (r->key == n) {
            found = -1;
            v = r->val;
        }
        r++;
        if (found)
            break;
    }
    return v;
}

int16_t snd_rec_index(int16_t n)
{
    SndRec *r;
    int16_t i;
    int16_t found;
    int16_t idx;

    idx = -1;
    i = found = 0;
    r = g_snd_recs;
    while (r < g_snd_recs + 16) {
        if (r->key == n) {
            found = -1;
            idx = i;
        }
        r++;
        i++;
        if (found)
            break;
    }
    return idx;
}

void sound_shutdown(void)
{
    if (g_sound_slot) {
        sound_control(0);
        timer_poll_sound(0);
        sound_driver_stop();
        sound_driver_free(g_sound_slot);
        sound_driver_unlink();
    }
    g_sound_slot = 0;
}

int16_t sound_load(char *name, char letter, int16_t port, int16_t a, int16_t b, int16_t c, int16_t d,
                   int16_t e, int16_t f)
{
    DOS_LOCAL(char, path, [80]);
    DOS_LOCAL(char, buf, [80]);
    char *p;

    strcpy(buf, name);
    for (p = buf; *p; p++)
        if (*p == '#')
            *p = letter;
    if (g_switch_l)
        strcpy(path, buf);
    else
        build_data_path(path, buf);
    sound_shutdown();
    g_sound_slot = sound_driver_load(path);
    if (g_sound_slot) {
        sound_driver_link(g_sound_slot);
        while (sound_driver_init(port, a, b, c, d, e, f))
            ;
    } else
        sound_driver_unlink();
    timer_poll_sound(g_sound_slot);
    return g_sound_slot;
}

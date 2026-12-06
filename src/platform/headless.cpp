/* headless.cpp -- the backend without a window (backend.h), for the tests and for runs nobody
 * watches: no time passes (with the oracle's virtual clock every tick read is one tick), the
 * keyboard and the mouse read a script, and nothing is shown. The mouse is the tests' (DOSBox-X's
 * driver: present, two buttons), where the script puts it: never moved or pressed without one,
 * so its event handler never runs. */
#define MSC_IMPL /* the native C library, not the game's */
#include <stdio.h>
#include <stdlib.h>
#include "port.h"
#include "run.h"
#include "load.h"
#include "backend.h"
#include "debug_env.h"

extern "C" int backend_open(void)
{
    return 0;
}
extern "C" void backend_close(void) {}
extern "C" int backend_realtime(void)
{
    return 0;
}
extern "C" uint64_t backend_now_us(void)
{
    return 0;
}
extern "C" void backend_poll(void) {}
extern "C" void backend_host(int) {}

/* ---------------------------------------------------------------- keyboard
 *
 * the keyboard script: each key is delivered once the keyboard has been polled `polls` times
 * since the last key (as tests/oracle's INT 16h hook does). An entry whose key is F000h | x is
 * the mouse's instead, with the next one (buttons << 8 | y, E000h); x and y in the driver's
 * 640 x 200 units. While it is next there is no key, and the mouse reads take it once they
 * have read the mouse as it was `polls` times (as the oracle's INT 33h hook does). */
struct ScriptKey {
    uint16_t polls, key;
};
static ScriptKey s_keys[4096];
static int s_nkeys, s_next_key;
static uint32_t s_polls;

/* port_screens(1): a checkpoint of kind 3 before each key and each mouse step the script gives,
 * as the oracle records them for a scripted session (load.h) */
static int s_screens;

extern "C" void port_screens(int on)
{
    s_screens = on;
}

static bool mouse_next(void)
{
    return s_next_key + 1 < s_nkeys && (s_keys[s_next_key].key & 0xf000) == 0xf000;
}

static void keylog(const char *what, uint16_t a, uint16_t b)
{
    if (!debug_env(ENV_PORT_KEYLOG))
        return;
    fprintf(stderr, "%s %08x key %04x after %u polls:", what, (unsigned)platform_ticks(), a, b);
    mem_callers(stderr, 1, 6);
    fputc('\n', stderr);
}

extern "C" void port_keys(const uint16_t *pairs, int n)
{
    s_nkeys = n < 4096 ? n : 4096;
    for (int i = 0; i < s_nkeys; i++)
        s_keys[i] = {pairs[2 * i], pairs[2 * i + 1]};
    s_next_key = 0;
    s_polls = 0;
}

extern "C" uint16_t backend_key_peek(void)
{
    if (s_next_key >= s_nkeys) {
        /* the script is done: no key, ever. OPENCOL_IDLE_STOP=N ends the run after N more polls
         * (designing a script: see where it got, OPENCOL_SHOT) */
        static long idle_stop = debug_env(ENV_OPENCOL_IDLE_STOP) ? atol(debug_env(ENV_OPENCOL_IDLE_STOP)) : 0;
        static long idle;
        if (idle_stop && ++idle > idle_stop)
            throw PortStall{"the key script is done"};
        return 0;
    }
    if (mouse_next()) { /* the mouse's turn: no key, no poll counted */
        static long idle_stop = debug_env(ENV_OPENCOL_IDLE_STOP) ? atol(debug_env(ENV_OPENCOL_IDLE_STOP)) : 0;
        static long idle;
        if (idle_stop && ++idle > 50 * idle_stop)
            throw PortStall{"the game polls the keyboard; the script's next entry is the mouse's"};
        return 0;
    }
    if (s_polls >= s_keys[s_next_key].polls)
        return s_keys[s_next_key].key;
    s_polls++;
    return 0;
}

extern "C" uint16_t backend_key_read(void)
{
    if (s_next_key >= s_nkeys) {
        /* nothing left to type: the original would wait for a key for ever */
        throw PortStall{"the game waits for a key the script does not have"};
    }
    if (mouse_next()) /* the original would wait here for ever too */
        throw PortStall{"the game waits for a key; the script's next entry is the mouse's"};
    keylog("K", s_keys[s_next_key].key, (uint16_t)s_polls);
    if (const char *shots = debug_env(ENV_OPENCOL_SHOTS)) { /* the screen before every key: PREFIX-NNNN.ppm */
        char path[1024];
        snprintf(path, sizeof path, "%s-%04d.ppm", shots, s_next_key);
        display_write_ppm(path);
    }
    if (s_screens)
        port_checkpoint(3);
    s_polls = 0;
    return s_keys[s_next_key++].key;
}

/* ---------------------------------------------------------------- mouse: where the script puts it
 *
 * A read (int 33h 03h) takes the script's next entry if it is the mouse's and due: the position
 * and the buttons. A new position is a movement, for the driver's event handler (machine.cpp calls
 * it from the read, as the oracle's hook does). */
static uint16_t s_mouse_x = 320, s_mouse_y = 100, s_mouse_b; /* where DOSBox's reset puts it */
static bool s_mouse_moved;

extern "C" uint16_t backend_mouse(uint16_t *x, uint16_t *y)
{
    keylog("m", 0, (uint16_t)s_polls);
    if (mouse_next() && s_polls++ >= s_keys[s_next_key].polls) {
        const ScriptKey &e = s_keys[s_next_key + 1];
        uint16_t nx = s_keys[s_next_key].key & 0x0fff, ny = e.polls & 0xff;
        keylog("M", s_keys[s_next_key].key, e.polls);
        if (s_screens)
            port_checkpoint(3);
        if (nx != s_mouse_x || ny != s_mouse_y)
            s_mouse_moved = true;
        s_mouse_x = nx;
        s_mouse_y = ny;
        s_mouse_b = e.polls >> 8;
        s_next_key += 2;
        s_polls = 0;
    }
    *x = s_mouse_x;
    *y = s_mouse_y;
    return s_mouse_b;
}

extern "C" int backend_mouse_moved(uint16_t *x, uint16_t *y)
{
    if (!s_mouse_moved)
        return 0;
    s_mouse_moved = false;
    *x = s_mouse_x;
    *y = s_mouse_y;
    return 1;
}

extern "C" int backend_pointer_edge(int *dx, int *dy)
{
    *dx = *dy = 0;
    return 0;
}

extern "C" int backend_middle_button(void)
{
    return 0;
}

extern "C" int backend_wheel(void)
{
    return 0;
}

/* the tests' turns of the wheel for a list (port_wheel), never a recording's: the map's zoom reads
 * backend_wheel, which stays 0 */
static float s_test_wheel;

extern "C" void port_wheel(float turns)
{
    s_test_wheel += turns;
}

extern "C" float backend_wheel_amount(void)
{
    float n = s_test_wheel;
    s_test_wheel = 0;
    return n;
}

extern "C" void backend_mouse_reset(void)
{
    s_mouse_x = 320;
    s_mouse_y = 100;
    s_mouse_b = 0;
    s_mouse_moved = false;
}

/* ---------------------------------------------------------------- the retrace: alternates, so a
 * wait loop ends */
extern "C" uint8_t backend_input_status(void)
{
    static uint8_t status;
    status ^= 0x09;
    return status;
}

extern "C" void backend_message(const char *text)
{
    fprintf(stderr, "%s\n", text);
}

extern "C" void backend_crash_message(const char *text, const char *)
{
    fprintf(stderr, "%s\n", text);
}

extern "C" void backend_set_game_dir(const char *, const char *) {}

/* no folder of the player's, nobody to ask: the tests name their folders */
extern "C" const char *backend_program_dir(void)
{
    return "";
}

extern "C" const char *backend_own_dir(void)
{
    return "";
}

extern "C" int backend_choose_folder(const char *, const char *, char *, int)
{
    return -1;
}

/* no map editor: the tests' menus are the original's */
extern "C" int backend_mapedit_available(void)
{
    return 0;
}

extern "C" int backend_mapedit(const char *, char *, int)
{
    return 0;
}

/* no sound card: the tests' original has none */
extern "C" int backend_audio_available(void)
{
    return 0;
}

extern "C" int backend_audio_start(int, void (*)(int16_t *, int))
{
    return 1;
}

/* the canvas that fits the window, for the wide view's fit (canvas.cpp): no window */
int display_fit_canvas(int *w, int *h)
{
    (void)w;
    (void)h;
    return 0;
}

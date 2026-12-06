/* host.cpp -- the map editor's machine (platform/host.h) in opencol's window.
 *
 * The editor's own host is a window of its own (host_sdl.c); built into opencol it runs here
 * instead, in the game's window (sdl_window.h) while the game waits: its screen, at the game's
 * size (the wide view's canvas, else the VGA's 320x200), through its own DAC, the keyboard as the BIOS queued it, the INT 33h mouse in screen
 * pixels, a millisecond clock. A US keyboard's codes, from the scan codes, as host_sdl.c makes
 * them. Closing the window ends the program, as it does in the game (mapedit_run). */
#include <string.h>
#include <vector>
#include <SDL3/SDL.h>
#include "sdl_window.h"
#include "mapedit_run.h"
#include "prefix.h"
extern "C" {
#include "host.h"
}

#define QUEUE 32                            /* the BIOS buffer held 15; the editor drains it often */

static std::vector<uint8_t> s_vga(HOST_W * HOST_H);
static std::vector<uint32_t> s_rgb(HOST_W * HOST_H);
int host_w = HOST_W, host_h = HOST_H;
uint8_t *host_vga = s_vga.data();
uint8_t host_vga_pal[0x300];

static struct {
    uint8_t dac[256 * 3];
    uint16_t keys[QUEUE];
    int key_head, key_tail;
    int shift;
    int mouse_x, mouse_y, buttons;
    int quit;
    uint64_t t0;
    int virtual_time;
    uint32_t virtual_ms;
    int dirty;
    uint32_t last_present;
    HostMouseHandler mouse_handler;
    HostKeyHook key_hook;
} H;

/* ---- keyboard */

struct KeyDef { uint8_t scan, plain, shifted; };

/* SDL scan code -> PC scan code (set 1) and the ASCII a US keyboard gives, plain and shifted */
static const KeyDef *keydef(int sc)
{
    static const struct { int sdl; KeyDef k; } table[] = {
        {SDL_SCANCODE_ESCAPE, {0x01, 0x1b, 0x1b}},
        {SDL_SCANCODE_1, {0x02, '1', '!'}}, {SDL_SCANCODE_2, {0x03, '2', '@'}},
        {SDL_SCANCODE_3, {0x04, '3', '#'}}, {SDL_SCANCODE_4, {0x05, '4', '$'}},
        {SDL_SCANCODE_5, {0x06, '5', '%'}}, {SDL_SCANCODE_6, {0x07, '6', '^'}},
        {SDL_SCANCODE_7, {0x08, '7', '&'}}, {SDL_SCANCODE_8, {0x09, '8', '*'}},
        {SDL_SCANCODE_9, {0x0a, '9', '('}}, {SDL_SCANCODE_0, {0x0b, '0', ')'}},
        {SDL_SCANCODE_MINUS, {0x0c, '-', '_'}}, {SDL_SCANCODE_EQUALS, {0x0d, '=', '+'}},
        {SDL_SCANCODE_BACKSPACE, {0x0e, 0x08, 0x08}}, {SDL_SCANCODE_TAB, {0x0f, 0x09, 0x00}},
        {SDL_SCANCODE_Q, {0x10, 'q', 'Q'}}, {SDL_SCANCODE_W, {0x11, 'w', 'W'}},
        {SDL_SCANCODE_E, {0x12, 'e', 'E'}}, {SDL_SCANCODE_R, {0x13, 'r', 'R'}},
        {SDL_SCANCODE_T, {0x14, 't', 'T'}}, {SDL_SCANCODE_Y, {0x15, 'y', 'Y'}},
        {SDL_SCANCODE_U, {0x16, 'u', 'U'}}, {SDL_SCANCODE_I, {0x17, 'i', 'I'}},
        {SDL_SCANCODE_O, {0x18, 'o', 'O'}}, {SDL_SCANCODE_P, {0x19, 'p', 'P'}},
        {SDL_SCANCODE_LEFTBRACKET, {0x1a, '[', '{'}}, {SDL_SCANCODE_RIGHTBRACKET, {0x1b, ']', '}'}},
        {SDL_SCANCODE_RETURN, {0x1c, 0x0d, 0x0d}}, {SDL_SCANCODE_KP_ENTER, {0x1c, 0x0d, 0x0d}},
        {SDL_SCANCODE_A, {0x1e, 'a', 'A'}}, {SDL_SCANCODE_S, {0x1f, 's', 'S'}},
        {SDL_SCANCODE_D, {0x20, 'd', 'D'}}, {SDL_SCANCODE_F, {0x21, 'f', 'F'}},
        {SDL_SCANCODE_G, {0x22, 'g', 'G'}}, {SDL_SCANCODE_H, {0x23, 'h', 'H'}},
        {SDL_SCANCODE_J, {0x24, 'j', 'J'}}, {SDL_SCANCODE_K, {0x25, 'k', 'K'}},
        {SDL_SCANCODE_L, {0x26, 'l', 'L'}}, {SDL_SCANCODE_SEMICOLON, {0x27, ';', ':'}},
        {SDL_SCANCODE_APOSTROPHE, {0x28, '\'', '"'}}, {SDL_SCANCODE_GRAVE, {0x29, '`', '~'}},
        {SDL_SCANCODE_BACKSLASH, {0x2b, '\\', '|'}},
        {SDL_SCANCODE_Z, {0x2c, 'z', 'Z'}}, {SDL_SCANCODE_X, {0x2d, 'x', 'X'}},
        {SDL_SCANCODE_C, {0x2e, 'c', 'C'}}, {SDL_SCANCODE_V, {0x2f, 'v', 'V'}},
        {SDL_SCANCODE_B, {0x30, 'b', 'B'}}, {SDL_SCANCODE_N, {0x31, 'n', 'N'}},
        {SDL_SCANCODE_M, {0x32, 'm', 'M'}}, {SDL_SCANCODE_COMMA, {0x33, ',', '<'}},
        {SDL_SCANCODE_PERIOD, {0x34, '.', '>'}}, {SDL_SCANCODE_SLASH, {0x35, '/', '?'}},
        {SDL_SCANCODE_KP_MULTIPLY, {0x37, '*', '*'}}, {SDL_SCANCODE_SPACE, {0x39, ' ', ' '}},
        {SDL_SCANCODE_F1, {0x3b, 0, 0}}, {SDL_SCANCODE_F2, {0x3c, 0, 0}},
        {SDL_SCANCODE_F3, {0x3d, 0, 0}}, {SDL_SCANCODE_F4, {0x3e, 0, 0}},
        {SDL_SCANCODE_F5, {0x3f, 0, 0}}, {SDL_SCANCODE_F6, {0x40, 0, 0}},
        {SDL_SCANCODE_F7, {0x41, 0, 0}}, {SDL_SCANCODE_F8, {0x42, 0, 0}},
        {SDL_SCANCODE_F9, {0x43, 0, 0}}, {SDL_SCANCODE_F10, {0x44, 0, 0}},
        {SDL_SCANCODE_HOME, {0x47, 0, 0}}, {SDL_SCANCODE_UP, {0x48, 0, 0}},
        {SDL_SCANCODE_PAGEUP, {0x49, 0, 0}}, {SDL_SCANCODE_KP_MINUS, {0x4a, '-', '-'}},
        {SDL_SCANCODE_LEFT, {0x4b, 0, 0}}, {SDL_SCANCODE_KP_5, {0x4c, 0, '5'}},
        {SDL_SCANCODE_RIGHT, {0x4d, 0, 0}}, {SDL_SCANCODE_KP_PLUS, {0x4e, '+', '+'}},
        {SDL_SCANCODE_END, {0x4f, 0, 0}}, {SDL_SCANCODE_DOWN, {0x50, 0, 0}},
        {SDL_SCANCODE_PAGEDOWN, {0x51, 0, 0}}, {SDL_SCANCODE_INSERT, {0x52, 0, 0}},
        {SDL_SCANCODE_DELETE, {0x53, 0, 0}},
        {SDL_SCANCODE_KP_7, {0x47, 0, '7'}}, {SDL_SCANCODE_KP_8, {0x48, 0, '8'}},
        {SDL_SCANCODE_KP_9, {0x49, 0, '9'}}, {SDL_SCANCODE_KP_4, {0x4b, 0, '4'}},
        {SDL_SCANCODE_KP_6, {0x4d, 0, '6'}}, {SDL_SCANCODE_KP_1, {0x4f, 0, '1'}},
        {SDL_SCANCODE_KP_2, {0x50, 0, '2'}}, {SDL_SCANCODE_KP_3, {0x51, 0, '3'}},
        {SDL_SCANCODE_KP_0, {0x52, 0, '0'}}, {SDL_SCANCODE_KP_PERIOD, {0x53, 0, '.'}},
    };
    for (auto &t : table)
        if (t.sdl == sc)
            return &t.k;
    return nullptr;
}

/* the BIOS's INT 16h, AH=00h code for a key press: scan code << 8 | ASCII (host_sdl.c's) */
extern "C" uint16_t host_key_translate(int sc, int shift, int ctrl, int alt)
{
    const KeyDef *k = keydef(sc);
    if (!k)
        return 0;
    int scan = k->scan, ascii;
    if (scan >= 0x3b && scan <= 0x44) {
        if (alt) scan += 0x68 - 0x3b;
        else if (ctrl) scan += 0x5e - 0x3b;
        else if (shift) scan += 0x54 - 0x3b;
        return (uint16_t)(scan << 8);
    }
    ascii = shift ? k->shifted : k->plain;
    if (alt) {
        if (scan >= 0x02 && scan <= 0x0d)
            scan += 0x78 - 0x02;            /* alt-1 .. alt-= are 78h..83h */
        ascii = 0;
    } else if (ctrl) {
        if (ascii >= 'a' && ascii <= 'z') ascii -= 0x60;
        else if (ascii >= 'A' && ascii <= 'Z') ascii -= 0x40;
        else if (scan == 0x1c) ascii = 0x0a;
        else if (scan == 0x0e) ascii = 0x7f;
        else ascii = 0;
    }
    return (uint16_t)(scan << 8 | (ascii & 0xff));
}

static void key_push(uint16_t code)
{
    int next = (H.key_tail + 1) % QUEUE;
    if (next == H.key_head)
        return;                             /* full: the BIOS beeped and dropped it */
    H.keys[H.key_tail] = code;
    H.key_tail = next;
}

extern "C" int host_key_ready(void) { host_pump(); return H.key_head != H.key_tail; }

extern "C" uint16_t host_key_get(void)
{
    host_pump();
    if (H.key_head == H.key_tail)
        return 0;
    uint16_t code = H.keys[H.key_head];
    H.key_head = (H.key_head + 1) % QUEUE;
    return code;
}

extern "C" void host_key_flush(void) { host_pump(); H.key_head = H.key_tail = 0; }
extern "C" int host_shift_flags(void) { host_pump(); return H.shift; }

/* ---- events */

extern "C" void host_set_mouse_handler(HostMouseHandler fn) { H.mouse_handler = fn; }
extern "C" void host_set_key_hook(HostKeyHook fn) { H.key_hook = fn; }
extern "C" void host_vram_touched(void) { H.dirty = 1; }

static void shift_from(uint16_t m)
{
    H.shift = (m & SDL_KMOD_RSHIFT ? HOST_SHIFT_RIGHT : 0) | (m & SDL_KMOD_LSHIFT ? HOST_SHIFT_LEFT : 0)
            | (m & SDL_KMOD_CTRL ? HOST_CTRL : 0) | (m & SDL_KMOD_ALT ? HOST_ALT : 0);
}

static void present_if_due(void)
{
    if (!H.dirty)
        return;
    uint32_t now = host_ms();
    if (now - H.last_present < 1000 / 70)
        return;
    H.dirty = 0;
    H.last_present = now;
    host_present();
}

extern "C" void host_pump(void)
{
    SDL_Event e;
    while (sdl_window_poll(&e)) {
        switch (e.type) {
        case SDL_EVENT_QUIT:
            mapedit_window_closed();        /* (does not return) */
            break;
        case SDL_EVENT_KEY_DOWN: {
            SDL_Scancode sc = e.key.scancode;
            uint16_t mod = e.key.mod;
            shift_from(mod);
            if (mod & SDL_KMOD_GUI)
                break;                      /* the host's shortcuts */
            const KeyDef *k = keydef(sc);
            bool keypad = sc >= SDL_SCANCODE_KP_DIVIDE && sc <= SDL_SCANCODE_KP_PERIOD;
            if (k && H.key_hook && H.key_hook(k->scan, 1, keypad))
                break;
            uint16_t code = host_key_translate(sc, (mod & SDL_KMOD_SHIFT) != 0, (mod & SDL_KMOD_CTRL) != 0,
                                               (mod & SDL_KMOD_ALT) != 0);
            if (code)
                key_push(code);
            break;
        }
        case SDL_EVENT_KEY_UP: {
            SDL_Scancode sc = e.key.scancode;
            shift_from(e.key.mod);
            const KeyDef *k = keydef(sc);
            if (k && H.key_hook)
                H.key_hook(k->scan, 0, sc >= SDL_SCANCODE_KP_DIVIDE && sc <= SDL_SCANCODE_KP_PERIOD);
            break;
        }
        case SDL_EVENT_MOUSE_MOTION:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            int wx, wy;
            if (e.type == SDL_EVENT_MOUSE_MOTION) {
                wx = (int)e.motion.x;
                wy = (int)e.motion.y;
            } else {
                int bit = e.button.button == SDL_BUTTON_LEFT ? HOST_BUTTON_LEFT
                        : e.button.button == SDL_BUTTON_RIGHT ? HOST_BUTTON_RIGHT : 0;
                if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
                    H.buttons |= bit;
                else
                    H.buttons &= ~bit;
                wx = (int)e.button.x;
                wy = (int)e.button.y;
            }
            sdl_window_point(wx, wy, &H.mouse_x, &H.mouse_y);
            if (H.mouse_handler)
                H.mouse_handler(H.mouse_x, H.mouse_y, H.buttons);
            break;
        }
        default:
            break;
        }
    }
    present_if_due();
}

extern "C" int host_quit_requested(void) { return H.quit; }

extern "C" void host_mouse(int *x, int *y, int *buttons)
{
    host_pump();
    if (x) *x = H.mouse_x;
    if (y) *y = H.mouse_y;
    if (buttons) *buttons = H.buttons;
}

extern "C" int host_wheel(void)
{
    host_pump();
    return sdl_window_wheel();
}

extern "C" int host_middle(void)
{
    return sdl_window_middle();
}

extern "C" int host_pointer_edge(int *dx, int *dy)
{
    return sdl_window_pointer_edge(dx, dy);
}

extern "C" void host_mouse_warp(int x, int y)
{
    H.mouse_x = x < 0 ? 0 : x >= host_w ? host_w - 1 : x;
    H.mouse_y = y < 0 ? 0 : y >= host_h ? host_h - 1 : y;
    sdl_window_warp(H.mouse_x, H.mouse_y);
}

/* ---- video */

extern "C" uint8_t *host_vram(void) { return host_vga; }

extern "C" void host_set_dac(int first, int count, const uint8_t *rgb6)
{
    for (int i = 0; i < count * 3 && first * 3 + i < (int)sizeof H.dac; i++)
        H.dac[first * 3 + i] = rgb6[i] & 0x3f;
}

extern "C" void host_get_dac(int first, int count, uint8_t *rgb6)
{
    for (int i = 0; i < count * 3 && first * 3 + i < (int)sizeof H.dac; i++)
        rgb6[i] = H.dac[first * 3 + i];
}

extern "C" const uint32_t *host_rgb(void) { return s_rgb.data(); }

extern "C" void host_present(void)
{
    uint32_t pal[256];
    for (int i = 0; i < 256; i++) {
        /* 6-bit DAC to 8 bits the way VGA monitors showed it: c << 2 | c >> 4 */
        uint32_t r = H.dac[i * 3], g = H.dac[i * 3 + 1], b = H.dac[i * 3 + 2];
        pal[i] = 0xff000000u | (r << 2 | r >> 4) << 16 | (g << 2 | g >> 4) << 8 | (b << 2 | b >> 4);
    }
    for (size_t i = 0; i < s_rgb.size(); i++)
        s_rgb[i] = pal[host_vga[i]];
    sdl_window_show(s_rgb.data(), host_w, host_h);
}

extern "C" int host_vretrace(void)
{
    uint32_t t = host_ms() * 70 % 1000;     /* 70 frames a second; retrace is the last ~1.4 ms of each */
    return t >= 900;
}

/* ---- time */

extern "C" uint32_t host_ms(void)
{
    if (H.virtual_time)
        return H.virtual_ms;
    return (uint32_t)(SDL_GetTicks() - H.t0);
}

extern "C" void host_virtual_time(int on) { H.virtual_ms = host_ms(); H.virtual_time = on; }
extern "C" void host_advance(uint32_t ms) { H.virtual_ms += ms; }

extern "C" void host_sleep(uint32_t ms)
{
    if (H.virtual_time)
        H.virtual_ms += ms;
    else
        sdl_window_wait(ms);
}

extern "C" void host_idle(uint32_t ms)
{
    if (!H.virtual_time)
        sdl_window_wait(ms);
}

/* ---- lifetime: the window is the game's, lent for the session (mapedit_run) */

extern "C" int host_init(const HostOptions *)
{
    memset(&H, 0, sizeof H);
    H.t0 = SDL_GetTicks();
    sdl_window_screen(&host_w, &host_h);  /* the game's: the editor lays itself out to it */
    s_vga.assign((size_t)host_w * host_h, 0);
    s_rgb.assign(s_vga.size(), 0);
    host_vga = s_vga.data();
    return 0;
}

extern "C" void host_quit(void) {}         /* the editor's fatal error calls it: the window stays */

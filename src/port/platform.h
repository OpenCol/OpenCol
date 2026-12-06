/* platform.h -- what the game's assembly did, as the port provides it (src/platform/).
 *
 * The timer and mouse drivers, the software cursor, the VGA copies, the sound driver's
 * loader and vectors, the upper-memory helpers and PKWARE's decompressor: the hardware layer
 * the 1994 program needed. src/platform/machine.cpp has them for every build; the host's side
 * (the keyboard, the clock, the mouse's movements, the screen shown) is a backend's
 * (src/platform/backend.h: headless.cpp for the tests, sdl.cpp for a window). */
#ifndef PORT_PLATFORM_H
#define PORT_PLATFORM_H
#include <stdint.h>
#include "records.h"

extern "C" {
/* The clock and the run. A test's run (tests/lockstep) has the oracle's clock: every read of a
 * tick count adds one to the game's (DS:92E8) and returns it, and the seed is pinned. */
int platform_virtual_clock(void);
int32_t platform_vtick(void);
int32_t platform_seed(void);      /* the pinned seed, or -1 */
int32_t platform_ticks(void);     /* the game's tick count (92e8, timer_ticks): 60.9 a second once
                                   * timer_install runs, still before it (machine.cpp) */
int32_t platform_wall_time(void); /* the host's time() with a real clock in a window, else -1 */
void platform_exit(int16_t code); /* the game's exit(): ends the run */

/* The I/O ports the game programs directly: the VGA DAC (3C7 read index, 3C8 write index, 3C9
 * data, three 6-bit values per colour), the input status (3DA, its retrace bits), the timer
 * (40-43) and the PIC (20/21), which have no effect headless. */
uint8_t platform_inb(uint16_t port);
void platform_outb(uint16_t port, uint8_t value);
const uint8_t *platform_dac(void); /* the 256 colours the DAC holds, 768 bytes */
/* BIOS int 10h with AX only (AH=0: set the video mode AL) */
void platform_int10(uint16_t ax);

/* The BIOS keyboard (int 16h) and data area (0040:0017 shift flags, 0040:006C ticks) */
uint16_t bios_key_read(void); /* wait for a key: scan code << 8 | character */
uint16_t bios_key_peek(void); /* the next key without taking it, 0 if none */
void timer_install(void);
void timer_remove(void);
void timer_poll_sound(int16_t on);
void timer_set_hook(void (*hook)(void));
void mouse_init(int16_t on, int16_t mode);
void mouse_show(void);
void mouse_hide(void);
int16_t mouse_read(int16_t *x, int16_t *y);
void mouse_set_hotspot(int16_t x, int16_t y);
void cursor_freeze(void);
void cursor_thaw(void);
int16_t cursor_into_port(void);
void cursor_out_of_port(void);
void cursor_set_surface(char *bits, int16_t w);
void cursor_set_clip(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
void cursor_set_origin(int16_t a, int16_t b);
void cursor_change_begin(void);
void cursor_change_end(void);
void video_set_mode(int16_t mode, int16_t set);
void screen_blit(DosPort *port, int16_t sx, int16_t sy, int16_t dx, int16_t dy, int16_t w, int16_t h);
void timed_copy(void *src, void *dst, int16_t n);
int16_t sound_driver_load(char *path);
void sound_driver_link(int16_t slot);
void sound_driver_free(int16_t slot);
void sound_driver_unlink(void);
int16_t sound_driver_loaded(void);
int16_t sound_driver_init(int16_t port, int16_t a, int16_t b, int16_t c, int16_t d, int16_t e, int16_t f);
void sound_driver_stop(void);
void sound_driver_poll(void);
int16_t sound_control(int16_t on);
void soundcard_set_volume(int music, int sound); /* opencol's volumes, 0 to 100 (soundcard.h) */
/* opencol's map scrolling (map_pan.cpp): the pointer at the window's edge, the middle button, the
 * host's clock (backend.h) */
int backend_pointer_edge(int *dx, int *dy);
int backend_middle_button(void);
int backend_wheel(void);
float backend_wheel_amount(void);
int backend_realtime(void);
uint64_t backend_now_us(void);
void stack_paint(void);
int16_t stack_used(void);
void *umb_alloc(int32_t size);
int16_t umb_free(void *p);
int32_t umb_free_size(void);
int16_t file_probe(void);
int16_t mapedit_offered(void); /* opencol: the main menu offers the map editor */
/* opencol: a session of the map editor; 1: play map play[DOS_NAME_MAX] */
int16_t mapedit_open(char *play);
/* the same, the editor opening the map `map` (NAME.MP) at once, as its M:file flag does */
int16_t mapedit_open_map(const char *map, char *play);
void port_editor_map_set(const char *map); /* opencol: Return to Map Editor (load.h) */
const char *port_editor_map(void);
/* opencol: the map a new game starts on (begin_game). g_map_file, the original's, has room for
 * 13 characters; the port's menus give names of up to DOS_NAME_MAX. port_map_file_set writes
 * both, g_map_file the name as far as it goes; port_map_file is the whole name while g_map_file
 * still begins it, else g_map_file */
void port_map_file_set(const char *name);
const char *port_map_file(void);
void port_return_to_editor_request(void);
int port_return_to_editor_wanted(void);
void port_restart_request(void);                /* opencol: Exit to Main Menu (load.h) */
void port_restart_request_arg(const char *arg); /* opencol: the war won: run again with -W (load.h) */
const char *opencol_version(void);              /* opencol: "0.5.1", the main menu's (opencol_version.cpp) */
void dos_175d_06b3(void);                       /* RTLink's exit hook: nothing to do */
/* The decompressor (the "dcl" assembly module, src/platform/dcl.cpp): the game keeps these as
 * far code pointers (ff_setup) and calls them through them. Each returns 0 or an error code. */
int16_t dos_181f_3014(FFIO rd, FFIO wr, void *work);     /* a stream through callbacks */
int16_t dos_181f_300a(FFIO rd, void *dst, void *work);   /* from a callback into memory */
int16_t dos_181f_3000(void *src, void *dst, void *work); /* from memory into memory */
/* an _asm block of the original, not yet rewritten in C: stops the program */
void port_asm_todo(const char *function);
}
#define PORT_ASM() port_asm_todo(__func__)
#endif

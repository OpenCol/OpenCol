/* backend.h -- what the platform needs from the host: the input, the time, the screen.
 *
 * src/platform/machine.cpp is the PC the game's assembly ran on (platform.h): the timer and
 * mouse drivers' cells in the data segment, the software cursor, the DAC, the BIOS calls. It
 * asks the host through these functions, which one backend implements:
 *
 *   headless.cpp  the tests' host: no time passes, the keys come from a script (port_keys),
 *                 the mouse never moves, nothing is shown;
 *   sdl.cpp       a window: the host's clock, keyboard and mouse, the screen presented, the
 *                 sound card's samples played (soundcard.cpp).
 *
 * The game is single-threaded and polls: platform_poll() runs at its polling places (a key
 * check, a mouse read, a tick read) and does there what the hardware did meanwhile -- the
 * backend's events, the timer interrupts that fell due, the mouse driver's movement handler.
 *
 * The host's loop (docs/port.md): the programs run the game on a fiber (fiber.h). Where the game
 * has waited long enough, or has nothing to do, backend_poll yields (port_yield), and the host's
 * loop, on the program's own stack, calls backend_host: the events taken, the screen presented,
 * the processor given back. Then the game goes on from its polling place. */
#ifndef PLATFORM_BACKEND_H
#define PLATFORM_BACKEND_H
#include <stdint.h>

extern "C" {
/* ---- the backend's ---- */
int backend_open(void);   /* before the run: 0, or an error */
void backend_close(void); /* after it */
/* 1: backend_now_us() is the host's clock and the timer interrupts follow it; 0: no time passes */
int backend_realtime(void);
uint64_t backend_now_us(void); /* microseconds since backend_open */
void backend_poll(void);       /* a polling place: port_yield when the host is due */
/* the host's side, between two slices of the game (or inside port_yield without a fiber): the
 * events taken, the screen presented when due; wait_ms > 0: the game waits for input or time,
 * the host may sleep that long (until an event) */
void backend_host(int wait_ms);
uint16_t backend_key_peek(void); /* int 16h 01h: the next key (scan << 8 | ASCII), 0 if none */
uint16_t backend_key_read(void); /* int 16h 00h: wait for a key and take it */
/* int 33h 03h: the buttons (1 left, 2 right) and the driver's position (mode 13h: x 0..639,
 * y 0..199) */
uint16_t backend_mouse(uint16_t *x, uint16_t *y);
/* a movement since the last call (the driver's event, mask 1): 1 and its position */
int backend_mouse_moved(uint16_t *x, uint16_t *y);
void backend_mouse_reset(void); /* int 33h 00h */
/* opencol's map scrolling (src/port/map_pan.cpp), not the game's mouse: 1 when the pointer is at
 * the window's edge (the window in front, the pointer in it), and which, -1 / 0 / 1 in dx and dy;
 * the middle button, 1 while it is held. The tests' host: never */
int backend_pointer_edge(int *dx, int *dy);
int backend_middle_button(void);
int backend_wheel(void);            /* the wheel: 1 a notch away from the player, -1 towards, 0 none */
float backend_wheel_amount(void);   /* the wheel's turns since the last call, fractions too (a list's) */
uint8_t backend_input_status(void); /* port 3DA: bit 3 vertical retrace, bit 0 display off */
/* a message for the player (an error before the game starts): a dialog, or stderr */
void backend_message(const char *text);
/* the run stopped (crash.h): text for the player, and the report's path, whose folder the player may
 * open from the dialog to attach it; or stderr */
void backend_crash_message(const char *text, const char *report);
/* the host's audio: 1 if it can play; then fill(out, frames) is called on the audio thread for
 * mono 16-bit samples at rate, from backend_audio_start until backend_close */
int backend_audio_available(void);
int backend_audio_start(int rate, void (*fill)(int16_t *out, int frames));
/* the game's folder and the one the map editor saves its maps to (main.cpp), for what runs beside
 * the game */
void backend_set_game_dir(const char *dir, const char *maps_dir);
/* the folder this program's file is in ("" when the backend does not say) */
const char *backend_program_dir(void);
/* the folder for what opencol writes (OPENCOL.INI, the log; the saved games in its saves/, the
 * maps in its maps/): the program's own, so that each copy of OpenCol keeps its own and may play its own copy of the
 * game; "" when the backend keeps none (the tests') */
const char *backend_own_dir(void);
/* ask the player for the game's folder: `text` and a choice of a folder (starting in `start`,
 * or the system's own when ""), or Quit. 1 and the folder in out[size]; 0 when the player
 * quits; -1 when this host cannot ask */
int backend_choose_folder(const char *text, const char *start, char *out, int size);
/* opencol's map editor (src/mapedit): 1 if this program has it; one session in the window,
 * then 1 with the map's file name in play[size] when the player chose Play This Map, else 0 */
int backend_mapedit_available(void);
int backend_mapedit(const char *open, char *play, int size); /* open: a map to edit at once, or NULL */

/* ---- machine.cpp's, for the backends ---- */
void platform_poll(void);
}
#endif

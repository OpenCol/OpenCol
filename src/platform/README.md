# platform: the PC the game ran on

The 1994 game did not talk to the hardware in C. Small assembly modules did it for it: the timer driver that counts the game's ticks and runs the palette cycling, the mouse and its software cursor, the VGA mode, the palette DAC and the screen copies, the BIOS keyboard, the loader of the sound driver (`ASOUND.COL`), and PKWARE's decompressor for the packed art. This folder does what those modules did, including every byte they wrote into the data segment, since the tests compare that segment with the original's byte for byte. It decides nothing about colonies or colonists: it is the machine under the rules.

The host's side is a backend's. `headless.cpp` is the tests' host and `opencol-headless`: no time passes, the keys and the mouse come from a script, nothing is shown, there is no sound card. `sdl.cpp` is `opencol`: a window, the host's clock, keyboard and mouse, and the sound card's samples played. `soundcard.cpp` runs the original's own sound driver in a CPU emulator on an emulated Sound Blaster. What the interrupts did between the game's calls runs at the game's polling places (a key check, a mouse read, a tick read): `platform_poll` (start here). The host's loop, between two slices of the game, is `backend_poll` and `backend_host` (start here); docs/port.md, "The platform" and "The host's loop", tells the whole story.

## Files

- `machine.cpp`: the polling place (`platform_poll`), the timer driver and the PIT, the mouse driver and software cursor (and its overlay for the wide view's map), the VGA mode, DAC and screen copies, the BIOS keyboard, the sound driver's loader and vectors, the XMS stubs (the original's frames 0a29, 0a58, 0d11, 0d1d, 1047, 1059 and the small modules), and opencol's map editor hooks.
- `dcl.cpp`: the decompressor, the hand-written assembly module at frame 10a5: the three "explode" routines that ff_setup installs, ported register for register.
- `headless.cpp`: the tests' backend: no time, the key script (port_keys), the mouse where the script puts it, a list's wheel turns only as a test gives them (port_wheel), no window, no audio.
- `sdl.cpp`: the window's backend on SDL3: the screen through the DAC, the host's clock, keys into the BIOS buffer, the mouse, audio, screenshots, `OPENCOL_SCRIPT` and `OPENCOL_RECORD`, and the window lent to the map editor.
- `soundcard.cpp`: the original's sound driver run in libx86emu on an emulated card: the OPL2 (ymfm), the Sound Blaster's DSP with its DMA and IRQ, EMS for the digitized effects, the DOS calls the driver makes.
- `backend.h`: what the platform asks of the host, which one backend implements, and `platform_poll`.
- `sdl_window.h`: opencol's window lent to another program (the map editor).
- `soundcard.h`: the emulated card, for machine.cpp, the settings and the tests.

## Main data

- `g_timer_ticks` (`int32_t`, DS:92E8): the game's tick count, 60.9 a second; written by the timer interrupt (`timer_interrupt` in machine.cpp), and with the tests' virtual clock by `platform_vtick` at every tick read.
- `g_fast_ticks` (`int32_t`, DS:8338): the timer interrupt's own count, 608.8 a second; written by the timer interrupt, and set back to 0 by the game (gfx, view, politics) before it times a wait.
- `g_tick_ptr` (`far_ptr<int32_t>`, DS:267A): where get_ticks reads the time: `g_timer_ticks` while the timer driver is in, the BIOS's count 0040:006C after; written by `timer_install` and `timer_remove`.
- The timer driver's other cells, by address: 0376/0377 its dividers, 0379 "installed", 92E4 the hook's far address, 92EC/92EE/92F2 the hook's due, late and running flags, 92F0 "a hook", 92F4 the sound driver's last poll answer, 92F6 "poll the sound driver" (read by the audio thread too).
- `g_mouse_on` (`int16_t`, DS:83AC): the mouse is there and on; written by `mouse_init`, read by the game's input code.
- `g_video_mode` (`int16_t`, DS:83AA): the video mode; written by `video_set_mode` (and the start subsystem).
- `g_cursor_port` (`DosPort`, DS:9300): the cursor's 16 x 16 shape at DS:06D4; set up by `mouse_init`, the shape drawn into it by the game (ui, between `cursor_change_begin` and `cursor_change_end`).
- The mouse module's cells, by address: 0586-05CA the cursor's place, clip, surface, origin and what `cursor_into_port` saved; 92F8 "software cursor"; 92FC/92FE the cursor's position; A899 the hide count (0 shown, FFh hidden once). The screen under the cursor is kept in video memory past the screen, at A000:FA00, the composed cursor at A000:FB00.
- The sound driver's vectors at DS:A654 (init, control, stop, poll, tick) and the loader's cells 26A2-26C5 (linked flag, the load's parameter block, the deferred control queue); written by the `sound_driver_*` functions.
- The palette DAC (`s_dac` in machine.cpp, 768 six-bit values): not in the data segment; written through `platform_outb` (3C8h, 3C9h), read by the screen (`platform_dac`).
- The BIOS data area at 0040:0000: the day's count 006C (the BIOS's INT 8, and `sdl.cpp` sets it to the time of day at start), the shift flags 0017/0018, the keyboard buffer 001A-003E (`sdl.cpp` fills it; the headless backend never does).
- The backends' own state: `headless.cpp`'s key script (`s_keys`, the polls counted since the last key, the mouse's place, at 320,100 after a reset); `sdl.cpp`'s window, the frame, the mouse, `s_quit` (end the game at its next polling place) and `s_present_now`; `soundcard.cpp`'s emulator, DSP, DMA, OPL2 and the lock `s_lock`.

## Functions

### platform.h (src/port/platform.h): what the game calls, defined in machine.cpp unless said

#### The clock and the run
- `platform_virtual_clock`: a polling place (`platform_poll`), then 1 when the run has the tests' clock, where every tick read is one tick. (start here)
- `platform_vtick`: the tests' clock: adds one to `g_timer_ticks` and returns it.
- `platform_seed`: the seed a test pinned, or -1.
- `platform_ticks`: `g_timer_ticks` as it is, without counting a read.
- `platform_wall_time`: the host's time() when the clock is real (no virtual clock, a backend whose clock runs), else -1; behind the C library's time().
- `platform_exit`: the game's exit(): throws PortExit, which unwinds the game's stack and ends the run.

#### The I/O ports, the video BIOS, the screen copies
- `platform_inb`, `platform_outb`: the ports the game programs: the DAC (3C7h, 3C8h, 3C9h), the retrace status (3DAh, the backend's), the timer chip's channel 0 (40h, 43h); the rest does nothing.
- `platform_dac`: the 256 colours the DAC holds, for the screen shown.
- `platform_int10`: BIOS int 10h with AH=0, set the mode: for mode 13h the 64 KB at A000 cleared as the BIOS clears them (unless AL's bit 7); nothing else.
- `video_set_mode`: the vgablit module's: records the mode in `g_video_mode`, and sets it when asked.
- `screen_blit`: a rectangle of a port's bitmap to the screen at A000, with the original's segment arithmetic; on the wide view's canvas, to the front canvas instead.
- `timed_copy`: the vgacopy module's dissolve from one screen buffer to another; here one plain copy of the 64000 bytes (the pace and its calibration are not reproduced).

#### The keyboard
- `bios_key_peek`: int 16h 01h: a polling place, then the next key without taking it, 0 if none.
- `bios_key_read`: int 16h 00h: waits for a key and takes it (the backend's).

#### The timer
- `timer_install`, `timer_remove`: the timer driver in and out: its counters reset, the PIT at 608.8 Hz or back to the BIOS's 18.2 Hz, `g_tick_ptr` pointed at the driver's count or at the BIOS's.
- `timer_poll_sound`: asks the timer interrupt to poll the sound driver (DS:92F6), or stops it.
- `timer_set_hook`: the function the timer runs at every game tick: the palette cycling (cycle_tick in ui).

#### The mouse and the software cursor
- `mouse_init`: the mode recorded, the cursor's shape port set, the mouse driver reset; when the mouse is wanted, the software cursor for mode 13h at the screen's middle, hidden, with the movement handler on.
- `mouse_show`, `mouse_hide`: the hide count up or down; the cursor drawn when it reaches shown, erased when it leaves it.
- `mouse_read`: a polling place, then the buttons and the cursor's position (int 33h 03h), with the movement handler run first if the read brought a move.
- `mouse_set_hotspot`: the point of the 16 x 16 shape that is the cursor's position.
- `cursor_freeze`, `cursor_thaw`: the cursor held still while the game draws; at the thaw it is moved to where the mouse went meanwhile.
- `cursor_into_port`, `cursor_out_of_port`: the cursor drawn into the screen port's bitmap where it overlaps the clip, so that a blit of the port shows it, and what it covered put back.
- `cursor_set_surface`, `cursor_set_clip`, `cursor_set_origin`: the bitmap, the clip rectangle and the origin `cursor_into_port` works on.
- `cursor_change_begin`, `cursor_change_end`: around a change of the cursor's shape: frozen, then the new shape composed and shown, and thawed.

#### The sound driver's loader and vectors
- `sound_driver_load`: with a card (`soundcard_load`) the driver is loaded and runs; without one, the original's failed load is reproduced (a block taken, named, freed) and 0 returned.
- `sound_driver_link`, `sound_driver_unlink`: the five vectors at DS:A654 pointed at the loaded driver's entries, or back at the loader's "return 0".
- `sound_driver_free`: the driver's block freed and the vectors unlinked.
- `sound_driver_loaded`: the "a driver is linked" flag.
- `sound_driver_init`: the driver's init, configured as INSTALL sets up the original Sound Blaster at 220h, IRQ 7, DMA 1, whatever CONFIG.COL says; then the samples start to flow. 0 without a card.
- `sound_driver_stop`, `sound_driver_poll`: the driver's stop and poll entries; nothing without a card.
- `sound_control`: the driver's control entry, with the game's request (the sound subsystem's tunes and effects, and its question whether a tune still plays); queued instead (8 at most) while the module defers; 0 without a card.
- `soundcard_set_volume`: opencol's Music and Sound volumes (defined in soundcard.cpp; see soundcard.h).

#### Memory, files and the rest
- `stack_paint`, `stack_used`: the original's stack check (paint the stack, count what was used); nothing here, since the port's stack is its own.
- `umb_alloc`, `umb_free`, `umb_free_size`: the XMS upper-memory helpers: there is no XMS driver, so nothing is allocated; `umb_free` still takes the block out of the table at DS:A66A as the original did.
- `file_probe`: the critical-error module's probe of a file; returns 0 (the C code's file_exists does the work).
- `dos_175d_06b3`: RTLink's exit hook: nothing to do.
- `port_asm_todo`: an assembly block not yet rewritten in C: stops the run (PortStall). Nothing calls it now.

#### The decompressor (dcl.cpp)
- `dos_181f_3014`: explodes a stream from a reader callback to a writer callback, through buffers in the work area; the byte count stored at the work pointer. Each of the three returns the work area's size when given none.
- `dos_181f_300a`: explodes from a reader callback into memory.
- `dos_181f_3000`: explodes from memory into memory.

#### opencol's additions, defined in machine.cpp and the backends
- `mapedit_offered`: 1 when the main menu offers the map editor (the window's program built with it; never headless).
- `mapedit_open`, `mapedit_open_map`: a session of the map editor in the window, empty or on a map; 1 when the player chose to play the map, its file name returned.
- `backend_pointer_edge`, `backend_middle_button`, `backend_wheel`, `backend_wheel_amount`, `backend_realtime`, `backend_now_us`: the backends' (see backend.h), declared here too for the map's scrolling (src/port/map_pan.cpp) and the lists' (src/port/scroll_list.cpp).

#### opencol's additions, defined in src/port
- `port_editor_map_set`, `port_editor_map`: the map a game was started on from the map editor, kept for Return to Map Editor (src/port/run.cpp).
- `port_map_file_set`, `port_map_file`: the map a new game starts on by its whole name, which may be longer than the 13 characters of the original's `g_map_file`; that is written too, as far as the name goes, and a name the original writes there itself wins (src/port/run.cpp).
- `port_return_to_editor_request`, `port_return_to_editor_wanted`: Return to Map Editor asked for (it also restarts the program), and taken once (src/port/run.cpp).
- `port_restart_request`: Exit to Main Menu: the program runs again from the start (src/port/run.cpp).
- `opencol_version`: OpenCol's version string, as the build sets it (src/port/opencol_version.cpp).

### backend.h: the host, one backend per program (headless.cpp or sdl.cpp)

#### The run and its time
- `backend_open`, `backend_close`: before and after the run. The window's: the window, the renderer, the BIOS keyboard buffer emptied, the day's count set to the time of day, the scripts and recording read; closes them after.
- `backend_realtime`: 1 when the host's clock runs and the timer interrupts follow it (the window); 0 headless.
- `backend_now_us`: microseconds since `backend_open`; always 0 headless.

#### The host's loop
- `platform_poll`: machine.cpp's polling place: the backend's poll, the timer interrupts that fell due since the last one, the mouse driver's movement handler; never reentered. (start here)
- `backend_poll`: the backend at a polling place. The window's yields to the host's loop every 4 ms, when a frame is due, when the game polls in a loop with nothing to do, and turns a closed window into `platform_exit`. Headless: nothing. (start here)
- `backend_host`: the host's side between two slices of the game: the scripts' input, the events, the screen presented when due, screenshots, then a sleep for the wait the game asked for. Headless: nothing.

#### The keyboard and the mouse, as the BIOS and the driver give them
- `backend_key_peek`, `backend_key_read`: the next key without and with taking it. Headless: the script's next key once the keyboard was polled its count of times; a read past the script's end stops the run. Window: the BIOS buffer, filled from the host's key presses.
- `backend_mouse`: the buttons and the driver's position (x 0..639, y 0..199). Headless: the script's next mouse step once it is due. Window: the pointer over the screen, a click released before the game looked still seen once.
- `backend_mouse_moved`: a movement since the last call, for the driver's movement handler.
- `backend_mouse_reset`: the driver's reset: headless, the mouse back at 320,100; the window's, its position given to the handler at the next poll.
- `backend_input_status`: port 3DAh, the retrace bits. Headless: alternates, so that a retrace wait ends. Window: follows a 70 Hz frame, and a retrace the game waits for presents the screen.

#### opencol's map scrolling (src/port/map_pan.cpp)
- `backend_pointer_edge`: 1 when the pointer is at the window's edge, and which edge; never headless.
- `backend_middle_button`: 1 while the middle button is held; never headless.
- `backend_wheel`: one notch of the wheel, away (1) or towards (-1); never headless.
- `backend_wheel_amount`: every turn of the wheel since the last call, a trackpad's fractions too (a list scrolls by them, a pixel at a time); headless, only the turns a test gave (port_wheel).

#### The host's services
- `backend_message`: a message for the player (an error before the game starts): a dialog in the window, stderr headless.
- `backend_crash_message`: the run stopped on an error (crash.h): the window hidden and a dialog with Close and Open the Folder (the report's), stderr headless.
- `backend_audio_available`, `backend_audio_start`: whether the host can play sound, and the audio stream started, its samples asked of the sound card on the audio thread. Never headless.
- `backend_set_game_dir`: the game's folder and the one the map editor saves its maps to.
- `backend_program_dir`, `backend_own_dir`: the folder of the program's file, and the folder opencol writes OPENCOL.INI and its log to, and its saves and maps into `saves/` and `maps/` there (the program's own); "" headless.
- `backend_choose_folder`: asks the player for the game's folder, or Quit; -1 headless.
- `backend_mapedit_available`, `backend_mapedit`: whether the program has the map editor, and one session of it in the window, the game waiting.

### sdl_window.h: the window lent to the map editor (sdl.cpp)
- `sdl_window_poll`: the next event for the editor (a closed window too: the editor ends, and the program with it); the window's own (full screen, a redraw) handled here; a script's quit ends the run.
- `sdl_window_screen`: the screen size the editor should draw: the wide view's canvas, else 320 x 200.
- `sdl_window_show`: one of the editor's frames shown as the game's are; none: the game's again.
- `sdl_window_point`: a point of the window as a point of the editor's last frame.
- `sdl_window_warp`: the host's pointer moved to a point of that frame.
- `sdl_window_wheel`, `sdl_window_middle`, `sdl_window_pointer_edge`: the wheel's notches, the middle button and the pointer at the window's edge for the editor, as the game's map scrolling has them (`backend_wheel`, `backend_pointer_edge`).
- `sdl_window_wait`: the editor waits: the host's loop runs meanwhile (the game's fiber yields).

### soundcard.h: the emulated Sound Blaster (soundcard.cpp)
- `soundcard_disable`: `--no-sound`: as with no card (the game's `-C:N` comes to the same through `soundcard_load`).
- `soundcard_load`: the driver the configuration names (N: none, any other letter: ASOUND.COL) loaded and relocated in a DOS block, EMS made present, the emulator set up; the block, or 0.
- `soundcard_free`: the driver stopped running and its helper block freed.
- `soundcard_active`: a driver is loaded and runs.
- `soundcard_call`: one of the driver's five entries (init, control, stop, poll, tick) run in the emulator under the lock; its AX.
- `soundcard_start`: after init: the audio stream started, and with it the timer's poll and tick on the audio thread.
- `soundcard_set_volume`: the Music and Sound volumes, 0 to 100, as gains: Music on the OPL2 and on a tune's DSP samples, Sound on the effects'.
- `soundcard_mix`: one sample mixed at the volumes set: the tests' view of the mix (tests/rules/test_sound.py).

## Careful here

- The data segment cells are written by address (`DW(0x92e8)`, `DB(0xa899)` in machine.cpp), most of them unnamed pads of `struct Dgroup`. The tests compare them byte for byte: every write the assembly made, its value and its width, stays, even where nothing seems to read it (`timer_install`, `mouse_init`, `cur_draw`, `sound_driver_load`'s failed load).
- Game code runs inside the polling places. `platform_poll` (from `bios_key_peek`, `mouse_read` and every tick read through `platform_virtual_clock`) runs the timer's hook (the palette cycling) and the mouse's movement handler, which redraws the cursor in video memory. With the window that can happen at any key check, mouse read or tick read. With the headless backend and the virtual clock the timer's hook never runs there, and the mouse's handler only when the script moves the mouse, so the tests barely see that path: try a change there in `opencol`.
- The tests' clock and script count reads. With the virtual clock every tick read adds one to `g_timer_ticks` (`platform_vtick`); headless, the key script delivers a key after a count of keyboard polls (`backend_key_peek`) and a mouse step after a count of mouse reads (`backend_mouse`). A tick read, key check or mouse read added or removed anywhere in the game changes the state and when the script's input arrives, and the lockstep fails.
- The headless backend is deterministic on purpose: no time passes (`backend_now_us` 0, `backend_realtime` 0, so `run_timer` never runs), the retrace bits alternate, the mouse starts at 320,100 and moves only by the script, there is no audio. A key wait past the script's end throws PortStall rather than wait for ever.
- Sound reseeds `rand()`. With a driver, `sound_control` tells when a track has ended; the sound subsystem's check_music then picks the next tune and reseeds `rand()` from the clock (random_activate). The emulated card also takes DOS blocks and sets the EMS and IRQ vectors in the port's memory. A game with sound is therefore not the same game twice: the tests and the recordings play with `-C:N`, and headless `soundcard_load` returns 0.
- Threads: the sound driver's poll and tick run on SDL's audio thread (`fill`, `timer_step` in soundcard.cpp), on the port's memory, reading DS:92F6 that `timer_poll_sound` writes. One mutex, `s_lock`, serializes every run of driver code (`soundcard_call`, `fill`, `soundcard_load`, `soundcard_free`): a new call into the driver goes through `soundcard_call`. Everything else is one thread: `backend_host` reads the game's memory only while the game is stopped at a polling place, and a closed window ends the game through `platform_exit` on the game's own stack (`backend_poll`; `backend_mapedit` when the editor's window is closed), never from the host's loop.
- The wide view's map: the software cursor is not drawn into A000 while the map's canvas is shown (`screen_is_map` in `cur_draw`, `cur_erase`, `cursor_into_port`); the window draws it from `cursor_overlay`. `cursor_mode_change` clamps its position to the 320 x 200 screen when a page comes back, or the cursor would be drawn over A000:FC00, where the palette is kept.
- The go-to route (path_preview.cpp): sdl.cpp's `convert` draws it over the frame from `path_overlay_draw`, then the cursor again over it, so the route lies under the pointer in both views. The game's screen never holds it: the headless program and every screenshot the tests compare are the original's.
- The world view (src/port/world_view.h): `present` calls `world_view_frame`, which draws the world again where the game's data changed; `world_draw` fills the map's rectangle with the wood (or black: `outside-map`), at the screen's scale, then draws the world's picture over it through the camera (nearest at a zoom of 1 or more, smooth below), then a sliding unit's picture and the cursor's blink (from the world's own pictures) through the camera, then what else the game drew over its map (an effect: `world_layers`) through the camera, then the route, then the menus' and popups' pixels where the game drew them (canvas.h's tags), then the pointer (at the pointer itself, by the cursor's hot spot: `cursor_hot_spot`). The middle button drags the camera to the pixel, the wheel zooms it at the pointer (on a Mac two fingers move it and a pinch zooms it), the pointer resting at the window's edge glides it (at Settings' edge scroll speed); `mouse_at_window` gives the game the point on its own map that shows what the pointer is on. OPENCOL_SCRIPT's `pmove`, `mdown`, `mup`, `ldown`, `lup`, `pwheel` and `pinch` send these as the window's events.
- dcl.cpp is ported register for register: 16-bit offsets wrap, far pointers move as segment:offset pairs, and the work area is read and written at the same offsets and in the same order, because the game's reader and writer callbacks see that memory.

## Calls and callers

- Calls: port, most (the screen and canvases for the window and the cursor: display_frame, canvas_to_front, cursor_overlay, path_overlay_draw; the fiber's port_yield; the DOS memory and files the sound driver needs; debug_env for the switches); game/lib (timer_rate, to program the PIT); third_party libx86emu and ymfm for the sound card; SDL3 in sdl.cpp.
- Called by: game/lib (the clock, the mouse's start, int 10h, the sound control), game/ui (the keys, the mouse, the cursor's shape, the palette cycling hook), port (the canvas, the map's scrolling, the settings' volumes, the host's loop), game/start (the mode, the mouse, the seed, the map editor), game/gfx (the cursor in the ports, the DAC ports), main (the backend's life, the folders), game/sound (the sound driver's load, init, control and stop), game/turn (the end of a game: the timer, the mouse, the sound driver), mapedit (the lent window), game/view (the dissolve), game/data (the DAC ports, and the decompressor through the far code pointers ff_setup installs).

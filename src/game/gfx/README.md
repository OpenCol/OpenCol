# gfx: drawing the screen, icons, text and colours

This folder is the game's drawing library: everything the colony screen, Europe, the map, the
popups and the reports put on the screen goes through it. It decides no rules. The game draws
into ports: a `DosPort` record (width, height, a far pointer to the pixels) naming an 8-bit
bitmap, one byte per pixel. `g_screen_port` is the screen's own bitmap; `screen_update` copies
a rectangle of it to the display, so a screen is drawn into a port first and shown after. On
top of the ports sit the icons (the pictures of units, buildings, goods and terrain, kept in
icon sheets that `data/` loads), the text in the game's fonts, and the palette: the 256
colours, their fades, and the colour cycling that makes the water move.

Start from `draw_icon` (an icon on a port), `draw_text` (a string in a font), `fill_rect` and
`port_blit_xy` (the rectangle operations), `screen_update` (a port shown), and `cycle_tick`
(the water's colours, run from the timer).

**The wide view.** Every function here that touches pixels first asks `port_is_canvas` (from
`src/port/canvas.h`) whether the port is one of the wide view's canvases, and if so hands the
work to the port's version: `fill_rect`, `port_blit`, `port_blit_xy`, `hline`, `vline`,
`replace_colour` and `port_pixel` go to the flat `canvas_*` operations of `src/port/canvas.h`;
the icon functions and `draw_text` go to `canvas_draw_icon*` and `canvas_draw_text`
(`src/port/canvas_draw.cpp`), which stage a band of the canvas's rows in DOS memory and call the
same function back on it; `swap_out_rect` and `swap_in_rect` move canvas rows through
`canvas_row_out` and `canvas_row_in`. `shade_blit` has no canvas version
(`canvas_unsupported`). Without the wide view no canvas exists and the original's paths run.

## Files

- `icons.cpp`: drawing an icon from a sheet: plain, scaled, only on empty pixels, as a one-colour shadow; and the small keyed sort the game uses everywhere.
- `palette.cpp`: the palette: sending it to the VGA's colour registers, fades, colour cycling, the retrace wait, timing the DAC.
- `ports.cpp`: creating and freeing ports, saving and restoring what a popup covers, showing a port on the screen.
- `primitives.cpp`: fills, blits, lines, frames, colour replacement, the textured fills, the shading blit, the swap files of saved rectangles.
- `text.cpp`: drawing a string in a font, the text colours, a string's width.
- `gfx.h`: the declarations of the functions the folder defines.

## Main data

- `g_screen_port` (`DosPort`, records.h `DosPort`): the screen's bitmap, what `screen_update` shows; read here, set up by start (and replaced by a canvas in the wide view's map mode).
- `g_europe_port` (`DosPort`): the second 320 x 200 bitmap, a back buffer (the map's tiles, the colony screen, the opening animation are drawn into it before being copied to the screen); read here, created by start.
- `g_tmp_port` (`DosPort`), `g_tmp_tag`: `port_save_under`'s copy of what a popup or menu covers, freed by `port_restore_under`.
- `g_swap_used` (`uint8_t[10]`), `g_swap_slot`, `g_swap_name`: the ten numbered swap files `swap_out_rect` writes saved rectangles to when there is no memory; written here.
- `g_keep_under`: when set, `port_restore_under` keeps the saved copy (or swap file) after restoring it; read here, nothing in the port writes it.
- `g_text_color` (`Colours`): the four colours a font's 2-bit pixels map to (0xff transparent); written by `text_colors`.
- `g_color_cycle` (`ColorCycle`, records.h): the colour-cycling ranges (start, count, speed, position), loaded by data's `load_color_cycle`, rotated here.
- `g_water_cycling`, `g_cycle_delay`, `g_cycle_colors`, `g_cycle_due` (`int32_t[8]`), `g_cycle_wait`, `g_cycle_rgb`: the cycling's state; set by `cycle_start`, run by `cycle_tick` (ui, start, screens and turn also switch it off and back through `g_water_cycling`).
- `g_palette` (`far_ptr<uint8_t>`): the palette `cycle_tick` rotates and sends; nothing in the port writes the pointer.
- `g_palette_busy`: set while colours are being sent or read, so the timer's `cycle_tick` stays out; written here and by data's `read_palette`.
- `g_dac_budget`, `g_dac_budget3`, `g_frame_ticks`, `g_fast_dac`, `g_dac_calibrated`: `dac_calibrate`'s measures: the retrace's length and how many colour bytes to send per retrace.
- `g_wood_tile`, `g_parch_tile` (`near_ptr<DosPort>`): the wood and parchment textures of `fill_rect_wood` and `fill_rect_parch`; read here; start sets `g_parch_tile`, `g_wood_tile` comes with the original's data (nothing in the port writes it).

## Functions

### Icons (icons.cpp)
- `draw_icon`: draws one icon of a sheet on a port at x, y, clipped to the port; a negative icon number draws it mirrored, colour 0xfd is transparent. (start here)
- `draw_icon_scaled`: the same, scaled to a percentage by dropping rows and columns, centred on x and standing on y.
- `icon_scaled_rect`: the rectangle a scaled icon covers (left, top, width, height, rounded), for the caller to clear or save; view's pieces uses it.
- `draw_icon_under`, `draw_icon_scaled_under`: as `draw_icon` and `draw_icon_scaled`, but writing only where the port's pixel is 0 (drawing behind what is already there).
- `draw_icon_shadow`: the icon's shape in one colour (its shadow or silhouette).
- `sort_16x16`: sorts n 16-bit keys ascending (unsigned), moving a byte array beside them; used by rule code (the AI's rankings, the natives' trade, independence, orders, combat, Europe's prices) as much as by screens.
- `sort_16x16_wide`: the same sort with 16-bit payloads, for the port's raised limits (independence uses it).

### The palette (palette.cpp)
- `cycle_start`: resets the colour-cycling ranges and their timers, sets the cycling's pace, and turns the water's cycling on or off.
- `cycle_tick`: the timer hook (ui installs it): rotates each cycling range whose time has come by one colour and sends the cycled colours; does nothing while `g_palette_busy` is set. (start here)
- `vram_stash`: saves or restores 32 colours of the palette copy kept in video memory, around ui's loading of a popup's portrait.
- `set_palette`: sends all 256 colours to the VGA in one burst after one retrace.
- `vsync`: waits for the next vertical retrace; no caller in the port.
- `set_palette_range`: sends a range of colours, at most `g_dac_budget3` bytes per retrace.
- `dac_write_range`: sends a range of colours and returns the timer ticks it took; `dac_calibrate`'s probe.
- `dac_calibrate`: at start, times the vertical retrace and how many colours can be sent within it, and sets the per-retrace budget from that.
- `palette_scale`: each colour byte shifted down and rounded, at least 1: the amount a fade changes a colour by at each step.
- `palette_fade_out`: fades the given palette to black in place, in steps of an eighth, one every `delay` fast ticks.
- `palette_fade_in`: raises the given palette, step by step, up to the palette copy in video memory; no caller in the port.

### Ports and the screen (ports.cpp)
- `mouse_screen_init`: points the mouse cursor's drawing at `g_screen_port` and clips it to the screen.
- `screen_update`: copies a rectangle of `g_screen_port` to the display, with the mouse cursor held still and drawn into the port for the copy, then taken out. (start here)
- `set_equip_video`: sets the video bits of the BIOS's equipment byte: monochrome for mode 7, else colour.
- `port_save_under`, `port_restore_under`: save the rectangle a popup or menu will cover (into `g_tmp_port` when asked and memory allows, else a swap file) and put it back after; the handle says which (-3: not saved).
- `port_create`, `port_create_named`: allocate a port's pixels of w by h (the second passes a tag, which the allocator ignores); -1 when it worked, 0 when not.
- `port_free`: frees a port's pixels and zeroes the record.

### Primitives (primitives.cpp)
- `fill_rect_parch`, `fill_rect_wood`: fill a rectangle with the parchment or wood texture, or a plain colour when the texture is not loaded.
- `shade_blit`: copies a rectangle enlarged by half both ways, with a dithered shading (the colony screen's view of the land around the colony, its only caller).
- `shade_pixel`: an empty stand-in: the original took its arguments in registers; `shade_blit` calls the file's register version instead.
- `port_pixel`: the address of pixel x, y of a port (in the canvas's own memory for a canvas).
- `port_clip`: clips a rectangle to a port; returns 1 when nothing is left.
- `mouse_stack_base`: the address of the mouse handler's stack in the data segment; no caller in the port.
- `port_fill`: fills a whole port with one colour.
- `port_blit`: copies a rectangle between two ports at the same position, unclipped. (start here)
- `fill_rect`: fills a clipped rectangle with one colour. (start here)
- `port_blit_xy`: copies a rectangle from one port position to another, unclipped. (start here)
- `buffer_put`, `buffer_get`: write and read one pixel of a port, unclipped (also the map generator's scratch planes).
- `hline`, `vline`: a horizontal or vertical line, clipped to the port.
- `frame_rect`: the outline of a rectangle, from two corners in any order.
- `replace_colour`: in a rectangle (unclipped), every pixel of one colour becomes another (start recolours a picture with it).
- `swap_out_rect`: writes a rectangle of a port to the next free numbered swap file; returns its slot or -1.
- `swap_in_rect`: reads a swap file back into the rectangle, and deletes it and frees its slot unless told to keep it.
- `fill_rect_tiled`: fills a rectangle with copies of a tile port, offset by the distance from a given origin.

### Text (text.cpp)
- `draw_text`: draws a string in a font at x, y with a gap between letters, in `g_text_color`'s colours, clipped to the port (a letter past the right edge ends it); returns the x after the text. (start here)
- `text_colors`: sets the four colours a font's pixels are drawn in.
- `text_width`: the width in pixels of a string in a font, with the gap after every letter but the last.

## Careful here

- `sort_16x16` decides outcomes, not only looks: the AI, the natives' prices and independence sort with it, and the order of equal keys is the original's insertion sort's. Keep it as it is.
- The pixel loops are the original's assembly written out, 16-bit registers and all: offsets wrap inside their segment (`draw_text`, `shade_blit`, the icons), a row offset past 7FFFh carries into the segment (`offset_carry` in `fill_rect`, `port_blit`, `port_blit_xy`, `replace_colour`), a count of 0 runs 65536 times (`replace_colour`, `shade_blit`, `hline`, `vline`, `set_palette_range`), and `hline`/`vline` also stop where the offset reaches 0. `vline` never adds the port's offset, as the original never did. Keep these when tidying.
- `DOS_LOCAL` locals: `draw_text`'s copy of the string, `swap_out_rect`/`swap_in_rect`'s file name, `dac_calibrate`'s saved palette and try count, the fades' step table, `sort_16x16`'s pad. Never move, reorder or remove them.
- Values the original left unset: `fill_rect` returns 0 when clipped away, where the original returned a stack slot it never set, and `shade_blit` starts `skip` at 0 where the original read the stack. `draw_icon_shadow` keeps an asm quirk: in a run, the pixels after the first opaque one test the shadow colour against the transparent colour.
- `port_save_under` writes a swap file (`swap_out_rect`) unless the caller asked for memory and got it (mode -2 never does), and `swap_in_rect` deletes it: file I/O in the middle of drawing a popup.
- `cycle_tick` runs from the timer, between any two lines of the game; `g_palette_busy` is how the palette functions keep it out. A new function that sends colours must set it too.
- A new drawing function that reaches a port's pixels through `port->bits` and its segment, without a `port_is_canvas` branch, fails on a canvas (`OPENCOL_CANVAS_TRAP=1` makes it stop at once). `shade_blit` refuses canvases outright.

## Calls and callers

- Calls: port (the wide view's canvas operations, mostly), platform (the mouse cursor, the VGA's ports through `platform_inb`/`platform_outb`, the screen copy), lib (memory, the clocks, `append_number_padded` for swap file names), data (`far_fread`/`far_fwrite` for the swap files, `read_palette`).
- Called by: port (the canvas and map code call back in), ui (popups, menus, messages), view (the map, the sidebar, the pieces), start (the opening screens, the palette at start), screens, colony (the colony screen), europe, units, politics, map, combat, lib, turn, natives, ai, data.

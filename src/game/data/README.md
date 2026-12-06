# data: the game's files, pictures and words

This folder reads the game's data files into memory. It decides no rules, but every rule table
and every word on the screen came in through it. Most of the game's art is kept in packed files
(a header with a table of members, each member stored plain or compressed); this folder opens
them, reads their members and runs the decompressor on them (the decompressor itself is
`src/platform/dcl.cpp`, installed by `ff_setup` as code pointers). On top of that sit the
loaders of icon sheets (the units, terrain, buildings), full-screen pictures, fonts, palettes and
the colour-cycling table. The memory pool is one block where the three icon sheets the map and
the colony screen use all the time are kept, reloaded by `pool_setup` whenever a screen has
borrowed the pool for its own pictures.

The game's words (the names of terrain, units, nations, seasons, the texts of popups) come from
the text resources, the `.TXT` files: `text_open` finds a section by its key, `text_get` reads
its lines, and `text_item_get` takes a line apart at its commas. Names the game keeps for the
whole session go into the string pool (`strings_store`), and the tables hold their index;
`strings` gives one back. All of this is loaded at start (start's `game.cpp`); the turn only reads
texts as popups and reports ask for them. `far_fread`/`far_fwrite` and `load_string`/`save_string`
are also the saved game's readers and writers.

Start from `text_open` and `text_get` (a text resource), `strings` (a stored name), `sheet_load`
and `pool_setup` (icon sheets), `load_picture` (a full-screen picture), and `ff_read` (a member
of a packed file).

## Files

- `compressed_files.cpp`: the packed files: opening, reading members, decompressing from a file or from memory, large reads and writes past 64 KB.
- `images.cpp`: loading icon sheets, full-screen pictures (with or without their palette), and whole packed files (the fonts).
- `palettes.cpp`: a palette file, the colour-cycling table, reading the palette back from the VGA.
- `pool.cpp`: the loading pool and the three icon sheets kept in it.
- `strings.cpp`: the string pool; strings in saved games.
- `text_resources.cpp`: the text resources: finding a section, reading lines and items.
- `data.h`: the declarations of the functions the folder defines.

## Main data

- `g_text_pool` (`Arena`), `g_text_count`: the string pool and the number of strings stored; the order of `strings_store` calls is each string's index.
- `g_text_file`, `g_text_buf` (`char[80]`), `g_text_cursor`, `g_field` (`char[80]`): the open text resource, its current line, the read position in it, and the last item taken; `g_text_buf` is also read directly by other subsystems (europe, screens, turn, ui, start, politics, units).
- `g_work_buf`, `g_pool_ptr`, `g_pool_left`, `g_pool_count`: the loading pool (80000 bytes), its free space and how many sheets it holds; written here.
- `g_map_icons`, `g_icons`, `g_building_icons` (`far_ptr<IconSheet>`), `g_map_icons2`: the terrain, the units-and-goods and the buildings icon sheets `pool_setup` loads into the pool; `g_map_icons2` is set to the terrain sheet once, when still 0.
- `g_load_dest`, `g_load_room`, `g_load_size`, `g_load_error`: where `sheet_load` puts a sheet when `pool_load` offers the pool, the room there, the size it took, and why a load failed.
- `g_palette_dest`: where `sheet_load` puts a sheet's palette (none when 0); set by ui's popups and screens' woodcuts and score around their loads.
- `g_ff_reader`, `g_ff_writer`, `g_ff_src`, `g_ff_dst`, `g_ff_in`, `g_ff_out`, `g_ff_in_left`, `g_ff_out_left`, `g_ff_work`, `g_ff_work_size`, `g_ff_type`: the decompressor's state for one member: where it reads and writes, the counts, its work memory.
- `g_ff_explode_b`, `g_ff_explode_to_mem`, `g_ff_explode_mem`, `g_ff_implode_b` (code pointers): the codec routines, set by `ff_setup`; no packing routine is installed.
- `g_io_hook_a`, `g_io_hook`: optional work memory and hook for the decompressor; nothing sets them in the port.

## Functions

### Packed files (compressed_files.cpp)
- `far_fread`: reads n records of a size into far memory: what the FILE has buffered, then straight from DOS in chunks under 64 KB (or all through a 256-byte buffer when `g_2624` is set); returns how many records it read.
- `ff_read_mem`, `ff_write_mem`: the decompressor's reader and writer for memory: copy a block from `g_ff_src` or to `g_ff_dst`, counting it against the limit.
- `ff_read_file`, `ff_write_file`: the decompressor's reader and writer for an open file.
- `ff_setup`: at start, installs the decompressor's routines.
- `ff_open`: opens a packed file for reading (checks its header and reads the member table) or writing (writes an empty header; `mode` is the first member's type); 0 when open. (start here)
- `ff_set_flag`: sets the flag byte of a packed file's first member; no caller in the port.
- `ff_close`: closes a packed file, writing its header back when it was written.
- `ff_read`: reads the next member of a packed file into memory: a stored member copied from the file, a packed one unpacked (read whole into a buffer first when memory allows, else straight from the file); returns how many records it got. (start here)
- `far_offset`: the offset half of a far pointer (the decompressor keeps a FILE pointer that way).
- `io_call_hook`, `io_set_hooks`: call the optional hook run after a transfer, and set it with the work memory it replaces; `io_set_hooks` has no caller in the port.
- `ff_decode`: sets the decompressor's reader, writer and work memory for one transfer (memory or file, each side) and runs it; returns its count (the bytes produced, for an unpack), 0 on failure.
- `far_fwrite`: writes n records of a size from far memory, in chunks under 64 KB.
- `ff_copy`: the stored (uncompressed) method: copies through the work memory.
- `ff_codec`: calls the codec routine for the method, the file's codec type and the kind: copy, pack, or one of the unpackers (file to file, to memory, memory to memory).

### Pictures (images.cpp)
- `sheet_load`: loads an icon sheet (a packed file of sprites): its table, its palette into `g_palette_dest` when set (else skipped), its pixels (unless packed, or flag 2 is set) into the pool's room when offered and big enough, else a new block. (start here)
- `load_picture`: loads a picture file's pixels into a port (aligned to the port's bottom when `flags` is set); 0 when it worked. (start here)
- `pic_load_181f_044e`: the same, also reading the picture's palette into the given buffer.
- `ff_load`: loads the first member of a packed file whole into a new block; start and screens load the fonts with it.

### Palettes (palettes.cpp)
- `load_palette_file`: reads a 768-byte palette file into a buffer; 0 when it worked.
- `load_color_cycle`: reads the colour-cycling table into `g_color_cycle` (no ranges when the file is missing).
- `read_palette`: reads the 256 colours back from the VGA, 64 bytes per retrace, with `g_palette_busy` set.

### The pool (pool.cpp)
- `pool_reset`: empties the pool.
- `pool_init`: at start, allocates the pool (80000 bytes); 0 when it worked.
- `pool_load`: loads an icon sheet into the pool's free space when it fits, else into its own block; its second argument goes to `sheet_load` as the flags.
- `pool_setup`: empties the pool and loads the three standing icon sheets into it; 1 when one fails to load, a fatal error when they load but do not all fit. (start here)

### Strings (strings.cpp)
- `strings_init`: creates the string pool of a given size.
- `strings_compact`: shrinks the string pool to what it holds; no caller in the port.
- `strings_store`: copies a string into the pool and returns its index. (start here)
- `strings`: the string of an index, found by skipping that many strings from the pool's start. (start here)
- `load_string`, `save_string`: read and write a string in a saved game (the characters and the NUL, at most 79 bytes read, then the end-marker byte `save_string` writes after them).

### Text resources (text_resources.cpp)
- `text_close`: closes the open text resource.
- `text_open`: opens a `.TXT` file and finds the section line of a key (no file name: searches on in the open file, from its current line; no key: only opens); 0 when found, else the file is closed. (start here)
- `text_get`: reads the next line into `g_text_buf`, trimmed, underscores made spaces, and puts the item cursor at its start; at the end of the file it closes it and returns null. (start here)
- `text_item_get`: the next comma-separated item of the current line, into `g_field`, trimmed at both ends.
- `text_item_number`: the next item as a number.
- `text_buf_seek_end`: puts the item cursor at the end of the line; no caller in the port.
- `text_string`: reads the next line and stores it in the string pool; returns its index.
- `text_item_string`: stores the next item in the string pool; returns its index.
- `text_item_binary`: the next item read as a binary number of 0s and 1s (a row of flags; a byte, so the last eight count).
- `text_search`: opens a file at a key and reads n + 1 lines, leaving line n after the key (from 0) in `g_text_buf`, then closes the file; 0 when found.

## Careful here

- The string pool's indexes are the order of `strings_store` calls (`text_string`, `text_item_string`) at start, and the game's tables keep those indexes: reading one more or one fewer name, or in another order, shifts every later name.
- `pool_reset` gives the pool to whoever loads next: a screen that loads its own pictures there (screens' woodcuts and score, ui's popups with a portrait, politics' congress) wipes the three standing icon sheets and must call `pool_setup` after, as those do.
- `DOS_LOCAL` locals are everywhere here (`far_fread`'s buffer and count, `far_fwrite`'s count, the `FileIO` records and paths of `sheet_load`, `load_picture`, `pic_load_181f_044e`, `ff_load`, `ff_open`'s and `ff_read`'s file positions, `load_palette_file`'s buffer, `text_open`'s key and path, `ff_copy`, `ff_codec`): the original's memory holds pointers to them. Never move, reorder or remove them.
- `ff_read_mem` and `ff_write_mem` move only the 16-bit offset of their far pointer, which wraps inside the segment, then store the pointer normalized; `ff_write_mem` returns that offset because the original left it in AX. `far_fread` and `far_fwrite` return 0 for a size of 0 for the same reason.
- `load_picture` and `pic_load_181f_044e` leave the packed file open when a read fails, and write into the port's pixels with no canvas branch: they expect one of the original's ports.
- `text_get` closes the file when it runs out, so a caller that reads past a section's end finds the file closed for the next `text_open` with no name.

## Calls and callers

- Calls: lib (memory blocks and arenas, `fatal_error`, file names), port (DOS reads and writes, far pointer forms, `port_trace`), platform (the VGA's colour registers for `read_palette`, and the decompressor through its code pointers), gfx (`port_pixel`).
- Called by: start (loading everything at start, the saved game), screens (pictures, woodcuts, the Colonopedia's texts), ui (popups' texts and portraits), politics, units, europe, port, colony, ai, natives, map, gfx (the swap files, `read_palette`), turn, combat, view.

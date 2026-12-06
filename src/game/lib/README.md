# lib: the program's small library

The 1994 program's own toolbox, under every subsystem: random numbers, far memory blocks and arenas, file names and data paths, a sort, string and number parsing, the clock, the fatal-error exit and a few debugging aids. None of it decides a rule, but every rule draws its chance through `rand_range`, so this folder is where the game's randomness lives. Start from `rand_range` and `random_activate` (chance), `far_alloc` and `heap_get` (memory), `file_open` (files), `fatal_error` (how the game stops), and `get_ticks` (time).

## Files

- `random.cpp`: the seed and `rand_range` (root_09ef).
- `memory.cpp`: far blocks from DOS or the upper memory, arenas carved from them, the low-memory record (root_0c05, root_108c, ovl31_78856, ovl31_78af2, ovl31_78b3e).
- `paths.cpp`: data paths, opening files, file name and extension helpers, zero-padded numbers (root_09f6, root_0b32, root_0b3f, root_0b4e).
- `strings.cpp`: newlines, trimming, decimal, hex and binary parsing (root_0afb, root_0b57, root_0c06, root_1094, root_109a, root_10a0).
- `sort.cpp`: an insertion sort of byte keys with a payload (root_0d05).
- `time.cpp`: the clocks and the PC timer's rate (root_0c0c, root_0c10).
- `errors.cpp`: the fatal error and the exit to the text screen (ovl29_77990).
- `debug.cpp`: debugging output: text to standard output, numbers on the map, the danger popup, a log file (root_1088, ovl30_78068).
- `crc.cpp`: one step of a CRC (ovl04_36976).
- `lib.h`: the declarations of the functions the folder defines.

## Main data

- `g_random_seed`, `g_event_seed`, `g_music_seed`: the seeds the callers hand to `random_activate`, which ignores them; set to 0 by start's `game_main`.
- `g_seed_base` (`int32_t`): the base of the seeds colony and natives give `random_reseed` (plus a place's x and y); written by start's `game_main` and the save loader.
- `g_dos_low`, `g_heap_low`, `g_dos_first`, `g_heap_first`, `g_dos_low_saved`, `g_heap_low_saved`: the least free memory seen, in DOS and in the upper memory; written by `far_alloc_tagged`, `mem_low_save` and `mem_low_refresh`; `xms_probe` resets `g_heap_first`.
- `g_mem_request`, `g_mem_avail`, `g_mem_heap`, `g_mem_trace`: the last allocation's size, the DOS and upper memory free then, and whether it failed; written by `far_alloc_tagged`, read by `error_report`.
- `g_xms_ok`, `g_umb_arena_seg`: whether an XMS driver was found (never, in the port), and the upper memory block's arena header; written by `xms_probe` (the second only when the first is set).
- `g_free_hook`, `g_in_callback`: a far function called after every free, and the flag set while it runs; used by `POPUP_DTOR` and `call_guarded` (nothing in the port writes the hook).
- `g_err_level`: the level from which `fatal_error` stops the game; nothing in the port writes it.
- `g_exit_hook_a`, `g_exit_hook_b`: functions `error_report` calls before exiting (b first); nothing in the port writes them.
- `g_tick_ptr`, `g_fast_ticks`, `g_timer_ticks`: the clocks `get_ticks`, `fast_ticks` and `timer_ticks` return outside the tests; counted by the platform's timer interrupt; gfx, view and politics reset `g_fast_ticks` to time an effect.
- `g_log_opened`: whether `debug_log` has started its log file this run.
- `g_data_path`, `g_data_path_given`: the folder of the game's data files; written by start's startup (`startup.cpp`), read by `build_data_path`.

## Functions

### Random numbers (random.cpp)
- `rand_range`: (start here) a number from `lo` to `hi`, from one call of the original's rand(): rand() times the range's size, shifted right 15.
- `random_activate`: (start here) reseeds rand through `random_seed_now`; the seed passed in is not used.
- `random_seed_now`: reseeds rand from the BIOS tick count (low 15 bits), or from the tests' pinned seed; it reads the clock either way.
- `random_reseed`: reseeds rand with a given seed (colony and natives use it for a sequence fixed by a place).
- `random_seed_zero`: returns 0; start's `game_main` stores it in the three seeds.

### Memory (memory.cpp)
- `far_alloc`: (start here) a far block of `size` bytes, from the upper memory when it has room, else from DOS; 0 when none (or when `size` is 0 or less).
- `far_alloc_tagged`: the allocation itself; notes the request and the lowest free memory seen (the tag is not used).
- `POPUP_DTOR`: frees a far block (DOS, upper memory, or OpenCol's native region), then calls the free hook; despite its name, not about popups.
- `far_resize`: grows or shrinks a DOS block in place; -1 on failure.
- `arena_create`: allocates an arena (a block handed out piece by piece); a failure is a fatal error.
- `arena_wrap`: makes an arena over memory it does not own.
- `arena_free`: frees an arena's block when it owns it, and empties it.
- `heap_get`: (start here) the next `n` bytes of an arena; running out is a fatal error.
- `arena_shrink`: gives an arena's unused tail back to DOS when 16 bytes or more are left; returns its size.
- `mem_low_save`, `mem_low_refresh`: keep the lowest-free-memory record, and bring it up to date with what is free now.
- `dos_mem_avail`: the largest free DOS block, in bytes.
- `far_mem_free`: the larger of the free DOS and upper memory.
- `xms_probe`: the original's check for an XMS driver; in the port there is none, and it records that.
- `call_guarded`: calls a far code address (when not 0), with `g_in_callback` set meanwhile.
- `PTR_NORMALIZE`: a far pointer normalized; the port's pointers already are, so it returns it.
- `mem_nop`: does nothing.

### Files and paths (paths.cpp)
- `file_open`: (start here) opens a game file in the data folder (a leading star is dropped).
- `build_data_path`: a file's path in the data folder.
- `file_exists`: whether a game file can be opened; -1 when it can, 0 when not.
- `file_length`: an open file's length.
- `ADD_EXTENSION`: adds an extension when a name has none, and upper-cases it.
- `CHANGE_EXTENSION`: replaces a name's extension, upper-cased.
- `GET_FILENAME`, `GET_PATH`: the file name, or the folder, of a path, upper-cased (`GET_PATH` gives the whole path when it has no backslash).
- `MAKE_PATH`: joins a folder and a name, adding a backslash when the folder does not end in one; upper-cased.
- `append_number_padded`: appends a number to a string as `digits` digits with leading zeros.

### Strings (strings.cpp)
- `CUT_AT_NEWLINE`: cuts a string at its last newline.
- `ADD_NEWLINE`: appends a newline.
- `TRIM_TRAILING`: removes trailing spaces and tabs.
- `FILEIO_PURGE_ALL_SPACES`: trims spaces and tabs at both ends (not inside, despite its name).
- `stoi`: a number from text, decimal, or hex, binary or decimal after a 0x, 0b or 0d prefix.
- `xtoi`, `btoi`: a number from hex or binary digits, stopping at the first other character.

### Sorting (sort.cpp)
- `sort_pairs_by_key`: an insertion sort of `n` byte keys ascending, moving a byte of payload with each; the colony screen uses it.

### Time (time.cpp)
- `get_ticks`: (start here) the game's clock; on the tests' clock every read is one tick.
- `bios_ticks`: the BIOS tick count (18.2 a second).
- `fast_ticks`: the timer interrupt's fast count (`g_fast_ticks`), used to time short effects such as palette fades.
- `timer_ticks`: the timer driver's tick count (`g_timer_ticks`).
- `timer_rate`: sets the PC timer's rate (the divisor of channel 0).
- `timer_driver_cycle`: installs the timer, polls the sound driver once, unlinks the sound driver and removes the timer; nothing in the game calls it.

### Errors (errors.cpp)
- `fatal_error`: (start here) when `level` is at least `g_err_level`, looks up the error's and the module's names in two data files and ends the game through `error_report`, with two data values.
- `error_report`: restores the text screen, prints the error, the failed allocation (if any), the memory, DOS error and stack state and a warning file (only another warning file for code -20), runs the exit hooks and exits with code 3.
- `shutdown_screen`: stops the sound driver (when loaded) and the timer, resets the mouse for text mode and returns to the 80 x 25 text mode.
- `read_nth_line`: the nth line of a game file (35 characters at most), cut at its first control character; returns 1 and leaves `dest` alone when the file or the line is missing.
- `type_file`: prints a game file to standard output, line by line, up to a line that marks its end.

### Debugging (debug.cpp)
- `bad_defense`: shows a debug popup with a message and three numbers; called where the game finds itself in a state it should not be in.
- `map_number`: draws a number on a map square when it is on screen, for the debug views of paths, plans and site values.
- `show_line`: writes text to standard output, then a line break unless `kind` is 0.
- `debug_log`: appends three numbers and a message to the game's log file (started anew on the first call of a run).

### Checksum (crc.cpp)
- `crc`: one bit of a CRC on the word `p` points to (shift right, XOR the polynomial when the bit shifted out was 1), returned, not stored; europe uses it to make a nation's seed.

## Careful here

- `rand_range` is the hot spot every rule draws from: every call, in every subsystem, must stay in the same order and the same number of times, or every draw after it moves and the game is no longer the original's. A new feature that needs chance draws from src/port/random_streams.h instead.
- `random_activate` ignores its seed and reseeds rand from the clock (`random_seed_now`, `bios_ticks`), so the draws after it depend on the time; on the tests' clock every read is one tick. A call added or removed anywhere changes the draws that follow.
- `get_ticks`, `bios_ticks`, `fast_ticks`, `timer_ticks`: on the tests' clock each read advances it, so an extra read changes later timing and seeds; never read the clock just to look.
- `bad_defense` shows a popup in the middle of rule code (combat, politics, units, ai, map), and `fatal_error` ends the game: a rule change that reaches one of them changes what the player sees.
- DOS_LOCAL locals (stored in the original's memory): `file_open`, `GET_FILENAME`, `GET_PATH`, `MAKE_PATH`, `FILEIO_PURGE_ALL_SPACES`, `sort_pairs_by_key`, `read_nth_line`, `type_file`, `error_report`, `fatal_error`, `map_number`; never move, reorder or remove them.
- `TRIM_TRAILING` on an empty string looks at the byte before it, as the original's 16-bit int did; `sort_pairs_by_key` copies element by element in the original's direction: keep both as they are.

## Calls and callers

- Calls: platform (the clock, the pinned seed, the timer's ports, video mode, mouse, sound driver), port (DOS memory blocks and files, far code addresses), gfx (`map_number`'s text), ui (`bad_defense`'s popup), map (`on_screen`), units (`stack_check` for the error report).
- Called by: data, start, ui, colony, map, gfx, natives, europe, screens, politics, units, ai, combat, sound, turn, view, platform, port.

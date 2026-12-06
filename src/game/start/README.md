# start: starting the program, the main menu, new games, loading and saving

This subsystem runs before the first turn and around it. `viceroy_main` reads the command line and CONFIG.COL and calls `game_main`, which sets up the screen, the timer and the random seeds, loads the game's text tables (`load_data`, `init_data`), its fonts, tiles and sound, and shows the opening menu (`begin_game`). From that menu the player starts a new game (`start_new_game`: the difficulty, the nation and leader, the King's greeting, the New World or America map, each nation's first ships and colonists), loads a saved game, or sees the Hall of Fame. Then the turn loop (turn's `game_loop`) takes over until the game ends.

During play, the game menu's Save and Load come back here (`save_game_dialog`, `load_game_dialog`), as do the turn's autosaves and the debug demo's saves (`demo_stop`) and the throne room scenes (`KingRoom`). The map screen's menu bar is built here too (`create_main_menu`). In `opencol`, the main menu is OpenCol's own (New Game, Load Game, Settings, Map Editor, Hall of Fame, Exit) wherever `settings_offered()` is true; `opencol-headless` keeps the original's. Start reading at `game_main`, `begin_game`, `start_new_game` and `save_game`.

## Files

- `game.cpp`: beginning a game: the main menu, the new game, the game's data tables, the King's throne room, writing and reading saved games, the program's setup and shutdown.
- `main_menu.cpp`: the map screen's menu bar, the terrain tiles, and the save and load dialogs with their list of slots.
- `setup_screens.cpp`: the new game's picture screens: the difficulty, the nation, and the custom New World's choices.
- `startup.cpp`: the program's entry: the command line switches and CONFIG.COL.
- `version.cpp`: the version and date shown on the main menu.
- `start.h`: the declarations of the functions the folder defines.

## Main data

- `g_game` (`GameState`, records.h): the game's state record; set up by `start_new_game` and `get_game_options`, written and read whole by the saves.
- `g_unit_types`, `g_buildings`, `g_terrain_rows`, `g_goods`, `g_fathers`, `g_spec_recs`, `g_tribe`, `g_level`, `g_class` (records.h): the game's rule tables, filled once from the game's text files by `load_data`; read everywhere after.
- `g_misc_words`, `g_nation_name`, `g_nation_adjective`, `g_difficulty_words`, `g_goods_name_word` and the other word tables: string ids filled by `load_data`.
- `g_recruit` (`Recruit[6]`): the artillery and ships for sale in Europe with their prices, set by `init_data`.
- `g_nation_text` (`NationText[4]`): names and leaders from `load_data`, the leader typed and who is human from `get_game_options`; saved and loaded with the game.
- `g_custom_choice` (`int16_t[18]`): the custom New World's choices, drawn or set by `begin_game` and `customize`; read by map's generation.
- `g_menu`: the map screen's menu bar, built by `create_main_menu`.
- `g_menu_sel`, `g_slot_ok`: the selected row of a setup screen; which save slots hold a readable game (`build_slot_menu`).
- `g_map_file`, `g_map_file_name`, `g_custom_map`: the map a game starts on, chosen in `begin_game`; opencol writes and reads `g_map_file` through `port_map_file_set` and `port_map_file` (platform.h), which keep a name longer than its 13 characters.
- `g_debug_mode`, `g_autoplay`, `g_multi`, `g_from_opening`, `g_independence_won`, `g_data_path`, `g_sound_letter`: set from the command line by `parse_switch` (`g_multi` also from the environment by `viceroy_main`, `g_sound_letter` also by `load_config`).
- `g_exit_value`: the program's exit code, set when a file or memory needed at start cannot be had, or a map file fails to load.
- `g_random_seed`, `g_event_seed`, `g_music_seed`, `g_seed_base`: the seeds set by `game_main`; `g_seed_base` is saved and loaded with the game.
- `g_woodtile_port`, `g_parch_port`, `g_opentile_port`, and the `g_popup_*` colours: the popups' tiles and colours, made by `game_main` and `popup_colours_game`/`popup_colours_plain`.

## Functions

### game.cpp: loading and saving
- `choose_file`: a popup listing the files that match a pattern, ten at a time with items to page back and forth (in opencol all of them in one popup that scrolls, 11 at a time: src/port/scroll_list.h); copies the chosen name.
- `popup_colours_game`, `popup_colours_plain`: the popups' colours and tile: the game's (from the colour table `load_data` reads, the wood tile) or the plain ones of the opening screens.
- `save_game`: writes the whole game (header, records, statistics, map planes, trade routes, then OpenCol's own part) into a slot's file, through OpenCol's .SVX. (start here)
- `read_save_header`: reads a saved game's header (version, map size, game state, nation names), for the slot list; says why a file is not one the game can load.
- `load_game_file`: loads a saved game in full: header checks, the map's memory, every record, the sound settings, the war's colours, the menu's hidden item.

### game.cpp: a new game
- `get_game_options`: the new game's choices: the difficulty and nation screens, the leader's name, the nation's introduction; makes the chosen nation human and the others computer players, or asks which nations are human in a multi-player game.
- `load_terrain`: reads one terrain type's row (movement, defence, yields) from the text.
- `setup_building`, `setup_purchase`: one building's upgrade chain, and one unit for sale with its price; used by `init_data`.
- `init_data`: the buildings' upgrade chains and the artillery and ships for sale.
- `load_data`: reads the game's text tables into memory: seasons, terrain, resources, nations, leaders, buildings, jobs, goods, units, orders, tribes, fathers, colours, the many word lists.
- `KingRoom`: the throne room scene for the player's nation, the King saying a text in his own font. A page of the wide view (`PageScope`): on the map, `g_europe_port` is a canvas outside DOS memory.
- `KingHowdy`: the King's greeting at the start of a new game.
- `start_new_game`: a new game: the state reset, the options asked, the King's army sized by difficulty, the greeting, the New World generated or the America map loaded, each nation's ship, pioneers and soldiers created off the map and bound for its starting place, the natives set up. (start here)
- `enter_game_screen`, `enter_plain_screen`: clear the screen and set the game's or the plain popup colours.
- `begin_game`: the opening menu and its loop: a game won with -W, the debug demo's game, a new game of each kind, Load Game, the Hall of Fame, and OpenCol's map editor, settings and custom scenario. (start here)
- `palette_refresh`: fades the current palette out.
- `game_main`: the program around the game: the video mode, the timer, the random seeds, the data, fonts, tiles and sound, then `begin_game` and turn's `game_loop`, then the shutdown. (start here)

### main_menu.cpp: the menu bar and the save dialogs
- `create_main_menu`: builds the map screen's menu bar from the menu text's sections, with OpenCol's Settings and exit items in `opencol`.
- `tiles_load`, `load_terrain_tiles`: cut a sheet of twelve 16 x 16 tiles out of a picture; the terrain tiles.
- `save_name`: a slot's file name: a fixed stem, the slot's number in two digits, and the .SAV extension.
- `demo_stop`: saves the game into a numbered slot: the turn's autosave, the save after independence won, the debug demo's stop, and the save before a fatal error.
- `build_slot_menu`: the popup listing the save slots, each with its difficulty, leader, nation, season and year, or empty or damaged.
- `save_game_dialog`: the game menu's Save: pick a slot, save, say whether it worked.
- `load_game_dialog`: the game menu's and the opening menu's Load: pick a slot (in `opencol`, also a 1994 save, the quick save or an autosave), load, say why when it fails.
- `load_saved_game`: OpenCol's: loads a saved game of any name, as a slot is loaded.

### setup_screens.cpp: the new game's screens
- `custom_cell_xy`, `custom_draw_cell`, `custom_draw_screen`: the custom New World screen's layout, one choice's box, and the whole screen.
- `customize`: the custom New World screen: four rows of three choices, by keys or mouse; Esc goes back.
- `difficulty_cell_xy`, `difficulty_draw_cell`, `difficulty_draw_screen`: the difficulty screen's layout, one level's box, and the whole screen.
- `set_difficulty`: the difficulty screen (a popup when its picture is missing); Esc goes back.
- `nation_cell_xy`, `nation_draw_cell`, `nation_draw_screen`: the nation screen's layout, one nation's box, and the whole screen.
- `set_nation`: the nation screen (a popup when its picture is missing), with a fifth choice for a multi-player game; Esc goes back.

### startup.cpp and version.cpp: the program's entry
- `startup_nop`: does nothing.
- `skip_to_char`: moves a command line pointer past a character.
- `parse_switch`: one command line switch: no sound, the debug demo, multi-player, the map file, the data path, the opening, a game after independence won, and others.
- `load_config`: reads the sound card settings from CONFIG.COL.
- `viceroy_main`: the program's main: the environment, CONFIG.COL, the switches, then `game_main`. (start here)
- `set_version_slots`: puts the version and its date into the text slots the main menu shows.

## Careful here

- The saved game's layout is the original's .SAV, byte for byte: the static `write_save` and `read_save_records` in game.cpp must stay mirror images of each other. What the original's records cannot hold goes into OpenCol's own part (`opencol_part_write`, `opencol_part_read`, the .SVX), never into the stream; a map bigger than the original's gets its own version and goes through `classic_check`.
- Saving reseeds the random numbers: `write_save` calls `random_activate`, which seeds from the clock (or the tests' pinned seed), as the original did. Loading and `start_new_game` do the same. Never add or remove one.
- rand_range order: `start_new_game` draws the 16 base sale prices and the starting year's low part; `get_game_options` draws the nation in the debug demo; `begin_game` draws five custom choices with `rand_range(0, 3)` (the customize screen shows four rows of three). Keep every call, in order and count.
- DOS_LOCAL locals in `begin_game`, `KingRoom`, `save_game`, `load_game_file`, `read_save_header`, `build_slot_menu`, `choose_file`, the dialogs and the setup screens: the static helpers (`begin_game_choose`, `king_room_scene`, `write_save`, `load_save`) get them by reference from the original function. Keep them where they are. `save_game` writes its local `p` into the file without ever setting it (zero).
- Two programs, two menus: code under `settings_offered()` runs only in `opencol`; `opencol-headless`, which the recordings replay, runs the original's menus. A change outside those branches reaches the recordings.
- `game_main` (in its static `game_run`) tests `g_woodtile_port` again after creating `g_parch_port` (the original's slip), and `g_opentile_port` borrows `g_slide_port`'s pixels: drawing into one draws into the other.

## Calls and callers

- Calls: port (the .SVX saves, the map layers, `classic_check`, the settings), ui (popups, the menu bar, text dialogs, the main menu's pages), data (the text files, fonts, pictures, file reads and writes), gfx (the screens, palettes, ports), platform (the mouse, the map editor, the seed), lib, sound, map (the map's memory, generation and loading), view, politics (the war's colours, nation names), screens (the Hall of Fame), turn (`game_loop`), europe, natives, units (the starting units).
- Called by: port (the program's entry, OpenCol's saves and loads), turn (`create_main_menu`, `KingRoom`, `palette_refresh`, `demo_stop`), ui (the game menu's save and load), and colony, map, europe, ai (`demo_stop`: the debug demo's stop, and map's save before a fatal error).

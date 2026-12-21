# ui: menus, popups, messages and the player's turn

This folder is how the game talks with the player. It holds the human player's turn on the map
screen: which unit is active, what each key and click does, the Orders menu's commands, and the
tutorial's hints. It also holds the building blocks every other screen uses: the popups (a text,
a list of choices, check boxes, a text field, a speaker's picture), the menu bar, the message line
under it, the keyboard and mouse as the game polls them, and small helpers that build and draw
strings.

Each turn, the turn loop calls `human_turn` for the player's nation. It activates the units one by
one: a unit with standing orders (go to, plow, road, trade route, fortify) carries them on
(`process_active_unit`), otherwise `human_input` waits for a key, a click or a menu command and
hands it on (`map_key`, `map_mouse`, `menu_command`). Most of the game's questions come from the
game's text file through `show_text_dialog` and its variants with a speaker (`popm`, `popi`,
`popk`). These all end in `Popup_exec`, which runs a popup until the player answers.

## Files

- `human_input.cpp`: the player's turn: the active unit, keys and the mouse on the map screen, the menu commands, the orders, the option dialogs, the tutorial hints, a few debug views.
- `popups.cpp`: popups: building one, laying it out, drawing it and running it; popups read from the game's text files, with their fill-in words and numbers; OpenCol's main menu pages.
- `menus.cpp`: the menu bar and its drop-down menus.
- `messages.cpp`: the message line: a short message shown for a time.
- `input.cpp`: the keyboard and the mouse as polled each frame; the slides shown while the New World is built.
- `text.cpp`: appending punctuation, words and numbers to a string, and drawing strings in the small and big fonts.
- `drag.cpp`: the mouse cursor while an icon is dragged.
- `ui.h`: the declarations of the functions the folder defines.

## Main data

- `g_game` (`GameState`, records.h): the player's turn lives in its fields `selected_unit` (the active unit), `view_mode` (0 a unit is active, 1 the cursor moves freely), `human_turn_active` and `end_of_turn_pending`. The option dialogs write `game_flags`, `colony_options` and part of `hint_flags`; the tutorial hints set bits of `hint_flags` and `tutorial_flags`. Written here and in many other places.
- `g_menu` (`far_ptr<void>` to a `Menu`, records.h): the map screen's menu bar. Built in start (main_menu.cpp); its items are shown, hidden and greyed here. Its first field `chosen` is the command the player picked.
- `g_popup_tribe`, `g_popup_dude`, `g_popup_nation`, `g_popup_help` (`int16_t`): the speaker of the next popup (a tribe's chief or the King, an advisor, a nation's leader) and whether it offers help on F1. Set by callers everywhere, cleared by `Popup_exec`.
- `g_name_slots` (`char[5][0x40]`), `g_text_args` (`int32_t[6]`): the words and numbers a popup's text fills in. Set by `set_name_slot`, `popup_say`, `popup_country`, `set_text_arg_l` (and by colony, start and port code directly), read by `expand_text_template`.
- `g_check_mask` (`int16_t`): the answers of a check-box popup, one bit per box. Read and written by `Popup_exec`, set and tested by the option dialogs (and by the colony screen's custom house and start's new game).
- `g_popup_input` (`char[80]`), `g_popup_number` (`int16_t`): what the player typed in the last text field (`popup_ask`, `popup_ask_number`). Read by units, colony and start too.
- `g_mouse_x`, `g_mouse_y`, `g_mouse_buttons`, `g_mouse_pressed`, `g_mouse_clicked`, `g_mouse_held`, `g_dragging`, `g_mouse_right` (`int16_t`): the mouse as `poll_input` saw it last. Written only here, read by the colony, Europe and report screens and many others.
- `g_key`, `g_key_handled` (`int16_t`): the map screen's last key and whether something used it. Only this folder uses them.
- `g_msg_text` (`char[80]`), `g_msg_active`, `g_msg_kind` (`uint8_t`), `g_msg_due` (`int32_t`), `g_msg_x`, `g_msg_y`, `g_msg_w`, `g_msg_h`: the message line's text, its time and its place on the screen. Written by messages.cpp; other screens move it with `set_message_area`.
- `g_map_center_x`, `g_map_center_y` (`int16_t`): the map's centre, scrolled by the number keys here (view, units, colony and the turn loop set it too).
- `g_popup_col0` to `g_popup_col4`, `g_popup_text_color` and the `g_menu_*_col` globals: the colours of popups and menus.
- `g_demo_slide`, `g_demo_time` (`int32_t`), `g_demo_stop`: the slides shown while the New World is built (`build_check`).
- `g_cheat_step` (`int16_t`): how far the player got in the key sequence that turns the cheat menu on (`map_key`).

## Functions

### The player's turn (human_input.cpp)
- `human_turn`: the human player's turn: draws the map, activates the first unit, then runs each active unit's orders or the player's input until the turn ends, the game ends or autoplay takes over. A test scenario that handed the nation to the computer skips it. (start here)
- `process_active_unit`: the active unit carries on its standing orders (plow, road, go to, build a colony, trade route, fortify); with none, `human_input` waits for the player.
- `human_input`: the input loop of the map screen: blinks the cursor, sends a key to the menus, the map keys and the mode keys, the mouse to the menu bar or to the part of the screen pressed, runs a chosen menu command, takes down an expired message, and opens the first menu on a lone Alt press. Returns once something was done. (start here)
- `GameBrains_EndUnitTurn`: the active unit's move is over: reveals the land around it; unless the unit can still move this turn (or when forced), activates the next unit and centres the map on it. With none left, switches to view mode and marks the end of turn pending. Shows the tutorial's hints. Returns 1 when the new unit is fortifying, fortified, plowing or building a road (the map is not recentred).
- `GameBrains_SetViewMode`: switches to view mode (the cursor moves freely), redraws the active unit's square, and greys or hides the unit's menu items.
- `MainWin_CheckMenuItems`: in unit mode, shows, hides and greys the Orders menu's items for the active unit (found or join a colony, plow or clear forest, road, the ship's and the carrier's items).
- `check_for_colonist`: tells whether a unit can work in a colony and whether it is a pioneer.
- `land_ho`: the first landfall: the discovery woodcut, then asks the player to name the new land (the nation's country name), and the tutorial's next hint.
- `check_tut`: the tutorial's hints for the active unit, each shown once (bits of `hint_flags` and `tutorial_flags`); one judges the land around a pioneer for a first colony.

### Keys and the mouse on the map screen (human_input.cpp)
- `map_key`: the map's keys: the cheat menu's key sequence, the keys that ask to quit, the number keys that scroll the map, and the arrow keys that move the active unit (unit mode) or the cursor (view mode).
- `unit_mode_key`: in unit mode, Enter opens the colony under the cursor.
- `view_mode_key`: in view mode, Space goes back to the next unit, or ends the turn when no unit is left; Enter opens the colony under the cursor, else ends the turn when it is pending.
- `mouse_dispatch`: sends the held mouse to the part of the screen where the press began.
- `mouse_area`: which part of the screen the mouse is on: the map, the minimap or the status panel.
- `map_mouse`: the mouse on the map: a long press drags the active unit (dropped next to it, it moves one square; farther, it gets orders to go there), the right button switches to view mode, a click opens the player's colony or the list of the player's units on that square, else centres the map there.
- `mini_mouse`: a click on the minimap centres the map there.
- `status_click`: a click on the status panel ends the turn when it is pending, else switches between the units and view mode.
- `cursor_reset`, `cursor_arrow`: set the mouse cursor to one of the cursor sheet's icons; the arrow.
- `set_zoom`: sets the map's zoom (0 to 3) and recentres.
- `map_frames`: shows the map with its layers taken off one by one (details, then forests), waits for a key, and puts them back one by one on the H key. The world view keeps its own camera and dissolves the same stages into its own picture (`world_view_hidden_begin`, `world_view_hidden_frame`, `world_view_hidden_done`).

### The Orders menu (human_input.cpp)
- `orders_activate`: the player's units on a square: a lone unit that can still move or has orders becomes active at once; otherwise up to ten are listed in a popup to choose from. The chosen unit loses its orders.
- `orders_wait`: the active unit waits; the next unit becomes active.
- `orders_hold`: the active unit does nothing more this turn.
- `orders_sentry`, `orders_fortify`: sentry; fortify, which first asks when the unit stands next to a colony of a nation the player has a peace treaty with, and breaks the treaty if the player goes on.
- `clear_selected_orders`: clears the active unit's orders.
- `orders_build`: found a colony (after the checks: not after the Declaration (with the rule option colonies-after-independence, only until the war is won: `independence_bars_colonies`), the colony limits, not at sea, not next to a colony or a colony being founded, not on mountains, and warnings about no access to the sea and, on the two easiest levels, poor land or no forest), or join the player's colony the unit stands in.
- `orders_clear`, `orders_road`: plow or clear the forest (refused on plowed land); build a road (refused on a road or a colony). On a tribe's land (for clearing, only a forest), a tribe at peace with the player first asks to be paid: paying takes the gold and settles the claim, refusing stops the unit.
- `orders_load`, `orders_unload`: load or unload the active ship or wagon train in the colony it stands in.
- `orders_overboard`: lists the active ship's cargo and dumps the goods chosen.
- `orders_europe`: the active ship sails for Europe (not after independence).
- `orders_port`: asks for a colony (or Europe) and gives the active unit orders to go there.
- `orders_route`: asks for a trade route and its next stop and puts the active unit on it.
- `orders_disband`: disbands the unit under the cursor (the active one in unit mode) after asking; a ship with units aboard is refused. With the cheat menu, removes a colony or a village under the cursor.

### Menu commands and option dialogs (human_input.cpp)
- `menu_command`: runs a menu item by its id: the GAME menu (options, save, load, declare independence, retire, exit), the VIEW menu (zoom, centre, Europe, find a colony), the orders, the reports, the Colonopedia, the trade routes, and the cheat menu (make units, remove a tribe, change the view or the human player, the revolution's steps); also OpenCol's Settings, Exit to Main Menu and Return to Map Editor. (start here)
- `game_menu_options`: the game options' check boxes, read from and written back to `game_flags`.
- `game_colony_options`: the colony report options' check boxes, from and to `colony_options`.
- `game_menu_sound`: the music, event music and sound effects switches, also kept in `hint_flags`.
- `game_menu_music`: the player picks a tune, which plays at once.
- `game_menu_debug`: the debug options' check boxes, from and to `g_debug_flags`.
- `find_city`: asks for a colony's name and centres the map on it when the viewing nation knows it.
- `memory_check`, `site_routine`, `strategy_routine`, `test_routine`: debug views: the free memory; each square's site value on the map; the viewing nation's plans and the land regions; a test popup with the unit and colony counts (it also clears three bits of `game_flags`).

### Popups: building one (popups.cpp)
- `popup_create`: a new, empty popup with its own memory arena, taking the position, flags and colours set for the next popup.
- `Popup_item`, `Popup_check`: add a choice; a check box (the popup becomes a check-box list).
- `Popup_string`: adds a line of text (a leading mark centres it or keeps it on its own line).
- `Popup_edit`: adds a text field with its label, first text and length.
- `Popup_sprite`: adds a picture row: an icon of a sheet, or a unit when the popup lists units, with its label and answer.
- `popup_attach`: attaches a record to the popup; the unit list uses it to frame the chosen unit.
- `Popup_set_width`: sets the popup's text width.
- `Popup_find_item`: the choice with a given answer.
- `Popup_grey`, `Popup_hilite`, `popup_ungrey_all`: grey a choice out (it cannot be chosen); show one in the other colour; ungrey all.
- `Popup_get_value`, `Popup_set_value`: a check box's value.
- `Popup_set_active`: which choice is selected first.
- `popup_next_bare`: the next popup has no frame and margins, and what it covers is not saved and restored.
- `popup_font`: the font and memory size of the popups read from text files.
- `hotkey_of`: the key that picks a choice, from the marked letter of its label (or a function key).

### Popups: showing one (popups.cpp)
- `Popup_exec`: runs a popup: loads the speaker's picture, lays it out, saves what it covers, then answers keys and the mouse (moving the selection, ticking boxes, typing in a field, F1 for help) until a choice, Enter or Esc; restores the screen and returns the answer (-1 on Esc). (start here)
- `popup_layout`: works out the popup's size and place: centred unless a position was given, kept on the screen, beside the speaker's picture.
- `popup_draw`: lays out and draws the whole popup.
- `popup_frame`: draws a popup's frame and background; combat analysis uses it for its own box.
- `popup_fill`: fills a rectangle with the popup's background (its tile, a plain colour, or for a bare popup the picture kept in `g_europe_port`).
- `popup_wrap_lines`: wraps the popup's text into lines and draws them, or only measures their height.
- `popup_draw_line`: draws one line of the popup's text.
- `popup_draw_items`, `popup_draw_edits`, `popup_draw_sprites`: draw the choices (with the selection and check boxes), the text fields, the picture rows.
- `popup_select_sprite`: selects a picture row and redraws them.
- `popup_draw_help`: the line that offers help on F1, when the popup has one.
- `popup_draw_dude`, `popup_load_dude`, `popup_set_dude_name`: draw the speaker's picture (the King's animated); load it, keeping the screen's palette; name the file to load.
- `popup_dude_tribe`, `popup_dude_ms`, `popup_dude_myr`: choose the speaker's picture: a tribe's chief by the tribe's anger with the player, or the King; an advisor; a nation's leader.
- `popup_show`: copies the popup's rectangle to the screen (unless the popup is drawn for later).
- `style_init`, `style_color`: a popup's text style (font, spacing, colours, shadow); pick its normal, other or selected colour.
- `style_text_width`, `style_draw_text`: measure a popup's text without its marks; draw it with its marks for the other colour and the hotkey letter, up to the mark of a right-aligned column.
- `font_height`: a font's line height in popups.
- `popup_load_colors`: reads the popup colours from their sheet (nothing in the port calls it).

### Popups from the game's text files (popups.cpp)
- `show_text_dialog`, `game_text_dialog`: shows a section of the game's text file and returns the player's answer; with a choice selected first. (start here)
- `popm`, `text_dialog_dude`: the same with an advisor speaking.
- `popi`, `text_dialog_tribe`: the same with a tribe's chief speaking.
- `popk`: the same with the King speaking.
- `text_dialog_sel`, `text_dialog_nation`: the same with a nation's leader speaking (despite its name, `text_dialog_sel` takes no choice to select).
- `ask_text_resource`: any text file's section as a popup, run and freed; returns the answer.
- `text_dialog_plain`: builds the popup for a section of a text file: its text, its choices or text fields, and its settings (place, width, small font, field length, check boxes, default). Also OpenCol's main menu pages.
- `begin_menu_page`: which page of OpenCol's main menu the next main-menu popup shows (OpenCol's own).
- `popup_ask`, `popup_ask_number`: a text field popup with a default; the text in `g_popup_input`, the number in `g_popup_number`.
- `expand_text_template`: fills a text's marks with the name slots, the numbers, the player's country and the year.
- `set_name_slot`, `popup_say`, `popup_country`, `set_text_arg_l`: set a word for the next text: a string; a word of the game's string table; a nation's country name; a number.
- `check_mask_reset`, `set_flag_bit`, `test_check_mask`: clear, set and test the check-box answers in `g_check_mask` (numbered from 1).

### The menu bar (menus.cpp)
- `menu_create`: a new, empty menu bar with its arena and the menu colours.
- `menu_add_submenu`, `menu_add_item`: add a menu to the bar (or at its right end); add an item to a menu.
- `menu_find_submenu`, `menu_find_item`: a menu, an item, by id.
- `menu_hide_item`: hides or shows a whole menu of the bar (despite its name); the cheat menu is one.
- `menu_item_disable`, `menu_enable_all`: grey an item out or back; ungrey all.
- `menu_item_hide`, `menu_show_all`: hide an item or show it again; show all.
- `menu_poll`: whether a press is on a menu's title in the bar; when asked, opens that menu.
- `menu_key`: Alt and a menu's letter opens that menu.
- `menu_hotkey`: an item's own key chooses it at once.
- `menu_open`: runs an open menu (the mouse, the arrows between items and menus, the letters, Enter, Esc) and leaves the chosen item's id in the bar's `chosen`.
- `menu_draw_bar`, `menu_draw_drop`: draw the bar (one title selected); draw an open menu.
- `menu_sub_rect`: where an open menu goes, kept on the screen.
- `menu_style_init`, `menu_font_height`, `menu_fill_rect`, `menu_text_width`, `menu_draw_text`: a menu's text style, its font's line height, its background, the width of a label and drawing it with its hotkey letter in the other colour.
- `menu_hotkey_of`: the key of a label's marked letter (or a function key).
- `menu_load_colors`: reads the menu colours from their sheet (nothing in the port calls it).

### The message line (messages.cpp)
- `ActivateAnyMessage`: shows the message built so far, for a time. (start here)
- `AddStringToMessage`, `AddToMessage`, `AddNumberToMessage`, `AddLongToMessage`, `AddBucksToMessage`: append a string, a word of the string table, a number, a long, an amount of gold, each followed by a space.
- `BackspaceMessage`: takes the last character off.
- `ActivateMessage`, `DrawAnyMessage`: start the message's time; draw the message line (the message, or a given text).
- `CancelMessage`: takes the message down (and erases it when asked), after `message_wait`.
- `message_wait`: waits a little for a key or a click while a message is up, then empties the keyboard.
- `message_shown`: takes the message down when its time is up; tells whether it did.
- `message_colors`, `set_message_area`: a message kind's colours; where the message line is (the map, colony and Europe screens each set it).

### The keyboard and the mouse (input.cpp)
- `poll_input`: reads the mouse once a frame and works out pressed, clicked, held and dragging.
- `input_reset`: starts the mouse's state afresh.
- `key_ready`, `key_get`: is a key waiting; read one (a character, or 0x100 and the scan code).
- `key_flush`, `flush_keys`: empty the keyboard (the same).
- `get_key`: waits for a key, the music playing.
- `wait_for_key`: waits for a key or a click (under autoplay, at most 120 ticks).
- `sync_frame`: when asked, waits until the clock has moved past the tick `poll_input` read.
- `shift_key`: whether Shift is held.
- `alt_letter`: the letter of an Alt-letter key; a small letter as a capital.
- `mouse_in_rect`, `mouse_in_box`: whether the mouse is in a rectangle, by size or by corners.
- `wrap_index`: wraps an index past either end of a list.
- `clear_screen`: blanks the screen.
- `cycle_install`: hooks the colour cycling (the water's animation) on the timer.

### While the New World is built (input.cpp)
- `build_check`: called between the steps of building the New World: shows the next slide every 570 ticks, up to ten; a key or a click ends the wait (returns 1 once it is over); Alt+Q or Alt+X turns debug mode on, and in debug mode a key or a click quits the program.
- `demo_slide`: shows slide n: a picture and its caption popup, with the difficulty, the nation, its country and its leader filled in on slides 2 to 4.
- `build_quiet`: turns `build_check` off while the map editor's random map generator runs (OpenCol's own).

### Dragging (drag.cpp)
- `drag_start`, `drag_stop`: the mouse cursor becomes the icon dragged (with its shadow when asked, the hotspot at its centre); the cursor becomes a sheet's icon, its hotspot read from marks in the icon's last row and column.

### Text (text.cpp)
- `space_string`, `spacer`, `comma_string`, `colon_string`, `period_string`, `percent_string`, `open_string`, `close_string`, `lbrace_string`, `rbrace_string`, `plus_string`, `minus_string`, `times_string`: append a space (or n), a comma, a colon, a full stop, a percent sign, brackets, braces (the popups' other-colour marks), a plus, a minus, a times sign to a string.
- `say_string`, `say_string_hilite`: append a word of the string table; in the other colour.
- `say_number`, `say_binary`, `say_long`, `say_bucks`: append a number; in eight binary digits; a long; an amount of gold.
- `say_terrain`: appends a terrain's name (a lake for a negative one; forests with their word after it).
- `text_width_far`, `text_width_big`: a string's width in the small font, the big font.
- `draw_string_plain`, `draw_string`, `draw_string_right`, `draw_centered`: draw a string in the small font: in the default colours; in a colour; ending at x; centred in a width.
- `big_text_plain`, `big_text_color`, `big_text_at`, `big_text`: the same in the big (popup) font, with a shadow colour.

## Careful here

- Rules decided inside popups: `orders_fortify` can break a peace treaty; `orders_clear` and `orders_road` take gold for a tribe's land; `orders_build` can stop on a warning; `orders_disband` deletes units, colonies and villages. On a popup that lists units, `Popup_exec` itself clears the orders of the unit selected when the player presses a key or clicks on it (the popup stays open). Changing these popups' choices or their order changes the game.
- The speaker globals (`g_popup_tribe`, `g_popup_dude`, `g_popup_nation`, `g_popup_help`) are set before a popup and cleared on every way out of `Popup_exec`, and by `text_dialog_plain` when the text is not found. A caller that sets one and then shows no popup leaves it for the next one (`orders_overboard` clears it by hand). `g_check_mask` is shared the same way: `Popup_exec` loads the check boxes from it and writes them back.
- The clock is input: `Popup_exec` and `wait_for_key` end by themselves after 120 ticks under autoplay, `human_turn` waits 30 ticks between units, `message_wait` waits up to 30. The tests' clock advances one tick per read (docs/port.md), so the recordings replay against these waits: do not add, remove or reorder `get_ticks` calls.
- `DOS_LOCAL` locals are everywhere here (`menu_open`, `Popup_exec`, `popup_wrap_lines`, `orders_build`, `find_city`, `MainWin_CheckMenuItems`, ...). The unused `spare` arrays in `orders_load` and `orders_unload` and `bufs` in `popup_draw` only hold their stack slots: keep them.
- OpenCol's additions stay behind `settings_offered()` or OpenCol's own state: `exit_to_main_menu` and the quit keys in `map_key`, the ids 2032 to 2034 in `menu_command`, the main menu pages in `text_dialog_plain`, the save keys and map panning in `human_input`. `opencol-headless` must keep the original's menus and keys, so the recordings replay.
- Positions on the map screen are written `LAYOUT_R`, `LAYOUT_B`, `LAYOUT_CX`, `LAYOUT_CY` for the wide view (`mouse_area`, `mini_mouse`, `menu_sub_rect`, `popup_layout`); a new position must be too.
- Names that mislead: `menu_hide_item` hides a whole menu while `menu_item_hide` hides one item; `g_mouse_in_bar` is set by `poll_input` when the mouse moved or a button changed, not by where the mouse is.

## Calls and callers

- Calls: units (activating the next unit, moving, the orders' work, creating and deleting units), view (drawing and centring the map, the cursor, the status panel, the menu bar), gfx (rectangles, icons, text), port and platform (the BIOS keyboard, the mouse, the memory, OpenCol's settings and restart), map (terrain, squares' features, land regions), colony (finding colonies, joining one, gold, cargo), screens (reports, Colonopedia, woodcuts, the final score), data (text files, the string table, sheets), politics (treaties, nations' names, the revolution), lib (the clock, memory arenas), natives (tribes' claims and bribes, removing villages), europe, start (save and load), sound.
- Called by: colony, europe, screens, units, start, port, politics, combat, view, ai, natives, turn (`human_turn`), map (`build_check`), lib.

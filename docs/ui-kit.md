# The UI kit: the game's elements, and how to build a screen from them

Colonization has no widget library. It has one popup engine, a menu bar, a handful of drawing
helpers, and screens that each draw their own buttons. This document lists every element the
game has, what it looks like, the code that draws it and how input reaches it. It is meant
for building OpenCol's own screens and panels (Settings, the volume panel, rule options) so
that they look and behave like the rest of the game.

**The rule:** a new screen is made of the game's elements, drawn by the game's own functions,
in the game's colours, fonts and tiles. Do not draw a look-alike. Where the game has no
element for something (a slider, a scrolling list), build it from the pieces below and say so
in its plan: "Missing elements" lists what is missing.

**Pictures.** The pictures are the original's screens, in `docs/ui-kit/`: the one part of the
game this repository holds, so that this document can show what it describes. They are made,
not drawn:

    build/venv/bin/python tools/ui_shots.py --game PATH/TO/COLONIZE

writes `docs/ui-kit/NAME.png` (a second or two each). Each is a headless run of the port,
started as a golden recording starts (`tests/golden/NAME.json`), so it shows the original's
screen exactly. `colony-screen`, `buttons-colony`, `popup-text`, `popup-sprites`,
`map-screen`, `status-panel`, the two menus, `popup-checkboxes` and `pedia-list` load
`tests/scenarios/_DECLARE.SAV`. To add a picture, add a row
to the tool's `SHOTS`.

Paths are under `src/game/` unless they start with `src/`.

## Contents

1. [Foundations](#1-foundations): the screen and ports, colours, fonts, tiles and art, icons, text
2. [The popup](#2-the-popup): frame, text, items, columns, checkboxes, text fields, icon lists,
   portraits, help line, paging, GAME.TXT dialogs
3. [The menu bar and the message line](#3-the-menu-bar-and-the-message-line)
4. [Elements of the full-screen pages](#4-elements-of-the-full-screen-pages): buttons, icon
   tabs, selection cells, list grids, labels, icon rows, the status panel, the nameplate
5. [Pointer, drag and blink](#5-pointer-drag-and-blink)
6. [The screens](#6-the-screens), as compositions of the above
7. [Building a new screen](#7-building-a-new-screen): recipes and rules
8. [Missing elements](#8-missing-elements)

## 1. Foundations

### The screen and ports

Everything is drawn into a **port**: `struct DosPort { h, w, bits }` (`src/include/records.h`),
an 8-bit bitmap with no clip rectangle of its own (each primitive clips to the port).

| Port | Size | Holds |
|---|---|---|
| `g_screen_port` | 320 x 200 | the back buffer every screen draws into |
| `g_europe_port` | 320 x 200 | a second page: a screen's background art, the source of its redraws |
| `g_woodtile_port`, `g_parch_port`, `g_opentile_port` | 32 x 24 | the background tiles |
| `g_tmp_port` | | what a popup or a dropdown covers (save-under) |
| `g_cursor_port` | 16 x 16 | the mouse pointer's shape |

Drawing into `g_screen_port` shows nothing until `screen_update(sx, sy, dx, dy, w, h)`
(`gfx/ports.cpp`) copies the rectangle to the display. A page keeps its art in
`g_europe_port` and restores rectangles from it with `port_blit` before redrawing them
(`colony_restore`, `europe_restore`): the game's dirty-rectangle pattern.

**Save-under:** `port_save_under(&g_screen_port, -8, rect)` copies what a popup or a dropdown
will cover into `g_tmp_port`; `port_restore_under` puts it back. Popups and menus do this
themselves.

**The wide view:** on the map screen, `g_screen_port` and `g_europe_port` can be larger than
320 x 200 (canvases, `src/port/canvas.h`, [resolution-plan.md](resolution-plan.md)). Every
full-screen page opens with `PageScope page;`, which puts the original 320 x 200 ports back
while it lives, so a page can keep the original's coordinates. Anything drawn over the map
(popups, panels) places itself with `SCREEN_W`, `SCREEN_H` and `LAYOUT_R(n)` / `LAYOUT_B(n)`
/ `LAYOUT_CX(n)` / `LAYOUT_CY(n)`: the original's `n`, kept at its distance from the right
edge, the bottom edge or the centre (each is `n` at 320 x 200).

### Colours

The game uses one 256-colour palette, VICEROY.PAL (`data/palettes.cpp`; screens restore it
with `set_palette(mem_far(0xa000fc00))`). The UI's colours are not literals scattered through
the code: they come from a table, **`g_colour_table[10]`**, read from NAMES.TXT `@COLORS`
(`start/game.cpp`). Use the table's slots, not the numbers.

| Slot | Index | Role | RGB |
|---|---|---|---|
| `[0]` | 68 | text | `#559634` green |
| `[1]` | 149 | highlight: hotkey letters, chosen text, `{...}` | `#c7a220` gold |
| `[2]` | 8 | greyed (disabled) text | `#555555` |
| `[3]` | 128 | the font's second ink, "enhance" | `#794934` |
| `[4]` | 47 | the font's third ink, the drop shadow | `#0c0c0c` |
| `[5]` | 138 | selection bar; also the map's frame colour | `#3c2018` dark brown |
| `[6]` | 149 | the status panel's orders line | `#c7a220` |
| `[7]` | 134 | popup frame, inner ring | `#593424` |
| `[8]` | 128 | popup bevel, top and right | `#794934` |
| `[9]` | 138 | popup bevel, bottom and left | `#3c2018` |

Fixed indices the code uses directly:

| Index | RGB | Used for |
|---|---|---|
| 0 | `#000000` | outer frames, label boxes, the line under the menu bar |
| 7 | `#aaaaaa` | **a sentinel, not a colour**: a popup or menu fill of 7 means "tile the wood" |
| 10 | `#55ff55` | selected cell on the colony map and in the market |
| 12 | `#ff0000` | deficits, error messages |
| 14 | `#ffff55` | blinking or dragging selection; the Europe buttons' hotkey letter |
| 15 | `#ffffff` | button text, labels, "End of Turn", the keyboard selection frame |
| 48, 57 | `#dbefff`, `#4159a6` | the colony and Europe button bevels |
| 119, 144-146, 97 | | report grid lines, title, subtitle, body, numbers |

Before a game (the main menu, the setup screens) popups use a second set,
`popup_colours_plain` (text 254, highlight 252, bevel 253/55, the OPENTILE tile), whose colours
come from the opening picture's palette. Both sets are installed by `enter_game_screen` and
`enter_plain_screen` (`start/game.cpp`).

The water colours 120-127 cycle (`cycle_start`, `cycle_tick`; the "Water Color Cycling"
option). Report pictures load their own palette into 152-251 only, so the UI's colours
survive on a report.

### Fonts

Fonts are `.FF` files of 2-bit glyphs: paper and three inks. `text_colors(paper, ink1, ink2,
ink3)` (`gfx/text.cpp`) sets the colours; paper -1 is transparent.

| Font | Height | Global | Used for |
|---|---|---|---|
| FONTTINY | 6 | `g_font` | the menu bar and dropdowns, the message line, the status panel, the colony and Europe screens, reports, the Colonopedia, labels |
| FONTINTR | 9 | `g_popup_font` | popups, `big_text*`, OpenCol's Settings |
| FONTKING | 7 | | the King's speeches |
| FONT-NP | 8 | | the woodcuts' nameplate |

The drop shadow is in the glyphs, not a second pass: FONTINTR's ink 2 is an inner tone and
ink 3 the shadow to the right and below. So popup text is drawn with
`text_colors(-1, [0], [3], [4])`, and it has its shadow wherever it is drawn. FONTTINY uses
ink 1 only (`draw_string(s, x, y, colour)` sets all three to one colour).

Text helpers (`ui/text.cpp`): `draw_string`, `draw_string_plain` (colour `[0]`),
`draw_string_right`, `draw_centered(s, x, w, y, colour)`, `text_width_far`; in FONTINTR with
its shadow: `big_text`, `big_text_color`, `big_text_at`, `big_text_plain`. Lines are
`font->height + 1` apart.

### Tiles and art

| Art | What | Where |
|---|---|---|
| WOODTILE.SS | the 32 x 24 wood tile | popups, the menu bar and dropdowns, the message line, the status panel and minimap (`fill_rect_wood`) |
| PARCH.SS | parchment | the colony's buildings (`fill_rect_parch`) |
| OPENTILE.SS | the opening screens' tile | popups before a game |
| WOODPANL.PIK | a full-screen wood panel | the Colonopedia, the score, the Hall of Fame (`wood_panel`) |
| OPENMENU, DIFFICUL, NATIONS, CUSTOMIZ | full-screen pictures | the main menu and the setup screens |
| COLONY, EUROPE, REPORT1-8, CCBKGD, DECOIND, WOODPAN2 | full-screen pictures | the colony, Europe, reports, Congress, independence, Hall of Fame |
| WOODFRAM.SS, NAMEPLAT.SS, WDCUTxx | frame, nameplate, picture | the woodcuts |

Pictures load with `load_picture(name, port, flags)` (pixels only) or
`pic_load_181f_044e(name, port, flags, pal)` (with the palette) from `data/images.cpp`, into
`g_europe_port`. `fill_rect_tiled(dst, src, x, y, w, h, sx, sy)` tiles a port aligned to
`(sx, sy)`: a popup aligns the wood to its own corner, so the grain moves with it.

### Icons

A sheet (`.SS`, `sheet_load`) is a list of icons numbered **from 1**; colour 0xFD is
transparent and a negative number draws the icon mirrored. The UI's sheets: ICONS.SS
(`g_icons`: goods, the cell frame, flags, the colony tabs), PHYS0.SS (`g_map_icons`),
BUILDING.SS, CURSOR.SS (the pointer). Named starts are in `src/include/game/icons.h`
(`ICON_GOODS` 23, `ICON_BOYCOTT` 56, `ICON_BELL` 63, `ICON_CELL_FRAME` 65, `ICON_EMPTY_HOLD`
123, ...).

`draw_icon(icon, sheet, port, x, y)`, `draw_icon_scaled(..., percent)` (centred on x,
bottom-aligned on y), `draw_icon_shadow(..., colour)` (every opaque pixel in one colour).
A unit is drawn by `piece_icon_draw`: its shadow, then the icon 2 pixels to the right.

### Primitives

`gfx/primitives.cpp`. The port is passed by value, in the original's argument order:

| Call | Draws |
|---|---|
| `fill_rect(x, y, w, port, h, colour)` | a filled rectangle |
| `frame_rect(x0, y0, x1, port, y1, colour)` | a 1-pixel outline, **corners inclusive**, not w/h |
| `hline(x0, x1, y, port, colour)`, `vline(x, y0, y1, port, colour)` | lines |
| `fill_rect_wood`, `fill_rect_parch`, `fill_rect_tiled` | tiled fills |
| `port_blit(x, y, w, src, dst, h)`, `port_blit_xy(...)` | copies between ports |
| `replace_colour(x, y, w, port, h, from, to)` | recolours a rectangle |

There is no bevel primitive: the popup's frame (below) and the two button functions draw
their own.

## 2. The popup

`ui/popups.cpp`. Every dialog in the game is one popup engine: a framed wooden box with text,
then either a list of items, or checkboxes, or text fields, or a list of icons, with an
optional portrait. It is modal: `Popup_exec` lays it out, saves what it covers, draws it, runs
its own input loop, puts back what it covered and returns the chosen key.

    DosPopup *p = popup_create(0x800, (DosFont *)(void *)g_popup_font);  /* the arena: 0x800 bytes */
    Popup_set_width(p, 160);                 /* optional: the minimum width (80 by default) */
    Popup_string(p, (char *)"^Title");       /* a line of text; ^ = a line of its own */
    Popup_item(p, (char *)"First", 1);       /* items: the text and the key returned */
    Popup_item(p, (char *)"Second", 2);
    int16_t key = Popup_exec(p);             /* the chosen item's key, -1 for Esc */
    Popup_dtor(p);

`popup_create` reads and then resets the "next popup" globals: `g_popup_flags`, `g_popup_x`
/ `g_popup_y` (the position, -1 = centred), `g_popup_dude` / `g_popup_tribe` /
`g_popup_nation` (a portrait), `g_popup_help` (the help line). Set them just before it.

### The frame

![A checkbox popup: Set Game Options](ui-kit/popup-checkboxes.png)

`popup_frame`. From the outside in:

    0 0 0 0 0 0 0 0 0 0 0      outer line: black (0)
    0 7 7 7 7 7 7 7 7 7 0      inner ring: [7] 134
    0 7 8 8 8 8 8 8 8 7 0      bevel: top and right [8] 128 (light), bottom and left [9] 138 (dark)
    0 7 9 . . . . . 8 7 0
    0 7 9 . wood. . 8 7 0      inside: the wood tile, aligned to the popup's corner
    0 7 9 9 9 9 9 9 9 7 0
    0 7 7 7 7 7 7 7 7 7 0

The inside starts 3 pixels in. There is no title bar and no drop shadow. Flag 0x10 ("bare")
draws no frame at all and fills from `g_europe_port`: a popup that is part of the Europe
screen.

**Layout** (`popup_layout`): the width is the largest of the minimum (80, or
`Popup_set_width`, or `@WIDTH`), the widest item and the widest field. Text wraps to it.
There is no maximum but the screen. The height is the sum of its rows plus the frame. The
popup is centred on `LAYOUT_CX(160), LAYOUT_CY(100)` unless a position is given, and clamped
to the screen.

### Text lines

`Popup_string(p, s)`. Text is FONTINTR in `[0]`, wrapped to the popup's width, `font height
+ 1` apart.
- `^text`: starts on a line of its own, left-aligned. This is how a title is written.
- `^^text`: a line of its own, centred.
- `{text}`: the text in the highlight colour `[1]`.
- `~x`: the next character in the highlight colour, and the item's hotkey.

A popup with text and no items is a message: any key or click closes it. Here, one with an
advisor's portrait, over the colony screen:

![A message popup with an advisor's portrait](ui-kit/popup-text.png)

### Items and the selection bar

![A popup with a portrait and two items, the first chosen](ui-kit/popup-portrait-items.png)

`Popup_item(p, s, key)` adds a row; `Popup_exec` returns its key. Rows are `font height +
row gap (3)` high, indented 4 pixels. The chosen row has a solid bar of `[5]` behind it, the
width of the popup.

| Item state | Set by | Looks |
|---|---|---|
| normal | | text in `[0]` |
| chosen | `Popup_set_active(p, key)` or `p->sel_item` | the `[5]` bar behind it |
| greyed | `Popup_grey(p, key, 1)` | text in `[2]`, skipped by the keys and the mouse |
| highlighted | `Popup_hilite(p, key, 1)` | text in `[1]` |
| separator | an empty string | a 1-pixel line in `[0]` across the row, never chosen |

Keys: Up and Down move (wrapping, skipping greyed rows); Enter, Space or F1 choose; Esc
returns -1; a hotkey (the letter after `~`, or `~F` and a digit for a function key) chooses
at once. Mouse: while the button is held the bar follows the pointer (off the popup, no row
is chosen), and the release chooses. Flag 0x01: a click outside every row also closes.

**Yes / No, OK** are not elements: they are items (`settings_ask` in `src/port/settings.cpp`
is a two-item popup; GAME.TXT's `@RETIRE` has `@DEFAULT=2` and the lines `Yes`, `No`).

### Columns

![Europe's purchase list: items with a right-aligned column, and the help line](ui-kit/popup-columns.png)

A `|` in an item splits it: the part before is left-aligned, the part after is right-aligned
to the popup's edge. This is the only kind of column (the Europe purchase list, the build
list). Pad with spaces after the `|` to keep a gap.

### Checkboxes

The picture under "The frame" is a checkbox popup.

`Popup_check(p, s, key, on)`, or `@CHECKBOX` in a GAME.TXT dialog, makes **every** item of the
popup a checkbox (a popup is all checkboxes or none). The box is a glyph of the popup font:
the item's text is prefixed `~[ ` and the `[` becomes `]` when it is on, drawn in the
highlight colour. Space or the item's hotkey toggles; Enter closes.

The values go in and out through a bit mask, not through `on`: `Popup_exec` sets item n from
bit n-1 of `g_check_mask`, and writes them all back when it closes.

    check_mask_reset();
    set_flag_bit(1, g_sound_music);          /* item 1 */
    set_flag_bit(2, g_sound_event_music);    /* item 2 */
    show_text_dialog(LIT("SOUNDOPTIONS"));
    g_sound_music = test_check_mask(1);

(`game_menu_sound`, `ui/human_input.cpp`.)

### Text fields and numbers

![A popup with a text field: Name: New England](ui-kit/popup-edit.png)

`Popup_edit(p, label, init, len)` adds a label and a field `len` "W"s wide: a 1-pixel frame in
`[0]` around the wood, the text 3 pixels in, a `_` cursor while there is room. A preset text
starts selected (a `[5]` bar behind it): the first key replaces it. Printable keys type,
Backspace deletes, Del clears the selection, Enter accepts (`Popup_exec` returns 0 and the
text is in `g_popup_input`), Esc returns -1.

A popup has items or fields, not both: `popup_layout` drops the fields if there are items.
`popup_ask(txt, key, default, max)` is a GAME.TXT dialog with one field;
`popup_ask_number(txt, key, default)` is a five-character field read with `atoi` into
`g_popup_number`.

### Icon lists

![An icon list: the units on a square](ui-kit/popup-sprites.png)

`Popup_sprite(p, sheet, icon, label, key)` adds a row with an icon on the left and a label to
its right; the rows stack down the popup's left side. With flag 0x02 the icons are units,
drawn 16 x 16 with `piece_draw`. Up and Down move a white (15) frame around the chosen icon
(drawn only once the arrow keys are used and `popup_attach` gave it data); a key or click
chooses.

### Portraits

The pictures of items and of columns above both carry one.

A popup can carry a speaker standing above or beside it: set `g_popup_dude` (an advisor or a
person, MSS pictures), `g_popup_tribe` (a native leader, IND pictures, by mood), or
`g_popup_nation` (a European leader, MYR pictures) before `popup_create`, or use the wrappers
`popm`, `popi`, `popk` (the King), `text_dialog_nation`. The portrait is placed left, centred
or right by its picture's own data, overlapping the frame. A portrait that would make the
popup 200 pixels tall or more is left out (flag 0x40).

### The help line

With `g_popup_help` set, the popup ends with GAME.TXT's "(F1 for Help)" right-aligned in
`[1]`, and F1 or a right click sets `g_dialog_help_used`: the purchase list above ends with
it.

### Long lists: paging, not scrolling

There is no scrolling list. A list longer than the screen is paged: the popup shows a page of
items and a "(More)" item that reopens it on the next page (`choose_file` in
`start/game.cpp`, 10 per page; the Europe lists). The Colonopedia's grid pages the same way
(below).

### Popup flags

`g_popup_flags`, before `popup_create`:

| Bit | Meaning |
|---|---|
| 0x01 | a click outside every row closes the popup too |
| 0x02 | the icons are units (16 x 16, `piece_draw`) |
| 0x04 | checkboxes (`Popup_check` sets 0x05) |
| 0x08 | no save-under: the caller puts back what the popup covered |
| 0x10 | bare: no frame, no margins, drawn over `g_europe_port` (`popup_next_bare()` sets 0x18) |
| 0x20 | draw only: `Popup_exec` draws it and returns, with no input loop (the Colonopedia's pages and the build screens draw text this way) |
| 0x40 | (set by the layout) the portrait is too tall and is left out |
| 0x80 | keyboard mode (set when there is no mouse, or by the arrow keys) |

0x20 with 0x08 is one way for a screen to get the popup's frame, wood and text, then draw over
it and run its own input. Settings' SOUND panel does the same without the flags: it calls
`popup_layout`, saves what the popup covers (`port_save_under`), draws it with `popup_draw` and
draws over it (`panel()` in `src/port/settings.cpp`, [volume-plan.md](volume-plan.md)).

### GAME.TXT dialogs

Most of the game's popups are sections of GAME.TXT (in the player's language), not code:

    @EXAMPLEOPTIONS
    @width=190
    @checkbox
    Set Example Options
    @options
    ~First Option
    ~Second Option

The Sound Options dialog is one, `@SOUNDOPTIONS`. `text_dialog_plain(file, key, sel)` builds a popup from a section without running it (so the
caller can add items); `ask_text_resource`, `show_text_dialog(key)` and
`game_text_dialog(key, sel)` build and run it. The section's text lines become
`Popup_string`s; after a blank line or `@OPTIONS` each line is an item (keys 1, 2, ...), or a
field label in an edit dialog. Directives: `@WIDTH=`, `@X=` / `@Y=` (in 320 x 200), `@DEFAULT=n`
(the item chosen first, or a field's text), `@LENGTH=` (a field's length), `@CHECKBOX`,
`@SMALLFONT` (FONTTINY), `@TEXT`, `@PROMPT`. Substitutions (`expand_text_template`):
`%STRINGn` (`set_name_slot`, `popup_say`, `popup_country`), `%NUMBERn` and `%HEXn`
(`set_text_arg_l`), `%COUNTRY`, `%YEAR`, `%%`.

OpenCol's own texts are not in GAME.TXT: [state-plan.md](state-plan.md) says where they go.

## 3. The menu bar and the message line

### The menu bar and dropdowns

![The GAME menu, with separators](ui-kit/menu-game.png) ![The ORDERS menu, with greyed items](ui-kit/menu-dropdown.png)

`ui/menus.cpp`; the items come from MENU.TXT (`create_main_menu`, `start/main_menu.cpp`). The
bar is the top 7 rows of the map screen, wood with FONTTINY titles in `[0]`, and a black line
under it at y = 7. COLONIZOPEDIA is right-aligned. A dropdown opens at y = 9 under its title:
a 1-pixel black frame, wood inside, rows `font height + 3` apart, the chosen row on a `[5]`
bar.

| Item | Looks | |
|---|---|---|
| normal | `[0]`, its hotkey letter in `[1]` | `~` before the letter |
| disabled | all in `[2]`, skipped | `menu_item_disable` |
| hidden | takes no row | `menu_item_hide` (the CHEAT menu) |
| separator | a 1-pixel line in `[0]` | an empty name |

There are no check marks in menus: on/off settings are checkbox popups.

Keys: Alt and a title's letter opens it (Alt alone opens the first); Up and Down move, Left
and Right go to the next menu, Enter chooses, Esc closes, an item's letter chooses at once.
Every enabled item's hotkey also works with the menu closed (`menu_hotkey`); `~F~n` makes an
F-key the hotkey. The mouse can press-drag-release or click-open-click. The chosen id goes to
`menu_command` (`ui/human_input.cpp`), and `MainWin_CheckMenuItems` greys and hides items for
the active unit before each opening.

### The message line

![The message line: English Caravel Inbound From London](ui-kit/message-line.png)

`ui/messages.cpp`. A line of FONTTINY text centred in the menu bar's place (`set_message_area(0,
0, W, 7)`), wood behind it, in `[0]`, or `[1]` (kinds 1 and 2), or red 12 (kind 3, an error).
Built with `AddStringToMessage` / `AddNumberToMessage` / `AddBucksToMessage`, shown with
`ActivateAnyMessage(kind, duration)`. It is not modal and goes away by itself; moving the
pointer onto it brings back the menu bar. The colony and Europe screens use it as their title.

## 4. Elements of the full-screen pages

The pages (the colony, Europe, reports, the Colonopedia) do not use widgets: each draws its
own elements at fixed positions and hit-tests the mouse against a list of rectangles
(`mouse_in_rect(x, y, w, h)`, `ui/input.cpp`). The area under a press is remembered
(`g_colony_drag_mode`, `g_drag_mode`), so a drag belongs to where it started.

### Text buttons

![The colony's BUY and CHANGE buttons, icon tabs and EXIT](ui-kit/buttons-colony.png) ![Europe's RECRUIT, PURCHASE and TRAIN buttons](ui-kit/buttons-europe.png)

| | Colony (`colony_draw_button`) | Europe (`europe_draw_button`) |
|---|---|---|
| size | text width + 6 by font height + 3 | 37 wide, font height + 3 |
| up | bevel: top and left 57, bottom and right 48; no face; text 15 at +3, +2 | the same bevel; label centred, its first letter 14 (the hotkey), the rest 15 |
| pressed | the bevel's colours swapped, face 15, text 0 | face 15, first letter 7, the rest 0 |
| examples | BUY, CHANGE | RECRUIT, PURCHASE, TRAIN, stacked 2 apart |

A button looks pressed only while a press that started on it is held; it acts on the release.
There is no shared button function: the two are near copies, one per screen. EXIT on both
screens is just the word in white (15) with a hit rectangle around it.

### Icon tabs

The colony's three view tabs (ICONS.SS 68-70, stacked at x = 303 from y = 132,
`draw_mode_buttons`): the chosen one framed in 63 with its icon one pixel down and right,
pressed in. Holding the button over a tab previews it.

### Selection cells

![The difficulty screen: selection cells](ui-kit/setup-cells.png)

The setup screens (difficulty, nation, customize; `start/setup_screens.cpp`) are a picture
with a grid of cells (`difficulty_cell_xy` and the like). The chosen cell has a coloured
`frame_rect` and its caption drawn twice, black one pixel to the right and then in colour, a
drop shadow. The selection follows the held mouse; clicking the title confirms.

### List grids

![The Colonopedia's list grid](ui-kit/pedia-list.png)

The Colonopedia's lists (`screens/colonopedia.cpp`): three columns of 24 rows of 100 x 7
cells over WOODPANL, the chosen cell on a `[5]` fill with its text in `[1]`, the rest in
`[0]`. "MORE" at the top left pages by three columns when there are more than 72 entries;
"EXIT" at the top right. Arrows (or 8 2 4 6) and Tab move, Enter or Space choose, Esc leaves.

### Labels

Black boxes 7 pixels tall with white text (15), clamped inside their panel: the colony's
building, cargo and map labels (`label_building`, `label_cargo`, `label_map`), Europe's cargo
labels. The Colony Report Options turn them off. `icon_count_label` is the same box with a
number, white, or red (12) for a deficit.

### Icon rows

`view/icon_rows.cpp`. `draw_icon_row(pic, n, m, x, y, span_a, span_b, a, flags)` draws n
icons squeezed into a width, the last `a` of them crossed out (icon 56): production, the
hammers (55), crosses (57), liberty bells (63). `in_icon_row` is its hit test;
`draw_multi_icon_row` groups several goods. Rows of units squeeze into smaller sizes the same
way (`draw_icon_scaled`).

### The goods strip and the holds

The market strip along the bottom of the colony and Europe (`draw_market`,
`europe_draw_market`): 16 goods 19 pixels apart, icon 23 + good, the amount under it (the
hundreds in 148, the rest in 61; green 10 when the custom house sells it, red when over the
warehouse) or Europe's bid/ask in 47. A ship's six holds (`compute_colony_cargo_box`): a full
load is icon 23 + good, a part load 39 + good, an empty hold 123. Selection frames are 10, or
14 while blinking or dragging.

### The status panel

![The status panel and minimap](ui-kit/status-panel.png)

The map screen's right side (`view/status_panel.cpp`, `view/minimap.cpp`): wood, a black frame,
the minimap (1 pixel per tile, a white rectangle for the view), then lines of FONTTINY from
y = 51: the season and year; gold and tax; the active unit (its piece, moves, location; its
nation and type; its speciality and orders in `[6]`); the terrain in parentheses; the cargo
("with" and icons); a colony or village block; the units on the square in 18-pixel rows,
"MORE" when they do not fit; "End of Turn", blinking white and black. A click on it ends the
turn or changes the view mode.

### Reports

![The labour adviser's report](ui-kit/report.png)

A REPORTn picture (its palette in 152-251) with a title in 144, a subtitle in 145, the body in
146, numbers in 97 and grid lines in 119 (`screens/reports.cpp`). The "OK" at the bottom right
(`report_ok_button`, a 30 x 14 frame in 119) is drawn, not hit-tested: any key or click
closes a report. The labour report's cells are clickable.

### The woodcut nameplate

![A woodcut: Discovery of the New World](ui-kit/woodcut.png)

A picture in WOODFRAM's frame, with a caption on a three-part plate (NAMEPLAT.SS: the left
end, a repeated middle, the right end) in FONT-NP (`screens/woodcuts.cpp`).

### Bars

There is one: the score's (`screens/score.cpp`), a `[5]` rectangle with the filled part in
`[0]`.

## 5. Pointer, drag and blink

- **The pointer** is software, 16 x 16, from CURSOR.SS (`drag_stop(n, g_cursor_sprite)`,
  `ui/drag.cpp`: icon 1 is the arrow, 2 the map's go-to cursor). Each icon's hot spot is
  marked in its row and column 16.
- **Dragging** a colonist, goods or a unit turns the dragged icon into the pointer
  (`drag_start(icon, shadow, sheet)`, optionally with a black shadow and a 2-pixel offset,
  the hot spot at its centre). Drop targets light up with the blinking frame colours (15, 14);
  the drop happens on the release, in the area the release is in.
- **Blinking**: selections flip every 20 ticks (`colony_cursor_update`, `europe_blink`); on
  the map `cursor_toggle` blinks the active unit, or the tile frame (ICONS.SS 19 + zoom) in
  view mode.
- **Input** (`poll_input`, `ui/input.cpp`): `g_mouse_pressed` (the press), `g_mouse_clicked`
  (the release), `g_mouse_held`, `g_dragging`, `g_mouse_right`; `key_get()` returns ASCII or
  0x100 | scan code; `wait_for_key()` returns on a key or a click.

## 6. The screens

Each screen, as the elements above. The setup screens, reports, the Colonopedia and the woodcuts are pictured in section 4; dialogs are popups over whatever is on the screen.

### Main menu

![The main menu](ui-kit/main-menu.png)

OPENMENU, the BEGINMENU popup in the plain colours (OpenCol adds its items in `begin_menu_skips`).

### Map

![The map screen](ui-kit/map-screen.png)

The menu bar or message line (0, 0, W x 7), the map (0, 8, 240 x 192), the minimap and status panel (from x = 241), the end-of-turn box; popups over it.

### Colony

![The colony screen](ui-kit/colony-screen.png)

The message line as title (a click renames), the buildings on parchment (0, 8), the colony map (200, 8, 120 x 120), the colonists, ships and production panels, icon tabs, BUY and CHANGE, EXIT, the goods strip (0, 179).

### Europe

![The Europe screen](ui-kit/europe-screen.png)

The message line as title, the dock picture, ships outbound, inbound and in port, the units on the dock, RECRUIT / PURCHASE / TRAIN, EXIT, the goods strip.

| Screen | Made of |
|---|---|
| Setup | a picture, selection cells; a text-field popup for the name |
| Reports | a REPORTn picture, text and grids, the drawn OK |
| Colonopedia | WOODPANL, a list grid; an entry is draw-only popups over the panel |
| Woodcut | a framed picture and a nameplate |

## 7. Building a new screen

### Choose the smallest element that does the job

1. **A question or a choice**: a popup with items. Nothing else is needed;
   `menu()` in `src/port/settings.cpp` is the pattern (a `^title`, items keyed 1, 2, ...,
   reopened on the last choice).
2. **On/off settings**: a checkbox popup, through `g_check_mask` (the Game Options, the Sound
   Options). A setting with more than two values is an item whose label shows the value
   ("Pixels: square") and that opens its own choice.
3. **A name or a number**: a text-field popup (`popup_ask`, `popup_ask_number`).
4. **A panel with something the popup cannot draw** (a slider, a picture): the popup laid out
   and drawn for the frame, the wood and the text, the screen's own drawing over its rows
   (`items_x`, `items_y`, the row height), and the screen's own input loop; save and restore
   what it covers yourself. `panel()` in `src/port/settings.cpp` is one, built: rows that are
   sliders (ten cells, the value right-aligned by the item's `|`), checkboxes (`~[ `, the font's
   glyphs) or items, with Left/Right, Home/End and dragging ([volume-plan.md](volume-plan.md)).
   A new slider is a row of it.
5. **A full page**: `PageScope page;` first, art into `g_europe_port`, elements drawn into
   `g_screen_port` and copied with `screen_update`, a list of hit rectangles, a loop on
   `poll_input` / `key_get`, Esc leaves. A page opened from the map puts the map screen back
   with `main_screen_redraw` when it closes, as the colony and Europe do.

### Rules

- **Colours by role**: `g_colour_table[...]` for text, highlight, grey and selection; the
  numbers above only where the game uses a number. Never colour 7 as a colour: it means
  "the tile".
- **Fonts**: FONTINTR (`g_popup_font`) for dialogs, FONTTINY (`g_font`) for panels and
  labels. A new font, tile or picture is new art: it does not exist in the player's copy.
- **Texts**: the game's words from its own files (GAME.TXT, MENU.TXT, NAMES.TXT) where they
  exist, so they are in the player's language; OpenCol's own as
  [state-plan.md](state-plan.md) says.
- **Positions over the map** from `SCREEN_W`, `SCREEN_H` and `LAYOUT_*`, not 320 and 200;
  a page inside `PageScope` keeps the original's.
- **Keys and mouse as the game does**: Up/Down/Enter/Esc and hotkeys on every list, the bar
  following a held button, the action on the release.
- **Do not change the original's popups**: the save-under is allocated in the game's memory
  at the popup's size (`port_save_under`), so a game popup or dropdown of a different size
  changes the game's allocations, and the lockstep sees it. Add OpenCol's items only where the port already does (`begin_menu_skips`) or in
  OpenCol's own popups.
- **`opencol` only**: OpenCol's screens and menus are offered by `opencol`, not by
  `opencol-headless`, so the tests' runs stay the original's.

## 8. Missing elements

What the game does not have, and what to build it from:

| Element | The game has instead | Build it from |
|---|---|---|
| slider | checkboxes, items | a draw-only popup and cells drawn over its rows ([volume-plan.md](volume-plan.md)) |
| scrolling list | paged lists with "(More)" | paging; a scroll bar would be new art |
| radio buttons | items; checkboxes are not exclusive | a popup with items, or a submenu whose label shows the value |
| tabs | the colony's icon tabs, one screen each | items that open a popup each, or icon tabs |
| tooltips on hover | labels drawn for everything at once | the label box (black, white FONTTINY text) |
| a popup with both items and fields | | two popups, one after the other |
| a progress bar | the score's bar | `fill_rect` in `[5]` and `[0]`, as the score does |

Shipped with the game but unused by the code: FONTSMAL, and the colour loaders for
MENUCOLR.SS and TEXTCOLR.SS (`menu_load_colors`, `popup_load_colors`). They are not part of
the kit.

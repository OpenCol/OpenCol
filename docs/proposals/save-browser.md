# Save browser: each saved game's map and facts in Load Game and Save Game (prototype)

**Verdict:** Worth doing as a display setting, on by default. A prototype is built and works.
Load Game and Save Game show the slots on a page of their own. Beside the list, the chosen
slot shows a small map of the game, as the player's nation knew it when they saved, and under it
the leader, nation, difficulty, season, year, turn, colonies and gold. The map is drawn by the
game's own minimap code when the game is saved, and kept as a new `.SVX` chunk that no game reads.
The game saved is the same with the browser on or off. One decision is open (decision 6 of
`modern.md`: slots or named saves). The prototype keeps the original's 10 slots.
**Kind:** quality of life (presentation only)
**Size:** S–M. One port module (`src/port/save_browser.cpp`, about 510 lines), two hooks in
`main_menu.cpp`, 15 lines in `svx.cpp`, a Settings switch and 10 words in the catalogue. Named
saves (decision 6, option C) would add M.

Prototype: branch `save-browser`, on main `b0e9e25`. Not merged, not pushed. Gate: ok. Pictures:
`docs/changes/save-browser/{before,after}.png`, from `_DECLARE.SAV` saved again by OpenCol, at
640 x 400 (opencol with `OPENCOL_SCRIPT`).

## What is asked

Item 5c of `modern.md`: *Today the original's 10 slots are listed as text. Show year, nation,
difficulty and a small map image per save. The minimap is the game's renderer since c4c2e6c, so
the image costs one pure draw at save time, kept as a chunk.* The 1994 `.SAV` files and older
`.SVX` files have no such chunk. They must still list and load, with a placeholder for the picture
and the facts read from the file when that is cheap.

## How it works today

![The original's Load Game: one line a slot, Conquistador Daniel of the English, Spring 1716](../changes/save-browser/before.png)

- `build_slot_menu` (`src/game/start/main_menu.cpp`) builds the original's popup. For each slot
  `COLONYnn.SAV` it reads the header (`read_save_header`: the game record and the four nations'
  names) and writes one line: difficulty, leader, "of the", nation, season and year. An unreadable
  slot is "(EMPTY)". It also fills `g_slot_ok[]`, which the dialogs read after the choice.
- OpenCol's additions to the same popup: `svx_slot` (`src/port/svx.cpp`) turns a slot whose `.SVX`
  cannot be read into "(DAMAGED)", "(NEWER OPENCOL)" or "(NOT A SAVED GAME)". In the player's
  program, a slot that loads a 1994 `.SAV` is marked "(1994)", and Load Game ends with "Import 1994
  save..." and "Quick save and autosaves...".
- `save_game_dialog` (slots 0-7) and `load_game_dialog` (slots 0-9) run the popup (`Popup_exec`)
  and act on the key it returns: the slot + 1, 11 or 12 for the extra items, 0 for none.

The minimap is `BlastMiniRegion` (`src/game/view/minimap.cpp`). For each square it draws one
pixel: black where the viewing nation has not been (the site plane's `0x10 << nation` bit), a
nation's or tribe's colour for a colony, village or seen unit, else the terrain's colour
(`g_terrain_colour`, the centre pixel of each terrain tile). It draws into `g_screen_port` at a
corner taken from `g_mini_x`, `g_mini_y` and the layout. Since c4c2e6c the map editor uses it as a
pure draw (`map_api_minimap`).

## The prototype

![OpenCol's Load Game: the slots on the left, the chosen game's map and facts on the right](../changes/save-browser/after.png)

### The picture, at save time

- **One pure draw.** `svx_save_end` calls `save_browser_thumb` after the game has written its
  stream, while the game it wrote is still in memory. Under `PURE_DRAW`
  (`docs/render-plan.md`), it points `g_screen_port` at a canvas of the port's (`canvas_wrap`), as
  large as the map. It sets the minimap's corner so that square (0, 0) lands on pixel (0, 0), and
  calls `BlastMiniRegion(0, 0, w, h, human, 0)` for the whole map. Then it puts the port and the
  corner back. Nothing else is drawn, and the screen is not touched. The game's state is given
  back by the pure draw's scope, and `OPENCOL_DRAW_CHECK=1` (the lockstep's) checks that it is
  unchanged.
- **The map as the player knew it.** The viewer is the human nation, found as the original's save
  dialog finds it (the first `CONTROL_HUMAN`, else England). So unexplored land is black, and
  only the units that nation saw are drawn. A game with Reveal Map shows everything, as the
  minimap does.
- **The chunk.** `THMB`, version 1, written just before `INFO`. It is neither REQUIRED nor KEEP:
  no reader needs it, and it goes stale once the game moves on (`svx-mpx.md`'s rule for KEEP).
  Layout: w, h (u16 each, at most 128 a side: a bigger map keeps one square of every k), the
  viewer (u8), the number of colours n (u8), n RGB triples (0-255, from the map's palette,
  `viceroy.pal`), then w × h bytes, each an index into those colours. The picture carries its own
  colours because the page that shows it may be on another palette (the main menu's), and so any
  other tool can draw it. For the 58 × 72 map it is about 4.2 KB, against about 60 KB for the
  rest of the file.
- **The game saved is the same.** The stream the game writes is untouched, and so is the `.SAV`
  the chunks project to (`tools/ocf.py to-sav`, which skips an unknown optional chunk). The
  picture is written whatever the switch says: the switch only chooses how the list is shown, so
  a game saved with the browser on and off is the same file. The tests' program writes it too,
  so the gate's lockstep and golden replays run the pure draw under the draw check on every save.

### The page, when the list is shown

- **The original's popup is still built.** `build_slot_menu` runs as before, so the game's memory
  and `g_slot_ok[]` are what the original's are. When the browser is shown, the dialog calls
  `save_browser_choose` in place of `Popup_exec`, and the page returns the key the popup would
  have returned. Everything after the choice (the save, the load, "(DAMAGED)"'s explanation, the
  extra items) is the dialog's own code, unchanged.
- **What a slot says.** `save_browser_choose` reads each slot's file itself, outside the game's
  memory. For an `.SVX`, it uses `svx_to_stream` and the `THMB` chunk. For a slot with no `.SVX`,
  it reads the `.SAV`'s bytes. From the stream it reads the game record (year, season, turn,
  difficulty), the nations' names (the human's leader and nation), the colonies (counting the
  human's) and the nation record (gold). These are fixed offsets in the original's records, and
  `static_assert`s tie them to `records.h`. A file it cannot read gets the original's words:
  "(EMPTY)", or `svx_slot`'s "(DAMAGED)" and so on.
- **The page.** A popup's frame and wood (`popup_frame`), 312 pixels wide, centred on the screen at
  any screen size. It is drawn straight on the screen, and what it covers is kept in the port's
  memory and put back, as the Founding Father cards do (`congress_choice.cpp`). On the left, one
  line a slot ("Spring 1716, English", "(1994)" after a 1994 save), then Load Game's extra items.
  On the right, the chosen slot's picture, scaled to fit a 118 × 100 box with its shape kept and
  each colour the nearest of the palette shown. Under it: the leader, then "English, Conquistador",
  "Spring 1716, turn 340", "10 colonies, 11,099 gold" and "Saved 2026-11-07 21:04". The game's
  records hold no date, so that last line is the file's own time on this computer
  (`dos_file_time`). It moves if the file is copied without its time, and it is written as
  year-month-day so that no language needs month names.
- **No picture.** A 1994 `.SAV` shows a black box saying "1994 save: no picture". An `.SVX` from an
  older OpenCol says "No picture". Both still show their facts. An empty slot shows an empty box.
- **Keys and pointer.** Up, Down, Home and End choose; Enter or Space takes; Esc leaves. The bar
  follows the pointer over the rows, so the picture and facts of the row under it show without a
  click. A pointer at rest leaves the keys' choice alone. A click on a row takes it, as in the
  original's popup. A click outside the page
  leaves, as a click outside the original's popup does.
- **A switch.** Settings > Saves: "Show each save's map and facts", on. `OPENCOL.INI`
  `[Saves] save-browser = on`. Off gives the original's popup of lines. The tests' program always
  shows the original's popup (`settings_offered`), so every recording replays as before.

Checked in the real program: Load Game from the main menu and from the GAME menu, loading a slot
from the page, Save Game into an empty slot from the page, and that slot then listed with its
picture.

## Old saves and old OpenCols

Nothing is broken in either direction:

- **New OpenCol, old files.** A 1994 `.SAV` and an `.SVX` written before the save browser list and
  load as before. They show a placeholder box for the picture and their facts, read from the file.
  Saved again, they get a picture.
- **Old OpenCol, new files.** `THMB` is not REQUIRED, so an OpenCol that does not know it skips it
  (`ocf_unknown`), lists the slot as usual and loads the game. Checked with a build of OpenCol
  without this branch (the rules harness, `load_game_file` of an `.SVX` with `THMB`): it loads,
  and saved again the game is byte for byte the same (`to-sav`), without the picture (it is not
  KEEP, so it is dropped rather than kept stale).
- **The 1994 game** cannot load any `.SVX`, as since 0.6. That has not changed.

## Decisions

### Decision 6 (open): the original's 10 slots, or named saves without a limit?

The prototype keeps the 10 slots (8 to save into). There are three options:

- **A. The 10 slots only (as built).** No more work. The page has room for them as they are. The
  limit stays: 8 games to save into, beside the two autosave slots, Quick Save and the kept
  autosaves.
- **B. Named saves in place of the slots.** Save Game asks for a name, and Load Game lists every
  `.SVX` in `saves/`, newest first, in a list that scrolls (`scroll_list.h`). The costs:
  - **The slot's name lives in the game's memory.** The dialogs copy the file name into
    `g_name_slots` (64 bytes in the data segment, `_fstrcpy(g_name_slots__char, buf)`), and the
    popup that follows says "saved as COLONY05.SAV" from it. `save_game` and `load_game_file` pass
    the name through the game's own 80-byte buffers to `svx_save_begin`. A long name in the game's
    memory differs from anything the original could hold. The safe way is for the game to keep
    saving to a slot name the original could have (a fixed `COLONYnn.SAV`), and for the port to
    rename the file. The message and the log then name the slot and not the player's name, unless
    that popup is replaced too.
  - **New UI the original never had:** a text field for the name (the game's own text entry, as
    the colony-naming box uses, ASCII only in its fonts), "overwrite?" when the name exists, a way
    to delete a save, and file names made safe on Windows and macOS.
  - **Old habits.** Where the 1994 saves sit (the game folder's `COLONYnn.SAV`, listed today
    as slots), and where a player who knows "slot 3" looks for it.
  - Size: M.
- **C. The 10 slots stay, with named saves beside them (proposed).** The page keeps the slots as
  they are. A last item, **"Named saves..."**, opens a second page of the same layout listing the
  named saves (with "New save..." at its top when saving). It is what `docs/limits-plan.md`
  already plans ("any number, named, browsed (the port's own menu, beside the original's ten
  slots, which stay)"), and
  the same way as "Quick save and autosaves...". It costs what B costs, but a player who never
  opens the item gets the classic slots, and the classic popup with the switch off stays one
  click away. Size: M.

Proposed: **C**, as a next step after this prototype. The browser is worth having with the 10 slots
alone, and C adds to it without changing it. **For the maintainer to decide.**

### Other open questions

1. **Pictures for old saves.** A 1994 `.SAV` and an older `.SVX` hold the map's planes, so a
   picture could be drawn for them too. But `BlastMiniRegion` draws from the game's planes, and
   loading another file's planes into the game's memory just to draw them is not a pure draw. The
   other way is a second copy of the minimap's colour rule in the port, reading the file's planes,
   and the project removed such copies in c4c2e6c. Proposed: keep the placeholder. Any save
   written again by OpenCol gets its picture.
2. **The default.** On, as the task set it for a presentation-only change. With it off, the page
   is the original's popup. The community may still want it off, as with the Turn Report.
3. **A larger page on larger screens.** The page is the same 312 pixels at every screen size,
   centred. At 640 x 400 and above, the picture could be drawn larger, or each line could carry a
   small picture of its own. That is left for later.
4. **Facts the original's line had.** The page's line drops the difficulty and leader from the
   list itself (they are under the picture). If players miss scanning the list for them, the line
   can take them back at the cost of width.

## Proof

- Build: `cmake -DOPENCOL_WERROR=ON`, no warnings.
- The chunk: a save written by the rules harness (`tests/rules/game.py`, the debug demo and
  `_DECLARE.SAV` loaded and saved again) has `THMB` before `INFO`. `tools/ocf.py to-sav` still
  rebuilds its `.SAV`, and the pictures decoded from it are the minimap (the whole Americas for
  `_DECLARE.SAV` in 1716; a small coast for England in the demo's 1522).
- **A promise of the format changes, and the tests say so.** Until now an `.SVX` was exactly
  the cut of its stream: three rules tests saved a game and checked that `svx_from_stream` and
  `tools/ocf.py from_sav` give back the same file byte for byte. The picture is drawn and not
  cut, so the promise is now "the file less its `THMB` chunk". `tools/ocf.py` names the chunk
  (`PICTURE`) and can write a file without it (`without`), and the three tests compare that.
  A new test (`test_svx_a_save_has_the_maps_picture`) checks the chunk: just before `INFO`, not
  REQUIRED or KEEP, the map's size, more than one colour, the same game without it, and a file
  without it still loads.
- The lockstep and golden replays write every save through the new code with
  `OPENCOL_DRAW_CHECK=1`, so the picture's pure draw is checked on every save they make. They are
  identical with it.
- The gate (`tools/gate.py`, default checks) on this branch: **ok**, 252 checks, 4 skipped (the
  unit, sorts, unit-auto and icons checks need `build/flat/FLAT.EXE`, which this worktree does not
  have). A first run failed on format (the new code not in clang-format's layout) and on the three
  rules tests above; both were fixed before the second run.

## Size

| Part | Lines |
|---|---|
| `src/port/save_browser.cpp`, `.h` | about 510 + 45 |
| `src/port/svx.cpp`: the chunk before `INFO` | 15 |
| `src/game/start/main_menu.cpp`: two hooks, an `extras` flag | 15 |
| `src/port/settings.cpp`, `ini.cpp`: the switch | 20 |
| `src/port/text/opencol.pot`: 10 words | 47 |

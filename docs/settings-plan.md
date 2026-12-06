# Plan: screen settings in the game's menus

The wide view (`docs/resolution-plan.md`) was first chosen on the command line only
(`--resolution`, `--aspect`). This plan lets the
player choose the screen size inside the game: from the **main menu**, before a game, and from
the **GAME menu** of the map screen, during one. The choice is remembered for the next start.

Like the map editor's item, everything here is `opencol`'s only. The tests' program,
`opencol-headless`, offers none of it, so its menus and the recordings stay the original's.

## What the player sees

**The main menu** (the original's BEGINMENU popup) gets one item, before "Open the MAP EDITOR":

    Start a Game in NEW WORLD
    ...
    View Hall of Fame
    Settings                    <- new
    Open the MAP EDITOR

**The GAME menu** of the map screen gets the same item first, and the original's option
dialogs move into it: Game Options, Colony Report Options and Sound Options leave the GAME
menu (Pick Music stays). The GAME menu reads: Settings, Pick Music; Save Game, Load Game;
DECLARE INDEPENDENCE; Retire, Exit to DOS. Every menu is a popup in the game's own style (wood,
its fonts), built in code from the game's popup functions (`popup_create`, `Popup_string`,
`Popup_item`, `Popup_exec`), since the player's GAME.TXT cannot be changed:

    SETTINGS                    DISPLAY                      SCREEN SIZE
      Display            ->       Screen Size: 800x600  ->     320x200, the original (15 x 12 squares)
      Sound                       UI Scale: 1x                 640x400 (35 x 24 squares)
      Input                       Pixels: square               640x480 (35 x 29 squares)
      Interface                   Screens: over the map        800x600 (45 x 37 squares)
      Saves                       Back                         960x600 (55 x 37 squares)
      Back
                                                               1024x768 (56 x 47 squares)
                                                               1280x800 (56 x 49 squares)
                                                               Fill the window
                                                               Back
                                                             UI SCALE
                                                               1x (window 800x600) ... 6x

- **The pages** (decided 2026-10-20): Display, Sound, Input, Interface and Saves. INPUT holds
  OpenCol's own map scrolling (below); INTERFACE the original's Game Options and Colony Report
  Options dialogs; SAVES the original's Autosave switch (Game Options' fifth, the same bit of
  `game_flags`, labelled from the player's GAME.TXT) and the autosaves kept (below). Later
  settings join the page they belong to.
- **Saves** (`src/port/saves.cpp`, docs/proposals/modern.md 5a/5b). *Quick Save* (Ctrl+S on the
  map) is Save Game without its dialogs, into slot 11 (COLONY11.SAV, an .SVX), which none of the
  original's paths write: 0-7 are the player's, 8 and 9 the autosaves, 10 the save reloaded after
  independence. It says so on the menu bar's message line (`ActivateAnyMessage`). *Quick Load*
  (Ctrl+L) is Load Game on that slot, the map drawn again after it as menu_command's 27 does.
  Neither key is the original's: menu hotkeys are letters and F-keys, and the map's own keys take
  Ctrl+Q and Ctrl+X only. *Keep the last 10 turns' autosaves*: after the original's autosave at
  the start of a turn (`demo_turn_check`: slot 9, or 8 in the spring of a year ending in 0) its file
  is copied to AUTOnnnn.SVX (nnnn the turn), the last N kept; a turn written again (an earlier save
  loaded and played on) drops the later turns first. Load Game's "Quick save and autosaves..."
  lists them, the latest first, by season, year and nation. OPENCOL.INI: `autosave-turns=N`
  (0 none; 10 by default; the switch sets 0 or 10). The tests' program has none of it.
- **Stretch** (Display): the picture as large as the window holds, its shape kept, through the
  sharp filter (`draw_frame`: whole pixels enlarged, then reduced smoothly), instead of the UI
  Scale's size centred in black. Window-only. OPENCOL.INI: `stretch=on|off` (off by default).
- **High-DPI**: the window asks for the display's own pixels (`SDL_WINDOW_HIGH_PIXEL_DENSITY`);
  the UI Scale counts points, each `pixel_density()` pixels, so a Retina screen or a Windows scale
  past 100% shows the pixels sharp instead of the system enlarging a smaller picture.
- In a game the two option dialogs are the original's, called as the GAME menu's items called
  them, on that game's options. From the main menu they are the same dialogs on the options a
  new game starts with: kept in OPENCOL.INI (`game-options=`, `colony-reports=`, the dialogs'
  bits) and set by `start_new_game` over its own (`settings_new_game`). A loaded game keeps the
  options it was saved with; the setup screens may still set Tutorial Hints.
- **Sound** replaced the original's Sound Options: the Music and Sound volumes and Background
  Music, the player's for every game, new or loaded (`docs/volume-plan.md`).

- Choosing a size changes the screen and returns to DISPLAY, which then shows the new size.
- "Pixels" switches between square and tall (4:3, as on a 1994 monitor) at once.
- "Screens" chooses how the 320 x 200 screens (the colony, Europe, the reports, the
  Colonopedia, the woodcuts...) show in a game in the wide view: **over the map** (the
  default), centred, a game pixel for a game pixel (the same size as the map's), in a black
  border, over the map as it was when they opened, dimmed by 30% and still (the
  game does not draw the map while they are open); or **full window**, as before. Window-only
  (`sdl.cpp`): the game and its tests are the same either way. OPENCOL.INI: `pages=over-map`
  or `pages=full`.
- **Input** (`src/port/map_pan.cpp`): three switches, all on at first. *Scroll at the window's
  edge*: the pointer resting within 4 points of the window's edge for 0.3 s scrolls the map a
  square every 0.09 s that way. *Middle button drags the map*: the map follows the pointer a
  square for each square it moves while the middle button is held (the game's mouse has two
  buttons; the middle one is OpenCol's only). Both run at human_input's loop, the map shown and
  no menu open, with no game button down, and both move the map with `set_center`, as a click on
  the minimap does, on a centre the view can still move to (so every step shows a new row or
  column, and none is spent past the map's edge). In view mode `set_center` moves the cursor too,
  as the minimap's click does. *Wheel zooms the map*: a notch away from the player chooses the
  VIEW menu's Zoom In (menu_command 36), towards Zoom Out (37), as the item's hotkey would: the
  menu's chosen command, which human_input's loop runs next and menu_poll clears, never an item
  the menu has switched off; then the wheel rests 0.2 s (a trackpad's flick is one zoom).
  OPENCOL.INI: `edge-scroll=`, `middle-drag=`, `wheel-zoom=` (on / off). *Edge scroll speed*, a
  slider from 1 to 10 (`edge-scroll-speed=`, 5 by default): a square every 90 ms at 5 by squares,
  900 points a second at 5 in the world view, both in proportion.
- The square counts are the map's at zoom 0, so the player sees what each size gives.
- **Two settings, one picture.** Screen Size is how many game pixels there are (how much map);
  UI Scale is how many of the window's points each game pixel takes (1x to 6x; 2x by default).
  The window shows the picture at exactly that scale, centred. A larger Screen Size shows more
  map with everything the same size, a larger UI Scale shows everything larger. "Fill the
  window" (`--fit`) makes the Screen Size the window's size divided by the UI Scale, so a
  larger window shows more map.
- The presets are a list in one place in the code; other sizes stay on the command line.

## What happens when the player chooses

- **From the main menu:** the window takes the new size, the menu shown in it at the same size
  (it is a 320 x 200 page); the map screen of the next game, new or loaded, uses the size. UI
  Scale and "Tall pixels" change the window at once.
- **From the GAME menu:** the change is made at once, when the size's popup has closed: every
  popup has put back what it covered, and the map screen is the current one, as at the map's
  safe point (`wide_resize_point`). There the port:
  1. makes the canvases of the new size, or leaves map mode for the classic screen;
  2. recomputes the view (`ComputeViewParameters`) around the same centre and zoom;
  3. redraws the map screen: the menu bar, the map and the sidebar.
- **The window follows the settings, not the reverse.** A window neither full screen nor
  maximized takes the Screen Size times the UI Scale (within the display) whenever one of them
  changes. Going full screen, or resizing the window, changes neither: the picture keeps its
  size, centred in black, and only a picture larger than the window is scaled down to fit it.
  With "Fill the window", resizing it changes the Screen Size instead, at the next safe point.
  OpenCol starts filling the window (`opencol` only, when OPENCOL.INI has no `screen=` line and
  no flag sets the view; the tests' program keeps 320 x 200). Until the player chooses a UI
  Scale, it is the largest whole scale (1x to 6x) that leaves the display's usable height at
  least 360 game rows (`display_fit_scale`): 2x on a 1440 x 900 laptop or at 1920 x 1080, 3x at
  2560 x 1440. With a fixed Screen Size it is the largest whose window, with its title bar and
  borders, fits the display: 4x at 1920 x 1080 for 320 x 200. It is worked out again at every start, so
  OPENCOL.INI has no `scale=` line until the player picks one.

### A redraw that changes nothing

Step 3 is the hard part. The sidebar's redraw (`status_redraw`) changes game state: it sorts
the stack under the map cursor and makes the colony there the current one
(`resolution-plan.md`, "Where the view recentres"). Today's width-only resize avoids it by moving
the sidebar's pixels; a new height, or a switch to or from the classic screen, cannot.

So the redraw saves what the sidebar changes and puts it back afterwards:
- every unit's stack links (`link`, `link2`) and each square's first unit;
- the current colony (`g_cur_colony_idx`, `g_cur_colony_rec`) and the colony rules' cache
  flag (`g_grid_marks_done`);
- whatever else the test below finds.

The pixels it drew stay. A size change is then pure display: the game continues exactly as if
nothing had happened.

## Remembered: OPENCOL.INI

- A text file in OpenCol's own folder, the program's (`backend_own_dir`), beside the program,
  above the `saves/` and `maps/` folders the game and the editor write into (0.8; 0.7 wrote them
  beside the program) unless `--save` names another: each copy of OpenCol keeps its own
  settings and may play its own copy of the game (decided 2026-10-22; 0.5 and 0.6 used the system's folder for it,
  `~/Library/Application Support/OpenCol`, `%APPDATA%\OpenCol`, `~/.local/share/OpenCol`).
  It is an .ini (`src/port/ini.h`, decided 2026-10-22): `[Game]`, `[Display]`, `[Sound]`,
  `[Input]`, `[Interface]`, `[Saves]` and `[New Game]`, one `key = value` a line and `;`
  comments; a new one is the skeleton, every key commented out under its explanation, and a key
  set takes its commented line. OpenCol 0.6 and before kept OPENCOL.CFG, the same keys as bare
  lines (0.4's beside the saves): the first start converts the one beside the program, or the
  saves' or the game's folder's, and leaves it as it was. The keys:

      screen=800x600          (or screen=original, screen=fit)
      scale=2                 (the UI scale, 1 to 6; none: the largest that fits the display)
      pixels=square           (or pixels=tall)
      pages=over-map          (or pages=full)
      edge-scroll=on          (or off: INPUT)
      edge-scroll-speed=5     (1 to 10: INPUT)
      middle-drag=on          (or off: INPUT)
      wheel-zoom=on           (or off: INPUT)
      stretch=off             (or on: DISPLAY)
      world-view=on           (or off: DISPLAY)
      outside-map=wood        (or black: DISPLAY, the world view past the map's edges)
      autosave-turns=10       (0 to 99, 0 none: SAVES)
      [Rules] NAME = VALUE    (each rule option the next new game takes, 0 the original's; a line
                               each, written by the player, never by Settings:
                               proposals/rule-options.md)
      game=/path/to/COLONIZE  (the game's folder the player chose: src/main/main.cpp)

- `opencol` reads it at start; the dialog writes it when the player changes something. A
  command-line flag (`--resolution`, `--fit`, `--scale`, `--aspect`, `--view classic`) wins for that run
  and is not written.
- An unknown line is kept as it was, so later settings can join the file.
- `opencol-headless` never reads it: the tests start from the command line only.

## The VIEW menu's zoom labels

The VIEW menu names the zoom levels by the original's square counts ("Zoom Level 120 x 96" ...
"15 x 12"), which are wrong on a larger screen. In the wide view the four labels are rewritten
with the real counts (for 800 x 600: 360 x 296 ... 45 x 37) whenever the size changes. The
labels come from the player's MENU.TXT; only `opencol`'s copies in the menu's memory change.

## How it is proven

1. **The classic gate is unchanged.** The tests' program offers no item, so every recording
   replays as now.
2. **A size change changes no rule.** `tests/lockstep/lockstep.py --wide-switch
   800x600,original,1067x600,640x480` replays a recording and switches the size at every
   checkpoint, cycling through the list, through the same function the dialog uses (with its
   redraw). Every checkpoint and every saved game must be identical to the original's, with
   `mask_wide.txt` only. In the AI recordings the map's safe point never comes (no human turn),
   so the switch runs at the checkpoint itself; the scripted human sessions switch at the
   safe point.
3. **The dialog and the file:** a key-script session on `opencol` (`OPENCOL_SCRIPT`) opens
   Settings, Display, Screen Size from both menus, chooses each preset, and checks the canvas's size, the
   screenshots and OPENCOL.INI.

## Status

All five steps are built: the menus above, the five sizes, OPENCOL.INI in the save folder,
the window left as it is.
- **The menus** (`src/port/settings.cpp`): SETTINGS, DISPLAY and SCREEN SIZE, each a list with
  Back (Esc too). SCREEN SIZE opens on the size in use. (The game's popups make every item a
  checkbox or none, so the pixels are an item that switches, not a checkbox.)
- **The switch** (`screen_apply`, `src/port/canvas.cpp`): the original's `main_screen_redraw`,
  in the new size, inside `GameStateGuard`, which puts back the units (their stack links), the
  current colony with what `set_colony` sets beside it, and each square's first unit.
- **Proof 2** (`tests/lockstep --wide-switch`, the gate's `switch` lines): every recording
  with no key script (the 52 AI seeds and the two selftest recordings) is identical to the
  original at every checkpoint and in every saved game while its size changes after every
  checkpoint through 800 x 600, original, 1067 x 600, 640 x 480 and 1001 x 563. Run by hand,
  the War of Independence (decl_d, decl_long) and the long all-AI game are identical too. Without
  the guard, two of the first three differ (stack links), so the test sees what the guard does.
  The test switches only where the map screen is current (a game, no page, the menu bar made).
- **Proof 3** was a scripted `opencol` session: the main menu's dialog writes OPENCOL.INI; in a
  game, original to 800 x 600, back to the original, then to "Fill the window", each drawn whole,
  with OPENCOL.INI following.
- **The zoom labels** read "Zoom 360 x 296" ... "Zoom #45 x 37" at 800 x 600: "Zoom Level ..." only
  where all four fit the dropdown's width, which stays the original's. A wider dropdown saves
  more of the screen under it, a memory request of the original's (`g_mem_request`), and the
  wide lockstep caught that (human_f).

## Steps

1. **The settings:** a small module (`src/port/settings.cpp`): the presets, OPENCOL.INI read
   and written, the command line's override.
2. **The switch:** `wide_resize_point` becomes "apply the screen setting": any size, the classic
   screen and back, with the redraw that changes nothing.
   **Gate:** proof 2 on the whole corpus.
3. **The dialog**, and its item in the main menu.
4. **The item in the GAME menu.**
   **Gate:** proof 3.
5. **The zoom labels.**

## Decisions for the maintainer

- The item's name: decided, "Settings", opening Display, then Screen Size.
- The presets in the list.
- Where OPENCOL.INI lives: decided 2026-10-22, beside the program in OpenCol's own folder, the
  saved games and maps in its `saves/` and `maps/` (0.8), not the system's place for settings.
- Whether choosing a size in the GAME menu also resizes a window that is not full screen.

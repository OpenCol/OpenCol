# Plan: higher resolutions

Today OpenCol shows the original's screen, 320 x 200 pixels, scaled by whole multiples to fit
the window. On a modern monitor the map shows 15 x 12 tiles, as it did in 1994, and the
rest of the window is either large pixels or black bars.

This plan adds a **wide view**. The game draws its map screen at a resolution the player
chooses, 800 x 600 for example, and shows more of the map:
- the map takes all the extra space, 45 x 37 tiles at 800 x 600 instead of 15 x 12;
- the menu bar spans the full width;
- the sidebar runs the full height, and its unit list uses the extra rows.

There are no black bands on the map screen. The wide view changes **no rule of the game**,
and the tests prove that. The original's 320 x 200 layout stays the default and the contract
(`docs/port-plan.md`). The wide view is an option on top of it. Scaling the interface up for
large monitors comes later (step 6).

## What the game draws, and where

What the code shows, which this plan is built on:

- **One screen, in DOS memory.** `g_screen_port` is a 320 x 200 port (a bitmap: height,
  width, far pointer) allocated in `game_main` (`start/game.cpp`). `screen_update` and
  `refresh_map` copy it to the VGA memory at A000h. `src/platform/sdl.cpp` reads A000h,
  converts it through the DAC palette and scales it. `g_europe_port`, also 320 x 200, holds
  the map's clean background (the cursor's blink restores from it) and a whole-screen copy
  while a popup is open (`ui/popups.cpp`, `ui/input.cpp`).
- **Two kinds of screens.**
  - The **map screen** is already parametric. `ComputeViewParameters` (`view/terrain.cpp`)
    derives the view from `g_zoom`: 15 << zoom by 12 << zoom tiles of 16 >> zoom pixels.
    Its pixel size is a pair of globals, `g_view_pw` x `g_view_ph` (240 x 192, set in
    `allocate_map_memory`). The mouse's map area tests them (`mouse_area`). A view wider than
    the map is already handled: zoomed out on a small map, `g_map_scr_x`/`g_map_scr_y`
    centre it.
  - The **pages** are drawn as fixed art at 320 x 200: the colony screen, Europe, the
    reports, the Colonopedia, the Continental Congress, the declaration, the score, the
    woodcuts, the setup screens and the main menu. They have nothing to show in more pixels.
- **Pixels are addressed as segment:offset.** The primitives (`gfx/primitives.cpp`) add
  offsets in 16 bits and carry 8000h into the segment, as the 1994 code did
  (`pixel_normalized`, `port_blit`). A port larger than 64 KB cannot exist in that model,
  and conventional memory has no room for a large one. Pixel addressing is concentrated in
  `gfx/primitives.cpp`, `gfx/icons.cpp`, `view/tiles.cpp`, `gfx/ports.cpp` and
  `gfx/text.cpp`, plus the software mouse cursor in `src/platform/machine.cpp`. The cursor
  assumes a 320-byte stride.
- **The view is game data, and the original's display reaches its rules.** (The first draft
  of this plan said no rule reads the view; the wide lockstep showed otherwise.)
  - `g_view_x0`..`g_view_y1`, `g_view_cols`/`rows` and `g_tile_w`/`h` are DGROUP globals.
    `g_zoom` and `g_map_center_x`/`y` are written into every saved game.
  - `possibly_center` moves the centre when a unit comes within two tiles of the view's edge,
    so a larger view would move it less often. A recentring moves the map cursor
    (`set_center`).
  - `status_redraw`, the sidebar, sorts the stack under the map cursor
    (`sort_stack_by_class`) and makes the colony there the current one (`set_colony`, which
    also clears a cache flag of the colony rules). The order of a stack is game state: it
    decides which unit comes first. So where the view recentres reaches the rules.
  - `on_screen` is the only other test of the view outside drawing, and only `lib/debug.cpp`
    calls it.
  - No code in `view/`, `gfx/` or `ui/` calls `rand()`.
  - The animations read the clock: the unit slide in `pieces.cpp` and the map reveal in
    `show_map.cpp`. Whether a move is animated depends on what the viewing nation can see,
    not on the screen, so the wide view animates the same moves. In the corpus the clock
    made no difference.
- **Maps over 12,000 squares are refused at load** (`map_check`). The map planes always hold
  the whole map, so the planes do not limit the view's size.

## The design

### Three layers, one per kind of change

1. **Presentation.** How the 320 x 200 screen reaches the window. It changes nothing in the
   game.
   - **Today:** whole-multiple scaling.
   - **New:**
     - a 4:3 aspect option: the 1994 screen was 320 x 200 on a 4:3 monitor, so each pixel
       was 1.2 times as tall as wide;
     - a choice of filter: nearest, or sharp bilinear for scales that are not whole
       multiples.
2. **The wide view.** The map screen is drawn on a canvas of W x H pixels:
   - W x H is the resolution the player chose;
   - the map, the menu bar and the sidebar fill it;
   - the presenter scales the canvas to the window;
   - the pages stay 320 x 200 and are shown scaled, centred in the window.
3. **Detailed art** (high-resolution tiles, units, fonts) is out of scope and would need a
   plan of its own. The game reads its screen back in several places: `shade_blit`,
   `replace_colour`, the area saved under each popup, and the cursor. Detailed art would
   need a second, true-colour layer kept in step with the indexed one, draw call by draw
   call. The wide view leaves room for that layer and does not depend on it.

The rest of this plan is layer 2, with layer 1 as its first step.

### The canvas: ports outside DOS memory

- A **canvas** is an 8-bit indexed buffer in the port's own memory, outside `g_mem`.
  - It uses the same DAC palette, so fades and the palette cycling work unchanged.
  - DOS's memory chain does not change, so every block lands where it did and every far
    pointer keeps its segment. The state comparisons and the saved games are unaffected.
- The record stays a `DosPort` of 8 bytes (`h`, `w`, `bits`).
  - A canvas's `bits.seg` is a **tag segment** in the ROM area (F000h and up), which the
    game never allocates. A side table maps it to the native buffer.
  - The primitives test `port_is_canvas(port)` and take a flat path with 32-bit offsets.
    Every other port takes today's path, unchanged.
- **The tag traps.** Converting a tag-segment far pointer to a native pointer (`mem_far`,
  `seg_byte`) aborts with the caller's name. Any code that addresses a canvas by segment
  arithmetic is then found the first time it runs, rather than by reading 1,181 functions.

### Two modes: map and page

- In **map mode**, `g_screen_port` and `g_europe_port` describe canvases of W x H. The game
  reads the screen's size from them (`.w`, `.h`), as `mouse_screen_init` and `port_clip`
  already do.
- In **page mode**, they describe today's 320 x 200 DOS ports, with today's bytes.
- A **page scope** (`PageScope` in C++, one object per entry) wraps each page's entry
  function. On entry it:
  - saves the two map-mode records;
  - puts the DOS records back;
  - calls `mouse_screen_init`;
  - tells the presenter "page".

  On exit it reverses each step. Scopes nest: a page opened from a popup over the map, or
  a report opened from the colony screen. The original already redraws the map after most
  pages. Each entry is checked, and the scope redraws where the original does not.
- The **presenter** (`sdl.cpp`) shows the canvas in map mode, scaled to the window. In page
  mode it shows the 320 x 200 screen itself at the largest whole multiple that fits the
  window, centred, over a backdrop: black, or the dimmed map canvas (to decide). A page is
  never scaled twice (to the canvas, then to the window).
- **Popups and menus over the map** are drawn by shared code (`ui/popups.cpp`,
  `ui/menus.cpp`, `ui/input.cpp`, `ui/messages.cpp`, `ui/human_input.cpp`). That code
  centres on 160 and clips at 320 and 200, in about 30 places.
  - Where the number is a position on the screen, it becomes `g_screen_port.w / 2`,
    `.w` or `.h`. Over a page that is still 160, 320 and 200, so the pages draw exactly as
    before.
  - Where it is a limit of the layout (a popup's text is at most 320 wide), it stays.

### The map screen's layout

Every position on the map screen becomes a member of one layout record (`src/port/layout.h`),
computed from W and H. At 320 x 200 each member equals the original's number, so the classic
build is the same program.

| Part | Classic (W = 320, H = 200) | Wide |
|---|---|---|
| menu bar | 0, 0, 320 x 8 | 0, 0, W x 8; right-aligned menus from W (`menus.cpp:275`) |
| map | 0, 8, 240 x 192 (`g_view_pw`, `g_view_ph`) | 0, 8, (W - 80) x (H - 8) |
| tiles shown | 15 << zoom by 12 << zoom | `g_view_pw / g_tile_w` by `g_view_ph / g_tile_h` |
| panel frame | 240, 49 to 320, 200 | W - 80, 49 to W, H |
| minimap area | 252, 9 to 308, 48 | W - 68, 9 to W - 12, 48 |
| status box | 241, 50, 79 x 150 | W - 79, 50, 79 x (H - 50) |
| stack list's last row ("MORE" below) | 184 (`status_redraw`) | H - 16 |
| "End of turn" line, lowest | 198 - font height | H - 2 - font height |
| end-of-turn box | 315, 197, 5 x 3 | W - 5, H - 3 |

- `ComputeViewParameters` computes the tile counts by division: 240 / (16 >> zoom) =
  15 << zoom and 192 / (16 >> zoom) = 12 << zoom, the same numbers at every zoom.
- In the wide view the division leaves pixels over at the right and bottom edges. They are
  filled with the background, and the view is centred in the map area. The original's
  `g_map_scr_x` is in tiles, so the half-tile offset is a new layout member.
- `mouse_area`'s map test already reads `g_view_pw`/`g_view_ph`. Its minimap and status
  rectangles move with the panel.
- **The sidebar fills the height with no new drawing code.** Its background is the tiled
  wood (`fill_rect_tiled`), which covers any height. The unit list stops at row 184 and
  writes "MORE", and "End of turn" is clamped above the bottom edge. Both limits become
  layout members, so a taller panel lists more of a stack.
- **The minimap keeps its size** (56 x 39) in this plan. A larger one, filling the panel's
  width, is step 6.
- **A tool finds the numbers.** `tools/layout.py`, like `tools/constants.py`, lists every
  number in the map screen's code (`view/`, `ui/`, `combat/combat_analysis.cpp`) that equals
  a screen or panel coordinate. Each is either named (a layout member) or allowed, with the
  reason in `tools/layout_allow.txt`. The gate keeps the count of unclassified numbers at 0.
  About 100 numbers are expected. Many of the 217 occurrences of 320, 200, 240 and their
  neighbours in `src/game` are percentages and page art, not layout.

### Where the view recentres

The wide view recentres exactly where the original did. `possibly_center` decides with the
original's 15 x 12 view (times the zoom) around the same centre (`classic_view`,
`src/port/canvas.h`), not with the larger one. The centre, the map cursor, and through it the
sidebar's sorting of stacks and its current colony, then change at the same moments as in the
original, and the wide view shows the same centre with more around it. The cost: the map
recentres when a unit nears the edge of the original's view, while it is still far from the
edge of the larger one. Recentring by the larger view is a later option (step 6), which
changes when stacks are sorted, and so the game.

### The resolution, and resizing

(Superseded by [settings-plan.md](settings-plan.md): the resolution and a UI scale are two
settings, and the window shows the canvas at exactly that scale. `--lines` became `--fit`, the
canvas being the window's size divided by the UI scale. What follows is the first design.)

- **Two forms of the setting:**
  - `--resolution WxH`: a fixed canvas. On a window of another shape it is letterboxed.
  - `--lines H`: the height is fixed and the width follows the window's shape,
    W = H x window width / window height. In full screen there are then no bands at all.

  Both have a minimum of 320 x 200. `--view classic` (the default) is today's game.
- **Presets** for a menu or a settings file, with the tiles each shows (zoom 0 and zoom 1;
  the map has 56 x 70 playable squares):

  | Resolution | Map at zoom 0 | Map at zoom 1 |
  |---|---|---|
  | 640 x 480 | 35 x 29 | 56 x 59 |
  | 800 x 600 | 45 x 37 | the whole map |
  | 600 lines, 16:9 (1067 x 600) | 56 x 37 | the whole map |
  | 1024 x 768 | 56 x 47 | the whole map |
  | 1280 x 720 | 56 x 44 | the whole map |

  From about 1000 pixels wide the whole width of the map fits at zoom 0. The original then
  centres the map in the view (`g_map_scr_x`), and the map area has bands of background
  either side. That is the map running out, not the screen.
- **Scaling to the window.** The canvas is scaled to fit, keeping its shape. A whole
  multiple uses nearest-neighbour; any other scale uses sharp bilinear (nearest to the next
  whole multiple, then a smooth reduction), so no pixel column is drawn wider than another.
  A height that divides the window's gives whole multiples: on a 1080-line screen 540 or
  360 lines, on a 1440-line screen 720 or 480.
- **A change of size applies at a safe point.** A resized window under `--lines`, or a new
  setting, changes the canvas. The change waits for the map's input loop with no popup open,
  the place where `human_input` waits for a key or the mouse. There the port:
  1. reallocates the two canvases;
  2. recomputes the layout and `ComputeViewParameters`;
  3. redraws (`DrawMap(1)` and the panel).

  Until then the presenter keeps showing the old canvas, scaled. A popup's saved-under area
  is never resized under it.
- **The mouse.**
  - `mouse_at_window` maps the window to the canvas, not to 320 x 200. The driver's range
    becomes 0..2W-1 by 0..H-1, as mode 13h doubles x.
  - The cursor's clip comes from `mouse_screen_init`, which runs at every mode change.
  - The cursor's stride comes from the surface, not from 320.

### Saved games

The wide view writes the same `g_zoom` and map centre as the classic one. Both are valid in
any layout, and `ComputeViewParameters` clamps the view when a game loads. A game saved in
the wide view loads in the original, and the reverse. The gate checks both directions.

### The map editor

It draws its own screen, at the game's size: the wide view's canvas (fit: the window's size at
the UI scale), or 320 x 200 in the classic view. The size is fixed when the editor opens. Its
map view holds as many whole squares as fit beside the info window. The info window and the
minimap stay at the right edge, and the margins show the wood backdrop. At 320 x 200 it is
the 1994 screen, unchanged (`src/mapedit/ORIGIN.md`).

## How it is proven

1. **Classic stays the contract.** Every step below keeps today's gate green: the lockstep,
   every screen pixel by pixel, and every saved game. The renaming of numbers and the use of
   `g_screen_port.w` are invisible there by construction, and the gate shows it.
2. **A canvas draws what a DOS port draws.** A unit test runs the same list of operations
   on a canvas and on a DOS port of the same size, and compares the pixels:
   - fills and blits;
   - icons and text;
   - lines and frames;
   - shading and colour replacement;
   - saving and restoring the area under a popup.

   The operations are random rectangles, including the edges. Then the whole classic gate
   runs with the map screen on 320 x 200 canvases: every screen must still match the
   oracle's. That proves the canvas path before it grows.
3. **The wide view changes no rule.** The recordings replay with the wide view
   (`tests/lockstep/lockstep.py NAME --wide WxH`). The state must be identical at every
   checkpoint, and every saved game byte for byte, with one short mask
   (`tests/oracle/mask_wide.txt`), each entry with its reason, and none of them game state:
   - the view's extent and the two port records;
   - the software cursor's cells (positions on the screen it is drawn on);
   - the message line's width and the sidebar's "End of turn" row;
   - the map drawer's and the text drawer's leftovers (the last square drawn, its coast
     corners, the last text colours).

   The map centre, the map cursor, the current colony and the order of every stack are
   compared, and so are the saved games, with no allowance. Recentring by the larger view
   failed this (26 of 55 AI recordings differed: the sidebar sorted other stacks), which is
   why the wide view recentres as the original did.
4. **The pages are still the original's.** Key-only human sessions replay in the wide view.
   At every checkpoint taken in page mode, the 320 x 200 screen must match the oracle's
   pixel by pixel. At map checkpoints only the state is compared. Mouse sessions on the
   map cannot replay across layouts, since a click lands on another square. They stay
   classic-only.
5. **Saves both ways.** A wide-view save loads in the oracle and continues in lockstep for
   5 turns, and the reverse.

## Status

What is built (the steps below say where it differs from the plan):
- **Canvases, map and page modes, the layout, the window:** `--resolution WxH` and
  `--lines H` in `opencol` and `opencol-headless`. The map, the menu bar and the sidebar fill
  the canvas; the pages show the original's 320 x 200; the window scales the canvas sharply.
- **Proof 1:** the classic gate is unchanged.
- **Proof 2:** the `canvas` gate step: 200,000 random operations of 19 kinds (fills, blits,
  lines, colour replacement, the five icon draws on the game's 179 icons, the four tile
  draws, text in both fonts, tiled fills, saving and restoring under a popup) on a canvas and
  on the original's DOS port agree at every pixel. It found two bugs before they shipped:
  scaled icons drawn at the wrong row, and small tiles drawn under, whose original code drifts
  left.
- **Proof 3:** at 800 x 600 every AI recording (52 seeds), the War of Independence and the
  long all-AI game are identical to the original at every checkpoint and in every saved game.
- **Proof 4:** 13 of the 16 scripted human sessions replay identically in the wide view,
  pages compared pixel by pixel; the three that click on the map are classic-only
  (`tests/oracle/wide_classic_only.txt`).
- **Proof 5:** the wide view's saved games are the original's byte for byte (proof 3), so
  the original loads them.

- **Resizing:** under `--lines` the canvas follows the window's shape, at the map's next safe
  point (`wide_resize_point`, the top of `human_input`'s loop). Only the map and the menu bar
  are redrawn there; the sidebar's pixels move to the new edge, since its own redraw sorts the
  stack under the cursor, which only the game may ask for.

- **The window:** `--aspect 4:3` shows each pixel 6/5 as tall as wide, in either view; any
  scale that is not a whole multiple is drawn sharp.

Not yet: `tools/layout.py` (the layout's numbers were found by hand,
file by file); other sizes in the gate (800 x 600 only).

## Steps

Each step ends with `GATE: ok`.

1. **Presentation:** the 4:3 aspect option and the filters in `sdl.cpp`. The tests compare
   the screen before the presenter, so the gate is today's.
2. **Canvases:** the tag segment, the side table and the trap, then the flat path in the
   primitives, icons, tiles, text, save-under and cursor.
   **Gate:** proof 2's unit test, and the classic gate with the map screen on canvases.
3. **Layout names:** `layout.h`, `tools/layout.py` and the allow list; then the shared
   popup and menu code reads `g_screen_port`.
   **Gate:** classic gate, unclassified layout numbers 0.
4. **Map and page modes:** `PageScope` on every page entry, and the presenter's two modes,
   still at 320 x 200.
   **Gate:** classic gate. The page list is complete when a classic session that visits
   every page never draws a page on a canvas, which the trap catches.
5. **The wide view:** `--resolution` and `--lines`, the map, menu bar and sidebar filling
   the canvas, the presenter's scaling, the safe-point resize, the mouse.
   **Gate:** proofs 3, 4 and 5.
6. **Later**, each change behind its own option:
   - **interface scale:** choose the lines for the player, so the canvas scales by a whole
     multiple (on a 1440-line monitor, 480 lines at 3x or 720 at 2x);
   - a larger minimap, filling the panel's width;
   - popups placed near the map's centre rather than the canvas's.

## Risks

- **Pages drawn without an entry function.** Some screens may be drawn from inside a loop
  that also draws the map, such as the combat animation (`combat_analysis.cpp` blits from
  `g_europe_port`) or messages in the end-of-turn sequence. The trap and step 4's
  every-page session find them. Each one becomes a scope, or a place where the map code
  draws a page-sized region.
- **Numbers that serve both modes.** A shared function used over the map and over a page
  must read `g_screen_port`, never a literal. `tools/layout.py` lists the shared code by
  call graph, not by folder.
- **The display reaches the rules** (the sidebar sorts stacks, sets the current colony).
  Found by proof 3 and handled by recentring as the original did. Any later change to what
  the map screen shows (step 6) must keep the sidebar's calls where they were, or be an
  option that is known to change the game.

## Decisions for the maintainer

- The default view at the first release: classic, or wide.
- The default resolution for the wide view. Proposed: `--lines 600`, which is 800 x 600 on
  a 4:3 screen and 1067 x 600 on a 16:9 one.
- Where the setting lives: the command line only, a settings file, or an item in the game's
  menu like the map editor's.
- What a page shows around it in a wide window: black, or the map dimmed.

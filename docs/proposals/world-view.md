# The world view: the map apart from the original's screen (prototype)

**Verdict:** Worth doing, as the base the smooth map features stand on. Step 1, the world picture
and a free camera, is built and works. On the map screen the map pans by the pixel, zooms by any
amount at the pointer, and fills the window to its edges, half squares included. The game underneath
plays exactly as before: its own view still moves by squares, and the rules see nothing else.
**Kind:** presentation (quality of life). It is an umbrella over the "partial squares", "pixel
scrolling" and "smooth zoom" requests (docs/proposals/smooth-zoom.md, option B).
**Size:** XL in total, in five steps. Step 1 is about 480 lines in a new port module
(`src/port/world_view.{h,cpp}`) and 350 in the window (`src/platform/sdl.cpp`), with two hooks in
the game (one line in `human_input`'s loop, one in `slide_icon`), three settings and five
phrases in the catalogue.

Prototype: branch `world-view`, worktree `../OpenCol-world`, on main `3d74777`. Not merged, not
pushed. Pictures: `world-view/*.png`, taken by `OPENCOL_SCRIPT` runs of `opencol` on a saved game
(Spring 1500, an 80 x 160 map).

## What is asked

Any window size should show more of the map, with no black bands and no fixed number of squares.
The map should fill the window even if the last square is only half shown, and it should scroll by
the pixel, not by the square. More generally, the "world" should be decoupled from the screen, so
it can be scrolled and zoomed freely.

## How it works today

- The map is part of the original's screen. The game draws its view, a whole number of squares
  around `g_map_center_x/y` at one of four zooms (16, 8, 4 or 2 pixels a square), into the same
  8-bit screen as the menu bar and the sidebar. The window scales that screen
  (docs/resolution-plan.md, docs/settings-plan.md).
- The view is game data. The centre and the zoom are in every saved game. Moving the centre can
  move the view cursor, and the sidebar's redraw sorts the stack under the cursor
  (docs/render-plan.md). That is why OpenCol's edge scroll and middle drag (`map_pan.cpp`) move it
  a square at a time, as a minimap click would.
- Since "Fill the window" became the default, the window shows as many whole squares as fit. The
  part of a square left over at the right and bottom is the wood background.

## The design

Three things, kept apart:

| | What it is | Who owns it | Saved |
|---|---|---|---|
| **The game's view** | The original's centre, zoom and squares | The game: the rules read it | Yes, as today |
| **The world picture** | The whole map, drawn by the game's own map code at 16 pixels a square | OpenCol (`world_view.cpp`) | No |
| **The camera** | Any point of the world and any zoom (1/8 to 4) | The window (`sdl.cpp`) | No (later: an SVX chunk) |

The window shows the world picture through the camera in the map's rectangle. The menu bar and the
sidebar stay the game's own pixels.

### The world picture

- **Drawn by the game's code.** `render` points the game's two map ports at two canvases of the
  map's size (`canvas_wrap`, as the editor's views do in `map_api.cpp`). It makes the view as large
  as the map at zoom 0, then runs what `DrawMap` runs: `map_draw_view`, `DrawVillages`,
  `DrawColonies`, `UpdateTerrain`, `GenerateUnits`. So the terrain, the fog as the viewing nation
  sees it, the settlements and the units are the original's pixels.
- **A pure draw.** It runs under `PURE_DRAW` and puts the data segment back as it found it, so it
  changes nothing in the game. `OPENCOL_DRAW_CHECK` can prove this.
- **Kept up to date from the game's data, not its screen.** Every 30 ms, at `human_input`'s loop
  and at each of the window's frames (so also while a popup is open or the other nations move),
  each square's data is compared with what the world was drawn from: the four map planes' bytes,
  and the records of the units, the colony and the settlement on it. A square whose data changed is
  drawn again, with its neighbours (a box of nearby squares at a time). What every square depends
  on (the viewing nation, the selected unit, the view mode) changing draws all of it, as does the
  loop coming back after a second or more away (a safety for anything the keys do not see). The
  game's own screen is never copied into the map: its zoom, its blink and what it drew over the
  map stay out of the world.
- **A unit's slide is a picture moving.** `slide_icon` (a `WorldSlide`) has the world drawn without
  the sliding unit, and the window draws its picture (zoom 0) between the two squares, at the step
  the slide is at, timed between steps: smooth at every zoom, even when the game's own slide is 2
  steps (its zoom 3).
- **Its cost.** On the 80 x 160 test map: all of it in 10 to 20 ms, a region in 0.4 to 0.8 ms.
  `OPENCOL_WORLD_LOG=1` prints each draw and its time.

### The camera, and the game's view following it

- **The player moves the camera, and the game follows by the square.** Each time the loop comes
  by, the game's view is moved so that it holds what the camera shows. Its zoom becomes the finest
  of the four whose view covers the camera's (`set_zoom`). Its centre becomes the camera's square
  (`set_center`), as a minimap click would set it. These are the calls the original makes, and
  they are made only where `map_pan.cpp` already makes them.
- **The game moves its view or its cursor, and the camera glides there if it must.** When the view
  changes for another reason (a unit near the edge, a key, the minimap, a colony's screen) or the
  cursor or the active unit changes, the camera glides in about 0.2 s to that square (the view's
  centre, or the cursor) when it is off the screen or within two squares of its edge, and keeps its
  own zoom. It aims at the square, not at the middle of the game's view: that view stops at the
  map's edges, so one wider than the map is always at the map's middle. When the game's zoom
  changed, the camera takes it. With Follow the Active Unit it centres on the active unit each
  time. (Corrected in `world-view-camera-jumps.md`.)
- **Clicks go where the player sees them.** The pointer over the map goes through the camera to a
  square and a point in it, then to the pixel on the game's own map that shows the same place
  (`world_view_to_game`). The game's mouse sits there, so every click, drag and go-to works as in
  the original. The window draws the pointer where it really is.

### What the window shows, moment by moment

| Moment | The window shows |
|---|---|
| The loop waits for the player | The world through the camera |
| The game changes its data: a unit moves, a square is revealed, the other nations move | The world, drawn again where the data changed within 30 ms |
| A unit slides | The world without it, and its picture moving between the two squares |
| The loop waits: the cursor blinks | The world, with the square bare (the unit's off phase) or view mode's cursor over it, from the world's own pictures |
| A menu or a popup is open | The world, and the menu or popup (the rectangle `port_save_under` saved what was under) where the game drew it, at its size, over the zoomed map |
| A page: the colony, Europe, a report | As today: the page over the dimmed map |

### Input

| Input | With the world view |
|---|---|
| Middle button, held | Drags the map, to the pixel |
| Wheel | Zooms at the pointer, by any amount |
| Two fingers (Mac) | Move the map, as Maps does; with Ctrl or Cmd, zoom |
| Pinch (Mac, SDL 3.4) | Zooms at the pointer |
| The pointer resting at the window's edge | The map glides that way, at INPUT's Edge scroll speed (5 of 10: 900 points a second) |
| Keys, minimap, menus | As in the original; the camera glides to the game's new view |

### Settings

- `[Display] world-view = on | off`, Settings > Display > World View. On by default. Off, it is
  the original's map with OpenCol's square-by-square panning.
- `[Display] outside-map = wood | black`, Settings > Display > Outside the Map. Past the map's
  edges the window shows the original's wood (`g_wood_tile`, the tile `fill_rect_wood` uses), at
  the screen's scale and still while the map moves over it; or black.
- `[Input] edge-scroll-speed = 1..10`, Settings > Input > Edge scroll speed, 5 by default: 900
  points a second at 5 in the world view, and in proportion. Without the world view the same
  setting makes the square-by-square edge scroll faster or slower (a square every 90 ms at 5).

### What the world view does not change

- **The tests' program.** `opencol-headless`, the recordings and the lockstep never call
  `settings_enable`, so `world_view_point` returns at once and nothing is drawn. Only
  `OPENCOL_WORLD_SELFTEST` turns it on there (below), without its camera.
- **The rules.** The world is a pure draw. The game's view is moved only by `set_center` and
  `set_zoom`, which the minimap and the zoom keys already call.
- **The saves.** The camera is not saved. The centre and the zoom saved are the game's, as today.

### Its proofs

`OPENCOL_WORLD_SELFTEST=N` runs the world view in any replay with the wide view, without its
camera, so the game's view is never moved. The gate sets it in every wide replay, with N = 1000,
and reports a `world` line for each. The checks:

- **The picture kept is the picture drawn whole.** Each time the world drew, each time the game's
  data changed (a hash of the whole unit, colony and settlement tables, `g_game` and the four
  map planes, not the per-square keys), and every Nth time the loop comes by, the world is drawn
  whole and compared with the one kept. A change the keys miss, or a region drawn too small,
  fails here.
- **The background is the picture where no unit is**, read through the window's own accessors
  (`world_view_picture`, `world_view_background`). The cursor's blink draws from the background.
- **A slide keeps to the game's own.** At its start and before and after each of `slide_icon`'s
  steps, the sliding picture shows; it is not behind the game's step, never ahead of the game's
  next one however long the step lasts, and never goes back.
- **The screen's tags are right at the loop.** When human_input's loop waits, no menu or popup
  is open, and every pixel of the map on the screen and on the front is tagged as the map's own
  (canvas.h). A drawing of the map's that no `CanvasLayer` names, or a popup's tags not put back,
  fails here.
- **The window's map is the game's map at the game's own view.** At the loop (zoom 0, nothing
  sliding) the map is composed as the window shows it (`world_compose`: the world, the blink, the
  two layers) and compared with the front, pixel for pixel, but for a square at the top and three
  at each side: a colony's name from a square above or beside the game's view reaches into it,
  which the world draws and the game, drawing its view alone, does not.
- **Through another camera, a popup is the game's and the rest the world.** On copies to the front
  while a menu or popup is open, the map is composed through a camera off the game's view: a
  menu's or popup's pixels must be the game's, the map's own pixels the world's.
- **It changes no rule.** The replay must still be identical. The tags are outside the game's
  memory.

Each check was proven by putting a bug back and watching it fail. The blink's 8-row offset failed
on every square. A slide placed at its end before its first step failed on every slide. The
visibility plane left out of the keys failed, and so did a region drawn without its padding.
Leaving the units out of the keys did not fail: in the corpus, every change to a unit also redraws
its square some other way (its slide, or a change of the selected unit that redraws everything).
The units' drawing left without its `CanvasLayer` failed at the loop (300 pixels, a unit's), and so
did a popup's tags not put back. The blink's offset failed the composed map (157 pixels, its
square), and a popup drawn whole, the world not showing through it, failed through the other camera.

### What the window draws, by the tags

Each pixel of the game's screen canvas carries a tag of what drew it last: the map's own drawing
(`TAG_MAP`), a menu or popup (`TAG_UI`, while `port_save_under`'s rectangle is open), or anything
else (`TAG_GAME`). Over the map, the window shows the world for the first, the game's pixel in place
for the second, and the game's pixel through the camera for the third (an effect, where it is in the
world). Nothing is guessed from the pixels, and nothing is listed by hand but the five places that
draw the map. The layers are made again only when the game copies to the front, and only within the
box holding their pixels (none, most of the time): 0.13 ms at a 661 x 377 canvas, about ten times in
120 frames.

![The VIEW menu over the map zoomed 1.5 times and panned by a fraction of a square](world-view/menu-over-zoom.png)

![Zoomed out to 0.3: the whole 80 x 160 map](world-view/zoomed-out.png)

![Zoomed in 2.5 times at the pointer](world-view/zoomed-in.png)

## Known limits

- **One art at every zoom.** The world is the zoom-0 art (16 pixels a square), scaled. Zoomed out
  it is smoothed, not the original's own zoom-1 to zoom-3 pictures (zoom 3's colour map, for
  example).
- **What the game draws over the map for a moment** (a combat's flash, the founding of a colony)
  is shown through the camera, scaled with it, as the game drew it at its own zoom. Something drawn
  over the map without `port_save_under` (a few of the original's messages) is taken for such an
  effect: it moves with the camera instead of staying where it was drawn.
- **The game's view follows the camera**, so the view cursor (in view mode) and the saved centre
  and zoom follow it too, by the square, as with `map_pan.cpp` today.
- **The squares the camera shows outside the game's view** (zoomed out between two of the game's
  zooms) take a click at the edge of the game's view. The game's zoom is chosen to cover the
  camera, so this happens only at the map's edges.
- **The minimap's rectangle** is the game's view, not the camera's.
- **A click on a colony** recentres the map rather than opening the colony in scripted runs. The
  same happens with the world view off, so it is not the world view's; it needs a look on its own.

## The steps

1. **The world picture and the camera** (built): pan, zoom, partial squares, the game following
   by squares, slides, menus and popups in place, the go-to route through the camera.
2. **The world from the game's data** (built): changes found in the game's data, not its screen;
   a slide as a picture moving; the cursor's blink from the world's pictures. Units as a layer of
   their own (the terrain and settlements the world picture, the units sprites over it) remains
   possible, for effects (a fade, a selection), not needed for correctness.
3. **Every map animation in place.** Combat's flash, the reveal, the founding drawn by OpenCol
   through the camera, as the slide is.
4. **Art per zoom, and the twin.** A world picture per zoom level for zooming out, and the
   Windows art at 2x from the twin layer (docs/graphics-plan.md), which the world would show as
   it is, since it never was a 320 x 200 screen.
5. **The camera saved** in an optional SVX chunk, so a game reloads where the player left it.

Each step keeps the tests' program the original's. The proof is the gate (its `wide` and `world`
lines), and `OPENCOL_DRAW_CHECK` on the world's draws.

## Decisions

Taken 2026-10-30:

1. **The default: on.**
2. **Two fingers on a Mac move the map**, as Maps does; with Ctrl or Cmd, or a pinch, they zoom.
3. **The game's zoom follows the camera's**, as in the prototype. The
   game's zoom is not seen while the world is shown; it decides which squares the game's own view
   holds. Following, that view always covers what the camera shows, so a click on any square
   reaches the game, and a slide drawn by the game is in its view. Kept, the camera zoomed out past
   the game's zoom shows squares the game's view does not hold: a click there lands at that view's
   edge, and a unit sliding there is not drawn. What following costs: the zoom saved in the game,
   and the zoom the map has when the world view is switched off, are the camera's last, not the
   one the player set with the keys.
4. **The edge scroll's speed is a setting** (INPUT, 1 to 10).
5. **Outside the map: wood**, black as a setting (DISPLAY).

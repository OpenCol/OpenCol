# World View: the map jumps to the centre, tiny UI when zoomed in, stray go-to orders (player feedback, no issue yet)

**Verdict:** worth doing. The jumps are a bug in OpenCol's own World View, not in the original,
so the fix is for everyone and changes no rule. The stray go-to orders come from the original's
click-and-hold. A switch that makes a left-drag on the map pan instead would help. The UI-size
request is mostly covered by UI Scale already; the setting is hard to find.
**Kind:** bug (World View camera) + quality of life (follow the unit, drag to pan) + presentation
**Size:** M. The camera fix alone is S (one function, presentation only). With a "follow the
active unit" setting and a drag-to-pan switch it becomes M. No save change, no AI change.

## What is asked

A player zooms the World View in with the wheel, past the zoom the game itself has. Their game
shows 75 x 49 squares at its own closest zoom, so the screen is very large for the UI Scale. They
report:

1. **The UI is too small** when the map is zoomed in. They ask for the UI to grow with the map, or
   for "the good ol' resolution", as on the colony screen.
2. **The view jumps to the middle of the map** after End of Turn, and even after moving a unit.
3. **A click on the minimap does not bring it back.**
4. **Units, ships most of all, get absurd go-to orders** when they try to move the view back, and
   use up all their moves at once.
5. **An option to centre on the active unit and keep it there.**

They guessed the cause themselves: after a wheel zoom "the game keeps thinking it's still zoomed
out". That is correct (below).

## How it works today

**The game's view and the camera are two things.** The World View shows the whole map through a
camera that zooms by any amount. Underneath, the game keeps its own view with four zooms
(`src/port/world_view.h:5-8`). When the camera zooms in past zoom 0, the game's view stays at
zoom 0: `game_follows` picks "the zoom whose view holds all the camera shows"
(`src/port/world_view.cpp:361-366`). So the game still shows 75 x 49 squares while the camera
shows perhaps 30 x 20 of them.

**Why it jumps to the middle (2).** The game decides when to recentre the way the original did.
It checks against the original's 15 x 12 view around its centre, not against what is on screen
(`possibly_center`, `src/game/view/main_screen.cpp:128`; `classic_view`,
`src/port/canvas.cpp:775-800`). This has to stay: a recentre moves the cursor, and the sidebar
sorts the stack under the cursor (`src/port/canvas.h:97-99`). So a unit five squares from the
centre recentres the game on that unit, after a move and when the next unit is selected at a new
turn (`src/game/ui/human_input.cpp:420`).

When the game's view changes, the camera glides to the **middle of the game's view**
(`camera_follows`, `src/port/world_view.cpp:342-357`, using `game_camera`, `:115-121`). The
game's view is pinned at the map's edges (`ComputeViewParameters`,
`src/game/view/terrain.cpp:21-37`). A view 75 squares wide is wider than the 58-square map, so its
first column is always 1 and its middle is always the map's middle, left to right. The game
recentres on the unit, its view does not move sideways, and the camera glides to the middle of
the map. Up and down the same happens near the map's top and bottom (49 rows of 72).

**Why the minimap does not help (3).** A minimap click sets the game's centre. The camera glides to
the middle of the game's view, which for the same reason is the middle of the map, left to right.

**Why units get go-to orders (4).** This is the original's mouse. With a unit active, hold the left
button on the map for 20 timer ticks (about 1.1 s at 18.2 per second) and the hold becomes a drag.
On release, the active unit gets a go-to order to the square under the pointer: the active unit,
whatever square the hold started on (`src/game/ui/human_input.cpp:2033-2064`). A player who
click-drags the map to pan it, as most map programs do, sends the unit there. The go-to runs at
once and uses its moves. *Unverified* that this is what the player did; it fits "when I try" to
move the view back. Panning in OpenCol is the middle button, the window's edge, or two fingers on a
Mac (`docs/GUIDE.md`, Input).

**The UI size (1).** UI Scale (Settings > Display) already makes everything bigger: the map, the
sidebar, the text (`src/port/settings.cpp:546-547`). With fill-the-window, a larger scale shows
fewer squares, and the wheel can zoom out again to see more of the map. 75 x 49 squares means a
small scale for this screen. `screen = original` (320 x 200) and World View off give the original's
screen. Nothing grows the sidebar and text *alone* while the map stays as zoomed.

**Following the unit (5).** Not offered. The camera only follows the game's view.

## For players

- **Everyone who zooms in with the wheel** gains from the camera fix. Today the deepest zoom is
  nearly unusable on maps narrower than the game's view, so this hits large windows at a small UI
  Scale hardest: big monitors, 4K.
- **Trackpad and laptop players** have no middle button. They are the ones who click-drag to pan,
  and they get the stray go-to orders.
- **Purists** lose nothing. The camera does not exist with World View off, and the click-and-hold
  go-to stays the default.
- **Feel:** a camera that stays where you put it is calmer. "Follow the active unit" saves a pan
  per unit for players who want it. Others like to see the unit come to them, so it should be a
  switch.

## Balance

None. All of it is presentation and input. The game's view, its centre, its zoom and the cursor
move exactly as today. The camera is never saved (`docs/proposals/world-view.md:132`).

## Breaking changes

- **Classic game, the gate:** none. The gate's World View self-test leaves the camera out
  (`src/port/world_view.cpp:384-388`), and the replays never use it.
- **Saves:** none.
- **OPENCOL.INI:** one or two new switches, off or on by default (Decisions).

## Technical limits

- **The game's own zoom stops at 0** (16-pixel squares, `src/game/view/terrain.cpp:14`). The camera
  goes to 4x (`Z_MAX`, `src/port/world_view.cpp:26`). Making the game's view truly smaller than its
  zoom 0 would change `g_view_cols`, which the rules see through the recentre test. So the camera
  must work out its own targets, not ask the game to zoom in.
- **The sidebar and text are drawn in the game's pixels**, on the same canvas as the map. Scaling
  them apart from the map means a second scale for the UI layer in the window (`sdl.cpp`), with the
  canvas's layout (`layout_r`, `layout_b`, `src/port/canvas.h`) and the mouse mapping. That is a
  separate, larger piece of work (L).

## What needs to be done

1. **The camera glides to the square, not to the view's middle** (the bug). In `camera_follows`,
   when the game's centre moved but its zoom did not, aim at the game's centre square
   (`g_map_center_x/y`) clamped only by the camera's own edges (`clamp_camera`), not at
   `game_camera`'s pinned middle. Better: glide only when that square is outside, or near the edge
   of, what the camera shows, so the view stops moving when the unit is on screen. A minimap click
   then lands where it was clicked. With `game_follows` unchanged, the game's centre ends up where
   the original would put it. S.
   Proof: the gate (no change); a script with `OPENCOL_WORLD_LOG`, zoomed in on `_DECLARE.SAV`, a
   unit moved east past the recentre line: the camera keeps the unit on screen. A minimap click on
   the map's west coast: the camera goes there.
2. **"Follow the active unit"** (Settings > Display, World View only). When the selected unit
   changes or moves, the camera centres on it. Camera only. S.
3. **"Left-drag on the map pans"** (Settings > Input). A hold that starts on a square other than the
   active unit's pans the camera instead of starting the go-to drag. A hold on the unit keeps the
   original's go-to. This changes what a click does, not the rules, so it can be switched at any
   time. With World View off it does nothing, or pans by squares as `map_pan.cpp` does. S to M:
   `human_input.cpp:2033` is the original's code and needs a hook.
4. **UI size:** point to UI Scale in the GUIDE, beside the wheel zoom ("too small? raise UI Scale,
   then zoom out"). Perhaps show the current UI Scale in the Settings > Display list, so it is easy
   to find. A UI scale separate from the map is a later proposal.
5. CHANGELOG lines (the fix under *On the map*, the switches), a GUIDE update for the switches, and
   a before/after GIF of an End of Turn while zoomed in.

## Decisions

**Built (2026-11-08), decided 2026-11-06:** 1 yes, no switch; 2 B, only when the unit leaves the screen;
3 off by default; 4 on by default; 5 no separate scale for now, since UI Scale already exists.

1. **Fix the camera for everyone?** It is OpenCol's own bug, with no rule or AI effect.
   *Suggestion: yes, no switch.*
2. **When should the camera move?** (A) every time the game recentres, to the unit's square;
   (B) only when the unit leaves what the camera shows, or comes near its edge. *Suggestion: B,
   with "Follow the active unit" giving A-plus for those who want it.*
3. **"Follow the active unit": default?** *Suggestion: off; the community decides.*
4. **Left-drag pans: default?** On is friendlier to trackpads; off is the original's mouse.
   *Suggestion: on when World View is on, a hold on the active unit still drags its go-to.
   The community decides.*
5. **A separate UI scale (sidebar and text apart from the map)?** *Suggestion: not now. Make UI
   Scale easier to find first, and see if players still ask.*

## Questions for the proposer

- What is your screen size, and which UI Scale and Screen Size are set? (75 x 49 suggests 2x or less
  on a large screen.) Does a larger UI Scale, with the wheel used to zoom out, give what you want?
- When units got go-to orders: did you hold the left button and drag the map? On a mouse or a
  trackpad?
- After a jump, which unit was active, and where was it: near the map's edge?
- A saved game (`.SVX`) where it happens would let us reproduce it exactly.

## Related issues and prior art

- `docs/proposals/world-view.md`: the World View's design. Its section *The camera, and the game's
  view following it* describes the glide this report changes.
- Civilization IV and FreeCol move the camera only when the active unit is off screen or near its
  edge. Both have a "centre on the selected unit" key. FreeCol has an option to always centre
  (*unverified* its default).
- No GitHub issue yet. Search terms tried: zoom, world view, center.

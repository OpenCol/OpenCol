# Plan: drawing that changes nothing

The original's drawing code changes the game. Redrawing the sidebar sorts the stack under the
cursor; drawing a colony makes it the current one; the colony screen draws its buildings in a
layout picked with the game's `rand()`. OpenCol keeps every one of these, since they are the
original's game: the lockstep proves it. But they make every screen a rules question: the wide
view's replays (`wide`, `switch`) exist because a larger map draws along other paths, and its
redraws run under `GameStateGuard`, which restores some of what a redraw changes. A new renderer
(docs/graphics-plan.md), or the map editor drawing with the game's code (docs/editor-plan.md),
needs drawing that changes nothing.

## The rule

Each state change the original's drawing makes is an **update**, kept where the original made it
and marked by a comment. A **pure draw** (`PURE_DRAW("name")` first: a redraw the game did not ask
for -- the wide view's, a new renderer's, the editor's) runs the same drawing, its updates too,
so that it draws what the original would draw, and then **gives back the game's state** as it
found it (`GiveBack`): the data segment's globals but the display's own, the map's planes, the
port's own memory (the split tables, the wide counts' high bytes, a bigger map's regions:
`port_native_keep`, the list `port_native_state` hashes), the count of `rand()`'s calls; the
square index is built again when the units moved. The current records it borrows (the current
colony's slot, the settlement's) come back too (`BorrowedRecords`). An update that asks the
player -- the TUTORIAL16 popup, the UNITFLAG and COLONYFLAG errors, the foreign report's
FOREIGNNOTAVAIL -- cannot be given back: `if (draw_may_ask())` runs it in the original's drawing
only. The original's calls give nothing back, so the classic game runs exactly as before and
every recording stays identical. src/port/draw_check.h holds the mechanism.

The first version (steps 2-6) ran a pure draw with the updates off. It changed nothing, but it
drew what the last update left: a colony's screen drawn after another colony's yields were
computed showed the other colony's yields and its colonists unsorted (3,518 pixels of 64,000
differed from the original's drawing of it), and the liberty report showed one colony's bells
on every row. A renderer needs the original's picture, so the updates now run and are given
back (step 9).

## What draws change today (inventory, 2026-10-20)

All of these happen in the original's game too, not only in the wide view.

| Kind | Where | What changes |
|---|---|---|
| Stack order | `status_redraw` (status_panel.cpp:183) | `sort_stack_by_class` on the stack under the cursor: unit links, and the planes' unit bit and owner through `relocate_unit` |
| Stack order | `colony_military_report` (reports.cpp:910) | `sort_stack_by_class(top, 1)` on every colony square |
| Colony order | `colony_panels_reset` (colony_screen.cpp:1384) | `sort_colonists_by_profession`: the colony record's colonists, jobs, progress, slots |
| Random draw | `make_building_table` (colony_screen.cpp:222) | `rand_range` picks the buildings' sites |
| Current records | `status_redraw` (:394 `set_colony`, :109 `say_where` writes `g_cur_colony_idx`, :569 `set_tribe` in debug) | the current colony, tribe |
| Current records | reports.cpp (`set_tribe`, `set_village`, `set_europe`, `set_colony` throughout; the liberty report's `colony_indian_table`, `compute_colony_parameters`) | records, a square's owner |
| Record writes in icon drawers | `TeepeeDraw` (pieces.cpp:364), `FortDraw` (pieces.cpp:455) | a village's anger clamped to 0; a foreign colony's `hist_pop` |
| Rules recomputed | colony screen redraws (`compute_colony_parameters`, `compute_colony_dynamic`; the TUTORIAL16 popup in `colony_change_selected`) | field marks, jobs, carriers, yields, a tutorial flag |
| View saved in the game | `cursor_toggle`, `set_center`, `possibly_center` (main_screen.cpp), `slide_icon` (pieces.cpp:526); the colony screen's map centre and zoom | `g_cursor_x/y`, `g_map_center_x/y`, `g_zoom` |
| Europe | `compute_europe_parameters` (europe.cpp:265) | the Europe screen's selection and counts |
| Error paths | `top_unit_in_square`, `find_colony` | the UNITFLAG and COLONYFLAG popups |

The wide view's `GameStateGuard` (canvas.cpp:899) restores the units, the current colony and a
few flags, but not the owner and unit bits `relocate_unit` writes, `TeepeeDraw`'s anger or
`FortDraw`'s `hist_pop`.

## The proof: the draw check

`OPENCOL_DRAW_CHECK` compares the game's state (the data segment less the display's own globals,
the map's planes, the port's own state: `port_native_state`, the count of `rand()`'s calls)
before and after every pure draw, after its state is given back, and stops the run naming the
draw and the first global it changed: a give-back that misses something fails by name. The display's own
globals are listed once (view geometry, square-drawing scratch, the minimap's origin, the
ports, the palette's cycle, the animation clock). The lockstep and golden replays set it, as
they set the classic check: a draw that changes state, now or after a later change, fails the
gate by name.

## Measured (step 1: the corpus with OPENCOL_DRAW_CHECK=report, 2026-10-20)

The 71 recordings' draws change these globals (the display's own, the machine's and the C
library's masked; the inventory's other sites, `TeepeeDraw`'s and `FortDraw`'s writes, the
colony screen's `rand_range`, are not reached by the recordings or not instrumented yet):

| Draw | Game state it changes |
|---|---|
| `status_redraw` (and `main_screen_redraw` through it) | `g_units` (the stack's sort), `g_cur_colony_rec`, `g_cur_colony_idx`, `g_cur_colony_is_players`, `g_grid_marks_done` |
| `colony_panels_reset` | `g_colonies` (the colonists' sort), `g_selected_colonist`, `g_map_center_x/y`, a plane byte, `g_depletion_rolls`, the yields (`g_prod`, `g_consumption`, `g_deficit`, `g_shortfall`, the centre's), the tile counts, `g_carrier_count`, `g_portrait_gap`, `g_best_job_*`, `g_grid_marks_done` |
| `colony_change_selected` | `g_prod` |
| `draw_europe_screen` | `g_land_unit_count`, `g_ships_in_port`, `g_damaged_in_port` |
| `reports_indian`, `reports_labor`, `reports_religious`, `reports_ship` | the current tribe, settlement, colony, nation |

## Steps

Each step is one entry point's split, proven by the gate (the classic game identical) and by
the draw check on that entry point's draws.

1. **The draw check**, in reporting mode: the replays list every draw that changes state, a
   complement to the inventory above (which was read from the source).
2. **The sidebar and the map screen** (done): the stack's sort in `status_redraw` is an update;
   `status_draw` and `main_screen_draw` are pure draws, and the wide view redraws with
   `main_screen_draw`: `GameStateGuard` is gone. Draws are marked `DRAW_SURVEY` for the report.
3. **The map's icons** (done): `TeepeeDraw`'s anger clamp and `FortDraw`'s `hist_pop` are updates.
4. **The cursor and the centre** (nothing to do): their writes are in the input loop's own
   functions, which no pure draw calls; a pure draw gives the centre and zoom back anyway.
5. **The colony screen** (done): its recomputes, the colonists' sort and the tutorial's popup are
   updates; `colony_screen_draw` is its pure draw.
6. **Europe and the reports** (done): `compute_europe_parameters`, the military report's sort and
   the liberty report's claims and yields are updates; `europe_screen_draw` is Europe's pure draw.
   (A report's own pure draw waits for a renderer that needs one.)
7. **The wide view** (done, with step 2); its redraws now run the original's updates and give
   them back (step 9), and the `wide` and `switch` replays stay identical.
8. **The check enforced** (done): the lockstep and golden replays set `OPENCOL_DRAW_CHECK=1`, so
   every pure draw they reach stops the replay if it changes the game; tests/rules/test_draws.py
   calls each pure draw in a game under it.
9. **The original's picture** (done): pure draws run the updates and give the state back
   (`GiveBack`); `draw_may_ask` keeps the popups out. tests/rules/test_draws.py draws a colony
   purely after another colony's yields were computed and compares it with the original's
   drawing of it, pixel for pixel.
10. **The reports** (done): each page of a report ends in `report_page_done`, the original's
   OK button, screen update and wait for a key. `reports_draw(report, nation, page)` draws one
   page (the reports by their picture's number, `REPORT_INDIAN` .. `REPORT_FOREIGN`, screens.h;
   the economic report's trade then its colonies' cargo, the colony report's garrisons then its
   Sons of Liberty) and stops there, or reports no such page; `labor_detail_draw(nation, spec)`
   draws the labor report's page for one specialty. Neither waits for a key, nor reaches the
   screens that follow a report (the continental report's Founding Fathers).

With that, a renderer or the editor can draw the game's screens from its state -- the map, the
sidebar, a colony, Europe, every report -- as the original draws them, and the wide view's replays
prove only what they were meant to: that a larger screen shows the same game.

What a pure draw does not give back: the screen it draws on (the original's 320 x 200 ports and
A000, or the wide view's canvas), and the display's own globals. A renderer that draws a screen
the game is not showing draws over the game's own picture; drawing into a surface of its own is
the graphics plan's twin layer (docs/graphics-plan.md).

The map editor draws its view and minimap so (docs/editor-plan.md, step 6): the game's pure draws
on the editor's map, into canvases over the editor's screens (`src/port/map_api.cpp`).

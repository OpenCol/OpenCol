# Trade routes: say when and why a unit stops following its route (#32)

**Done (next):** the message line, on by default (Settings > Interface > Route Ended), three
reasons (decisions 1-3 as suggested below; the Turn Report is not used, since routes run after
it). `src/port/route_notice.h`, `tests/rules/test_route_notice.py`. Decisions 4 and 5 stay open.

**Verdict:** worth doing, as a quality-of-life notice. It shows only what the player could learn
by moving the unit by hand, and it changes no rule. Two things to settle first: what form the
notice takes, since a blocking popup would change what a recorded game has to answer; and the
dead "wait while blocked" branch found while reading the code, which should be a separate issue.
**Kind:** quality of life (presentation)
**Size:** S, because the route is dropped in a handful of places in two files, and the reason is
known at each one. No save change, no AI change, no random draw.

## What is asked

When a human player's wagon train or ship stops following its trade route, say so: which unit,
where it is, and why (for example no way to the next stop, the way is blocked, or the stop is
gone). The rule stays the same: the route is dropped exactly when it is today. A Settings switch
turns the notice off.

## How it works today

A unit on a route has orders `ORDERS_TRADE_ROUTE` (`src/include/game/units.h:53`). Each turn
`perform_orders_route` (`src/game/units/orders.cpp:411`) either works the stop it is at or sends
the unit one step on with `perform_orders_move_to` (`orders.cpp:321`), which asks `move_to`
(`src/game/units/pathing.cpp:507`) for a direction.

The orders go back to none, with no message, in these places:

| # | Where | When | What the player could be told |
|---|---|---|---|
| 1 | `pathing.cpp:606-607` | the long-range path's next waypoint is the unit's own square: no way to the stop | "no way to the next stop" |
| 2 | `pathing.cpp:653-667`, then `orders.cpp:362-363` | the best step goes back the way the unit came | "it would have to turn back" |
| 3 | `pathing.cpp:671-673`, then `orders.cpp:362-363` | no square next to the unit can be entered: all blocked or, for a human, all farther away (`pathing.cpp:630`) | "the way is blocked" |
| 4 | `pathing.cpp:552-555`, then `orders.cpp:362-363` | the unit's destination is off the map, or the unit is already on it but it is not the stop (a stop whose colony is gone) | "the next stop no longer exists" |
| 5 | `orders.cpp:334-335` | a human unit's step is refused by `execute_move_unit` (`src/game/units/move_rules.cpp:184`), e.g. a foreign ship in the way at sea. Some of these already show the original's own popup ("SHIPCOMBAT"), but none says the route ended | "the move was refused" |
| 6 | `src/game/units/trade_routes.cpp:342`, `:850` | the player deletes the route | nothing: the player did it |

Corrections and additions to the issue:

- **A brave on the path** ends in case 1 or 3, depending on whether the long-range path still
  finds a way. The issue names `perform_orders_move_to`; the orders are cleared there for cases
  2 to 5, and inside `move_to` for case 1.
- **The original meant routes to wait out a blocked turn, but they never do.**
  `orders.cpp:362` keeps the route when `move_to` returns 8 ("no step this turn"), but `move_to`
  turns 8 into -1 before it returns (`pathing.cpp:671-673`). So a single turn with the way
  blocked always drops the route. This is outside #32 (it changes the game), but it explains
  why players see routes drop so often. It could be its own rule option or bug fix.
- **The player is not wholly in the dark.** By reading the code: the unit ends its turn with no
  orders (`end_unit_turn` in cases 1-3), so on the next turn the normal unit cycle stops on it
  and asks for orders. What is missing is the reason, and with several routes, that this unit
  was on one at all. *Not tested in game.*
- **When a stop's colony goes** (`delete_colony`, `src/game/colony/colony.cpp:921-931`), the stop
  is removed with `kill_dest`, which shifts the next-stop numbers only of the units of the nation
  whose turn it is (`trade_routes.cpp:310-323`). If the colony falls in another nation's turn,
  the route owner's units keep stale stop numbers: they head for the wrong stop, or past the end
  of the list. This is the issue's "related point"; it is real by the code and deserves its own
  issue. A route left with no stops would also divide by zero at `orders.cpp:498` (*unverified*
  whether a unit can reach that line with an empty route).
- The computer players do not set `ORDERS_TRADE_ROUTE` (only `src/game/ui/human_input.cpp:1049`
  does), so "human players only" costs nothing.

## For players

- **Gains:** anyone running several routes. Today a stopped wagon train is just one more unit
  asking for orders; the notice says it was on a route and why it stopped, so the player can
  fix the road, clear the brave or restart the route at once.
- **Newcomers** learn that routes are fragile (one blocked turn is enough), which the original
  never explains.
- **Purists** lose nothing: it is a switch.
- **Feel:** one more message per dropped route. Routes drop often (see the dead branch above), so
  a popup each time could be tiring in a long game; a non-blocking line is kinder.

## Balance

None: presentation only. The route is dropped at the same moment, with the same orders and the
same random draws. The information is the player's own unit's.

## Breaking changes

- **Saves:** none.
- **Classic game:** with the switch off, nothing changes. With it on, a *blocking* popup would add
  a keypress that recorded human games never sent, so the gate must run with it off, or the
  notice must not wait for input.
- **OPENCOL.CFG / OPENCOL.INI:** one new `[Interface]` switch.
- **Text:** GAME.TXT cannot change; the messages are built in code and go through
  `src/port/text/opencol.pot` like the other OpenCol strings.
- **Score:** none.

## Technical limits

- The reason must be carried from inside `move_to` to the place that clears the orders. It can
  live in a port-side variable (outside the original's 1 MB, like the Turn Report's state in
  `src/port/turn_report.h`); no original global or record changes.
- Cases 2-4 clear the orders in `perform_orders_move_to` after `move_to` returns -1 for several
  reasons, so `move_to` has to note which return it took (a reason code set beside each
  `move_to_done`).
- `move_to` also serves AI units, missions and go-to orders. The note must only be read when the
  unit was on a trade route and belongs to a human nation.

## What needs to be done

1. Add a port-side `route_stop_reason` set in `move_to` at each exit that can drop a route
   (`pathing.cpp:552`, `:554`, `:606`, `:653-667`, `:671`), and in `perform_orders_move_to`
   for case 5.
2. In `perform_orders_move_to` (and at `pathing.cpp:607`), when the orders were
   `ORDERS_TRADE_ROUTE`, become `ORDERS_NONE`, and the unit is human, hand the unit, its square
   and the reason to the notice.
3. Show the notice. Proposed: a line in the Turn Report when it is on (a "Units" part next to the
   colonies'), and otherwise the sidebar's non-blocking message line. Clicking the line selects
   the unit.
4. Add `[Interface] route-notices = on|off` to Settings > Interface, the GUIDE and the CHANGELOG.
5. **Proof:** a scenario from `tests/scenarios/_DECLARE.SAV` with a brave put on the only road
   (via `tests/rules/game.py`): the notice appears, and the save after the turn is byte for byte
   the same with the switch on and off. `tools/gate.py` green with the switch off.
6. Before and after pictures in `docs/changes/route-stop-notice/`.

## Decisions

1. **Form of the notice.** (a) a popup per unit, (b) a non-blocking message line, (c) a line in
   the Turn Report. *Suggest (c) when the Turn Report is on, else (b)*: no keypress is added, so
   recordings stay valid either way.
2. **Default.** The issue asks for on. As a quality-of-life switch that changes no rule, the
   maintainer may choose; *suggest on*, since it only adds information and does not block.
3. **Reasons shown.** Five reasons (table above) or three, as the issue lists? *Suggest
   three*: "no way to the next stop" (1, 2), "the way is blocked" (3, 5), "the stop is gone"
   (4). "It would have to turn back" means nothing to a player.
4. **The dead "wait while blocked" branch** (`orders.cpp:362` vs `pathing.cpp:671-673`): open a
   separate issue? It changes when routes drop, so it is a rule option (value 0 = drop at once),
   not part of this one. *Suggest yes.*
5. **Stale stop numbers when a colony falls in another nation's turn**
   (`trade_routes.cpp:310-323`): open a separate issue? It can send units to the wrong stop, so it
   is likely a bug fix in the original's own terms, but it changes where a route's units go.
   *Suggest yes, and decide its kind there.*

## Questions for the proposer

- The mod has seven messages for seven places. Which seven? The table above finds five ways a
  route ends on its own, plus the player deleting it. Are the two others the Europe sailing
  steps (`set_course_for_europe`, `set_course_for_new_world`), or something else?
- In the mod, is the message a popup, and did it get tiring when routes dropped often?

## Related issues and prior art

- #17 Better trade routes, #5 the "topup" bug, #4 boycotted goods (fixed), #6 Europe as a stop.
- FreeCol reports a unit whose route cannot be followed in its turn messages (*unverified*).
- OpenCol's Turn Report (`src/port/turn_report.h`, GUIDE "Turn Report") already gathers turn
  messages on one page and is the natural home for this one.

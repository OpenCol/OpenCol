# Rule options without a menu: OPENCOL.INI, the RULE chunk, and how to add one

**Verdict:** Built. Every change to the game's rules is an option whose value 0 is the original's
rule; a new game takes the options OPENCOL.INI names and keeps them to its end; a saved game
carries them in a `RULE` chunk; and with every option at 0 the game is the original's, which the
gate proves. There is no menu: no Game Rules page, nothing in Settings. Rule-changing pull
requests can be sent now (CONTRIBUTING.md, "Changing the game's rules").
**Kind:** feature (the frame every rule option uses)
**Size:** S. `src/port/rules.{h,cpp}`, one record in the save stream, one line in OPENCOL.INI, a
line in the log, two pilot options, and their rules tests.

This is the design document of what is built, and the contract for what comes next. It follows
[rules-plan.md](../rules-plan.md) (the options, the saved game, the tests) and the `.SVX` format
([svx-mpx.md](svx-mpx.md)). It keeps the decisions taken on 2026-10-19 for the earlier Game Rules
page design (rules chosen when a game starts and kept for the whole game, saved with it; no switch
during a game; no Hall of Fame mark), with one change: there is no page. OPENCOL.INI is the only
place a player chooses.

## The contract

- **Value 0 is the original's rule, for every option.** The game starts each option at 0, an
  original's save loads at 0, and the gate replays every recording at 0. "Off" is the original.
- **At the change, the original's lines stay as they were, beside the option's:**

      if (rule(RULE_AI_LOADS_WHAT_IT_PLANS))
          amounts = min(amounts, 100);
      else
          amounts = min(g_cur_colony_rec->stock[bestcolz], 100); /* the original's */

  The original's path is the `else`, so a reader sees both, and the Classic game runs exactly
  the lines it ran before. `rule()` reads the port's memory only: no call, no draw, nothing of
  the 1 MB, so asking it changes nothing.
- **One option is one change.** A fix that needs two unrelated changes is two options.
- **The values live in the port's memory**, never in the original's 1 MB, which stays byte for
  byte the original's and is what the lockstep compares.

## The options

`src/port/rules.cpp` holds the table, one line an option; `rules.h` the `enum Rule` beside it.

| # | OPENCOL.INI name | Values | Original | Kind | What a value other than 0 does |
|---|---|---|---|---|---|
| 1 | `custom-house-obeys-boycotts` | 0, 1 | 0 | choice | A human's Custom House keeps a good Parliament boycotts in store, keeps its tick, and sells it again when the boycott ends (the arrears paid, or Jakob Fugger). After the Declaration it sells everything. The CUSTOM list marks a held good "Muskets (Boycott)", and the colony's stock is not shown in the Custom House's green for it. Issue #19, variant A. |
| 2 | `ai-loads-what-it-plans` | 0, 1 | 0 | simulation | A computer player's ship or wagon train loading goods in its colony takes what it planned (`load_goods`): of the horses only those past 25 short of the warehouse's limit, of the tools and muskets those past 100, of the food 10 less below 110. The original takes up to 100 whatever it planned, a 1994 bug: the line that takes the stock again. |
| 3 | `colonists-may-leave-stockades` | 0, 1 | 0 | choice | Colonists may leave a human's colony with a stockade, fort or fortress as from any other, and the last one is asked ABANDON (`job_change_legal`), as in FreeCol's own rules. The original refuses with KEEPSTOCKADE while the colony has 3 or fewer, so it is never abandoned. A choice: it gives the human one the original refuses, but every state it leads to is one the original plays (its computer players' walled colonies go below 3 all the time, issue #18's count), so a build without it loads the game and plays on by the original's rule. The siege still holds. Issue #18, variant A. |
| 8 | `passengers-stay-aboard` | 0, 1 | 0 | simulation | Each land unit at sea has a ship of its own, the side table CARRIER (`src/game/units/passengers.cpp`, by the ship's id): `stack_ship` takes the ship's own passengers first, then those of no ship, never another ship's on the square. A unit boarding at sea (`move_unit_go`) takes the first of its nation's ships there with room; one boarding in port, the first ship to leave. Europe's arrivals, sailing, a ship turned around at sea, the disband question and a fight all ask `stack_ship`. Every nation, the computer players too. The table is REQUIRED and saved only with the option on; a game loaded without it has each unit's ship worked out by the original's rule (`passengers_work_out`). Issue #8, the proposal's fix C. |
| 10 | `hammers-and-bells-carry-over` | 0, 1 | 0 | simulation | On by default. A colony's hammers past its build's cost, and a nation's bells past its Founding Father's (`freedom_level`, taken before he joins), are kept for the next (`new_turn_colony`, `add_liberty`), at most what the turn made: hammers stored while the colony waited for tools, or for a build it has, are not banked. Every nation. The original sets them to 0. The bells of the intervention (during the war) and a warehouse's overflow are as in the original. Issue #30's "keep overflowing hammers". |
| 12 | `pioneers-plant-forest` | 0, 1 | 0 | simulation | A human's pioneer on open land (tundra to swamp) that is not plowed and is not a colony's or village's square may plant forest: Orders > Plant Forest, or N (`orders_plant`, `src/game/units/planting.cpp`). It works under `ORDERS_PLOW`, marked in the side table PLANTING (REQUIRED, saved only with the option on), so `perform_orders_clear` hands it to `perform_orders_plant`: after the turns clearing that forest takes (its `work_turns` + 2, halved for a Hardy Pioneer) the terrain byte gets 8, the forest of its land; 20 tools are used as for any pioneer's work; the road stays; no lumber and no tribe's anger. Plowed land is refused with the original's NOPLOW. The computer players never plant. Off by default until the community decides. Issue #58. |
| 13 | `raised-limits` | 0, 1 | 0 | simulation | The units' and colonies' limits raised past the DOS memory's (`limits_follow_rules`, `src/port/game_limits.cpp`, at a new game, a load and the tests' `port_set_rule`): 2,000 units (1,992 for the computer players and the natives), 1,000 a European nation, 100 colonies, 50 a nation (1,000 and 500 in 0.15). The original's 300 (292), 200, 48 and 38. Settlements and trade routes as before. Every nation: the computer players found colonies and raise units up to them (`build_another_colony`, `create_unit`). The tables hold more (docs/limits-plan.md), and a game past the original's limits saves as an `.SVX` only. On by default (OPCOL-85, the maintainer's decision). |
| 14 | `colonies-after-independence` | 0, 1 | 1 | simulation | Once the War of Independence is won (`GAMEFLAG_REVOLUTION_WON`), a human's Build Colony (`orders_build`, asking `independence_bars_colonies` in `src/game/politics/independence.cpp`) founds or joins a colony again. The original refuses it with NOCOLONIESEITHER from the Declaration (`GAMEFLAG_INDEPENDENCE`) to the end of the game, the war won or not. The computer players never reach that test. On by default, as OPCOL-102 asked; the default is for the community to confirm. OPCOL-102. |
| 15 | `europe-after-independence` | 0, 1 | 0 | simulation | Once the War of Independence is won (`GAMEFLAG_REVOLUTION_WON`) a human's ships may sail to Europe and back (`independence_bars_europe`, `src/game/politics/independence.cpp`): Orders > Sail to Europe (`orders_europe`), the port list's Europe (`orders_port`), the high seas and the map's edge (`move_rules`), a go-to ending on a sea lane (`perform_orders_move_to`). The original refuses with EUROPENOTLEAVE from the Declaration to the end of the game. The war itself and the computer players as in the original; `europe_new_turn` still does nothing after the Declaration. On by default, proposed: the community decides. OPCOL-103. |
| 17 | `traderoute-unload-cap` | 0, 1 | 0 | simulation | A trade route unloading at a colony puts in only what the warehouse holds; the rest stays aboard for the next stop. `attempt_cargo_to_colony` (`src/game/colony/colony_screen.cpp`), with the colony window closed (`g_colony_window_open` 0: only the route's loop calls it so), deposits up to the room and gives the rest back through `stow_cargo`, as its "how much?" path does; with no room it keeps it all and answers non-zero, and the route's unload loop (`perform_orders_route`) moves on to the next good. Food is not capped (the colony screen's WAREHOUSEFULL skips it too). Hand unloading and the colony screen's warning are not changed. Only a human's orders set a trade route, so the computer players are not changed. Off by default until the community decides; on is proposed. Issue #21. |

- **The number** is the option's identity in a saved game: stable, never reused, even for an
  option removed later. 4 to 7 and 9 are taken by options on their way, and 11 by
  beaten-ship-sinks-alone, made a fix for everyone (issue #31); 16 by traderoute-topup, on its way
  (issue #20); the next takes 18.
- **The name** is what a player writes in OPENCOL.INI and reads in the log; it is also written
  into the saved game beside the number, so a build that lacks the option can say which one.
- **The values** are 0 up to `values - 1`, a 16-bit number. Most options have two; an option
  with levels (a variant A and B of a fix) has more, and 0 is still the original's.
- **The kind** decides what a saved game needs from the build that loads it:
  - **choice**: the option only takes away a choice the player has anyway (#19: the player could
    untick the boycotted good). Every game played with it could have been played in the
    original, so a build without it may load the game and play it by the original's rule.
  - **simulation**: the option changes what the game does. A build without it must not load the
    game: it would play another game without noticing.

## How a game gets its options

**OPENCOL.INI's `[Rules]` holds the options the next new game takes, a line each:**

    [Rules]
    ; A human's Custom House keeps a good Parliament boycotts in store ...
    custom-house-obeys-boycotts = 1
    ; A computer player's ship or wagon train loading goods ...
    ai-loads-what-it-plans = 0

- **Every option has its line**, its description above it (`ini_rules_lines`): a new file lists
  them all at 0, and an option the file lacks (one a newer OpenCol added) gets its line at 0 at
  the next start. So the file is the list of what this OpenCol can change, and turning one on is
  changing one digit (decided 2026-10-23; until then one `rules=NAME:VALUE,...` line).
- **OpenCol 0.7's `rules=` line** is made those lines at the next start: `NAME` alone means
  `NAME:1`, and an option this OpenCol lacks keeps its line, for a later OpenCol that has it.
- The set as text, `NAME:VALUE,...` of the options that differ, is still what the log prints for
  a game and what a saved game's `INFO` holds; settings.cpp joins `[Rules]` into it for
  `rules_choose`.
- **Read when opencol starts**, with the rest of OPENCOL.INI (`settings_enable`); the values are
  never written: Settings keeps them as they are. To change the rules, edit the file while
  OpenCol is closed.
- **A name or a value this OpenCol does not have** is left out, and the log says so ("OPENCOL.INI's
  [Rules]: no-such-rule:1 is not a rule option of this OpenCol"). The other options are taken.

**The game's options are set at two moments only**, and kept in between:

| When | The game's options become |
|---|---|
| A new game (`start_new_game`, any way it is started: the main menu, debug mode, Play This Map, a scenario) | OPENCOL.INI's line |
| A new game while a session is recorded (`OPENCOL_RECORD`) | the original's, since the original replays the session; the log says the line was not used |
| A new game in the tests' program (`opencol-headless`, the rules tests) | the original's, unless a test set one (`port_set_rule`) |
| Loading an `.SVX` | its `RULE` chunk: the options it lists, every other one at 0 |
| Loading a 1994 `.SAV`, or an `.SVX` without a `RULE` chunk | every option at 0 |
| Exit to Main Menu, then a new game | OPENCOL.INI's line as opencol read it at its start |

Nothing else changes them: not OPENCOL.INI during a game, not a load's own OPENCOL.INI. A loaded
game plays by its saved game's options, whatever OPENCOL.INI says, on any computer.

## What a saved game holds

The game writes its save as the original did, one stream of records; what the original's records
cannot hold goes into the stream's OpenCol part (`opencol_part_write`), and the `.SVX` cuts each of
its records into a chunk of its own (`svx.cpp`). The options are its record 6, the `RULE` chunk:

    u16 entries, then each entry:
      u16 number   the option's (rules.h)
      i16 value    never 0: only the options that differ are written
      u16 flags    1 = REQUIRED: the option changes the simulation
      u8  length, then the name (ASCII): for the log and a refusal, never read to find the option

- **A Classic game writes no `RULE` chunk.** Its `.SVX` is what it was before options existed, and
  its chunks still join into the original's `.SAV` byte for byte (the projection rule): the gate's
  comparison with the oracle's saves is unchanged.
- **The chunk is REQUIRED when one of its entries is.** An OpenCol that does not know the chunk at
  all refuses the file, as it refuses any unknown REQUIRED chunk.
- **An entry this OpenCol cannot play** (a number it does not have, or a value past the option's)
  refuses the file when the entry is REQUIRED, the model the side tables already use (a `STAT`
  chunk of a table that changes the game, `side_table_known`). The load menu marks the slot
  **(NEWER OPENCOL)** and says which: "COLONY03.SVX was saved by OpenCol 0.7.0 (it needs:
  rule:some-new-rule). This OpenCol cannot load it." The `INFO` chunk carries the REQUIRED options
  as features (`rule:NAME`) for that sentence, and every option as `rules=NAME:VALUE,...`.
- **An entry that is not REQUIRED** and that this OpenCol cannot play is logged, and the game
  plays by the original's rule for it: the game is one the original could have played.
- **A choice-only game projects onto the original's `.SAV`** (`tools/ocf.py to-sav` skips the
  chunk); a game with a simulation option does not (`to-sav` refuses it: the original cannot
  play it).
- **Old saves stay valid when options are added**: an option a save does not list is at 0, the
  1994 rule, so the game plays as it did.

## How the player knows which rules a game runs

There is no menu, so the game says it where a player or a bug report looks:

- **OPENCOL.LOG**, at every new game and every load: `rules (a new game): the original's`, or
  `rules (a loaded game): custom-house-obeys-boycotts:1,ai-loads-what-it-plans:1` -- the
  OPENCOL.INI line's own text.
- **A crash report** (`CRASH-*.txt`) has a `Rules:` line beside the game's date.
- **The saved game's `INFO` chunk** has the same `rules=` line, and `python3 tools/ocf.py dump
  FILE` shows it, with the `RULE` chunk's options.
- **The load menu** says why a slot cannot be loaded, naming the option it lacks.
- **The CUSTOM list** of option #1 marks what the option holds back, in the game's own words,
  only when the option is on.

## How the tests prove an option

1. **At 0 it changes nothing**: the gate, every recording replayed with every option at 0 and
   compared at every checkpoint, and every saved game compared with the oracle's byte for byte.
   An option's code runs in the gate only as far as `rule()`.
2. **At 1 it does what it says**: a rules test per option (`tests/rules/test_*.py`), the
   original's rule first and the option's beside it, on the same set-up, so the test shows the
   difference: `test_custom_house.py` (the original sells a boycotted good; obeying, it stays in
   store, is sold again when the boycott ends, a good not boycotted is sold, after the Declaration
   everything is sold, a computer player's is never held), `test_ai_loads.py` (the original takes
   100 horses and 100 muskets whatever it planned; the option takes 75 and 50, leaving the colony
   75 and 100; ore, which is not held back, loads alike; computer players play 80 turns with it).
3. **The frame keeps them**: `test_rule_options.py`: a new game takes OPENCOL.INI's line, and
   without one is the original's; a name or value this OpenCol lacks is left out and logged; a
   saved game keeps its options through a load whatever OPENCOL.INI says, with its `RULE` chunk
   REQUIRED when a simulation option is on; a choice-only game's chunk is not, and projects onto a
   1994 `.SAV`, which loads with the original's rules; a Classic game writes no chunk; a save with
   a REQUIRED option or value this OpenCol lacks is refused, and the load menu names it; a
   choice-only one it lacks loads; and `svx.cpp` and `tools/ocf.py` cut such a game alike.

Not built yet: rules-plan.md's step 3, the corpus replayed port against port with an option on
(`lockstep.py --rules`), comparing up to the first place the option applies. The rules tests and
the gate cover each option until a third option asks for it.

## Adding an option, step by step

1. **The table**: a line in `k_rules` (`src/port/rules.cpp`) with the next number, a name in
   lower case with hyphens that says what the option does when on (`custom-house-obeys-boycotts`,
   not `fix-19`), how many values, the kind, and a description; and `RULE_...` with that number in
   `enum Rule` (`rules.h`), its comment saying what 0 (the original's) and each value do.
2. **The site**: `if (rule(RULE_X)) the option's lines; else the original's lines;` at the change,
   with a `/* opencol: */` comment that says what the option does and what the original does. When
   the change is a condition, ask `rule()` first, so that at 0 nothing else is evaluated
   (`rule(RULE_X) && custom_held(step)`). Keep the original's calls, draws and their order on
   the `else` side: a draw of chance the option adds is a random stream's (`random_streams.h`),
   never `rand()`. A popup that changes size with the option (a longer label) is the option's
   only.
3. **State the original has no room for** goes into a side table (`side_tables.h`), marked
   `SIDE_CHANGES_GAME` when it changes the game; a feature written on `api.h` lives in
   `src/features/` and asks `rule()` like any other code (`api.h` includes `rules.h`). The hook
   from the game into the feature is the option's site.
4. **A rules test**: `tests/rules/test_NAME.py`, the original's rule first, the option's beside it,
   set by `g.lib.port_set_rule(b'NAME', 1)` before the game runs, or OPENCOL.INI through
   `test_sound.enable` (it writes in the test's own scratch folder, never the player's).
5. **The docs**: a row in the table above, the folder's README where the site is (a 1994 bug kept
   on purpose names its option), and the player's README's *Rule options* list.
6. **The gate**: `tools/gate.py --gcc` ends with `GATE: ok`, every recording unchanged.

## When a menu comes later

Nothing in the model changes. A Game Rules page in the new game's setup would show the table
(names, values, descriptions), open on OPENCOL.INI's `[Rules]` and write its lines back, and call
nothing but what OPENCOL.INI reaches now (`rules_choose`); the game would still take its options at
`rules_new_game` and keep them. An in-game view would read `rule()`. Presets (*Classic*, later an
*OpenCol* set the community agrees on) are lines of text. The descriptions move from the table to
OpenCol's text catalogue (docs/text.md) when they are shown to players.

## Open questions, and the default taken for each

1. **One `rules=` line, or a line per option?** Decided 2026-10-23: a line per option, in
   `[Rules]` (above), every option listed with its description; the set as one piece of text
   stays in the log and a saved game's `INFO`.
2. **A build without a choice-only option: load the game or refuse it?** Taken: load it, log it,
   play the original's rule. The game remains one the original could have played; refusing would
   strand saves over an option that never changed the simulation.
3. **Is 0 always the original?** Taken: yes, for every option. #19's first prototype named it
   for the original's behaviour (`custom-house-ignores-boycotts`, on by default); naming an option
   for the change it makes and keeping 0 for the original means a save's `RULE` chunk, the log and
   OPENCOL.INI list only what differs, and "off" never needs looking up.
4. **A recorded session (`OPENCOL_RECORD`)** plays by the original's rules, since the original
   replays it. Taken; the log says OPENCOL.INI's line was not used.
5. **OPENCOL.INI read at start only.** Taken: edit it while OpenCol is closed. Reading it again at
   each new game would let a player edit it while OpenCol runs, but Settings writes the file back
   from what it read at start, and would undo the edit anyway.
6. **Hot-seat**: one set of options for the game, whoever plays (rules-plan.md, assumed).
7. **The Hall of Fame**: no mark for a game played with options (decided 2026-10-19).
8. **Presets**: none until a menu exists; OPENCOL.INI's line is the player's own set.

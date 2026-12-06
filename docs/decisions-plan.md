# Plan: the player's choices, apart from the screen

In the 1994 code a rule that needs the player's choice asks for it on the screen: it shows a
popup (accept the treaty? which cargo? how much?) and branches on what the popup returns. The
computer player's answer is usually a nation-control test beside it (`if (human) ans = popi(...);
else ans = 1;`). That welds the rules to the screen:

- a rules test cannot answer a question without scripting the keys that pick the item;
- a replay can only log raw keys, not "the player refused the tax";
- hot-seat, network play, a touch screen or a different AI have no place to plug in.

So rule code asks a **question** through one door, `decide()`. The Classic answerer is the
original's popup, called exactly as before: the Classic game does not change.

## The survey (2026-10-21)

Where the game waits for a player's choice: the popup functions of `src/game/ui/popups.cpp`
(`show_text_dialog`, `popm`, `popi`, `popk`, `text_dialog_sel`, `ask_text_resource`,
`popup_ask`, `popup_ask_number`, and `Popup_exec` on a popup the caller built with
`text_dialog_plain`). Outside popups.cpp they are called from **395 places**. A call whose result
is read decides something; one whose result is dropped is a message, but for a few that leave
their answer in a global (a name typed into `g_popup_input`, check boxes in `g_check_mask`).

| Kind | Sites | What |
|---|---:|---|
| Rule questions | 68 | A rule waits for the player: accept the tribe's peace, pay the back taxes, which cargo to take, name the colony. **The decision interface's subject: the 66 live ones converted.** |
| Screen commands | 32 | The colony screen's, Europe's and the trade routes' own dialogs: how many to load, which ship to click, what to build, a route's name. The screen is already the player's interface; they are listed below for a later command interface. |
| Program menus | 19 | New game, difficulty, nation, leader's name, game options, load and save slots, exit, retire. |
| Debug menus | 17 | The cheat and debug menus (`menu_command`, `game_menu_debug`, `bad_defense`). |
| Messages | 259 | "Press a key": they inform and decide nothing. Out of scope (below). |

By subsystem:

| Subsystem | Rule questions | Screen commands | Program | Debug | Messages |
|---|---:|---:|---:|---:|---:|
| ai (diplomacy, foreign_scout) | 19 | | | | 39 |
| natives | 8 | | | | 38 |
| combat | 3 | | | | 41 |
| europe | 5 | 9 | | | 18 |
| politics | 5 | | | | 22 |
| turn | 3 | | | | 14 |
| map (lost_city) | 1 | | | | 2 |
| units (move, move_rules, orders; trade_routes) | 7 | 8 | | | 17 |
| colony (colony_screen, colony) | 7 | 9 | | | 27 |
| ui (human_input: orders; menus) | 10 | 6 | 6 | 16 | 28 |
| start, screens, lib | | | 13 | 1 | 13 |

The rule questions by the answer's shape:

- **yes or no** (two items, often "never mind" and the act): 46 sites (two of them dead, below). The burial mounds, the
  tribe's welcome and its demands, the envoys' complaints and offers, the King's frigate, funds
  and tax, the back taxes, the treasure's transport, attacking with part of a move, learning a
  skill, mercenaries, the declaration, keeping on after the score, attacking a tribe, breaking a
  treaty, landfall, sailing to Europe, unloading past the warehouse, building a colony anyway,
  disbanding, abandoning a colony, the teachers, an expert's skill, buying a building.
- **one of N from the game's text**: 11. The envoy's request (4) and its price to withdraw (3), a
  scout at a foreign colony (4), foreign trade (3), the King's audience (5), the native haggling
  and the goods to buy (3-4), the claimed forest, road and land (3: refuse, pay, take).
- **one of a list the code builds**: 9. A cargo hold (capture, sell to natives, trade with a
  foreign colony, throw overboard), a nation (alliance target, incitement target), a Founding
  Father, a recruit from the docks (Fountain of Youth, Brewster, Europe), a village action.
- **a name**: 2. The colony's name (`perform_orders_build`) and the New World's (`land_ho`).
- **a number**: none among the rule questions; the amounts (`HOWMUCH1`..`HOWMUCH5`) are the
  colony's and Europe's screen commands.

## The design

### A question id per site

`src/port/questions.h` lists the questions, one line each: an id named in the game's words
(`Q_NATIVES_WELCOME`, `Q_TAX_RAISE`, `Q_LANDFALL`, ...), a number that is never reused (logs and
replays name a question by it), and its kind (`DECIDE_CHOICE`, `DECIDE_TEXT`, `DECIDE_NUMBER`).
The comment above each says where it is asked (file, function, the game's text key) and what
its answers mean. Two sites asking the same question share its id (`MERCENARIES` in
`revolution_check` and `buy_mercs`; `HAVETREATY` from a move and from Fortify). A site whose
text key decides which question it is picks the id at run time: Lost City Rumours show one
popup for every outcome, and only `LOSTCITY4` (the burial mounds) asks something, so the site
asks `outcome == 4 ? Q_LOST_CITY_BURIAL : Q_MESSAGE`.

### The answer

The answer is what the original's call returns, unchanged: the item's number as the popup
returns it (the game's text counts its items from 1; a list the code builds gives each item its
key, a cargo hold + 1 and 99 for "nothing", a nation + 1); for a name or a number, 0 for taken or
-1 for Esc, with the name in `Decision.text` or the number in `Decision.number`. The game reads
them where it always did (`g_popup_input`, `g_popup_number`): an answerer's are written there.

### The context

`Ask(Q_X)` carries what the question is about, the values the rule already holds:
`.nation(n)` (the nation asked), `.party(p)` (the other side: a European nation or a tribe as a
nation 4-11), `.unit(u)`, `.colony(c)`, `.goods(g)`, `.amount(a)` (the money or quantity it
names). `-1` (0 for the amount) where it is about no such thing. The texts' other names (the
leader, the goods' name in a sentence) are already in the name slots the popup reads.

### One entry point

    ans = DECIDE(Ask(Q_NATIVES_WELCOME).nation(nation).party(tribe_nation).unit(unit),
                 popi(LIT("INDIANWELCOME"), g_cur_tribe));

`DECIDE(ask, call)` is `decide(ask, [&] { return call; })` (src/port/decisions.h). It:

1. offers the question to the **answerer**, if one is registered (`decision_answerer`), then to
   the tests' table (`port_answer`);
2. if neither answers, makes **the original's call, there, once**, and returns what it returned;
3. logs the question with its context and answer either way.

The Classic game is unchanged because the call is the original's, evaluated in the same place,
in the same order, the same number of times: the lambda captures by reference and runs inside
`decide()`, between the statements it ran between before. Its rand calls, drawing, sound, popups
and `DOS_LOCAL` buffers are the original's. What a site adds is the `Ask`, evaluated first: its
arguments must be reads only (locals, globals, a record's field) -- no call that draws, sounds,
rolls or writes. The lockstep and golden replays prove it.

The computer player's branch is untouched: a question replaces only the human's popup. A
different AI answering for a computer nation would wrap both branches; that is a later step and
changes the game (open question 3).

### When an answerer answers

The popup is then never built or shown, and `decide()` leaves what the popup's end would have
left (`popup_not_shown` in decisions.cpp, after `Popup_exec`'s end, `popup_exec_end`):

- the next popup starts with no speaker and no help (`g_popup_nation`, `g_popup_dude`,
  `g_popup_tribe` -1; `g_popup_help`, `g_popup_over_europe`, `g_dialog_help_used` 0), as the
  site's own `g_popup_dude = 3;` before the call would otherwise leak into the next popup;
- the text file a built popup was read from is closed (`text_close`, which `Popup_exec` does
  first);
- a name or number typed is in `g_popup_input` / `g_popup_number`.

The screen is left as it is: the popup restores what was under it before it returns, so the
screen after an answered question is the screen the original shows after its popup closed.
What an answered question does not do, by design: the music and the speaker's animation the
popup would have played, its key flush and mouse reset (`input_reset`), and the one game write a
popup makes itself, waking a sentried unit picked in a unit list (`Popup_exec`'s sprite lists,
none of them a rule question). The rule's own updates around the popup -- the woodcut, the
music, `force_map`, the redraw after -- still run, since they are the site's, not the popup's.

With an answerer, the game is no longer the original's frame by frame (no popup drawn, no keys
read, fewer ticks), so the Classic proof does not apply to it; the game stays consistent, which
the rules tests check by playing on after an answered question.

### The log

Every question is logged however it was answered: `{question, nation, party, unit, colony,
goods, amount, answer, number, text, turn, by}` (`struct Decision`). The tests read the last
4096 (`port_decision_get`); `OPENCOL_DECISIONS=FILE` writes one line each; a host may register a
logger (`decision_logger`).

**How it fits the replays (docs/replay-plan.md).** The replay's truth stays the host boundary:
the keys that answered a popup are in the input track, and re-running the session asks the same
questions and gets the same answers. The decision log is then an *index* of the session, like
the turn track: the Story view's "you refused the King's tax in 1621" comes from it without
re-running anything (it extends the plan's TEXT events with a DECI event: turn, question,
context, answer). When an answerer that is not the player answers -- another seat, a network
peer, a different AI -- its answers come from outside the program, so they are host inputs: the
recorder logs them as a channel of the input track (*(calls since the last answer, question,
answer)*), and a replay answers from that channel, as it answers the keys from theirs.

### Where it lives

- `src/port/decisions.h`, `decisions.cpp`: the mechanism, the port's own; `port.h` includes it,
  so every game file can ask.
- `src/port/questions.h`: the question ids, the table the tests read (`C.Q_TAX_RAISE` in
  `tests/rules/game.py`).
- The game's sites: `DECIDE(...)` around the original call, nothing else changed.

### Tests

`tests/rules/game.py`: `g.answer(C.Q_TAX_RAISE, 2)` answers a question by id, every time or the
next n times; `g.decisions()` lists the questions asked, with their context, answer and who
answered. `tests/rules/test_decisions.py` plays the King's tax raise (accepted and refused: the
tax rises, or the furs are thrown in the harbour and boycotted), a declaration of independence
(yes and no), a colony founded with the name answered (and not founded on Esc), and a question
nobody answers (the original's popup, closed by `g_autoplay`, logged as the popup's) -- with no
key script.

## Status

Converted: all 66 live rule-question sites, under 59 question ids: the pilot (13 sites), then
ai (17), then natives, combat, europe, politics, turn, units, ui's orders and the colony screen's
rule questions (36). Each step was proven by the full gate with GCC (`GATE: ok`: every recording
identical to the original, the golden replays, the rules tests).

Two of the 68 are not converted, and keep no id: `try_to_set_job`'s GRADUATE and DROPOUT arms
(colony/colony_screen.cpp) are never reached -- `job_change_legal` returns neither
(src/include/game/jobchg.h) -- and their keys are in no shipped text.

Not converted, by design or for later:

**Screen commands** (32): their screens are already the player's interface; a command interface
for the screens (a renderer's, a touch layer's) would take them, not this one.
- colony/colony_screen.cpp: `colony_select_profession` (the profession menu),
  `attempt_cargo_to_ship`, `attempt_cargo_to_colony`, `unit_transfer_cargo` (HOWMUCH1-3),
  `colony_click_ship`, `colony_click_units`, `colony_hammer_change` (what to build),
  `colony_rename` (RENAMECOLONY); colony/colony.cpp: `possible_popup` (zoom to the colony).
- europe/europe.cpp: `attempt_cargo_from_europe`, `attempt_cargo_to_europe`,
  `attempt_europe_ship2ship` (HOWMUCH3-5), `attempt_to_set_sail`, `europe_click_ship`,
  `europe_click_unit`, `europe_recruit_any` (train), `europe_purchase` (and REALLYBUY).
- units/trade_routes.cpp: `ask_port`, `route_get`, `dest_get`, `choose_cargo`, `route_click`,
  `route_create` (TRADETYPE, TRADENAME), `route_delete` (SUREDELETE).
- ui/human_input.cpp: `orders_activate` (the unit list), `find_city`, `game_menu_music` (the
  advisors' picks).

**Program menus** (19): start/game.cpp `choose_file`, `get_game_options` (LEADERNAME, the options),
`begin_menu`, `begin_game_choose`; start/main_menu.cpp `save_game_dialog`, `load_game_dialog`
(and their messages); start/setup_screens.cpp `set_difficulty`, `set_nation`;
ui/human_input.cpp `menu_command` (RETIRE, DOS), `map_key` (DOSYES), `game_menu_options`,
`game_colony_options`, `game_menu_sound` (check boxes).

**Debug menus** (17): ui/human_input.cpp `menu_command`'s cheat items, `test_routine`,
`memory_check`, `game_menu_debug`; lib/debug.cpp `bad_defense`.

**Messages** (259): they decide nothing, so the Classic game and the rules tests need nothing of
them; a headless run without `g_autoplay` would wait at each for a key. Cheap later: route the
message functions (`popm`, `popi`, `show_text_dialog` with the result dropped) through
`Q_MESSAGE` with their text key, and let a host dismiss them -- one change in popups.cpp, not
259 sites.

## Open questions for the maintainer

1. **Screen commands:** a second interface (commands a screen accepts: load 50 furs onto this
   ship, buy, build) or questions like these? The amounts and the trade routes' dialogs are the
   ones a touch layer and a network game need first.
2. **Messages:** dismiss them by a host's choice (the touch layer's "tap to continue", a network
   game's other seats not waiting), as above?
3. **A different AI** answering for a computer nation means a decision in the computer's branch
   too, and changes the game. Is the AI's branch a question as well (with the original AI as its
   Classic answerer), or is a new AI a rule option (docs/rules-plan.md) that replaces whole
   functions?
4. **Hot-seat:** the original's MULTI mode asks each human in turn on one screen. With per-seat
   answerers, a question goes to the seat of `Decision.nation`: is that the right owner for every
   question (an envoy's question goes to the nation it meets; the King's to his colonies'
   nation), or do some need a "who answers" of their own?
5. **The log in saves:** should a game's decisions travel in its `.SVX` (a chunk), or only in the
   replay's chronicle?

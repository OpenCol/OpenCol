# Turn Report: the colonies' messages on one page (prototype)

**Verdict:** Worth doing as a display option, off by default (Daniel, 2026-10-23). A prototype is built and works. At the
start of your turn, the colonies' messages ("Hartford has run out of ore", "A new cargo of furs is
ready at Boston") are no longer a popup each, with the map jumping to each colony. They are kept,
and after the colonies' turns one page lists them, a line each, by colony, the worst first. A click
on a line opens the colony. The game plays exactly as if you had clicked Continue Turn on every
popup, an answer the original always allows.
**Kind:** presentation (quality of life)
**Size:** S-M. One port module (about 560 lines), three hooks in the game (two in
`possible_popup`, two lines around the colony loop), a menu item, a key, a Settings switch and 47
words in the catalogue.

Prototype: branch `turn-report`, worktree `../OpenCol-turnreport`, on main `0d956bf`. Not merged, not
pushed. Gate `--gcc`: ok, 314 checks. Pictures: `turn-report/*.png`, from `_DECLARE.SAV` (Autumn 1716),
taken by `build/proto-turnreport/run.sh` (opencol with `OPENCOL_SCRIPT`).

## What is asked

Loading `_DECLARE.SAV` and ending the turn, the next turn starts with a long row of popups saying
that colonies are short of something. This is annoying. A screen that gives a quick overview of
what happened would be better.

## How it works today

![Four of the fourteen popups, each on another colony](turn-report/before.png)

In `_DECLARE.SAV`, ending the turn gives six popups from the other nations and the natives
(the Dutch get their independence, a Tupi raid, a battle, religious unrest), then **fourteen**
from your own colonies: "New Haven has run out of ore", "Hartford has run out of ore",
"Providence…", "Baltimore…", "Boston has run out of cotton", and so on. Each one centres the map on
its colony first, so the map jumps fourteen times, and each asks *Continue turn* or *Zoom to colony*.

All the colonies' messages go through one function:

- `new_turn_bookkeeping` (`src/game/turn/turn.cpp`) runs `new_turn_colony` for each colony of the
  nation whose turn starts.
- `new_turn_colony` (`src/game/colony/colony.cpp`) reports everything through `possible_popup`:
  shortages (LUMBER, COTTON, TOBACCO, CANESUGAR, FURS, ORE, TOOLS), food (FOODLOW, FOOD1/2,
  STARVE1/2, VANISH), building (BUILT, NEEDTOOLS, ALREADYHAVE, NOMOREWAREHOUSE, NOMOREWAGONS),
  cargo (CARGOREADY0/1/2, SPOIL1-4), Sons of Liberty (SONSUP/DOWN, REBEL*, TORY*, (IN)EFFICIENT),
  schooling (TRAIN*, NEWCOLONIST) and mine depletion. 40 message keys in all.
- `possible_popup` shows only for a human player's colony. Unless the colony screen is open, it
  centres the map on the colony and offers *Continue turn* / *Zoom to colony*. *Zoom* sets
  `g_msg_seen`: the colony's later messages stop offering it, and the colony screen opens at the
  end of that colony's turn.
- The original has one way to quiet them: GAME > Colony Report Options turns whole kinds off
  (`COLOPT_NO_MATERIALS_SHORTAGE`, `COLOPT_NO_FOOD_SHORTAGE`, …). The messages are then gone, not
  gathered.

## The prototype

![The Turn Report: fourteen messages from ten colonies, the chosen line's whole message below](turn-report/report.png)

### What it is

- **Kept, not shown.** While the report is on, `possible_popup` builds the popup as the original
  does (the colony's name and numbers filled in), hands it to `turn_report_add`, and frees it
  unshown. It returns *Continue Turn*. The map is not moved.
- **One page after the colonies.** After the colony loop in `new_turn_bookkeeping`, the page shows
  if there was anything. It looks like the original's advisers (REPORT5, the Economic Adviser's
  picture, 320 × 200):
  - a line per message: a colour mark (red: people starve or the colony is lost; orange:
    production stopped, waste or tools missing; yellow: a note; green: good news), the colony's name
    on its first line, a goods icon, and a short form ("Out of ore: blacksmiths idle", and in
    other turns forms like "<goods> at warehouse capacity (<n>)", "<building> needs <n> tools,
    <m> here");
  - colonies with the worst message first, a thin rule between colonies;
  - under the list, the chosen line's whole message as the popup said it. The pointer moved over a
    line chooses it;
  - "Autumn 1716: 14 messages from 10 colonies" as the second line; 12 lines in view, the rest
    scrolled to (the wheel, the bar, the keys: docs/proposals/scrolling.md).
- **Click to act.** A click on a line (or Return) opens that colony, on the panel *Zoom to colony*
  would have opened (goods or buildings). Closing the colony returns to the report, with that
  colony's lines grey. Esc or OK closes the report.
- **Again later.** REPORTS > Turn Report (Shift+F10) shows the last turn's report again.
- **A switch.** Settings > Interface: "Turn Report: One Page / Popups", Popups by default; OPENCOL.INI
  `[Interface] turn-report = on` (off by default). The tests' program leaves it off unless `OPENCOL_TURN_REPORT=1`,
  so every recording replays as before.

![Back from Providence: its line is grey](turn-report/seen.png)

### Code

| Where | What |
|---|---|
| `src/port/turn_report.{h,cpp}` | the list, the short forms (a table of the 40 keys: cost, goods, arguments), the page |
| `colony.cpp`, `possible_popup` | no centring while collecting; the popup kept and freed instead of shown |
| `turn.cpp`, `new_turn_bookkeeping` | `turn_report_begin(nation)` before the colony loop, `turn_report_end()` after |
| `human_input.cpp`, `main_menu.cpp`, `menucmd.h` | CMD_TURN_REPORT 2036, REPORTS item, Shift+F10 |
| `settings.cpp`, `ini.cpp`, `debug_env.*` | the switch, the INI key, OPENCOL_TURN_REPORT |
| `opencol.pot` | `turn.*` (title, hint, 40 short forms), `menu.turn_report`, `interface.turn_report_*` |

A message the table does not know shows its first sentence, marked yellow.

### What the page does not change

- **The rules.** The answer is *Continue turn*, which the player can always give. The page calls no
  rule code and draws no random number; it is a pure draw (`PURE_DRAW("turn_report")`).
- **The popup's leftovers.** An unshown popup leaves what `Popup_exec`'s end would have left, as
  `decisions.cpp`'s `popup_not_shown` does: no speaker or help for the next popup, GAME.TXT closed.

### A trap found on the way

The game draws a string through an **80-byte buffer on its own stack** (`draw_text`'s
`DOS_LOCAL buf[80]`). The first prototype drew the whole message wrapped at 300 pixels, about 80
characters a line, and overwrote `game_loop`'s nation counter `n`, two frames up. The next "nation"
was 114: no colonies on the map, a black minimap, gold 6655794. Every string the page draws is now
cut to 79 characters (`DRAWN_MAX`), and src/port/README.md's "Careful here" says so for the next page.

## For players

- One look at the start of a turn instead of fourteen clicks; the map stays where it was.
- Nothing is lost: the full text is under the list, and REPORTS > Turn Report brings it back.
- Classic players can switch back to the popups in Settings > Interface.

## Breaking changes

None to the game: off, it is the original; on, the game plays as if every popup had been answered
*Continue turn*.

## Technical limits

- **When a colony opens.** In the original, *Zoom to colony* opens the colony in the middle of the
  colony loop, before the colonies after it in the loop have had their turn. From the report it
  opens after all of them. Nothing a player does in one colony's screen feeds another colony's turn
  (production, food and building are each colony's own), so the difference is the order, not the
  outcome. The colony screen's building table reseeds its own random stream, so it draws the same.
- **Recording.** A session recorded with `OPENCOL_RECORD` and the report on has no keys for the
  popups the original would show, so the original cannot replay it. Recording should turn the
  report off (decision 5).
- **Only the colonies' messages.** The other popups at the start of a turn stay popups: Europe's
  news (`europe_new_turn`: prices, recruits, the King), ships refitted (REFIT), natives (raids,
  converts), foreign affairs and the frigate the King sends (decision 3).
- **Hotseat.** The report is per seat: each human nation sees its own; Shift+F10 shows the last one
  made.
- **Not saved.** The report lives until the next turn; a loaded game starts with none.

## What needs to be done

1. Daniel's decisions below.
2. A rules test (tests/rules): `OPENCOL_TURN_REPORT=1` on a human turn with shortages; the
   decisions log has no popup for them, the state at the next checkpoint equals the run answering
   *Continue turn* to each popup, and `turn_report_*` lists the keys.
3. The colours checked on the other report pictures if decision 2 changes the background.
4. If decision 3 widens it: route the other start-of-turn messages through the same list
   (a hook in `popm` while collecting, for the keys known to be news, not questions).
5. The README entries, the catalogue words and the gate are done; `tools/ci.py` (all GCCs) before
   merging.

## Decisions

1. **Default.** Decided (Daniel, 2026-10-23): off; the player turns it on in Settings > Interface.
2. **Look.** The adviser-style page (REPORT5's picture) as built, or a smaller window over the map?
3. **Scope.** Only the colonies' messages (as built), or every start-of-turn news popup (Europe,
   natives, refits)? The questions (recruits to choose, the King's frigate) would stay popups.
4. **Key.** Shift+F10 (free in the original), or another?
5. **Recording.** Turn the report off while `OPENCOL_RECORD` is set?
6. **Short forms.** The 40 short lines are OpenCol's English (opencol.pot `turn.*`); keep them, or
   show the message's first sentence from the player's own GAME.TXT (always in the player's
   language, but longer and with the colony's name twice)?
7. **Severity.** Are the four colours right (red people, orange production, yellow note, green good)?
   For example, should "new cargo ready" be green or yellow, and "Sons of Liberty down" orange?
8. **Kinds left out.** Should the report still show the messages the Colony Report Options turned
   off (it now shows only what the game said)? That would make the options a filter on the page
   rather than a silence.

## Related

- docs/proposals/modern.md, 3a (message log, declined for now) and 3c (end-of-turn summary): the
  report is neither; it is the start of the turn, for one turn, with no saved log.
- The console prototype (branch `console`) keeps every popup in a log; the report could feed it.

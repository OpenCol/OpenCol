# turn: the game loop and a nation's turn

This folder is the program's main loop: one pass of `game_loop` is one turn of the game (a year before 1600, a season after). Each pass the natives move first, then the four European nations in order, each with the same step at its start: `new_turn_bookkeeping` repairs ships, runs Europe's turn (prices, immigrants, the King's taxes), moves the ships at sea between the map and Europe, and runs every colony's turn. Then a computer nation plays its units (`foreign_turn`, in ai/) and the player plays theirs (`human_turn`, in ui/). After the four, the calendar moves on and `end_of_game_check` decides whether the game is over: no colony by 1600, the War of Independence won or lost, retirement.

Start with `game_loop` (start here) to see the order of a turn and every subsystem it hands control to, then `new_turn_bookkeeping` (start here) for what happens to a nation before it moves. `end_of_game_check` (start here) holds the victory and defeat rules.

A turn, as `game_loop` runs it:

1. Once per pass, unless a saved game was just loaded: `set_ranks` (ai/), every unit's moves reset, `indian_turns` (natives/).
2. For each European nation 0 to 3 (a loaded game resumes at the player's nation):
   - with several human players, the screen is blanked and the next player is announced;
   - `new_turn_bookkeeping`, unless the nation is defeated (control 2) or the game was just loaded;
   - a computer nation: the autosave (`demo_turn_check`, when the autosave option is on) if it is the player's nation, then `foreign_turn` (ai/);
   - the human: the autosave (option on), `buy_mercs` (politics/: a mercenary offer), then `human_turn` (ui/).
3. If no nation was human (all computer, no autoplay, no debug demo), the player still gets a `human_turn` to look and end the turn.
4. The turn counter, then the year or the season (a dialog at the 1600 change).
5. `end_of_game_check` (not under autoplay or the debug demo); if the war was won, the closing animation is chained (`play_closing`; in `opencol`, the game runs again with `-W` at once).
6. In the debug demo (`-D`): every fourth turn a woodcut, a random colony or Europe is shown; the demo ends after a time or at independence or 1725 and chains the opening (`play_opening`).

## Files

- `game_loop.cpp`: the 1994 module root_030d: the game loop, the autosave check, and chaining to the opening and closing programs.
- `turn.cpp`: the 1994 module ovl03_2ef64: a nation's start of turn and the end of the game.
- `turn.h`: the declarations of the functions the folder defines.

## Main data

- `g_game` (`GameState`, records.h): the year, season, `turn_counter`, `turn_nation`, `view_nation`, `game_in_progress` and `game_flags`; the loop advances the calendar and ends the game here, and every subsystem reads it.
- `g_nation_text` (`NationText[4]`, records.h): who plays each European nation (`control`: 0 human, 1 computer, 2 defeated, control.h); read here to pick the branch, written by start/ and politics/.
- `g_game_loaded` (char): a saved game was just loaded, so the first pass resumes at the player's nation and skips the start-of-turn steps; set by start/, cleared here.
- `g_independence_won` (int16_t): the war is won, the game is scored; set by `end_of_game_check` and by start/'s `-W` switch, read and cleared by `game_loop`.
- `g_show_europe`, `g_europe_arrival_unit` (int16_t): open the Europe screen at the end of the start of turn, announcing that ship; cleared here, set by europe/ (`g_show_europe` by `process_off_board_ships` and `europe_new_turn`, the ship by `process_off_board_ships`) and by a ship repaired in Europe here.
- `g_goods_value` (`uint8_t[4][16]`): each nation's selling price of each goods; rebuilt from the prices here after a load, otherwise written by europe/, read by the AI.
- `g_nation_colony_count` (`uint8_t[4]`, a wide array, dgroup.h): colonies per nation; kept by colony/ and combat/ as colonies are founded and lost, recounted by ai/ statistics and, for the player, by `end_of_game_check`.
- `g_autoplay`, `g_debug_mode`, `g_debug_jump`, `g_woodcut_tour`: the computer-plays-all and debug demo switches, and the demo's woodcut tour position.

## Functions

### The loop (game_loop.cpp)
- `game_loop`: the main loop: every turn of the game, in the order listed above, until the game ends or is quit. (start here)
- `demo_turn_check`: the autosave at the player's turn: slot 8 in the first season of every tenth year (after turn 2), slot 9 otherwise, and tells the port's saves which it kept.
- `begin_game_nop`: an empty function the start of a game calls.
- `play_opening`, `play_closing`: build the command line of the opening or the closing animation program and chain to it.
- `run_program`: stops the music, the timer and the mouse, blanks the screen and runs another program in the game's place; the port has no other program, so the run ends there.

### A nation's turn and the end (turn.cpp)
- `new_turn_bookkeeping`: a nation's start of turn: explores around its units, lone converts checked (`unit_rules`), damaged ships repaired, Europe's turn, ships at sea moved, Europe opened if a ship arrived or was repaired there, every colony's turn, statistics and rebel sentiment, and every eighth turn the King's offer of a frigate (a tax rise for the player) when colonies are blockaded or besieged. (start here)
- `unit_rules`: a native convert alone on a square with no colony or village counts its turns and leaves after 8 (the unit is deleted, with a message for a human owner); returns 0 when the unit is gone.
- `end_of_game_check`: counts the player's colonies and decides the end: no colony by 1600, the War of Independence won or lost (with warnings first), other nations granted independence, the retirement warnings and retirement; when the game ends it asks whether to keep playing. (start here)

## Careful here

- `new_turn_bookkeeping` starts with `port_checkpoint(2)`, and `indian_turns` with kind 1: the tests' recordings compare the whole state there. Code moved before or across these lines changes what the lockstep compares.
- The order of the steps in `game_loop` and `new_turn_bookkeeping` is the order of their `rand_range` calls: never reorder, skip or add a call. In `game_loop`'s debug demo the random colony's y is drawn before x (commented: Microsoft C evaluated the arguments right to left).
- Popups and screen drawing inside rule code: `new_turn_bookkeeping` (repaired ship messages, the King's frigate dialog), `unit_rules` (the converts' departure), and `end_of_game_check` with its static helper `end_of_game_events` (warnings, victory, defeat, retirement, the scoring question). They show only for a human nation; a rule change here changes what the player sees.
- DOS_LOCAL locals: `game_loop` (`mx`, `my`, `n`), `run_program` (`tries`, `args3`), `play_opening` and `play_closing` (`buf`), `end_of_game_check` (`msg`). Never move, reorder or remove them.
- A loaded game: `g_game_loaded` makes the first pass skip the nations before the player and the start-of-turn steps; `game_loop` also rebuilds `g_goods_value` from the prices, leaving `set_europe` on nation 3. Keep both when changing the loop.
- `end_of_game_events` computes percentages with `int16_t` casts (the King's share of the population, other nations' support): 16-bit wrap kept from tools/wrap16.py.
- `run_program` ends the port's run (the port's `execv`, in port/msc.cpp, throws instead of starting a program): the debug demo's end never returns. In `opencol` (`settings_offered`), `play_closing` does not chain: it asks for the program to run again with `-W` (`port_restart_request_arg`, as Exit to Main Menu runs it again), which loads slot 10 and scores the game, as the closing program's chain back did. The closing pictures are not shown.

## Calls and callers

- Calls: europe/ (Europe's turn, the ships at sea, the Europe screen, the King's frigate and tax), ai/ (`foreign_turn`, statistics, ranks), ui/ (`human_turn`, popups), politics/ (mercenaries, rebel sentiment, treaties when another nation becomes independent), colony/ (`new_turn_colony`), view/ (the map and status redraws), start/ (the King's room, saves, the main menu), natives/ (`indian_turns`), screens/ (final score, woodcuts), sound/, units/ (deleting converts, the King's frigate), map/ (exploring), data/, lib/ (`rand_range`, `get_ticks`), platform (the timer, mouse and sound driver before chaining), the port's saves (which autosave was kept).
- Called by: start/ (`game.cpp` runs `game_loop` once a game is begun or loaded, and calls `begin_game_nop`).

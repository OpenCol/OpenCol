# screens: the Colonopedia, the advisors' reports, the score and the woodcuts

This folder holds the game's full screens that show the state of the game rather than play it. The Colonopedia is the encyclopedia: a list of entries (goods, units, terrain, specialists, buildings, Founding Fathers, concepts) sorted by name, and a page for each, drawn from the game's own tables with its text below. The advisors' reports (Indian, religious, Continental Congress, labor, economic, colony, naval, foreign affairs) each read the records of one European nation and draw them on one or more pages. The score screen counts a nation's points (its citizens, Founding Fathers, gold, rebel sentiment, independence), Fame turns them into a rank with its picture, and the Hall of Fame keeps the best five games in a file. The woodcuts are the pictures with a title that the game shows once per game at the first of an event (a new colony, meeting the natives, the Pacific, a burning colony, ...), with their music.

None of this runs every turn by itself. The player opens the Colonopedia from the map's menu (the colony and Europe screens open its pages directly) and the reports from the map's menu and the F-keys in the colony and Europe screens; the game's events call `woodcut`; the end of a game (victory, retiring, losing every colony) calls `FinalScore`. Start from `pedia_menu` for the Colonopedia, `reports_econ` (or any `reports_*`) for a report, `score_report` and `FinalScore` for the score, and `woodcut` for the woodcuts. `reports_draw` draws a report's page without waiting or changing the game; only the tests call it so far.

## Files

- `colonopedia.cpp`: the Colonopedia: its list of entries, the list's page and its input loop, and one page per kind of entry (ovl22_68ee0).
- `reports.cpp`: the eight advisors' reports, their pages, and OpenCol's pure draws of them (ovl05_37340).
- `score.cpp`: the score screen, Fame and its rank picture, the Hall of Fame (ovl05_39e58).
- `woodcuts.cpp`: which woodcuts were shown, the music set for each, and drawing one with its title plate (root_02fd, ovl22_6b6c4).
- `screens.h`: the declarations of the functions the folder defines, and the report numbers `reports_draw` takes.

## Main data

- `g_pedia_list_word`, `g_pedia_list_cat`, `g_pedia_list_idx` (far pointers, 216 entries each): the Colonopedia's list: each entry's name (a word id), its kind (0 goods to 6 concepts) and its index in its table; allocated by `pedia_list_alloc`, filled by `pedia_list_fill`, freed by `pedia_list_free`.
- `g_pedia_list_n`, `g_pedia_top`: the number of entries in the list, and the first of the three columns of 24 shown; written by the Colonopedia only.
- `g_pedia_word` (`int16_t[30]`), `g_pedia_count`: the concepts' names for the Colonopedia's last kind; read here, written by start when the game's texts load.
- `g_game.woodcuts_seen` (`uint8_t[4]`, records.h `GameState`): one bit per woodcut already shown in this game (saved with it); written by `woodcut_set`.
- `g_layout_x`, `g_layout_y`: where the score screen draws its next colonist icon; written by `score_report` and `pop_guy`.
- `g_water_cycling`: the palette's animation of the water; the reports and Fame turn it off while they set their own palette and give it back, the woodcuts set it again from the game's option afterwards (owned by ui and start).
- `g_palette_dest`: where `pool_load` puts a picture's palette; set by `Fame` and `woodcut_show` around their loads, then cleared.
- `g_popup_y`: where the next popup goes; every Colonopedia page sets it to put its text box under its drawing.
- `g_nation_population`, `g_nation_colony_count`, `g_avg_colony_size`, `g_military_power`, `g_unit_tally`, `g_nation_cargo_capacity`: the nations' census the foreign affairs and Continental Congress reports show; read here, written mostly by ai's census (the colony count also by colony, combat and turn).
- `g_nations[n].trade_tons`, `g_nations[n].trade_gold` (records.h `Nation`): a nation's trade in Europe, per goods, for the economic report; read here, written by europe (and by colony and ai).
- HALLFAME.DAT: the Hall of Fame, five `FameEntry` records (records.h), read and written by `HallOfFame` (the port reads and writes it in the save folder: docs/port.md).

## Functions

### The Colonopedia's list (colonopedia.cpp)
- `pedia_menu`: the Colonopedia: fills the list with one kind of entry (or all, kind 7), sorts it, lets the player move through it with the keys or the mouse, opens the chosen entry's page, and comes back to the list until the player leaves it (Esc, Exit, or a click on nothing). (start here)
- `pedia_list_alloc`, `pedia_list_free`: allocate the list's three arrays (1 when that fails), and free them.
- `pedia_list_add`: adds an entry (its name, kind, index) while there is room for 216.
- `pedia_list_fill`: adds every entry of one kind: the 16 goods, the 23 units, the terrain (not the second band of forests), the specialists (not the teacher), the buildings (not the town hall's two upper levels, the capitol or its expansion), the 25 Founding Fathers, the concepts.
- `pedia_list_sort`: sorts the list by name, ignoring case (a bubble sort that steps back one entry after each swap).
- `pedia_list_swap`: swaps two entries of the list (nothing in the game calls it; the sort swaps in place).
- `pedia_list_draw`: draws the three visible columns of names, the chosen one highlighted, and the More and Exit words at the top.
- `pedia_cell_pos`: an entry's position on the screen, or -1 when its column is not shown.
- `pedia_cell_hit`: what the mouse is on: an entry, the More word (-2), the Exit word (-3), or nothing (-1).
- `pedia_entry_name`: an entry's name as listed (a forest terrain gets the word for forest after it).

### The Colonopedia's pages (colonopedia.cpp)
- `pedia_backdrop`: draws the wood panel (a plain fill when the picture does not load) and keeps a copy of it in the Europe screen's port.
- `pedia_heading`: appends the kind of entry (from the Colonopedia's texts) to a page's title.
- `pedia_text`: shows the entry's text from the Colonopedia's texts in a box under the drawing.
- `pedia_goods`: a goods' page: the raw material and what is made of it, each line with the specialist who works it.
- `pedia_cargo_line`: one line of a goods' page: the specialist's icon, a row of the goods' icons, and its name with the expert's.
- `pedia_unit`: a unit's page: the unit drawn (every specialist for colonists, the plain and expert forms for soldiers, pioneers and the like, damaged artillery), its combat strength, veteran or attack bonus, moves and holds.
- `pedia_terrain`: a terrain's page: a 3 x 3 sample of the land with its forest, hills, river, road and resource, each goods it yields with the plough, road, coast, river, resource and expert bonuses, its movement cost and its defence bonus.
- `pedia_show`: a specialist's page (the name misleads: it shows a job): the expert's icon, the buildings where the job is worked, level by level, and the goods it makes.
- `pedia_building`: a building's page: its picture, the specialist who works there and what he makes, and the building it needs first.
- `pedia_father`: a Founding Father's page: the name and the text.
- `pedia_misc`: a concept's page (the last kind of entry): the name and the text.

### Report pages (reports.cpp)
- `report_load_picture`: draws a report's picture (the n-th report's) with its palette, with the water's animation paused while the palette is set.
- `report_ok_button`: draws the OK box at the bottom of a report's page.

### The reports (reports.cpp)
- `reports_indian`: the Indian advisor: for each tribe met (or extinct), its mood toward the nation, its name and level, its villages, the nation's missions there, its muskets and horse herds.
- `reports_religious`: the religious advisor: the crosses made toward the next convert to Europe's docks, as a row of crosses.
- `reports_continental`: the Continental Congress: the next Founding Father (or the intervention to come), the bells gathered, rebel and Tory sentiment, the Crown's expeditionary force and the intervention force, and the Founding Fathers already in Congress; then, outside the colony and Europe screens, the Founding Fathers' screen.
- `reports_labor`: the labor advisor: how many colonists of each specialty the nation has; a click on one opens `extended_labor_report`, and the report comes back after it.
- `extended_labor_report`: the labor report for one specialty: how many are in Europe or at sea, outside the colonies, and in each colony.
- `reports_econ`: the economic advisor's first page: the nation's trade in Europe per goods (tons and gold, bought or sold) and today's bid and ask prices; then `econ_report2`. (start here)
- `econ_report2`: the economic advisor's next pages: every colony's warehouse stock per goods, 17 colonies a page (in opencol one list that scrolls).
- `econ_report3`: draws the background of an `econ_report2` page: the picture, the titles, the grid and the goods icons.
- `colony_military_report`: the colony advisor's first pages: each colony's fort and the military units in it; then `colony_liberty_report`. In opencol each is one list that scrolls; Esc or OK goes on to the next.
- `colony_military_top`: the picture and titles of a garrisons page.
- `colony_liberty_report`: the colony advisor's next pages: each colony's rebel percentage, its printing press or newspaper, its bells and its statesmen (in opencol one list that scrolls).
- `colony_report_top`: the picture and titles of a Sons of Liberty page.
- `reports_ship`: the naval advisor: each ship of the nation (and each unit aboard one at sea), its cargo, where it is and where it is going, 7 a page. In opencol it is one list that scrolls (src/port/scroll_list.h), moved by the wheel, the bar and the keys; Esc or OK closes it. The scrolling reports make the original's updates (stacks sorted, yields computed) once, in its order, then draw their rows as pure draws with the static helpers the pages draw with.
- `ship_report_top`: the picture, title, column heads and grid of a naval page.
- `reports_foreign`: the foreign affairs advisor: each European nation's leader, and with Jan de Witt (or everything revealed) its colonies, population, military and naval power and merchant marine, its wars and peaces, its rebels and Tories; after the Declaration only a message that it is not available.

### Reports as pure draws (reports.cpp)
- `reports_draw`: OpenCol's: draws one page of one report (by `REPORT_*` number) as the original would, without waiting for a key, and gives the game's state back; 1, or 0 when there is no such page.
- `labor_detail_draw`: the same for the labor report of one specialty.

### The score (score.cpp)
- `score_report`: the nation's score: citizens (by specialty), Founding Fathers, gold, burned villages, rebel sentiment, an early independence, bells after the intervention, and independence (a percentage, halved for each other nation free before); drawn on the score screen when asked, and returned; once the game is scored, the screen only says so and 0 is returned. (start here)
- `wood_panel`: draws the wood panel (a plain fill when the picture does not load).
- `pop_guy`: draws the next colonist icon of the score screen's rows of citizens.
- `Fame`: the rank: the score scaled by the difficulty, the title of that rank drawn over its picture with the nation's exploits, and a tune for the rank; returns the rating, and the rank through its pointer.
- `HallOfFame`: the Hall of Fame: reads the file, puts a new game in its place when given one, draws the best five, waits for a key and writes the file back.
- `FinalScore`: the end of a game: the score, Fame's screen, and the Hall of Fame with this game in it. (start here)

### The woodcuts (woodcuts.cpp)
- `woodcut`: shows a woodcut the first time in a game (woodcut 0 every time), after setting the music for it (a mood or one tune); returns 0 when shown, 1 when it was already seen or could not be shown. (start here)
- `woodcut_set`, `woodcut_get`: mark a woodcut as shown (or not), and ask whether it was.
- `woodcut_show`: loads the woodcut's picture, its frame and title plate and the font, draws it with its title, waits for a key, then puts back the game's palette and redraws the map screen; a negative number shows it quietly (a palette fade first, no wait, no redraw).
- `woodcut_draw_sheet`: draws a picture sheet's first image at the position the sheet gives.
- `blank_screen`: clears the screen to black and shows it.

## Careful here

- Reports that change the game: `colony_liberty_report` recomputes each colony's claims and yields (`colony_indian_table`, `compute_colony_parameters`, `compute_colony_yield`), and `colony_military_report` sorts each colony's stack (`sort_stack_by_class`); both are marked as updates (src/port/draw_check.h). `reports_continental` goes on to the Founding Fathers' screen (`show_fathers`) after its key, unless the colony or Europe screen is open. A change to a report can change the game, not only what it shows.
- `pedia_unit` draws a unit by creating a real one (`make_fake_unit_2`, the player's, off the map) in the unit table and deletes the last unit at the end; it returns at once when the table is full. Keep the pair, and nothing between them may add or remove units.
- The pure draws: `report_page_done` (a static helper) ends every page; inside `reports_draw` it throws when the page asked for is drawn, so what follows a page never runs there. A new page must end in it. `reports_foreign`'s message asks the player only when `draw_may_ask()`.
- `score_report` with `draw` 0 still draws the Continental Congress line and, after the intervention, the bells line onto the screen's port (without showing them), and a unit whose icon is not a plain colonist's is counted with the specialty of the one counted before it; both as the original computes them.
- `Fame` turns the water's animation off and gives it back only when it shows its screen: its early returns (no score, no rank, not shown, already scored) leave it off. Its `(int16_t)(mult * score)` wraps at 16 bits.
- The Colonopedia keeps its backdrop in `g_europe_port`, the Europe screen's port (`pedia_backdrop`, `pedia_text`, `pedia_list_draw`): its contents are lost after the Colonopedia.
- DOS_LOCAL locals (stored in the original's memory): in almost every function here, among them `pedia_terrain` (many), `pedia_menu`, `pedia_list_sort`, `pedia_cell_hit`, the reports' text buffers and `reports_labor`'s cell arrays, `score_report`, `Fame`, `HallOfFame`'s records, `FinalScore`'s entry, `woodcut_show`'s buffers and palette; never move, reorder or remove them.
- `woodcut_show`'s drawing (the static `woodcut_draw`) builds a title with the year in front and then overwrites it with the title alone: the plate shows only the title, as in the original.

## Calls and callers

- Calls: ui (the texts and popups, string building, wait for a key, the input loop), colony (specialties, jobs, yields, finding a colony), gfx (icons, text, rectangles, lines, palette fades), view (unit and colonist icons, a colony's fort, `main_screen_redraw` after a woodcut), data (pictures, the picture pool, the game's texts), politics (names, treaties, Founding Fathers, `show_fathers`), units (the stack at a colony, the fake unit), sound (the woodcuts' moods and tunes, Fame's tune), lib, natives (a tribe's anger), port (`draw_may_ask`, `villages_burned`), map, europe (prices, `set_europe`).
- Called by: colony (the colony screen's F-keys and its links into the Colonopedia), europe (the same in Europe), ui (the map's menus), combat (woodcuts), start (the Hall of Fame, `blank_screen`), turn (`FinalScore`, the woodcuts), politics (a Founding Father's page), units, map, ai, natives (woodcuts).

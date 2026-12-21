# Playing OpenCol

How to use what OpenCol adds to *Sid Meier's Colonization*. Starting it for the first time is in
the [README](../README.md); what changed in each release, with pictures, is in the
[CHANGELOG](../CHANGELOG.md); why OpenCol works this way is in [VISION.md](VISION.md).

- [Starting OpenCol](#starting-opencol)
- [Your saved games](#your-saved-games)
- [Settings](#settings)
- [On the map](#on-the-map)
- [Bugs fixed for everyone](#bugs-fixed-for-everyone)
- [Rule options](#rule-options)
- [The map editor](#the-map-editor)
- [From the command line](#from-the-command-line)
- [Reporting a problem](#reporting-a-problem)

## Starting OpenCol

The first time, OpenCol asks for your game's folder: the one with `VICEROY.EXE` in it, or a
folder above it. Put OpenCol into your game's folder, or start it there, and it plays that copy
without asking. To use another copy later, see `OPENCOL.INI` below, or start it with
`--game FOLDER`.

On Linux OpenCol cannot ask: put it into your game's folder (the one with `VICEROY.EXE`; in the
GOG version, `COLONIZE`) and start it there, or start it with `--game FOLDER`. Without either it
says so and stops.

On macOS, instead of right-click > *Open* the first time, you may run
`xattr -dr com.apple.quarantine .` in Terminal, in OpenCol's folder.

## Your saved games

OpenCol keeps everything it writes in its own folder, the one the program is in: your saved
games in its `saves` folder, the maps you make in its `maps` folder, and its settings
(`OPENCOL.INI`) and its log beside the program. Each copy of OpenCol is on its own, so two copies can
play two different copies of the game, and a copy on a USB stick takes everything with it. Put
OpenCol where you can write (not in `Program Files`); if it cannot write to its folder it says so
and stops.

OpenCol 0.7 kept its games and maps beside the program; the first start moves them into `saves`
and `maps`.

OpenCol saves a game as `COLONYnn.SVX`. The 1994 saved games already in your game's folder,
from the original or an earlier OpenCol, are in the list to load too, marked **(1994)**; saving
one again writes it to OpenCol's `saves` folder as an `.SVX`, and the 1994 file stays as it was. At the
end of the list, **Import 1994 save...** loads any other `.SAV` there. A slot OpenCol cannot load
says why: **(NEWER OPENCOL)** for a game saved by a later version, **(DAMAGED)**, or **(NOT A
SAVED GAME)**.

Load Game and Save Game show the slots on a page of their own. Up and Down, or the pointer over a
row, choose a slot; Enter or a click takes it; Esc leaves. Beside the list, the chosen saved game
shows a small map, as your nation knew it when you saved, and under it your leader and nation,
the difficulty, the season, year and turn, your colonies, your gold, and when the file was saved
(its date and time on your computer). Games saved in 1994 or by an
OpenCol before the save browser have no map (a box says so) but show the rest. To have the
original's list of lines instead, turn off **Show each save's map and facts** in Settings >
Saves.

`OPENCOL.INI` is a text file you can read and change while OpenCol is closed: its settings are in
sections (`[Display]`, `[Sound]`...), one `name = value` a line, each explained by the comment
(`;`) above it; a setting shown after a `;` is off until you take the `;` away. To use another copy
of the game, delete the `game = ` line in `[Game]`, and OpenCol asks again.

If you put OpenCol into the game's folder, its saves and settings are written there too, beside
the game's own files.

## Settings

Open **Settings** from the main menu, or from the GAME menu while you play. **Display** has:

- **Screen Size**: how much of the map you see. The original's 320 x 200 shows 15 x 12 squares;
  640 x 400 shows 35 x 24, 800 x 600 shows 45 x 37, and so on, or **Fill the window**. The
  sidebar lists more of a stack too.
- **UI Scale**: how big everything is on your screen, 1x to 6x: the map, the sidebar, the text.
  If the sidebar's text is too small to read, raise it, then zoom the map out with the wheel.
- **Screens**: whether the colony, Europe, the reports and the other full-screen pictures open
  in a window over the map (they keep the original's size) or on their own.
- **Pixels**: square, or as tall as a 1994 monitor showed them.
- **Stretch**: off, the picture keeps whole pixels and black borders fill the rest of a large
  window; on, it fills the window (its shape kept), the pixels kept sharp.
- **World View** (on at first): the map is drawn whole and shown through a camera. It pans by
  the pixel and zooms by any amount at the pointer (the wheel, or a pinch and two fingers on a
  Mac), and fills the window to its edges, half squares included. The game underneath still
  moves its view by squares, as the original's does; off, the map is shown as the original
  showed it. The map stays where you put it, and moves only when the active unit, or the square
  you chose on the minimap, is off the screen or near its edge.
- **Outside the Map**: what the World View shows past the map's edges, the original's wood or
  black.
- **Follow the Active Unit** (off at first): the World View centres on the active unit each time
  it is chosen or moves, even when it is already on the screen.

OpenCol starts filling the window: a larger window, or full screen, shows more of the map, with
no black bands beside it. Until you choose a UI Scale, it is the largest that leaves the screen
at least 360 game pixels tall (2x on a laptop or at 1920 x 1080, 3x at 2560 x 1440). It
remembers what you choose; Screen Size 320 x 200 is the original's screen. **Sound** has:

- **Music** and **Sound**: the volume of the music and of the sound effects, from Off to 100%.
  Move them with Left and Right, or click and drag along them; the music changes as you move it.
- **Background Music**: checked, music plays all the time; unchecked, only when something happens.

They take the place of the original's Sound Options, and they are yours, not a game's: every
game, new or loaded, plays with them. **Input** has:

- **Scroll at the window's edge**: rest the pointer at the edge of the window (or of the screen,
  full screen) and the map moves that way (gliding in the World View, a square at a time
  without it), at the **Edge scroll speed** you choose, 1 to 10.
- **Middle button drags the map**: hold the middle button and move the mouse; the map follows it.
- **Left button drags the map**: in the World View, drag the map with the left button too. A drag
  that starts on the active unit is still its go-to drag, and a click is still a click. Off, a
  left button held on the map for a moment is the original's go-to drag, wherever it starts.
- **Wheel zooms the map**: a notch away from you is the VIEW menu's Zoom In, towards you Zoom Out.
- **Show go-to routes**: the route a unit will take, drawn on the map (see *On the map* below).

All five are on at first. Without the World View the edge, the middle button and the wheel move
the map as a click on the minimap or the VIEW menu does. Over a long list or report the wheel scrolls the list instead.
**Interface** holds the original's Game Options and Colony Report Options, and OpenCol's
**Village Notes**, **Action Cursors**, **Congress Details**, **Turn Report**, **Combat
Analysis**, **Colony Names** and **Route Ended** (all described under *On the map*; the Turn
Report is off at first, the others on). **Saves** has the
original's Autosave (which saves the game every turn, and every ten years in a second slot) and
**Keep the last 10 turns' autosaves**: each turn's autosave is kept besides, so you can go back
up to ten turns; and **Show each save's map and facts**, the save browser (on at first; under
*Your saved games*). The game's options are, in a game, that game's; in the main menu, the ones every
new game starts with. The rules are the same at every screen size.

**Quick Save and Quick Load**: on the map, **Ctrl+S** saves the game at once (no questions) and
**Ctrl+L** loads that save. **Load Game** lists it, with the autosaves kept, under **Quick save and
autosaves...**.

## On the map

None of these change the game: they show what the game already knows, and each can be turned
off in Settings.

- **The go-to route**: while you drag a unit to send it somewhere, the squares it will go
  through are drawn on the map, with the turn it reaches each stop, amber where it meets another
  nation and a red cross where it cannot get. A unit already on its way shows its route when the
  pointer rests on it, and a trade route's leg is brown. Yellow marks where something happens:
  boarding or leaving a ship, a Lost City Rumour, a village. Into unexplored land the route is
  the one you would plan from what you have seen, grey under the fog, with a "?" on the target:
  it gives nothing away.
- **The pointer says what a move does**: dragging a unit next to a village, a foreign colony or
  unit, the pointer shows **talk** (a scout's visit, or a battle the game starts with a
  question), **attack**, or **landfall** (a ship carrying passengers onto the shore), in place
  of the original's "TO".
- **Village notes**: once your scout or a colonist has been to a village, the sidebar keeps what
  you were told there: the skill it teaches, the goods it sells and the three it wants, the one
  it badly needs first. A faded good is one the village would refuse today.
- **Village Adviser** (REPORTS menu, or **Shift+F9**): every village you know, with its notes,
  the tribe's mood, a mission and your nearest colony; the ones you scouted first. Click a
  column's name to sort by it, or a village to go there on the map.
- **Founding Fathers**: when Congress chooses the next one, each candidate has a card with his
  face, what he does, and for some of them (Fugger, La Salle, Revere, Pocahontas, Paine,
  Brewster, de Brébeuf, Las Casas) what he would change for you now. The keys are the
  original's; F1 or a right click opens the Colonopedia.
- **Turn Report** (off at first: Settings > Interface): the colonies' messages at the start of a
  turn (food running out, workers idle, a warehouse full) come on one page instead of a
  popup each, the worst first. Click a line to open that colony; REPORTS > Turn Report
  (**Shift+F10**) shows the page again.
- **A die for colony names**: the box that names a new colony has a die left of the name. Click
  it, or press **Tab**, for another random free name from your nation's list, as often as you
  like. The name shown at first is the next one in the list; if you found the colony with
  another name, it is offered again next time. Computer players name their colonies at random.
  **Colony Names: In Order** (Settings > Interface) gives the original's names, in order. Unlike
  the rest of this list, it changes what is saved: the colonies' names.
- **Lists scroll**: the Naval, colony, trade and labor reports, the Village Adviser, the sidebar's
  units on a square and the long popups (the map list, Go to, the trade routes) scroll smoothly
  with the wheel, the scroll bar, the arrow keys, PgUp/PgDn and Home/End, in place of the
  original's pages. Esc leaves a report; OK or Enter goes on to its next part.
- **100 trade routes**, not the original's 12: the 12 was the 1994 program's memory, not a rule.
  Past 12 the list scrolls.
- **Route ended**: when a wagon train or ship stops following its trade route because it can go
  no farther, the line at the top of the screen says which unit, where, and why: "Route ended:
  Wagon Train near Jamestown, way to Plymouth blocked". The reasons are *no way to* the stop,
  the *way blocked* (a unit stands on every square beside it, often a brave on the road), or
  *its next stop is gone*. The route ends exactly when it did in the original; give the unit
  its route again once the way is clear. **Route Ended: Silent** (Settings > Interface) turns
  the message off.
- **Combat Analysis in full** (with the game's own Combat Analysis option on): before a battle,
  every step of both strengths in the order the game applies it, the hidden ones too (the
  difficulty level's bonus and handicaps, a colonist's halving against soldiers, the Crown's
  regulars), then each side's combat strength and the attacker's chance to win. **Combat
  Difficulty** hides the difficulty level's lines; **Combat Analysis: Original** shows the
  original's list.


## Bugs fixed for everyone

A few of the original's bugs are fixed for everyone, not as rule options, because the original
contradicts itself there or loses your units
([VISION.md](VISION.md), *Bug fixes*):

- **Trade routes deliver boycotted goods**: after a Tea Party, a wagon or ship on a route
  unloads the boycotted good at a colony stop, as unloading by hand does; the original carried
  it for good. In Europe it stays aboard, unsold, while the boycott lasts.
- **Ships leave an abandoned colony**: when a colony is abandoned, starves or is disbanded, its
  ships sail out to the sea beside it with their passengers; the original left them on the land,
  where they vanished.

## Rule options

Changes to the original's rules that players may disagree about come as *rule options*. Value
0 is always the original's rule, and every option at 0 is the classic game. Each option's
default is decided with the community, and is said below. There is no menu for them yet:
`OPENCOL.INI` (in OpenCol's folder: *Your saved games*, above) has a `[Rules]` section with a
line for each, its description above it, and 0 (the original's rule) or 1 (on). A new option's
line is added at its default; a line you have set is never changed. Change them while OpenCol is
closed:

    [Rules]
    custom-house-obeys-boycotts = 1
    ai-loads-what-it-plans = 0
    colonists-may-leave-stockades = 0
    passengers-stay-aboard = 0
    hammers-and-bells-carry-over = 1
    pioneers-plant-forest = 0
    raised-limits = 1
    colonies-after-independence = 1
    europe-after-independence = 1
    traderoute-unload-cap = 0

A `rules = ...:1,...` line from OpenCol 0.7 is made those lines at the next start.

- **custom-house-obeys-boycotts** (on at first): your Custom Houses keep a good Parliament
  boycotts in store, and sell it again once the boycott ends (the arrears paid, or Jakob Fugger). The Custom
  House list marks those goods "(Boycott)". After the Declaration there are no boycotts to obey.
- **ai-loads-what-it-plans** (off at first): a computer player's ship or wagon train loading in
  its colony leaves the horses it needs for breeding, 100 tools and muskets, and some food, as its plan
  says; the original takes up to 100 of the good whatever it planned.
- **colonists-may-leave-stockades** (off at first): a stockade, fort or fortress no longer keeps
  3 colonists in your colony: they leave as from any colony, and the last one may abandon it, as in FreeCol. The
  original refuses ("We cannot voluntarily reduce below three..."), so a fortified colony can never
  be abandoned. A siege still keeps them in.
- **passengers-stay-aboard** (off at first): each unit at sea sails on a ship of its own. A unit
  boarding at sea takes the first of your ships there with room; one boarding in a colony or on
  Europe's docks goes with the first ship to leave. A ship takes only its own passengers and
  those of no ship, so two ships on one square, or arriving from Europe together, no longer swap
  them, and an empty ship beside a loaded one can be disbanded. In Europe nothing shows which
  ship a unit on the docks is on: choose "Board ship" again and it goes with the first ship to
  sail. The computer players' ships keep their own passengers too. The original's first ship
  to leave takes whoever fits, which also let two ships hand units over at sea.
- **hammers-and-bells-carry-over** (on at first): the hammers a colony makes past what its build
  costs go to the next build, and the bells past a Founding Father's go to the next father.
  Only the last turn's surplus is kept, not hammers stored while the colony waited for tools.
  The original throws them away. Goods past the warehouse's room are still lost.
- **pioneers-plant-forest** (off at first): a pioneer standing on open land that is not plowed
  can plant forest: **Orders > Plant Forest**, or **N**. It takes as long as clearing that
  forest would (half for a Hardy Pioneer) and 20 tools, and the square becomes the forest of its
  land; a road stays. Plowed land is refused, and so is a colony's square. The original never
  lets a cleared forest grow back.
- **raised-limits** (on at first): a game holds up to 2,000 units (1,000 a nation) and 100
  colonies (50 a nation). The original stops at 300 units (200 a nation) and 48 colonies (38 a
  nation), the limits of its DOS memory. The computer players grow up to the new limits too.
- **colonies-after-independence** (on at first): once the War of Independence is won, Build
  Colony (**B**) founds a colony, or joins a unit to one, again. During the war it is still
  refused. The original refuses it from the Declaration to the end of the game ("New colonies
  can't be founded during the War of Independence"), even once the war is over.
- **europe-after-independence** (on at first): once the War of Independence is won and you
  keep playing, your ships can sail to Europe and back again. The original refuses for the rest
  of the game, saying ships cannot sail to Europe "for the duration of the War of Independence"
  even after the war is over. During the war nothing changes.
- **traderoute-unload-cap** (off at first; on is proposed): a trade route unloads at a colony
  only what the warehouse holds; the rest stays aboard for the next stop. The original unloads
  everything, and what is past the warehouse spoils at the end of the turn, with no warning.
  Food is not capped. Unloading by hand is not changed.

The next new game takes those options and keeps them to its end: its saved games
carry them, and loading one plays by them, whatever `OPENCOL.INI` says by then. A 1994 saved game
plays by the original's rules. `OPENCOL.LOG` says which rules each game plays by
("rules (a new game): ..."). A saved game with an option that changes how the game plays (the
second and the fourth to the tenth above) loads only in an OpenCol that has that option.

## The map editor

**Map Editor** in the main menu opens the 1994 editor in the game's window, at its Screen Size.
Beyond the original:

- **A first choice**: a new empty map of the width and height you give, an existing one, or a
  random one made as the game makes a New World, at any size from 58 x 72 to 228 x 228.
- **Undo and Redo** with more steps (Map menu; Ctrl+Z and Ctrl+Y).
- **Map > Resize Map...**: the new squares ocean, the map kept at an edge or centred; Undo takes
  it back.
- **A check of the map** before saving it.
- **Editor > Export Map as PNG**: the whole map as a picture.
- **Editor > Play This Map in Game** starts a game on the map you are editing; in it, **Return
  to Map Editor** (GAME menu, or Esc) goes back to the same map.
- **The mouse as on the game's map**: the wheel zooms at the pointer, the middle button drags the
  map (a middle click centres it), and the map scrolls at the window's edge. **Map > Paint
  Without Shift** makes a click paint and a right click pick up.

**The Place menu** puts more than terrain on the map, one layer at a time (Tab for the next):

- **Terrain** (F5), **Resources** (F6), **Rumours** (F7), **Villages** (F8), **Start Squares**
  (F9) and **Roads** (F10: roads and plowing). Shift-Left places, Shift-Right takes away; - and +
  choose the tribe or the nation, and Shift-Left on a village makes it the tribe's capital.
- **Units**: the unit and its expertise, and whether the nation's own start (its caravel, soldier
  and pioneer) stays or your units replace it; passengers ride in a ship's hold.
- **Start Year...**: the year the game begins.
- **Nations...**: each nation's gold, tax and Founding Fathers in Congress from the start.
- **From a Seed...** fills the resources and rumours as the game would (or type a seed to get a
  layout back); **Clear Layer...** empties one.
- **View > Show All Layers** turns the layers' marks on the map off.

A map without these layers plays as the original does; a map with them plays them exactly, and
the first ships arrive on their nation's start square.

**Your maps:**

- Saved maps go to OpenCol's `maps` folder as `.MPX` files, and the game plays them from there.
- **New Game > America** starts the America map; saving `AMER2` in the editor changes it, for
  OpenCol only, and New Game then shows **AMERICA (edited)**.
- A map from elsewhere (a `.MP`, with its `.MPP` if it has one, or a `.MPX`) goes into the `maps`
  folder too: the editor opens it, and **New Game > Custom Scenario** plays it. Its name may be
  up to 31 characters, where DOS allowed 8 and an extension (`CARIBBEAN.MP` as well as
  `CARIBB.MP`); a longer one the lists leave out.
- A map may be larger than the original's 12,000 squares, up to 228 squares a side; the 1994 game
  cannot play those, and a game on one is saved for OpenCol only.

## From the command line

| Option | What it does |
| --- | --- |
| `--game FOLDER` | play the copy of the game in FOLDER, for this run |
| `--save FOLDER` | keep the saved games in FOLDER |
| `--resolution 800x600` | the Screen Size |
| `--fit` | Fill the window |
| `--scale 3` | the UI Scale |
| `--aspect 4:3` | show the pixels as a 1994 monitor did |
| `--no-sound` | play without sound |

## Reporting a problem

Something that does not work, works differently from the 1995 game, or stops the game: please
[open an issue](https://github.com/OpenCol/OpenCol/issues/new) on GitHub (you need a free GitHub
account). A bug of the original game itself, a rule you would change, a feature you miss: open
an issue too. Check the [open issues](https://github.com/OpenCol/OpenCol/issues) first: it may be
there already, and a comment there helps too.

In the issue, please give:

- **what happened**, and what you expected instead;
- **how to make it happen again**, step by step, if you can;
- **OpenCol's version** (the release you downloaded, e.g. v0.7.0) and **your system** (Windows
  10 or 11, 64- or 32-bit; macOS and which version; Linux);
- **your copy of the game**: Steam, GOG, or another;
- **a saved game from just before the problem**, zipped and dragged into the issue's text box.
  Your saves are the `.SVX` files in OpenCol's `saves` folder (see *Your saved games* above). It is the
  most useful thing you can send: with it, the problem can be replayed exactly;
- **`OPENCOL.LOG`**, beside the program: every run writes one, with what the game said and did.
  If OpenCol stopped on an error, it wrote a `CRASH-...txt` there too and said so: send that
  as well.

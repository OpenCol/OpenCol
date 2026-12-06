# The map editor as a scenario editor (.MPX steps 8 and 9)

**Status:** step 8 built; step 9's start year and nations built; its colonies and tribes planned,
with the questions they need answered (below).

`docs/proposals/svx-mpx.md` decided that an `.MPX` is a scenario as well as a map, and that the
map editor becomes the scenario editor straight away (decisions 11, 16-20). A scenario is a
starting point: a new game starts on it, the player still chooses the difficulty, the nation and
the rule options, and what the scenario leaves out comes from the original's new-game code.

The calls below marked **(proposed)** were made while building, to be confirmed or changed.

## Step 8: roads, plowing and placed units

### What the file holds

| Chunk | Flags | Holds |
|---|---|---|
| `IMPR` v1 | REQUIRED | w*h bytes, row by row: each square's road (`MAP1_ROAD`, 0x08) and plowed (`MAP1_PLOWED`, 0x40) bits, as the feature plane holds them. Written only when a square has one. |
| `UNIT` v1 | REQUIRED | 4 bytes, one per European nation: 1 when its placed units replace its standard start, 0 when they come as well; a count (u16); then per unit 8 bytes: nation u8 (0-3), type u8 (`UNIT_COLONISTS` .. `UNIT_MAN_O_WAR`), job u8 (`jobs.h`, or 0xff for what `create_unit` gives), a byte 0, x u16, y u16. |

Both are layers of the map (`src/port/map_layers.h`), read by the game's and the editor's one
reader (`mpx_read_layers`) and written by one writer (`mpx_from_map`); `tools/ocf.py` writes the
same bytes.

### What a new game does with them

- **Roads and plowing:** after the map is built, each square's bits go into the feature plane,
  which the new game had cleared. A saved game keeps them as any road.
- **Units:** for each European nation in the game, its standard start (a caravel or merchantman,
  pioneers and soldiers, sailing in from the east) unless the scenario replaces it; then its
  placed units, made with the game's own `create_unit`, each with its job. Land units on a square
  of water ride the nation's ship there (`stack_ship`), sentried. They are placed before the
  villages, so a village is never put on them.
- A map with neither plays as before.

### Decided while building (proposed)

1. **Only the European nations' units.** The natives' braves come with their villages, as now.
2. **No cargo, no orders.** A ship or wagon train starts empty; every unit starts with no orders
   (passengers sentried). Cargo and fortified units can be a later version of `UNIT`.
3. **Roads and plowing are the feature plane's own bits.** The editor paints them into its feature
   plane, so Undo, Resize and the view (the game's renderer already draws them) need nothing new;
   `IMPR` is those two bits, written so that a new game keeps them.
4. **Where they go is the game's rule:** a road on any land; plowing on land that is not forest
   (the game clears a forest instead), hills, mountains or arctic; a land unit on land, or at sea
   on its nation's ship while it has room; a ship at sea; never on a village or another nation's
   units.
5. **"Instead of the standard start"** is per nation, off at first.

### The editor

Two more layers in the Place menu: **Roads** (F10) and **Units** (Tab, or the menu).

- **Roads:** the panel chooses Road or Plowed (- and +, or a click); Shift-Left places it, across
  squares in one stroke, Shift-Right takes it away.
- **Units:** the panel lists the nations (- and + choose) with their placed units, the unit to
  place (a click chooses the type, then the expert for those that have one), and whether the
  nation's standard start stays (a click switches it). Shift-Left places one more unit on the
  square, Shift-Right takes the last one away. Units are drawn as the game draws them, with a
  flag in the nation's colour.
- The checks before saving add: a unit on a square the terrain painted since no longer holds.

## Step 9, first part: the start year and the nations (built)

| Chunk | Flags | Holds |
|---|---|---|
| `SCEN` v1 | REQUIRED | the start year u16 (0: the game's 1492), u16 0; then per European nation 12 bytes: what it sets u8 (1 gold, 2 tax, 4 fathers), the tax u8, u16 0, the gold i32, the fathers u32 (bit f: Founding Father f). |

- **A new game** sets the year, and each nation's gold, tax and fathers where the scenario sets
  them; the rest is the new game's. A father given is in the nation's Congress from the start
  (`set_father`, the nation's count, the father's owner), as `give_me_liberty` counts one; what a
  father does once on joining (John Paul Jones's frigate, La Salle's stockades, Pocahontas's
  peace) is not done, since the game has nothing yet for it to act on **(proposed)**.
- **The editor:** Place > Start Year... (1492 to 1800) and Place > Nations...: a nation, then its
  Gold, Tax (0 to 70%) and Founding Fathers (a list, each pick switching one), or All as the game
  gives them. Undo, save and load keep them.
- **Not a decided `.SVX` chunk** **(proposed):** svx-mpx.md decision 16 has a scenario reuse the
  `.SVX`'s chunks, but those are the game's whole records (`NATN` is the 316-byte record); a
  scenario sets a few fields of a game that does not exist yet, so `SCEN` names only those.

## Step 9, the rest: colonies and tribes (planned; questions first)

**Colonies.** The game's own way would be: the founder made with `create_unit` and taken in by
`create_colony`, the standard buildings `perform_orders_build` adds, then each further colonist
made on the colony's square and taken in by `set_job` (as a unit joins), the extra buildings
(`set_building`) and the goods. Three questions decide the rest:

1. **Who works where?** An outdoor job (farmer to fisherman) needs a square around the colony.
   `set_field` claims it -- and on a tribe's land that is the natives' claim, a price to pay or
   their alarm, with popups for a human player. Options: the scenario names each worker's square
   (the claim taken at the start, no price); or only indoor jobs are placed and the outdoor
   workers left for the player or the computer to set; or the game's computer placement
   (`colony_plan`) is run once for every colony at the start.
2. **Land claims and the natives:** does a scenario colony next to a village start with the
   tribe's alarm as the game would make it, or none?
3. **A colony's name:** typed in the editor, or the nation's next name from its list
   (`get_colony_name`) when left empty?

**Tribes** (each tribe's alarm towards each nation, missions, what it has taught) follow the
colonies, as planned below.

## Step 9 as first planned

Each is an `.SVX` chunk's meaning, reused (decision 16), but made by the game's own code at the
start, never copied as a record (svx-mpx.md: "A scenario never copies raw records").

1. **The start year** (and season): one field. The game's turn count starts at 0 whatever the year.
2. **The nation panel:** gold, tax rate, Founding Fathers already joined, the stance towards each
   other nation and tribe. A nation the scenario leaves alone keeps the standard values.
3. **Colonies:** a colony tool -- a name, its nation, its colonists (each with a job and a
   square or building), its buildings beyond the standard ones, its goods. Founded with the
   founding code (`colony_found` and its callers), so the squares' owners, the stacks and the
   counts stay the game's.
4. **The tribe panel:** each tribe's alarm towards each nation, its missions, what it has taught.

Order: 1 and 2 are small and need no new tool; 3 is most of the work; 4 last. Each has rules tests:
a scenario's colony produces and is listed in the reports; the gold and the fathers hold at turn
1; a nation left out gets the standard start; a scenario started twice with one seed gives the
same game.

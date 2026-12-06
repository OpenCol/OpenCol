# Design: Chronicles, a replay of every game

Status: **draft for discussion**. Nothing here is implemented. The aim is to agree on what a
replay *is* for a Colonization player. How it works inside the port, and the work in order, is
[replay-plan.md](replay-plan.md), which revises decision 1 and the tiers below.

## The idea in one paragraph

Every game you play writes a **chronicle**: a small file on disk that holds the game turn by
turn. It is written automatically and needs no setup. When the game ends, by victory, defeat,
retirement or the year 1850, the chronicle is sealed and appears in a **Chronicles** library,
reachable from the main menu and from the Hall of Fame. Opening one shows the New World from your
first landfall to the last turn: a time-lapse map, the story as it happened, graphs of every
nation, and the option to **take command from any turn** and play it differently.

## Why players want it

| Who | What they get |
|---|---|
| The player who just finished a 300-turn campaign | A memento. Watching 40 hours collapse into two minutes of a map filling with colonies is the payoff Colonization never gave. Civilization (1991) ended with exactly this kind of replay; Colonization has only the score screen and the Hall of Fame. |
| The community (Discord, forums) | One file to share: "how I won on Viceroy with eight colonies". Others can watch it, read the graphs and branch from any turn. |
| The learner | Watch the AI expand, see when the King raised taxes and how strong the Royal Expeditionary Force was at the declaration. |
| The OpenCol developers | A bug report with a chronicle attached contains the save from every turn before the bug. With the exact track (tier 3) it also reproduces the bug. |
| The "what if" player | Every turn is a save. "Take command from 1702" turns a lost war into a new game. |

## Design decisions

### 1. Record the state of each turn, not only the input

There are two ways to build a replay:

- **Input log.** Store the seed and every key and mouse event, then re-run the game. The files
  are tiny and the replay is exact. But the log needs the exact same build of the game, it can
  only start at turn 1, and seeking to 1750 means simulating every AI turn before it, which takes
  minutes. It also depends on the clock: the original reseeds `rand()` from the BIOS clock in
  about 24 places, and `opencol` (the SDL build) runs on the real clock by default. The input
  recorder that exists today (`OPENCOL_RECORD`) requires `--virtual-clock` and a `--seed` for
  this reason.
- **State snapshots.** Store the saved game at every turn. A Colonization save is about 35 KB
  (`tests/scenarios/_DECLARE.SAV` is 35,689 bytes) and consecutive turns differ little.
  Any turn can be opened instantly. The format is the 1994 save format, which every OpenCol
  version must keep reading anyway, so old chronicles keep working after updates and after
  rule fixes.

~~Decision: snapshots are the chronicle.~~ **Revised in [replay-plan.md](replay-plan.md):** the
input log is recorded always and is the truth, and the snapshots are its index. Re-simulation
measured at about 100 turns a second, not minutes, and a hash per snapshot lets any build
check how far it can replay a log exactly, so no build has to be pinned.

### 2. Recording is always on, and the library shows only finished games

A game does not know in advance that it will be finished, so the journal is written from the
first turn of every game. The library then sorts what it has:

- **Sealed**: the game reached a final score (`FinalScore`): independence won, defeat (no
  colonies by 1600, or the REF winning), retirement, or the end of time.
- **Unfinished**: the player quit or loaded another game. These are hidden behind a filter and
  pruned automatically (default: keep the 20 most recent), so the replay folder never grows
  without limit.

The original lets the player keep playing after the score ("SCORED" dialog). The chronicle then
stays open, and the turns after the score become an **epilogue** chapter.

### 3. One turn = one snapshot, taken when the human gets control

The snapshot is taken at the moment the human player's turn begins, after all the AI nations
and the natives have moved. That is the state the player actually saw and acted on. "Turn 112,
Spring 1650" in the viewer then means the same thing as in the game.

Optional, for smoother playback: a light snapshot of unit positions only after each nation's
phase (the unit table is 28 bytes per unit). The viewer animates units between those positions.
The full save is still written once per turn.

### 4. Saves, reloads and branches

Players reload. A chronicle that pretends they did not would be a lie, and one that shows every
reload would be noise. So the chronicle is a **tree**:

- Every snapshot has a parent.
- When the player loads an earlier save of the same game, the journal records a **branch
  point**. The turns after it belong to a new branch.
- The viewer shows the **line that reached the end** by default. Abandoned branches are
  available ("show the roads not taken") as faint markers on the timeline.
- A game finished with no reloads earns an **Unbroken** seal in the library. It costs nothing to
  compute, and it is the kind of badge a community likes to show off.

How does a loaded save find its journal? When the game writes `COLONYnn.SAV`, the recorder notes
the file's hash next to the journal ID and turn in an index file in the replay folder. When a save
is loaded, its hash finds the journal. A save the index does not know (one from the original
game, or from a friend) starts a new chronicle that begins "from a saved game, Autumn 1623".
The save files themselves are never changed, so they stay compatible with the original.

### 5. The recorder only watches

OpenCol's contract is that the port plays exactly like the original, which the lockstep gate
proves. The recorder must not change that:

- It reads game memory and never writes it. It draws no random numbers and shows no popups.
- It writes outside the game's own files: no extra fields in the `.SAV`, and nothing in
  `HALLFAME.DAT`. The link from a Hall of Fame entry to its chronicle is kept in OpenCol's own
  index, keyed by the entry's contents (leader, nation, year, score).
- The gate runs its lockstep recordings with the recorder **on**, so a recorder that disturbs the
  game turns the gate red.

## What the player sees

### Where chronicles appear

1. **The final score.** After the score and Hall of Fame screens, a new prompt: *"Your chronicle
   has been written. Review it now?"*
2. **The Hall of Fame.** An entry with a chronicle carries a small book icon. Selecting it opens
   the chronicle.
3. **The main menu**, under OpenCol's additions: *View a Chronicle*. This opens the library:
   leader, nation, difficulty, final year, score, outcome, the Unbroken seal and the date played.
   Sorting and filtering are by those columns.
4. **Opening a file directly.** Dropping a chronicle on the window, or running
   `opencol --chronicle FILE`, opens it. This is how a shared chronicle is watched.

### The viewer

A single screen in the game's own style (wood panel, the game's fonts), with four views over
one shared timeline.

**The timeline (always visible).** A scrubber across the bottom from the first landfall to the
last turn, marked with event icons: Founding Fathers, wars, the declaration, colonies lost.
Controls: play/pause, speeds of 1, 4 and 16 turns per second, step one turn, and jump to the next
event. The year and season are shown large, as on the game's status panel.

**Map (the time-lapse).** The whole New World at minimap scale, each nation's land shaded in its
colour. Colonies appear as they are founded and grow with their population. Native settlements
fade as they are destroyed. Events appear as short captions over the place where they happened:
*"1634: Jamestown founded"*, *"1702: the Spanish take Havana"*. This is the two-minute movie and
the default view.

**Turn (the game's own map).** Any turn shown at full size, drawn by the game's own map renderer
from that turn's snapshot. You can scroll freely. Hovering over a colony or unit shows what it
was: size, buildings, production, cargo. Because the snapshot is a complete save, this view
renders exactly as the game did at the time.

**Graphs.** Every nation over time, the four Europeans and optionally the King: colonists,
colonies, gold, tax rate, rebel %, Liberty Bells, military strength, Founding Fathers, score.
The graphs come from data the save already contains, so they need no extra recording.

**Story.** The chronicle as a history book written in the game's voice. Sources: the events
derived from the snapshots, plus the game's own message texts as the player saw them (see
*Events*). Example: *"In the Spring of 1650, as the Crown raised the tax to 14%, the colonists of
Plymouth held a party and threw the furs into the harbour."* Exportable as plain text or HTML for
sharing on a forum.

**Fog of war.** A toggle on every view:
- *As you saw it* (the default): the player's own visibility from that turn's snapshot.
- *Revealed*: the whole map, which is safe because the game is over.
- *As the Dutch saw it*: any nation's visibility.

### Take command from here

From any turn: *"Take command of the colonies in 1702?"* This starts a new game from that
turn's snapshot. The new game writes its own chronicle, linked to its parent, so the library can
show "branched from *Peter Minuit's Dutch, 1702*". This turns the chronicle into a tool: a
"what if" sandbox, a training ground for hard situations, and a way to share challenge
positions ("hold New Amsterdam against this REF").

## Events

Events are what make a replay readable. They come from two sources, and neither changes the
game:

1. **Differences between consecutive snapshots.** These are facts and are reliable, which makes
   them good for timeline markers:
   - colony founded, abandoned, captured or grown past a threshold, and a stockade, fort or
     fortress built;
   - a native settlement destroyed or a mission founded;
   - a Founding Father joined (the nation's father flags);
   - the tax rate changed, a boycott;
   - first contact, war or peace (the relation tables);
   - the declaration of independence, the REF landing, independence won;
   - a nation eliminated, a large gold change (a lost city's treasure, a treasure train).
2. **The game's own messages.** Every popup the player sees is a key in the game's text files
   (`KINGTAX`, `WINNING`, `LOSENOCOLONIES`, ...) plus the names filled into it. Logging the key,
   the names and the turn lets the Story view quote the game word for word. This is flavour, and
   the list of keys worth keeping is curated.

## The file

One file per game, `replays/YYYY-MM-DD HHMM Leader, Nation, Difficulty.ocr`, in the folder where
the game keeps its saves.

It is a sequence of chunks, like PNG: each chunk has a type, a length, a payload and a CRC. A
reader skips chunk types it does not know, so later versions can add tracks without breaking old
viewers.

```
"OCHR" magic, format version
HEAD  game id (random 128 bits), OpenCol version, rule options in force,
      start (new world / America / custom map / loaded save), leader, nation, difficulty, date
SNAP  snapshot id, parent id, turn, year, season, full|delta, compressed save bytes
UNIT  (optional) unit positions after one nation's phase
EVNT  turn, event type, arguments          -- derived on write, can be recomputed
TEXT  turn, message key, filled-in names   -- the game's own words
BRCH  branch point: from snapshot id, the save that was loaded
INPT  (tier 3) the input log between two snapshots, with every clock read
FINL  the Hall of Fame entry, the score breakdown, the outcome
INDX  footer: offsets of every SNAP (can be rebuilt by scanning)
```

- **Append-only, crash-safe.** A turn is appended and flushed when it is taken. A crash or a
  forced quit loses at most the current turn, and a file without `INDX` is still readable.
- **Deltas.** A full snapshot every 10 turns. The turns between store the XOR against the
  previous snapshot, compressed, which is mostly zeros. Estimate, to be measured: 2 to 5 KB per
  turn, so 1 to 2 MB for a full 300-turn game. If that holds, size is not a concern.
- **Rule options belong in the header.** OpenCol's planned fixes come behind options and change
  mechanics. A chronicle records which were on. "Take command from here" restores them, and the
  library can show "original rules" as a badge.

## Tier 3: the exact track

(Always recorded since [replay-plan.md](replay-plan.md); what follows is what it gives.)

When the input log is recorded alongside the snapshots, together with every clock read so that
the reseeds replay exactly:

- **Watch every move.** The viewer re-simulates from turn N's snapshot to turn N+1 and shows
  each unit move, battle and popup as they happened. This is a true replay, not an
  interpolation.
- **Verification.** Re-running the log from the first snapshot must reach the final snapshot's
  state. That makes a chronicle *proof* of a game, for community ladders and challenge seeds.
- **Bug reproduction.** The issue template can ask for a chronicle. The turn before the bug,
  plus the input that triggered it, is the repro.

It costs build pinning (the log replays only on a build with identical rules) and the clock work.
The OPENCOL_RECORD recorder and the lockstep tooling already do most of it, so this tier is
cheaper here than in most games. It is still optional for 1.0.

## Phases

| Phase | Delivers | Player value |
|---|---|---|
| 1. Journal | Recorder (one snapshot per turn, deltas, branches, sealed on `FinalScore`), the replay index, and a CLI: `opencol-chronicle info FILE`, `extract FILE TURN > COLONY07.SAV` | Every turn of every game can be loaded. Bug reports carry history. |
| 2. Time-lapse | Library screen, the Map view, the timeline, events from diffs | The two-minute movie at the end of a game. |
| 3. Depth | Graphs, the Story view and its export, Hall of Fame link, Take command from here, fog toggle | The chronicle becomes a tool, not only a memento. |
| 4. Exact | Unit tweening, the exact track, verification, export of the time-lapse as a GIF or video | Watching every move, proof of play, shareable clips. |

Phase 1 is small and useful on its own. It can ship long before any viewer exists.

## Open questions

1. **Names.** "Chronicle" fits the period and differs from "save". Alternatives: "Journal",
   "Ship's log", "Annals".
2. **Main menu.** The original's start menu is part of the contract. Do OpenCol's additions get
   their own menu item, a key, or a submenu reached from the Hall of Fame only?
3. **Retention.** Keep every sealed chronicle forever (they are small), and prune only
   unfinished ones?
4. **Branches in a shared file.** Strip abandoned branches on export to keep shared files small
   and private, or keep them, since the reloads are part of the honest story?
5. **Graphs of the AI.** Showing every nation's numbers is a strategy tool. Should it be gated
   behind *Revealed*, as fog is?
6. **Tier 3 by default?** If the clock work is cheap, recording the exact track always (it is
   tiny) makes every chronicle verifiable at no cost to the player.

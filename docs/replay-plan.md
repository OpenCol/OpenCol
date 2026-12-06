# Plan: replays

Status: **design, for discussion**. Nothing here is implemented.

[replays.md](replays.md) describes what a player gets: the *Chronicles* library, the viewer,
the events, the file's chunks. This plan describes how it works inside the port, what it rests
on, and the work in order. Where the two differ, this plan revises the draft (decision 1 below).

## In one paragraph

OpenCol can already replay a game exactly. The lockstep gives the port a key script, and the
port plays the original's game to the byte. A replay applies the same idea to a game a person
played on the real clock. Everything the game took from the host is written down as it happened:
the keys, the mouse, the timer's interrupts, the time of day, and the files it read. The port
can then run the game again and reach every state the player saw, every AI move and every battle
included. Beside that **input track**, a **turn track** keeps one snapshot per turn. It lets a
viewer jump to any turn at once, and it keeps a replay readable after a later version has
changed the code.

## What it rests on

Measured on main (43bca40, `build/cmake`, RelWithDebInfo -O2, Apple silicon):

- **Re-simulation is fast.** `opencol-headless --seed 4660 -D -C:N` (the debug demo, four
  computer players) played 360 turns, to 1726 with 259 units, in 3.2 s. Replaying a game from its
  first turn is a matter of seconds. The draft assumed minutes.
- **A turn's snapshot is small.** A saved game is about 35.6 KB, and 12 KB with zlib. Compressed
  against the previous turn's (`zstd -19 --patch-from`), a late-game turn takes **2.6 KB**, so a
  300-turn game is about 1 MB. A plain XOR delta does not help (13 KB): `delete_unit` compacts
  the unit table, so the records shift between turns.
- **The test switches record a test, not a game.**
  - `--seed N` makes every reseed (`random_seed_now`, called by `random_activate` in about 25
    places) restart `rand()` from the same value. That pins the game for the lockstep, and it is
    not how the game plays.
  - `--virtual-clock` stops the timer's interrupts, so the music stops and every wait ends at
    once.
  - `OPENCOL_RECORD` (sdl.cpp) needs both. It stays what it is: a way to make scripts the
    *original* can replay in DOSBox-X.
- **Real time reaches the game's state** in these ways:
  - the tick reads (`lib/time.cpp`), which feed the reseeds, `g_seed_base` and the demo's timer;
  - the timer's interrupts, applied at the polling places (`run_timer`): they change the counters
    in the data segment and call the timer's hook, which is game code;
  - the time of day: `msc_time`, and the BIOS day count that sdl.cpp sets from the host's clock
    at start (0040:006C);
  - the retrace bit (port 3DA), which the window backend derives from `backend_now_us()`;
  - the number of passes a waiting loop makes before a key arrives, which decides at which poll
    the key is seen;
  - **the sound driver**, which runs on the audio thread (`soundcard.cpp`), on the port's memory,
    at the rate of the samples it makes. Whatever the game's thread reads of its state depends
    on the host's audio timing.

  None of this is a problem for the lockstep (headless, virtual clock, no sound). All of it is
  for a replay of a game played in the window.

## Decisions

### 1. The input track is the truth; the turn track is an index

This changes the draft's decision 1. The draft made the snapshots the chronicle and the input log
an optional "tier 3", for three reasons: the log needs the same build, it can start only at turn
1, and seeking means re-simulating. The measurements above remove the third, and the hash chain
(decision 4) answers the first. Recording the inputs always, and treating the snapshots as an
index of them, gives:

- **every move, not an interpolation:** the AI's turns, the battles and the popups are re-run,
  not guessed between two snapshots;
- **a bug report that reproduces:** a crash, a hang or a wrong rule comes with the run that
  produced it, and `opencol-headless --replay FILE` runs it again under a debugger;
- **proof of play:** re-running the inputs must reach every recorded snapshot.

The turn track is still recorded live, because it is what makes a replay last:
- the viewer's time-lapse, graphs and story read it without running the game;
- a version that can no longer re-run the inputs exactly still shows every turn;
- *Take command from here* can start from it on any version.

### 2. Record at the host boundary, not the player's actions

| Approach | Why not |
|---|---|
| Snapshots only (the draft's tiers 1-2) | Shows turns, not moves. Reproduces no bug. Proves nothing. |
| Log the player's orders ("unit 12 moves north"), as many strategy games do | It would hook hundreds of the 1994 UI's paths, and the AI, the clock and the reseeds would still have to be pinned. It is not exact. |
| Pin the seed and the clock, as the tests do | Not the game: no music, no waits, every reseed the same. |
| **Log every value the host gives the game** | Chosen. The port is deterministic given those values (the lockstep proves it every day), the boundary is narrow (`backend.h` plus a few port calls), and an exact replay follows from it without any knowledge of the game. |

### 3. A session is one program run; a chronicle is one game

Re-simulation can only start where a run starts: at program start. The game's call stack is
native, not in the 1 MB, so a memory image cannot be resumed in the middle of a turn (but see
*Machine keyframes*). So:

- **A session** (`replays/sessions/ID.ocs`) is the input track of one run of `opencol`, from
  its start. Everything that run does is in it: the menus, several games, loads.
- **A chronicle** (`replays/ID.ocr`) is one game. It holds the turn track and a list of
  *segments*: which session, from which poll to which, played which turns. A game played over
  three evenings is three segments in three sessions. A load is a branch (the draft's tree).
- **Share** writes a chronicle with its segments' sessions inside, as one file.
- A session that no chronicle refers to is deleted when the program exits, for example a run
  that only visited the menus or the map editor.

### 4. Replays check themselves: a hash chain, not a pinned build

At every turn snapshot the recorder also stores a **state hash**: the same state that
`tests/golden/golden.py` hashes. That is the data segment outside `tests/oracle/mask.txt` and the
stale pointers, the map's planes, the far data segment and the count of `rand()` calls. A replay
re-runs the session and compares its hash at each turn:

- **equal all the way:** the replay is exact; every move can be shown and the game is proven;
- **different from turn N:** this build plays differently (a later fix, a different compiler,
  a hidden host input). The viewer shows moves up to turn N and turns only after it, and says so.

So a replay is never refused for coming from another version. It shows as much as can be shown.
A Classic game keeps replaying on later versions for as long as they keep the original's rules,
which the gate keeps proving.

### 5. The recorder only watches

This is the draft's decision 5. The recorder does not write the game's memory, draw random
numbers or show anything. It writes nothing into `.SAV` files or `HALLFAME.DAT`. Its hooks only
read. The gate runs the lockstep with the recorder on.

### 6. Seeking re-runs the session

To show turn 200, the port re-runs the session headless to turn 200 (no screen presented, no
waits) and then shows it. At 100 turns a second this needs no keyframes. One cost is unknown: a
human's turn re-runs every pass of the game's waiting loops (see *Measure first*). Keyframes come
only if that measurement asks for them.

## The boundary

Every value the host gives the game passes through **one layer**, `src/port/replay.{h,cpp}`,
between machine.cpp (and the other port files below) and the backend. While recording, it
passes each value through and logs it. While replaying, it returns the logged value and never
asks the host.

| Channel | Where it comes from today | What is logged |
|---|---|---|
| Timer | `run_timer`: the interrupts due since the last poll, from `backend_now_us()` | the count, at the polls where it is not 0 |
| Keyboard | `backend_key_peek` / `backend_key_read` | each key, with the empty peeks before it (the script's `0xSSAA@N`) |
| Mouse | `backend_mouse`, `backend_mouse_moved` | buttons and position when they change, with the reads before (`mouse@X,Y,B,N`) |
| Retrace | `backend_input_status` (port 3DA, from the host's clock) | bit 3's changes, with the reads before |
| Time of day | `msc_time` (`platform_wall_time`), sdl.cpp's day count at start | each value read; the day count in the session's header |
| Files | `dos.cpp` / `msc.cpp`: reads from the write folder (saves, `HALLFAME.DAT`), directory listings, `stat` | each file read, embedded once by content hash; each listing and size as returned |
| Game folder | `VICEROY.EXE` and the data files | their hashes in the header; a replay needs the same game |
| Sound | the driver's state as the game's thread sees it | the values the game's thread takes from the driver (see *Sound*) |
| Display | Screen Size, UI Scale, `--fit`, `--resolution` | the settings in the header; a change from a window resize (with `--fit`), as an event at its poll |
| Rules | OPENCOL.INI's `rules=` (rules-plan.md) | the options in the header; after that they travel in the saves, which are embedded |
| Map editor | `backend_mapedit` | its result and the map file, embedded. The editor's own session is not replayed: the viewer shows "the map editor was open" |

**The format extends the key script that exists.** Each channel is a stream of *(calls since the
channel's last entry, value)*, so an entry costs nothing while nothing changes. The streams are
written in chunks of about one second of play, each chunk flushed when it closes. A crash loses
at most that second, and the file up to the crash still replays up to the crash.

**Strict mode, for finding a missed input.** Each chunk also carries a rolling hash of the order
of the boundary calls (channel and caller). `--replay FILE --strict` compares it at every call
and stops at the first call that differs, naming its callers (`mem_callers`), as
`PORT_TICKLOG` does. A host input the layer does not know about shows up there as a divergence.

### Sound

The driver runs `ASOUND.COL` in libx86emu on the audio thread, at its rate in the samples it
makes. The game's own calls into it (init, control, stop) come from the game's thread. Two
things have to be established before sound is recorded:

1. **The seam.** Every place the game's thread reads something the driver wrote: return values
   of its calls, and any cell of its memory the game reads directly. Each is logged. If the game
   reads driver memory directly, that read goes through a port function first, so there is one
   seam.
2. **Allocation stays the same.** Loading the driver shifts the DOS blocks by 46 KB. A replay
   loads it exactly as the recording did, but in headless replay its audio side does not run,
   and its block is masked in the state hash.

Until both are done, a session records with sound **off** in its header, and the viewer replays
it silent. Watching a replay with music is a later step: the driver runs for the speakers, and
the game reads its logged values.

## The turn track

**When.** A snapshot is taken when the human's turn begins, after every AI nation and the natives
have moved (turn/game_loop.cpp, where `GameBrains.awaiting_human` is set). It is also taken when
a game is loaded (a branch point), at the final score, and when the session ends.

**What.** Each snapshot holds:
- the saved game's image;
- the state hash (decision 4);
- turn, year and season;
- the poll count in the session, so that watching can seek to it.

**The image without running the game's code.** `save_game` writes through the game's stdio,
whose buffers live in the data segment, so calling it would change the state the replay
compares. A port-side `save_image(buf)` reads the records in `save_game`'s order and touches
nothing. A gate step proves that its output equals the file `save_game` writes, byte for byte,
at every save of every recording.

**Compressed against the previous snapshot**, with zstd and the previous image as dictionary
(2.6 KB a turn, measured above), with a full image every 25 turns for random access.

**Events.** Two kinds:
- Most events are derived after recording, from the differences between snapshots (the draft's
  list: colonies, fathers, wars, tax, the declaration). Code for them is never in the game.
- One read-only hook in the message popup logs the text key and the names filled into it, for
  the Story view.

## The files

Both files use the draft's chunked format: a type, a length, the payload and a CRC; an unknown
type is skipped; append-only; and the index at the end can be rebuilt by scanning.

    session  .ocs   "OCSE" version
      HEAD   session id, OpenCol version and commit, compiler, game files' hashes,
             arguments, settings, rule options, sound on/off, BIOS day count at start
      FILE   content hash, name, bytes         -- every file read from the write folder
      INPT   one second of channel streams + the call-order hash
      MARK   poll, what happened: game started/loaded/saved, game id, turn
      END    poll count, how the run ended (exit, crash signal)

    chronicle  .ocr  "OCHR" version
      HEAD   game id, leader, nation, difficulty, rule options, start kind
      SEGM   session id, from poll, to poll, first and last turn, parent segment (branches)
      SNAP   turn, year, season, session poll, state hash, image (full or against the previous)
      TEXT   turn, message key, names
      FINL   the score, the outcome, the Hall of Fame entry
      SESS   (in a shared file) a whole session, embedded
      INDX   offsets of every SNAP

The files live in `replays/` in OpenCol's own folder (`backend_own_dir()`, the program's, beside the saves). A
game id travels in the saves' ORIGIN record (rules-plan.md), so loading a save finds its
chronicle. A save from the original game, or one without an ORIGIN record, starts a new
chronicle.

**Sizes, estimated.**
- Turn track: about 1 MB per 300 turns.
- Keys and mouse: a few bytes per action.
- The timer is the largest stream: up to 608.8 interrupts a second fall at distinct polls, about
  1-2 bytes each, which is 2-4 MB an hour before compression.

If the measurement confirms that, the lever is to apply the interrupts in whole game ticks
(60.9 a second) in `opencol`, which cuts that stream about ten times. It changes only how finely
`fast_ticks` advances between the game's ticks, which times animations and not rules. The
lockstep is not affected, because it has no timer.

## Playing a replay

- **Verify** (`opencol-headless --replay FILE --verify [--strict]`): re-run every session of a
  chronicle and compare the hash chain. It prints "exact", or the first turn that differs. Bug
  reports, the gate and community ladders use this.
- **Watch** (`opencol --replay FILE`, or from the viewer): the game runs in the window with its
  input from the log.
  - At 1x the logged timer sets the pace.
  - Faster speeds present fewer frames.
  - *Skip to turn N* re-runs headless to that turn's poll, then presents.
  - The window's keys and mouse drive the viewer (pause, speed, seek), never the game.
- **Take command.** Two ways:
  - **Exact, while watching:** at any moment the input layer switches from the log to the
    player. The new session starts with a reference to *(parent session, poll)* and records from
    there, so the new game is itself replayable from the program's start.
  - **From the turn track, on any version:** the snapshot is loaded as a save. This is not an
    exact continuation, because the `rand()` state and the memory outside the save differ, and
    the new chronicle says "branched from".
- **The overview** (the draft's library, time-lapse, graphs and story) reads the turn track
  only. It is port-side C++ drawn with the game's fonts and popups, as Settings is
  (`src/port/settings.cpp`), and it never runs the game.

### Machine keyframes (only if needed)

If re-running a long human game takes too long, the port can save its whole machine at the **top
of the turn loop**: the 1 MB, the port's own state (machine.cpp's statics, the open files, the
canvases, the rules) and the session's position. The native call stack at that point is the
same short chain every time, so restoring is: rebuild the program to that chain, copy the
machine back, and continue. It needs every piece of the port's own state to be listed, and a
gate step proving that a run restored mid-way is identical to a run straight through. It is a
project of its own, and it is not needed unless *Measure first* says so.

## What the gate checks

- **The recorder changes nothing:** the lockstep and golden run with the recorder on.
- **`save_image` equals `save_game`'s file** at every save of every recording.
- **Round trip on the real clock** (new step `replay`): `opencol` with `SDL_VIDEODRIVER=dummy`,
  the host's clock and a scripted session with waits (`OPENCOL_SCRIPT`). It is recorded, then
  verified headless with `--strict`, and must be exact. It runs twice, because two real-clock
  runs differ from each other and each must still match its own recording. This is the first
  gate step to exercise the real clock at all.
- **The format:** a truncated session replays up to its end; unknown chunks are skipped; a
  chronicle without INDX opens.

## The work, in order

| Step | What | Size |
|---|---|---|
| 0. Measure first | Session bytes per hour; passes per second of the waiting loops; time to re-run a long human session; the sound seam (where the game's thread reads the driver). | S |
| 1. The boundary | `replay.{h,cpp}`; every host value of the table through it; sdl.cpp's day count moved into it; files and listings; `--replay --verify --strict` in both programs; gate step `replay` (sound off). | M |
| 2. The turn track | `save_image` and its gate step; the snapshot hook; the hash chain; zstd (third_party, as libx86emu and ymfm); the chronicle file, segments and branches; the game id in ORIGIN; sealing at the final score; pruning; `opencol --chronicle info FILE` and `extract FILE TURN OUT.SAV`. | M |
| 3. Bug reports | The issue form asks for the chronicle; an abort or crash keeps its session and says where it is. | S |
| 4. Watch | Playback in the window, speeds, pause, seek, take command (both kinds). | M |
| 5. The overview | The draft's library, time-lapse, graphs, story and Hall of Fame link. | L |
| 6. Later | Sound in playback; keyframes if step 0 asks; GIF/video export; ladders built on `--verify`. | - |

Steps 1 to 3 are useful on their own. Every game becomes a reproducible bug report long before
anyone sees a viewer.

## Risks

- **A host input nobody listed.** One missed value and replays drift. The guards: strict mode,
  the real-clock gate step, and the hash chain, which says so instead of showing a wrong game.
- **Native undefined behaviour.** The 1994 code reads uninitialised locals (`plan_move`). In the
  same binary that repeats; across compilers it may not. The hash chain shows it, and each case
  found is a fix for the port.
- **Privacy.** A session holds the names the player typed and the saves the game read, and never
  a host path. Share should say what the file contains.
- **Disk.** Sessions with no chronicle are deleted at exit. The draft's retention rules apply to
  unfinished chronicles.

## Open questions

1. **zstd or deflate?** zstd's dictionary mode gives 2.6 KB a turn against deflate's 12 KB. zstd
   is one more library in third_party.
2. **Apply the timer in whole game ticks** in `opencol`, if step 0 shows the timer stream is
   large? It changes nothing the lockstep sees, and only how finely `fast_ticks` advances.
3. **Watching with sound:** worth doing in step 4, or later?
4. **Shared files:** keep the abandoned branches (and their sessions), or strip them on Share?
5. **Ladders and proof of play:** Classic rules only, or any options recorded in the header?

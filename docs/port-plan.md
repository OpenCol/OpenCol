# Plan: a modern port of Colonization for DOS that plays exactly like the original

OpenCol starts from dos-decomp (not published), the DOS game's source
recovered as C. Every function there compiles with Microsoft C 6.00A to the shipped machine
code. This plan turns that source into a port that compiles with today's compilers and runs
natively on Windows, macOS and Linux, **without changing a single game mechanic**. Fixes and new
features come later, on top of a port that is first proven identical.

"Identical" is decided by tests that compare the port with the original game, never by
playing and looking. Each step below ends in a **gate**: a command that exits 0 when the port
agrees with the original and prints the first difference when it doesn't. A step is done when
its gate is green.

## The contract

The port must play exactly like `VICEROY.EXE` (494,910 bytes, SHA-256 `a17ed64c…e2e3`, the DOS
version GOG sells). Given the same saved game, the same random seed and the same input, both must
reach the same state at every step of every turn. Same state means:
- every global variable;
- the map;
- every unit, colony, tribe and nation;
- the random number generator's position;
- the saved game the game writes.

Pixels and sound join the contract later (steps 6 and 7). The original's bugs are part of the
contract: the port reproduces them, and fixes come after 1.0, each behind an option.

## What we start from

- **The decomp is complete.** 1,181 functions in 157 modules. 1,179 are byte-identical to the
  shipped code, and the 2 that MicroProse wrote in assembly are C equivalents. The data segment is
  defined in the source. The 13 hand-written assembly modules (timer, mouse, VGA, stack check,
  critical-error handler, sound-driver loader, upper memory, PKWARE's decompressor) are cut from
  the player's EXE when the decomp is built.
- **The game can play itself, deterministically.** Run with `-D`, it sets `g_autoplay` and plays
  an AI-only game with no input. Byte patches applied to a copy of the EXE, and one switch, make
  it repeatable:
  - **virtual time:** the tick functions count calls instead of timer interrupts;
  - **a pinned seed:** the game reseeds `rand()` from the BIOS clock at 24 places;
  - **zeroed stack frames:** one AI routine, `plan_move`, reads an uninitialised local;
  - **no wall-clock end:** the debug demo otherwise stops after a fixed time;
  - **sound off** (the `-C:N` switch): the music reseeds `rand()` when a track ends.

  With them, the decomp's rebuild and the original wrote identical saved games for 292 turns
  (1492 to 1692). That harness, which ran the original under DOSBox-X, is the starting point for
  the oracle below.
- **The state has fixed addresses.** Medium model: all globals live at known offsets in one 64 KB
  data segment, including the arrays of units (DS:0x3144), colonies (DS:0x5d46), nations and
  tribes. The map's planes are far allocations reached through `g_plane` pointers, and the trade
  routes a far table. dos-decomp's `link/symbols.tsv` names every address.
- **The Windows port solved the same problem.** win-port proves its port with:
  - an oracle (the original, recorded);
  - a per-function differential;
  - a state model between the 16-bit and native layouts;
  - an autoplay lockstep from saved games;
  - scripted UI sessions;
  - a coverage map;
  - one `gate.py`.

  We reuse that design. Its main lesson: **the port's differences are almost always integer-width
  bugs**, 16-bit arithmetic that no longer wraps.

## Step 0. The repository

```
OpenCol/
  decomp/          dos-decomp, a git submodule at a pinned commit (a squashed `git subtree`
                   until 2026-10-20). Never edited here: a fix goes to dos-decomp, then the
                   submodule moves to it.
  src/             the port, generated once from decomp/ by an importer (retired once the port
                   ran), then owned by the port. Every edit is checked by the gates.
  platform/        what replaces DOS and the hardware: SDL3 window/input/audio, timer, files,
                   the C run-time pieces the game used (rand, sprintf, ...).
  tests/
    oracle/        the original under DOSBox-X: patches, hook TSR, checkpoint recorder
    unit/          the per-function differential (original in an emulator vs the port)
    lockstep/      the end-to-end comparison, checkpoint by checkpoint
    scenarios/     manifest of the scenarios: saves, seeds, scripts, and their hashes
  tools/           gate.py (every check, STATUS.md, coverage), wrap16.py, literals.py
  status/          what the gates last measured (STATUS.md is generated from it)
```

- Game files never go in the repository. The tests take the player's game directory, as the
  decomp's build does, and refuse any other `VICEROY.EXE`.
- **Recordings stay local.** Checkpoints and logs are derived from the game, so the repository
  keeps only their hashes in a manifest.
- **Scenario saves are public.** A saved game is a player's file, not the game's data:
  `tests/scenarios/_DECLARE.SAV` is in the repository (decided 2026-10-21).

**Gate:** `tools/gate.py` runs and reports "nothing to test yet". CI builds on all three systems.

## Step 1. The oracle: the original, recorded

Run the shipped `VICEROY.EXE` headless and deterministic, and record its full state at fixed
points.

- **DOSBox-X** runs a scratch copy of the player's game directory, as the existing harness does.
  The determinism patches are applied to a copy of the EXE, and each one is checked by its byte
  pattern before it is applied.
- **A small TSR** (a resident hook program, loaded before the game) provides the hooks:
  - **`rand()` log:** every call, with its value and caller. When the port diverges, the first
    differing draw usually names the function on its own.
  - **Checkpoint dump:** at each turn step, written to a file: the whole data segment, the map
    planes (followed from `g_plane`), the far route table, the tick count and the `rand()`
    state. A turn step is the start of each nation's turn, the natives' turn and the end of the
    turn, a call site in the turn loop that the patch redirects through the TSR.
  - **Pokes:** set a global at a step (`g_autoplay`, a nation's `control`), and call a game
    routine once (see the declaration below).
- **Saves too.** The game's own autosave (COLONY08/09.SAV) is collected at every turn, as now:
  a second, coarser surface that needs no hooks.

**Gate:** `oracle --selftest`. Two runs of one scenario, one loaded 64 KB higher in memory,
produce identical checkpoint streams.

## Step 2. The scenarios: what the tests replay

A fixed corpus of recorded runs of the original. Every later gate replays it.

1. **AI against AI, new games.** `-D` games at fixed seeds, on the five difficulty levels, on
   the America map and on random maps, to 1725 (where the debug demo ends a game) or for N
   turns. This exercises the AI, economy, natives, trade, combat and Founding Fathers over
   whole games.
2. **The War of Independence, from `_DECLARE.SAV`** (35,689 bytes, a game on the eve of the
   declaration):
   1. load it in the original: copied in as a COLONY slot and loaded through the menu by
      scripted keys;
   2. declare independence deterministically. The player's menu command runs
      `liberty_declared`. It checks that rebel sentiment is at least 50% and asks the DECLARE
      question, and a yes calls `revolution`. That runs `declaration_of_independence` (the
      animated document) and sets up the war. At the start of the player's next turn the TSR
      calls `revolution` once, after checking the save meets the same conditions. The menu
      keystrokes with a scripted yes are the fallback;
   3. hand every nation to the computer, as the debug menu's SETHUMAN "none" does (all four
      nations' `control` = 1), and set `g_autoplay`;
   4. play 150 turns or more:
      - the Royal Expeditionary Force landing and its battles;
      - the Tory penalty and the bells;
      - the foreign intervention;
      - the war's end.

   **Spike this first.** It is not yet known whether the AI drives the rebel nation's units
   after the declaration. If it doesn't, the King's side still plays and most of the war's rules
   still run. The rebel side then needs a scripted move list, or we accept the partial coverage
   and record it.
3. **Targeted saves for rare rules.** A save edited (savegame-editor) to sit one step before a
   rare event:
   - a Lost City rumour of each kind;
   - each Founding Father's effect;
   - native conversion and burning a mission;
   - an embargo and a boycott;
   - a colony's starvation;
   - a ship lost at sea.
4. **Coverage.** Which of the original's functions the corpus executes, from instruction-level
   coverage in the emulator mapped through `functions.tsv`. This is the honest measure of what
   the tests can catch. A function nothing reaches gets a targeted save, not hope.

**Gate:** regenerating the corpus reproduces its manifest exactly.
**Tracks:** scenarios recorded, turns recorded, functions covered (of 1,181).

## Step 3. The port skeleton

Done (an importer, then by hand in `src/game`; the importer is retired and `src/` is the
source). What was built differs from the first
draft of this plan in one deliberate way: **the port runs on a copy of the original's memory.**

- **The memory model** (`src/port/mem.h`). `g_mem` is the 16-bit machine's 1 MB; the player's
  VICEROY.EXE is loaded into it as DOS loads it (`src/port/load.cpp`), so DGROUP's initial bytes
  (the game's tables and strings) come from the player's copy and the repository holds none.
  Every global is an accessor at its 1994 offset; DOS's own memory chain (`src/port/dos.cpp`)
  hands out blocks first-fit, so a block lands where it did in the original and a far pointer to
  it holds the same segment. A state of the original loads with one copy; a comparison is
  byte for byte.
- **Pointers.** Code holds native pointers into `g_mem`. A pointer the original *stored* keeps
  its stored form: `far_ptr<T>` (offset, segment), `near_ptr<T>` (a DGROUP offset), `code_ptr<F>`
  (a far code address, mapped to the port's function by `src/port/code_table.cpp`: overlay
  thunks in the linker's form). Each converts to and from `T *` implicitly, so the bodies read
  as they did and every record keeps its size. **That is why the port is C++17.** String
  literals are the original's, in DGROUP (`LIT("...")`); locals whose address is taken live on
  a stack in the original's stack area (`DOS_LOCAL`).
- **Each function sees the data as its translation unit declared it.** A global declared with
  another type in a function's original file gets an accessor of its own; a record view that
  names a member at another offset or with another type is a record of its own (`IconRec__v1`).
- **`_fastcall`'s register rules** (int AX/DX/BX, char AL/DL/BL, near pointer BX first, long
  DX:AX) decide how calls through differently-ordered declarations map onto one prototype.
- **The run-time library** (`src/port/msc.cpp`): `rand()` with its state where the original kept
  it, printf's 16-bit formats, buffered stdio on the original's `_iob`.
- **The platform** (`src/platform/`): headless first. The 13 assembly modules' effects, the VGA
  DAC and status ports, the BIOS keyboard, the decompressor (`dcl.cpp`).
- **Determinism hooks**, the same as the oracle's patches: the tests' clock (each tick read is
  one tick), the pinned seed, locals zeroed (`-ftrivial-auto-var-init=zero`).

**Status:** 1,181/1,181 functions compile and link; no inline assembly is left; the game boots
headless and plays the debug demo.

## Step 4. Unit tests: the per-function differential

The workhorse. For one function at a time, run **the original machine code** and **the port's
C** from the same state with the same arguments, and compare the results:
- the return value;
- every byte of the globals and map planes the call changed;
- the framebuffer, for drawing functions.

- **The original side runs in an emulator** (unicorn, 16-bit real mode), not in DOSBox. It
  runs the decomp's objects linked flat, without overlays, plus the asm modules cut from the
  player's EXE:
  - these are the same bytes as the shipped functions, and dos-decomp's build checks every
    fixup's target;
  - so this is the original code, minus RTLink's overlay manager, which would otherwise have
    to be emulated;
  - DOS shrinks to the few INT 21h file services some functions call;
  - one cross-check keeps it honest: replayed from a checkpoint, the flat original reaches the
    next checkpoint exactly as DOSBox-X did.
- **The states are real.** Checkpoints from the scenarios: `_DECLARE.SAV` just loaded,
  mid-game autoplay turns, the war.
- **The inputs are real, then extreme.**
  - **Recorded calls:** the oracle logs each call of the function under test with its
    arguments and replays them. The arguments the game actually passes are the important ones.
  - **Generated edge cases:** bounds, negatives, zero, values whose products overflow 16 bits,
    map edges.
- **The order is bottom-up.** Leaves first: arithmetic, lookups, tests on the map. Then their
  callers, with the callees already proven, so a failure names one function.
- **What is masked:** values that are code addresses (callbacks) are compared by symbol, not by
  number. Each other mask is written down with its reason.

**Gate:** `tests/unit --all`. Every ported function agrees on every recorded and generated
input.
**Tracks:** functions differentially verified (of 1,181).

**Status:** `tests/unit/auto.py` runs every function whose parameters are integers (837) on
recorded states, with arguments chosen by the parameters' names: 489 agree with the original,
none differ, and 348 cannot run in the emulator (they call DOS or the BIOS, or wait for input).
`diff.py`, `icons.py` and `sorts.py` cover the hand-written cases, the icon drawing and the sorts.
The arguments are generated, not yet recorded from the oracle's calls.

## Step 5. End-to-end: the autoplay lockstep

The port runs headless (rendering into a framebuffer nobody shows). It loads the same scenario
with the same seed, uses the same virtual clock and starts every local at zero, the rule the
zeroed original follows. Then it plays by itself, and its state is compared with the oracle's at
every checkpoint:
- the whole data segment, every global;
- the map planes and the route table;
- the save file of every turn.

The documented exceptions are masked: four bytes of uninitialised stack the game writes into
every save, and code addresses.

On the first difference the tool stops and prints:
- the scenario, turn, step and nation;
- the first differing global, by name and element (`g_colonies[12].stock[GOODS_FURS]: 140 vs
  141`), from the symbol table;
- the first differing `rand()` call, with its caller.

Then a unit test is written for the function that call names, if step 4 didn't already have
one.

**Gate:** `tests/lockstep --corpus`: every checkpoint of every scenario is identical. Both
scenario types from step 2 are in the corpus, AI-only and the War of Independence.
**Tracks:** **turns in lockstep / turns in the corpus.** This is the headline number. It starts
at 0% and must reach 100%.
**Release soak:** 200 new seeds played to the end with zero divergence.

**Status:** every checkpoint of every recording is identical (STATUS.md), and so is every saved
game the original wrote. The corpus: AI-only games from 52 seeds, from 1492 to the 1720s (one
runs to 1725); the War of Independence from `_DECLARE.SAV`, to 1755. The soak has 52 of its 200 seeds,
each 400 seconds long, not yet to the end.

## Step 6. Playable

- **Screens:** scripted human sessions (map, colony, Europe, natives, Colonopedia, reports,
  Continental Congress, the King, the declaration, the menus, load and save). The framebuffer
  and palette must match the oracle's at every step.
- **Input:** SDL keyboard and mouse mapped to what the game read from INT 16h and INT 33h. A
  session recorded on the port must replay identically on the original.
- **Saves both ways:** a port save loads in the original and continues in lockstep, and the
  reverse.

**Gate:** every session's frames identical, and both save directions in lockstep for 5 turns.

**Status:** scripted sessions (keys and mouse, `tests/scenarios/*.keys`) cover the new game and
its options, the map, the colony screen, Europe, the reports, Colonopedia, trade routes, the
menus, saving, declaring independence and fighting as the player, retiring. Before every key and
mouse step the screen is compared, pixel by pixel, and it is identical. A session played in
`opencol` and recorded (`OPENCOL_RECORD`) replays identically in the original. The port's
saves are the original's byte for byte, so either loads the other's.

## Step 7. Sound and music

The order and timing of sound and music events is the contract: the oracle logs the driver
calls. Then audio output: OPL emulation (Nuked OPL3) for AdLib, MIDI for Roland.

**Gate:** the sound event log is identical over the whole corpus.

**Status:** playing, not yet compared. `opencol` runs the original's Sound Blaster driver
(`ASOUND.COL`, its AdLib music and its digitized effects from `COLDIG.BIN` in EMS) on an
emulated card (`src/platform/soundcard.cpp`: libx86emu for the CPU, ymfm for the OPL2), its
timer calls on the audio thread. What remains is the gate: the oracle's driver log, and a
deterministic tick on both sides. The recordings run with `-C:N`, no sound driver, as the
tests' port does.
(Any `-C:` switch means no sound; the driver comes from `CONFIG.COL`, which the installer
wrote: on the GOG copy, `G`, General MIDI on an MPU-401 at 330h.) Without the switch the
original loads and links `GSOUND.COL` under the oracle's DOSBox-X: a 46 KB block at the first
free segment, which moves every later allocation, and the five vectors at DS:A654 into it.
For the gate, the port has to load the driver where DOS's overlay load does (today it takes a
block of its own), and first, make the oracle run the driver's tick on the tests' clock. Today
the timer interrupt calls it in real time, and the game asks the driver whether the music still
plays (`check_music`), so a run with sound is not yet the same run twice.

## The gate and the status

- `tools/gate.py`, quick (minutes, after every change) or `--full` (every scenario, before a
  merge). It prints one line per check and ends with `GATE: ok` or `GATE: FAILED (names)`.
- `STATUS.md` is generated from what the gates recorded, never written by hand:

```
step 1 oracle     selftest PASS
step 2 corpus     scenarios 24   turns 9,800   functions covered 1,034/1,181
step 3 skeleton   compiling 1,181/1,181
step 4 unit       verified 640/1,181
step 5 lockstep   turns 4,120/9,800 (42%)   first fail: _DECLARE turn 31 g_nations[1].tory_penalty
```

(The numbers above are an illustration, not a measurement.)

## Risks

- **Autoplay after the declaration** may not drive the rebels. Spike it in step 2 before
  building on it.
- **Integer width.** This will be most of the bugs. The differential finds them function by
  function; lockstep catches the ones that only show over many turns.
- **Uninitialised reads.** `plan_move` is the known one. The port gives every local a zero
  start, and the oracle runs with zeroed frames. Any other read found is masked or fixed, and
  written down.
- **Anything that reads the clock** (animations, popup timeouts, autoplay closing popups after
  120 ticks) must use the virtual clock on both sides, or lockstep breaks for reasons that are
  not rules.
- **Coverage gaps.** Lockstep proves only what the corpus executes. The coverage number shows
  the blind spots, and targeted saves close them.
- **The oracle itself.** A wrong patch or hook is wrong in every run. The selftest, and
  DOSBox-X against the flat emulator, guard it.

## The first tasks, in order

1. Import dos-decomp into `decomp/` (`git subtree add`, pinned) and lay out the tree. CI runs
   dos-decomp's `check.py`.
2. Bring the DOSBox-X harness over: the determinism patches, the TSR, save collection, the
   `--selftest`.
3. Checkpoint dumps (data segment, planes, routes, rand state), and the `_DECLARE.SAV` spike:
   load, declare, all-AI autoplay, 150 turns, on the original alone.
4. The flat emulator oracle, and the first differential tests on ten leaf functions, against
   hand-written C that will become the port's.
5. `tools/import.py`, the 16-bit types, the platform stubs, and a first headless lockstep over
   one short AI-only scenario.

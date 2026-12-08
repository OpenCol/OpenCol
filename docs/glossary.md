# Glossary

The words this project uses, each with where it lives. For how the pieces fit together, read
[port.md](port.md); for your first change, [first-change.md](first-change.md).

## Proving the port plays like the original

**Oracle.** The original game, run in DOSBox-X and made deterministic: a pinned seed, a clock that
advances one tick per read, stack frames zeroed. It records what the tests compare against.
`tests/oracle/oracle.py`; it needs DOSBox-X and your copy of the game.

**Recording.** One run of the oracle: a scenario (a seed, the game's arguments, maybe a key
script or a saved game to load) and the checkpoints the original reached. Recordings hold the
game's memory, so they stay on the machine that made them, in `build/oracle/NAME/`. The scenarios
themselves are in `tests/scenarios/` and in each recording's `meta.json`.

**Checkpoint.** A moment where the oracle and the port both stop and their state is compared:
the start of every nation's turn (and the natives' turns), and, in a session with a key script,
before every key and mouse step. Its state is the data segment, the map's planes, the far data
segment and the count of `rand()` calls; at an input step, the screen too.

**Lockstep.** Running the port on a recording's scenario and comparing it with the recording at
every checkpoint, and every saved game byte for byte. On the first difference it names the
global (or the pixel, or the save's byte) and the turn. `tests/lockstep/lockstep.py NAME`. It
needs the recordings.

**Golden.** Hashes of the port's own state at every checkpoint of every recording, and of every
saved game it writes: `tests/golden/NAME.json`, in the repository. They are written only after a
lockstep found every recording identical to the original, so a hash there is a state the original
had. `tests/golden/golden.py check --game DIR` replays them with nothing but your game (no
DOSBox-X, no recordings) and names the first checkpoint that differs. It says where your change
altered the game; the lockstep says what.

**Gate.** `tools/gate.py --game DIR`: every check in one command (the build, the source checks,
the per-function differentials, the lockstep, the rules tests, golden, the wide view's replays).
It ends with `GATE: ok` or `GATE: FAILED (names)`. A check whose inputs you lack says `skipped`.
`tools/ci.py` runs the checks that need no game, and builds with warnings as errors.

**mask.txt, stale pointers.** Not every byte of the data segment is the game's. `tests/oracle/mask.txt`
lists the ranges a comparison skips, each with its reason: the timer and mouse drivers' cells,
the C library's tables, timings measured at start. `tests/oracle/stale.txt` lists globals the game
leaves pointing at a stack frame that has returned; the port's frames are elsewhere, so such a
pointer is taken as the same when both values point into the stack.

**Unit-auto differential.** `tests/unit/auto.py` (the gate's `unit-auto` steps): every function
whose parameters are integers is run twice on recorded states, once as the original's machine
code in an emulator (unicorn) and once as the port's C++, and the return value, the data segment
and the map planes are compared. `tests/unit/auto.txt` holds each function's verdict.
`tests/unit/diff.py` does the same for functions with hand-written argument ranges.

**Flat link.** The original's code linked without its overlays, so that one function can run in
an emulator with no DOS and no overlay manager: `build/flat/FLAT.EXE`, made by
`tests/unit/flat.py` from the decomp submodule. Only the per-function differentials use it.

**Decomp submodule.** `decomp/`, OpenCol/dos-decomp (not published, not in this repository): the
decompiled C source of the DOS game, which compiles back to the shipped machine code. `src/game/`
was imported from it once and is edited by hand since. Only the tests against the original use it
(the oracle, the flat link), from a checkout of it at `decomp/`; the port builds without it.

**Rules test.** A Python test in `tests/rules/test_*.py` that starts a seeded game on the port,
runs it to a checkpoint, sets up a situation through the records' fields by name
(`g.unit(3).type`, `g.dg.g_game.year`), calls a game function or lets the game play on, and asserts the
outcome. It needs only your game. It is how a rule that differs from the original on purpose is
tested, where there is nothing to compare with. `tests/rules/run.py`, `tests/rules/game.py`.

## The original's memory

**Native memory.** The port's own memory, outside the copy of the 16-bit machine's 1 MB: what
OpenCol adds lives there (the wide view's canvases, the side tables, the tables' entries past
the original's limits). The game reaches some of it by far pointers through **native regions**
(`src/port/mem.h`, `mem_region`, `mem_native_alloc`: a bigger map's planes). The lockstep never sees it.

**Data segment, DGROUP, struct Dgroup, g_ macros.** The original's global variables lay in one
64 KB segment, its data segment (DGROUP in the linker's words). The port keeps it at the same
place in its copy of the memory: `g_dgroup` is its first byte, and `struct Dgroup`
(`src/include/dgroup.h`) is its layout, every global a field at its 1994 offset, checked at
compile time (`DG_AT`). Each field has a macro of its own name, so the code writes `g_units[u]`
and means `((Dgroup *)g_dgroup)->g_units[u]`. A rename is one whole-word substitution over the
tree.

**Pad.** A run of bytes in `struct Dgroup` that nobody has named yet (`pad_004d`). It is not
free space: the game uses those bytes, it is just not known how. To name some, split the pad and
add the field's `DG_AT` line and macro.

**far_ptr, near_ptr, pointer form.** A pointer the original stored in its memory keeps the bytes
it had. `far_ptr<T>` is 4 bytes, an offset and a segment; `near_ptr<T>` is 2 bytes, an offset into
the data segment; `code_ptr<F>` is a far code address. All convert to a native `T *` and back
(`src/port/mem.h`). A far pointer's arithmetic moves its 16-bit offset only, as Microsoft C's
did. The same byte can be named by many segment:offset pairs; which **form** the original stored
(its segment) matters, since the saved games and the comparisons hold it: `mem_normalized` and
`mem_formed` record which form a block's pointers take.

**DOS_LOCAL.** A local variable whose address the code takes and stores in the original's memory.
The port keeps it on a stack inside the data segment, where the original's stack was, so the
stored pointer has the original's bytes: `DOS_LOCAL(char, buf, [80]);` (`src/port/mem.h`). Never
move one to another function, reorder or remove one: the addresses would change.

**LIT, LIT_AT.** The game's string literals are the original's bytes in its data segment, not the
compiler's: `LIT("...")` finds the literal there by its content. Where the data segment holds
several copies, `LIT_AT("...", offset)` names the one the original's code used;
`tools/literals.py` writes them and checks them (the gate's `literals`).

**wrap16, 16-bit int.** Microsoft C's `int` was 16 bits; C++ promotes to 32. The port keeps the
1994 types (`int16_t`, `uint16_t`), and `tools/wrap16.py` writes a cast into every expression
whose 32-bit result could differ: a product that wrapped still wraps, an unsigned comparison
stays unsigned. Keep every one of those casts. `tools/wrap16.py --check` is a CI and gate step.

## The port's own features

**Classic.** The 1994 game as it was: every rule at its original value, the original's screen
size. "The classic game" is what the gate proves byte for byte. In the code, `classic_view()`
(`src/port/canvas.h`) is the original 320 x 200 view, and `classic_check()` (`src/port/mem.h`)
marks a path only a raised limit can take; the replays set `OPENCOL_CLASSIC_CHECK` so a classic
game that takes one stops. In the rules plan, *Classic* is also the preset with every option at
its original value.

**Pure draw, draw_may_ask.** The original's drawing changes the game in places (redrawing the
sidebar sorts the stack under the cursor). A pure draw (`PURE_DRAW("name")`) is a redraw the game
did not ask for (the wide view's, the editor's): it runs the same drawing and then gives the
game's state back as it found it. An update that would ask the player something cannot be given
back, so it is guarded by `if (draw_may_ask())`. `src/port/draw_check.h`,
[render-plan.md](render-plan.md).

**Side table.** OpenCol's own data per unit, colony, settlement, tribe or nation, kept in native
memory beside the original's table, one row per entry, following it as the game creates and
deletes entries (hooks in `create_unit`, `delete_unit` and the like). `src/port/side_tables.h`,
[state-plan.md](state-plan.md). The first ones are the ids and the random streams
(`src/port/random_streams.h`); a unit's route and home high bytes (`UnitExt`) are one too.

**OCF, .SVX, .SAV, STAT chunk.** `.SAV` is the 1994 game's saved game; OpenCol loads it. OpenCol
saves `.SVX` (games) and `.MPX` (maps), both in OCF, OpenCol's file container: a header and a
list of chunks, each with an id, a version, flags (REQUIRED, KEEP) and a CRC (`src/port/ocf.h`,
`src/port/svx.h`, `src/port/mpx.h`). Each side table is saved as one `STAT` chunk (but `UnitExt`,
whose `UEXT` chunk is older). `tools/ocf.py`
lists, checks and converts these files.

**Projection.** The rule that keeps the classic game provable after the move to `.SVX`: for a
game the original can hold, the original's chunks of an `.SVX`, joined in order, are the
original's `.SAV` byte for byte. `tools/ocf.py to-sav` does that join; the lockstep and golden
compare the port's `.SVX` saves through it (`ocf.project_saves`).
[proposals/svx-mpx.md](proposals/svx-mpx.md).

**Limits, game_limits.h.** The original's table sizes (300 units, 48 colonies, 84 settlements,
12 trade routes, the map's size), named once in `g_limits` (`src/port/game_limits.h`). Every place
in the game that knew one reads it there. They are the original's, but for the rule option
raised-limits (1,000 units, 100 colonies, on by default); the tests raise them (`port_set_limits`)
to prove the code ready past them. [limits-plan.md](limits-plan.md).

**Native table, a table's projection, the address map.** A table moved out of the 1 MB (the
settlements, the trade routes, the tribes and the colonies, the units; the game record, the nations
and their texts, which never grow: `FixedTable` and a plain record): every entry lives in the port's
own rows, the truth (`NativeTable`, `src/include/dgroup.h`), and the 1 MB keeps only a projection of the original's entries at their
1994 address, written where the tests compare that memory (the checkpoints) and read back where
it was written by bytes (`src/port/projection.h`). A stored pointer into the projection reaches
the rows through the address map (`mem_at`, `mem_near` in `src/port/mem.h`), so the 1994 code
keeps its pointers. A pointer the game keeps to an entry past the original's is a tag the
pointer's type decodes itself: `NearRecRef` (F000h + n, the current colony and settlement) and
`FarRecRef` (segment FFEFh, the current route and stop). `OPENCOL_PROJECTION_TRAP`, which the replays set, poisons the projection
between checkpoints. [memory-plan.md](memory-plan.md). (The `.SVX`'s projection to a `.SAV`,
above, is the same idea for the saved game.)

**The map's planes, native.** The map's four byte planes (terrain, features, region and owner,
sites and sight) live in the port's memory for every map: a bigger map's in native regions, the
original's map's in native regions whose projection is the four DOS blocks the game allocates,
written at the checkpoints as a table's is (`src/port/projection.h`). `g_plane0..3` keep the blocks'
addresses; the map's accessors read a square through `plane_byte` (`src/include/dgroup.h`), a far
pointer the game stores reaches the native plane through the address map, and the generator's port
operations through `mem_planes_redirect`. [memory-plan.md](memory-plan.md), step 8.

**Native count (`Count`).** One of the 19 counts the original kept in a byte in the data segment
(a nation's units, ships and colonies, the unit tallies, a region's units, colonies and villages,
a tribe's villages, ...): its value is one 16-bit number in the port's memory (`NAME_native`), the
truth, so a raised limit takes it past 255; the data segment holds its low byte, written with every
write, since the 1994 code reads those bytes by address past its own arrays' ends. A saved game
keeps the low bytes in the original's records and the high bytes in the `WIDE` chunk.
`src/include/dgroup.h`, [memory-plan.md](memory-plan.md) (step 6). A record's field kept the same
way (a unit's home, a nation's villages burned) is a `Wide` field: its byte in the record and a
high byte beside it.

**api.h, handle, feature file.** `src/port/api.h` is how new code reads the game: a handle per
kind of entry (`oc::UnitRef`, `ColonyRef`, `SettlementRef`, `TribeRef`, `NationRef`, `OwnerRef`,
`RouteRef`) holds an index and reads the record by field name (`oc::unit(i).attack()`,
`oc::colony(i).stock(GOODS_FOOD)`, `oc::game().year()`), returning plain numbers and strings, and
another entry as its handle (`c.nation()`, `u.owner()`),
whichever memory the table lives in; `OC_SIDE_TABLE` and `handle.side<Row>()` are a side table by
its row type. A feature file is a file under `src/features/`: it reaches the game through api.h
alone, and `tools/api_check.py` refuses the 1 MB's names there (`far_ptr`, `DOS_LOCAL`, `LIT`,
`g_*`, ...). CONTRIBUTING.md, "Writing a feature"; [memory-plan.md](memory-plan.md).

**Rule option.** A change to the game's rules that the player chooses, whose value 0 is the
original's rule: `if (rule(RULE_...)) new lines; else the original's lines`. A new game takes the
options OPENCOL.INI's `rules=` line names and keeps them to its end; a saved game carries them in
its `RULE` chunk. `src/port/rules.{h,cpp}`;
[proposals/rule-options.md](proposals/rule-options.md), [rules-plan.md](rules-plan.md).

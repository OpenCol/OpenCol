# The port: how it is built, and how it is proven

The port is the DOS game's decompiled C (`decomp/`), turned into C++ that builds with a modern
compiler and runs on a copy of the original's memory. The tests compare it with the original
game, run in DOSBox-X, and the port must match the original at every checkpoint.

## Building and running

You need CMake, a C++17 compiler (clang or GCC) and, for the tests, Python 3 and DOSBox-X. The
game's data and program come from your own copy of *Colonization* (the DOS version 3.0 of
February 1995, as sold by GOG): the port reads `VICEROY.EXE` at start to fill its data segment,
and the repository holds nothing of the game (but the UI kit's screenshots, [ui-kit.md](ui-kit.md)).

    cmake -S . -B build/cmake && cmake --build build/cmake -j4
    build/cmake/opencol-headless --exe GAME/VICEROY.EXE --game GAME --save SAVEDIR -D -C:N

`opencol-headless` is the tests' program: no window, no sound, the tests' clock. `-D` is the
game's debug demo, four computer players. The game reads its files from `--game` and writes
into `--save`, which it reads first, so your copy of the game is never written.

With SDL3 installed (found through its CMake package; `-DSDL3_DIR=...` or `CMAKE_PREFIX_PATH`
name one elsewhere), the build also makes `opencol`, the game
in a window, to play. Started in the game's folder (the one with `VICEROY.EXE`), or put in that
folder, it needs no arguments; it saves in `saves/` in its own folder (the program's), its map
editor in `maps/` there, the game's folder only read; `--game DIR` and `--save DIR` choose
otherwise:

    build/cmake/opencol --game GAME --save SAVEDIR

It runs on the host's clock with a seed from the clock, as the original did. The window scales
by whole multiples and can be resized; F11 or Alt+Enter switches to full screen. The sound is
the original's: its driver for the Sound Blaster (`ASOUND.COL`) runs on an emulated card
(`src/platform/soundcard.cpp`); `--no-sound`, or the game's own `-C:N`, plays without.
`OPENCOL_SHOT`, `OPENCOL_SCRIPT` and the other variables at the top of `src/platform/sdl.cpp`
take screenshots and send input, for runs nobody watches (`SDL_VIDEODRIVER=dummy`; with
`SDL_AUDIODRIVER=disk` the sound goes to a file).

**The wide view** (`--resolution WxH`, or `--fit` for the window's size at the UI scale, `--scale N`;
[resolution-plan.md](resolution-plan.md)) draws the map screen on a canvas of that size:
- `src/port/canvas.h`: canvases are bitmaps outside the 1 MB, named by a `DosPort` whose bits
  are a tag in the HMA. The rectangle operations have flat versions; the original's icon, tile
  and text drawing run unchanged on a band of the canvas's rows staged at C000:0000.
  `OPENCOL_CANVAS_TRAP=1` makes the HMA unreadable, so code that addresses a canvas by its
  segment stops at once with its callers.
- In map mode `g_screen_port` and `g_europe_port` are canvases; every page (the colony, Europe,
  the reports, ...) runs in a `PageScope` on the original's 320 x 200 ports, and
  `main_screen_redraw` returns to map mode. Positions are written `LAYOUT_R(n)`,
  `LAYOUT_B(n)`, `LAYOUT_CX(n)`, `LAYOUT_CY(n)`: the original's n, kept at its distance from
  the screen's right or bottom edge or its centre; at 320 x 200 each is n.
- `opencol-headless --resolution WxH` with `OPENCOL_SHOTS=PREFIX` writes the screen before every
  key (PREFIX-0000.ppm, ...).
- `opencol` offers **Settings** (Display: Screen Size, Pixels) in the main menu and the GAME menu
  (`src/port/settings.cpp`, [settings-plan.md](settings-plan.md)), remembered in OPENCOL.INI
  in OpenCol's own folder (beside its `saves/` and `maps/`, and `game=`, the game's folder the player chose); a size chosen in a game redraws the map screen at once, with the game's
  state given back (a pure draw, `main_screen_draw`: [render-plan.md](render-plan.md)). `opencol-headless` offers none of it.
- `tests/lockstep/lockstep.py NAME --wide-switch 800x600,original,...` changes the size after
  every checkpoint, as the dialog does.
- `tests/lockstep/lockstep.py NAME --wide WxH` replays a recording with the wide view and
  compares it with the original, skipping only what says where the map is shown
  (`tests/oracle/mask_wide.txt`, each range with its reason, and the saves' view bytes).

**The main menu.** `opencol`'s main menu is its own, on the original's BEGINMENU popup: New Game
(a page with the original's three kinds of new game, from GAME.TXT, and Back), Load Game,
Settings, Map Editor, Hall of Fame, Exit (`begin_menu` in `src/game/start/game.cpp`, the items
in `text_dialog_plain`). Each answers as the original's item did; Esc on it still exits, as
the original's did. Its title is OpenCol's version ("OpenCol 0.5.1"), in place of GAME.TXT's
"Colonization Version 3.0": the build's `OPENCOL_VERSION`, which `tools/release.sh` sets, else
`git describe` (`cmake/version.cmake`). `opencol-headless` shows the original's menu, so the
recordings replay.

**Exit to Main Menu.** The GAME menu ends with Exit to Main Menu and Exit Game (the original's
Exit to DOS; Ctrl+Q, Ctrl+X, Alt+Q and Alt+X on the map ask the same, Yes first chosen, as the
original's did). Esc on the map is Exit to Main Menu: both ask whether to exit without saving,
save the game first (a save cancelled or failed keeps the game), or keep playing. Exit to
Main Menu ends the game as Exit to DOS does, through the original's own shutdown, and
`main.cpp` then loads the program again and runs it from its start (`port_restart_request`):
nothing of the game left behind can reach the next one, as if the player had started OpenCol
again. Only the BIOS data area (the keyboard buffer, the clock) is kept, as a PC keeps it.
The map editor's Editor menu has the same two items (OpenCol/mapedit's `exit_choice`).

**The map editor.** The main menu's Map Editor: the 1994 map editor runs in the game's window while the game waits, and returns to
the menu. Its code is [OpenCol/mapedit](https://github.com/OpenCol/mapedit)'s, copied into
`src/mapedit/` (`ORIGIN.md` names the commit), with three things around it:
- every global name it defines takes the prefix `mapedit_` (`prefix.h`, made by
  `tools/mapedit_prefix.py`, or `cmake --build build/cmake --target mapedit-prefix` when its
  code changes), since both programs are 1994 code with many of the same names;
- its machine (`host.h`) is implemented on opencol's window (`host.cpp`, `sdl_window.h`);
- a session (`run.cpp`) turns on the editor's improvements (more Undo with Redo, the checks
  before saving, Export Map as PNG, Play This Map, the new-map menu whose Generate random map
  runs the game's New World generator: `map_generate_for_editor`, with `build_quiet` keeping
  `build_check` off the screen and the input meanwhile), reads the game's folder and writes its
  maps to opencol's folder (`msc_set_write_root`), and comes back to the game from its fatal
  exit and a closed window. An editor that cannot start says why (`backend_message`); Play
  This Map returns the map's name, and the main menu starts a game in America on it
  (`begin_game`), as choosing the map there would.
The tests' program does not offer the item: its menus stay the original's.

**The log and crash reports.** `opencol` writes OPENCOL.LOG in its own folder, beside OPENCOL.INI
(`src/port/log.h`). The log of each of the two runs before is kept as OPENCOL.LOG.1 and .2, and a log
over 5 MB is turned over the same way. Each line has a time and a kind:
- `port`: the build and the system, the game's folder with VICEROY.EXE's size and hash, the
  settings, the clock and the seed, each save written or loaded;
- `warn`: the port's trouble, which went to stderr alone before (a Windows release has none);
- `game` and `date`: each message the game showed while a game is played, with the choice taken
  (one read-only line in `Popup_exec`);
- `out`: what the game wrote to its standard output (an error's text);
- `error`: why the run stopped.

The player's home folder is written as `~`. When a run stops on an error, `src/port/crash.h` writes
CRASH-YYYYMMDD-HHMMSS.txt beside the log and tells the player in a dialog, which can open the folder.
The errors are a failed check (`port_fatal`: the memory checks in `mem.cpp`, the classic, index,
table and draw checks), a routine the port cannot run (`PortStall`), the game's own error (`exit(3)`
with text written after it set the text mode: the original's out-of-memory and file errors), and an
exception. The report holds:
- the error and its text;
- the build, the folders, the last save written, and the game's date;
- the native stack, as module+offset (the release's symbols name them);
- the log's last 300 lines.

A run that ends without a report leaves OPENCOL.RUN behind: it was killed, it hung, or it crashed
where no check saw it. The next start writes that run's report from its log and says so. A
`SIGTERM`, Exit, and every error above remove the marker. `OPENCOL_CRASH_TEST=KIND[@N]` stops a run
on purpose at its Nth polling place: `fatal`, `stall`, `throw`, `error` or `kill`
(`opencol --help-env`). `opencol-headless` keeps no folder. It writes no log or report and says what
stopped it on stderr, as before.

For Windows, `opencol.exe` cross-compiles with llvm-mingw's clang (`cmake/mingw-x86_64.cmake`,
`cmake/mingw-i686.cmake`, with an SDL3 built for it named by `-DSDL3_DIR`): the compiler the gate
builds with and the macOS release's, so the lockstep checks the code the players run (GCC at -O3
once made the Colonopedia hang on Windows alone). `tools/release.sh` downloads llvm-mingw itself,
checked by SHA-256; its runtime is the UCRT, in Windows 10 and later. `tools/release.sh
VERSION` builds and packs the releases, each one program with SDL3 linked in
(`-DOPENCOL_STATIC_SDL=ON`): macOS (Apple silicon and Intel) and Windows 64-bit and 32-bit, and
Linux x86-64 when asked for (`RELEASE_TARGETS="macos windows linux"`; it needs Docker). It downloads SDL3's source itself, checked by SHA-256, and builds it as a static
library for each. Linux is built in Docker on Ubuntu 20.04 with GCC 13
(`tools/release/linux.Dockerfile`), its C++ runtime linked in: the program needs glibc 2.29 or
later and loads the rest (X11, Wayland, ALSA, PulseAudio) when it starts, as SDL does.
`RELEASE_TARGETS="linux"` builds only that one; no release or check builds Linux unless named. The macOS and Windows programs write the same
saved games, byte for byte.

## How the port is made

- **`src/game/`**: the game's 1181 functions, imported once from `decomp/` and edited by hand
  since: `src/` is the source, and `decomp/` the reference it came from. They read as the
  decompiled C does. A folder per subsystem (`colony/`, `europe/`, `units/`, `ai/`, `natives/`,
  `combat/`, `politics/`, `map/`, `view/`, `ui/`, `screens/`, `start/`, `turn/`, `sound/`,
  `gfx/`, `data/`, `lib/`); a file per module of the original (`colony/colony_screen.cpp`) or,
  for the small library ones, per theme (`gfx/primitives.cpp`), the functions in the original's
  order. Each file's first lines name the decomp modules it holds. Each subsystem's header
  (`colony/colony.h`) declares the functions its folder defines, and a file includes the
  headers of the subsystems it calls.
- **The code's layout** is clang-format's (`.clang-format`; `python3 tools/format.py FILE`,
  clang-format 23.1). The port's code builds with `-Wall -Wextra` and no warnings under clang
  and GCC; `-DOPENCOL_WERROR=ON` (as `tools/ci.py` builds) makes a warning an error. GCC is built with
  `-fno-aggressive-loop-optimizations`: the 1994 code reads past the end of arrays on purpose,
  and GCC may otherwise shorten a loop from an array's declared length.
- **The memory is the original's** (`src/port/mem.h`). `g_mem` is the 16-bit machine's 1 MB:
  - `src/port/load.cpp` loads the player's `VICEROY.EXE` into it as DOS loads it;
  - the data segment is `struct Dgroup` (`src/include/dgroup.h`): every global a field at its 1994
    offset, each offset checked at compile time, the unnamed bytes as pads; `g_units` is
    `((Dgroup *)g_dgroup)->g_units`, which is also how a debugger shows it;
  - every record keeps the original's layout and size (`src/include/records.h`);
  - DOS's own memory chain (`src/port/dos.cpp`) hands out blocks where the original got them.

  A state of the original is therefore one copy, and a comparison is byte for byte.
- **Pointers.** The code holds native pointers into `g_mem`. A pointer the original stored
  keeps the bytes it had:
  - `far_ptr<T>` holds an offset and a segment;
  - `near_ptr<T>` holds an offset into the data segment;
  - `code_ptr<F>` holds a far code address, mapped to the port's function by
    `src/port/code_table.cpp`.

  All three convert to `T *` implicitly and take one by assignment; that is why the port is
  C++. A far pointer's arithmetic moves its 16-bit offset only, which wraps inside the segment,
  as Microsoft C's did.
- **The original's data, not the port's:**
  - string literals are the original's, in the data segment (`LIT("...")`);
  - locals whose address is taken live on a stack inside the data segment (`DOS_LOCAL`), as
    the original's did.
- **16-bit arithmetic.** Microsoft C's `int` is 16 bits. `tools/wrap16.py` writes its meaning
  into every expression where a 32-bit result could differ:
  - a product that wrapped still wraps;
  - an unsigned comparison is still unsigned.
- **Named constants.** `src/include/game/*.h` names the game's enumerations (unit types, goods,
  jobs, buildings, nations, terrain, fathers, orders, sounds, woodcuts). `tools/constants.py`
  finds the numbers still written as numbers where what receives them says which enumeration
  they belong to (a unit's `type`, a `goods` parameter, a colony's `stock[]`, a variable every
  use of which agrees), and writes the name.
- **The platform** (`src/platform/`) does what the game's assembly modules did, including
  every byte they wrote into the data segment (`machine.cpp`, `dcl.cpp`):
  - the timer, the mouse and its software cursor;
  - the VGA mode and its palette DAC;
  - the BIOS keyboard;
  - the decompressor.

  The host's side is a backend's (`backend.h`). `headless.cpp` serves the tests and
  `opencol-headless`: no time passes, the keys and the mouse come from a script, and there is
  no sound card. `sdl.cpp` serves `opencol`. What the interrupts did between the game's calls
  runs at the game's polling
  places: the key checks, the mouse reads and the tick reads. That covers the timer's counts
  and its palette-cycling hook, at the rate the game programmed into the PIT, and the mouse
  driver's movement handler. With the headless backend none of it runs.
- **The host's loop** (`src/port/fiber.h`). The 1994 game owns its loop: it polls wherever it
  waits and never returns between two frames. The programs run it on a fiber, a stack of its
  own (Windows's fibers, else `ucontext`), and keep the loop on the program's stack
  (`main.cpp`):

      while (fiber_resume(game))            // the game, until a polling place yields
          backend_host(port_yield_wait());  // the events, the screen, the wait it asked for

  `backend_poll` yields (`port_yield`) every 4 ms, when a frame is due, and when the game polls
  in a loop with nothing to do (then the host sleeps until an event or the next millisecond,
  `SDL_WaitEventTimeout`); a key wait and a retrace wait yield too. The host's side
  (`backend_host`) takes the events, presents the screen and takes the screenshots, reading the
  game's memory while the game is stopped at a polling place: one thread, never both at once.
  What can only end the game -- a closed window, a script's `quit` -- is a flag that
  `backend_poll` turns into `platform_exit` on the game's stack, at its next polling place.
  The map editor's waits yield as well (`sdl_window_wait`); it takes its own events while it has
  the window. Without a fiber (the tests' library, `libport`), `port_yield` does the host's work
  in place, as before. The game's code is unchanged and the loop is where a web or mobile host
  needs it: a frame callback that resumes the game.
- **The sound card** (`src/platform/soundcard.cpp`): the original's own driver, 16-bit code,
  runs in a CPU emulator (`third_party/libx86emu`) on the port's memory, on the machine it
  expects: the AdLib's OPL2 chip (`third_party/ymfm`), the Sound Blaster's DSP with its DMA
  and IRQ, EMS for the digitized effects (`COLDIG.BIN`), and the DOS calls it makes. Its timer
  calls (poll at 60.9 Hz, tick at 304.4 Hz) run on the audio thread, so the music keeps its
  tempo; one lock serializes every run of driver code. As in the original, a track that ends
  reseeds `rand()`: a game with sound is not the same game twice, which is why the tests and
  the recordings play with `-C:N`.
- **Microsoft C's library** (`src/port/msc.cpp`):
  - `rand()` produces the same numbers, with its state where the original kept it;
  - `printf` formats with 16-bit widths;
  - stdio uses buffered FILEs where the original kept them.

## The tests

| Test | What it checks |
|---|---|
| `tests/oracle/oracle.py` | Runs the original in DOSBox-X, made deterministic (a pinned seed, a clock that advances one tick per read, zeroed stack frames), and records checkpoints: the data segment and the map at the start of every nation's turn. |
| `tests/lockstep/lockstep.py NAME` | Runs the port on the same scenario and compares every checkpoint with the recording: the data segment, the map planes, the far data segment, the count of `rand()` calls, and in a scripted session the screen before every key and mouse step. Every saved game the original wrote must be one the port wrote, byte for byte. On the first difference it names the global (or the pixel, or the save's byte) and the turn. |
| `tests/unit/diff.py`, `auto.py`, `icons.py`, `sorts.py` | Function by function: the original's machine code, in an emulator (unicorn), against the port's C++, on states the oracle recorded. `auto.py` does it for every function whose parameters are integers and that runs without DOS (`tests/unit/auto.txt` lists each one's verdict). |
| `tests/rules/run.py` | The rules tests: `tests/rules/test_*.py`, each a function that starts a seeded game on the port (`game.py`'s `Game`), runs it to a checkpoint, sets up what it needs through the records' fields by name (`g.dg.g_units[3].type`), calls a game function or lets the game play on, and asserts the outcome. They test what the lockstep cannot: a rule that differs from the original on purpose. They need the player's game and nothing else. |
| `tests/golden/golden.py` | The port's own state, hashed, at every checkpoint of every recording, and every saved game it writes: `tests/golden/NAME.json`, in the repository, written by `tools/gate.py --write-golden` only after a lockstep found every recording identical to the original. `golden.py check` replays them with nothing but the player's game, no DOSBox-X and no recordings, and names the first checkpoint that differs, and the parts of the state that differ there: each record table, the rest of the data segment in 16 blocks named by their first and last globals, each map plane, the far data, the screen (each part's hash, 4 hex digits, beside the checkpoint's). The original's saved games, which the recordings caught, are published as the release asset `opencol-test-saves-1.tar.xz` (tag `test-saves-1`; manifest `tests/golden/saves.txt`): `golden.py fetch-saves` puts them in `build/golden-saves/`, and then a saved game the port wrote otherwise is compared with the original's by record and field (`tests/golden/savediff.py`, the records' layouts as the rules tests read them), and a state that differs names the original's next saved game. The lockstep still says the most: the first byte. The 12 recordings that load a saved game take it from `tests/scenarios/_DECLARE.SAV`. Where the recordings are, the gate checks the golden files in the lockstep's own replay (`lockstep.py --golden`, golden.py's hashes and verdict), not in a second one; golden.py replays only the others. |
| `tools/gate.py` | All of the above. It ends with `GATE: ok` or `GATE: FAILED`; `--status` writes `STATUS.md`. `--gcc` also builds the port with GCC, the Linux release's compiler, and replays every recording on it. A check that passed is not run again while nothing it depends on has changed (its line says `(cached)`): the build by its content (`tools/gatecache.py`'s `binary_id`: no debug map, UUID, signature or version string), the recording, the source, tests and tools, the game, the Python, the environment's switches; only passes are kept, in the user's cache folder that all checkouts share, and `--no-cache` runs all. Every gate on the machine takes its cores from one budget of `OPENCOL_GATE_SLOTS` slots (the cores but two). A full `--gcc --asan` gate on 10 cores: 199 s with nothing cached (175 s before, when a gate took more than its cores; 153 s with 10 slots), 2 s again unchanged or after a docs-only change (140 s before), two at once 281 s each (363 s). `tools/gate_cache_test.py` proves the reuse gives no false green. |

### Playing a scenario: key scripts

A recording can play the game as a person would. Its key script, also `opencol-headless --keys`, is a
list of steps:

- `enter`, `down`, `alt-v`, `f1`, `b` and so on: a key, as the BIOS gives it. `enter@300` waits
  for 300 keyboard polls first (200 by default).
- `click@X,Y`, `rclick@X,Y`, `press@X,Y`, `move@X,Y` and `drag@X1,Y1,X2,Y2`: the mouse, in screen
  pixels. A last number (`click@X,Y,40`) gives the mouse reads to wait before each step (20).
  The mouse moves first, in a step of its own, because the game's mouse read takes the position
  before it asks the driver.

Before each step the oracle records a checkpoint with the screen port's bitmap. The lockstep
therefore compares every screen the player saw, pixel by pixel, as well as the state.

In the original, `tests/oracle/hooks.asm` answers INT 16h and INT 33h from the script. When
the mouse moves, it calls the game's handler as the driver would. With the virtual clock, the
game polls the same number of times between steps in every run. In the port,
`src/platform/headless.cpp` does the same. `tests/scenarios/*.keys` hold the human sessions:
- a new game, the reports and the menus, Europe;
- from a saved game: the colony screen, unit orders, Colonopedia, trade routes, ships in Europe,
  saving, declaring independence and fighting the war as the player, retiring;
- the colony screen and Europe with the mouse.

To write one, run the port headless with `OPENCOL_IDLE_STOP=3000 OPENCOL_SHOT=out.ppm` (the
screen when the script ends) and `PORT_KEYLOG=1` (the function that took each key and each
mouse step). Then record the original with the same script.

Or play it. `opencol --virtual-clock --seed N -C:N` with `OPENCOL_RECORD=game.keys` writes what you
do as a key script: each key with the polls before it, each change of the mouse with the reads
before it. Recorded in the original (`oracle.py run NAME --seed N --script "$(cat game.keys)"
--direct --no-demo`), it replays your game, and the lockstep compares the two.
`tests/scenarios/sdl_recorded.keys` is one such session.

[STATUS.md](../STATUS.md) gives the current corpus and its results:
- AI-only games from 52 seeds, 1492 to the 1720s;
- the War of Independence played from a save, to 1755;
- human sessions played by key scripts, with the keyboard and the mouse.

The port is identical to the original at every checkpoint of every recording.

### When the port differs

- `lockstep.py -v` lists every differing word, by name.
- To find the first `rand()` call where the two runs part:
  1. record the original with its `rand()` callers (`oracle.py run ... --randlog --t0 TICK`);
  2. run the port with `PORT_RANDLOG=file,TICK`;
  3. compare the two logs with `tests/lockstep/randdiff.py`.
- To compare one function's calls:
  1. record the original with `oracle.py run ... --trace FUNCTION`;
  2. run the port with `PORT_TRACE=FUNCTION`.
- `PORT_TICKLOG=from,to` shows who reads the clock.
- In a scripted session, `--randlog` also writes a line for every key read (`K`), every mouse
  read (`m`) and every mouse step taken (`M`), with the tick; `PORT_KEYLOG=1` writes the same in
  the port. The first line that differs places the split.

The differences found so far fall into these kinds:
- a 16-bit product that wrapped;
- Microsoft C evaluating a call's arguments right to left;
- a bug of the original that read one byte past an array: the port reads the variable that sat
  there in the original's stack frame;
- the segment form a far pointer had when the original stored it;
- which copy of a string literal the original used, where the data segment holds several
  (`tools/literals.py`);
- Microsoft C's library: a CR at the end of a text-mode read, `setbuf` flushing first;
- the order of the game's own steps: its mouse read takes the cursor's position before it asks
  the driver.

One kind of difference is not a difference: a pointer the game leaves at a stack frame that
has returned. The port's frames are not where the original's were. `tests/oracle/stale.txt`
lists these pointers; each is one the game sets again before every use. A comparison takes one
as the same when both values point into the stack.

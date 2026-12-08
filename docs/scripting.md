# Scripts: Lua in a sandbox

OpenCol can run small programs written in [Lua 5.4](https://www.lua.org/manual/5.4/), so that
players can add content without building OpenCol: first, map generators
([proposals/map-generators.md](proposals/map-generators.md), OPCOL-3). This page says what a
script may do and why. The code is `src/port/script.cpp` (`script.h` is its interface), on Lua
as it came (`third_party/lua`). Nothing in the classic game runs a script: a game played without
one is the original's, and the gate proves it as before.

## A script is untrusted

A script may come from a download. So it runs in a sandbox, a Lua state of its own that can
compute and nothing else. It cannot read or write a file, start a program, see the clock or
the network, or load other code.

| A script has | Taken out, and why |
|---|---|
| **base**: `assert`, `error`, `pcall`, `xpcall`, `pairs`, `ipairs`, `next`, `select`, `type`, `tostring`, `tonumber`, `rawget`, `rawset`, `rawequal`, `rawlen`, `getmetatable`, `setmetatable`, `print`, `warn`, `_G`, `_VERSION` | `load`, `loadfile`, `dofile` (code from a string or a file), `collectgarbage` (the collector is OpenCol's) |
| **string** | `string.dump` (a function as bytecode, the first step of every known escape from Lua's VM) |
| **table**, **utf8** | nothing |
| **math** | `math.random`, `math.randomseed`: chance is `rng`'s, below |
| **rng**: `rng:int(lo, hi)`, `rng:chance(pct)` | (OpenCol's) |

Not opened at all, and not even built into OpenCol: `io`, `os`, `debug`, `package` (so no
`require`) and `coroutine`.

- **Text only.** A script is loaded as text (Lua's mode `"t"`). Precompiled Lua (bytecode) is
  refused: Lua does not check bytecode, and a crafted chunk can break out of the VM.
- **`print`** writes a line to OPENCOL.LOG (`script NAME: ...`), each line cut at 400 bytes, and
  64 KB in all for a script's state; past that its output is dropped, said once.
- **`setmetatable`** refuses a metatable with `__gc`: Lua runs a finalizer without the
  hook below, so an endless loop in one could not be stopped. The strings' metatable and the
  rng's are hidden: `getmetatable("")` is `false`.

## Limits

A script that loops forever or eats memory stops with an error; OpenCol goes on.

- **Memory**: the state's whole heap is capped through the allocator Lua is given (64 MB unless
  the caller says otherwise). Past it, an allocation fails as Lua's "not enough memory": the
  script stops, and the player reads "NAME: the script needed more than 64 MB of memory".
- **Time**: each load and each call may take 5 seconds unless the caller says otherwise. The
  time the game itself spends inside `classic.build_check` and `classic.find_continents` (its
  loading screen) is not counted. Past it the script is stopped: "NAME:LINE: the script ran too
  long (more than N ms)". A script that catches that error with `pcall` is stopped again at its
  very next instruction.
- **How**: a script runs with no hook. Lua 5.4 stops at every instruction while any count hook is
  set, whatever its period, which cost a map generator about a third of its time. Instead a
  watchdog thread (`src/port/watchdog.h`) waits, and when the time is up sets the hook from
  outside, as Lua allows: it stops the script's thread for that moment (a signal on macOS and
  Linux, the thread suspended on Windows), the way Lua's own `lua` stops a script on Ctrl-C.
  Should the watchdog be missing (its thread could not be made), the run is counted by a hook
  every 1000 instructions instead, 250,000 instructions to the millisecond.
- **The time is a machine's**: a script near its limit could finish on a fast computer and be
  stopped on a slow one. A map generator should take a small part of it: Classic (Lua) takes
  about a tenth of a second on the largest map.
- **Known limit**: the script is stopped at its next VM instruction, not inside one of Lua's
  C functions. A pathological pattern (`string.find` with many `.-` on a long string) can take a
  long time inside one call. It cannot get out of the sandbox, only be slow.

## The same seed, the same result

A map generator must make the same map from the same seed on every machine, so that a seed can
be shared.

- **`rng`** is a PCG32 generator of the script's own, seeded by the caller (pcg32_srandom with
  the sequence "OpenCol"). `rng:int(lo, hi)` is an integer from lo to hi, both included, without
  bias (at most 2^32 values); `rng:chance(pct)` is true pct times in 100 (an integer 0-100) and
  always takes one draw, whatever pct. The tests check a fixed sequence on every compiler.
- It **never** draws from the original's `rand()` nor from the random streams
  (`random_streams.h`): one draw more there and the classic game is no longer the original's
  (`src/game/map/README.md`, "Careful here").
- **Tables keyed by strings** are walked by `pairs` in the same order in every run: OpenCol
  builds Lua with one seed for its string hashes (`cmake/lua_user.h`), not the time and the
  addresses Lua mixes in by default. Tables keyed by tables or functions are walked in an order
  that depends on memory addresses: sort, or use `ipairs`.
- **Integers** are exact everywhere (64-bit). **Floats**: `+ - * /` and `math.sqrt` are IEEE and
  the same on x86-64 and ARM64, but `math.sin`, `math.exp` and the like come from each system's C
  library and may differ in the last bit, and the 32-bit Windows build may compute with more
  precision. A script that must reproduce exactly keeps to integers.
- `tostring` of a table or a function shows an address: different in every run.

## A map generator's `classic`

A script that build_map runs as a map generator (`src/port/mapgen.h`,
[proposals/map-generators.md](proposals/map-generators.md)) gets one more table, `classic`: the
calls the original's New World generator makes, so that a script can be that generator again,
draw for draw. No other script has it.

- **The game's calls work only while build_map runs the generator**: anywhere else they raise
  "classic.NAME: only in a map generator, while build_map runs it". They are the only way a script
  reaches the map or the original's `rand()`.
  - `width()`, `height()`, `choice(i)` (the CUSTOMIZE choices, 0 to 4; `generate` also gets them as
    its arguments: `generate(w, h, c0, c1, c2, c3, c4)`).
  - `get(plane, x, y)`, `set(plane, x, y, v)`: planes 0, 1 and 3 (1 and 3 are scratch while it
    runs), addressed as the original's `buffer_get` addresses them, one square past each edge at
    most. `fill(plane, v)`, `fill_rect(plane, x, y, w, h, v)`, `frame_rect(plane, x0, y0, x1, y1, v)`,
    `copy(dst, src)`: the original's `port_fill`, `fill_rect`, `frame_rect` and do_rivers' copy.
  - `rand_range(lo, hi)`: the original's `rand_range` on the original's `rand()`. The generator
    takes `rand()`'s state at its first draw and hands it back, with the count of its draws, before
    each call into the game and at its end: the game then goes on as after the original's
    generator. A generator that never calls it never touches `rand()`.
  - `find_continents()`, `region_size(i)`, `water_access(x, y)`, `build_check()`, `ocean(x, y)`,
    `on_map(x, y)`, `is_ocean(x, y)`, `terrain_at(x, y)`, `per_area(n)`, `per_width(n)`: the game's
    functions, returning their C integers (0 is false, as in C).
  - `dir_dx`, `dir_dy`, `ortho_dx`, `ortho_dy`, `ring_dx`, `ring_dy`: the direction tables, indexed
    from 0 as the C indexes them.
  - `leave{land_count = , x_lo = , x_hi = , y_lo = , y_hi = , x = }` writes what the original's
    block leaves in the memory (`g_x_lo`, `g_y_lo` as bytes; `x_hi`, `y_hi` whole, as OpenCol keeps
    them for a bigger map), and `rivers_begin()` / `rivers_end(move, ni)`
    hold do_rivers' two stack variables where do_rivers keeps them while a port of it calls
    `build_check`. Only a copy of the original that must match it byte for byte needs these.
- **C's integer arithmetic**, always there: `i16(v)` and `i8(v)` wrap to a signed 16- or 8-bit
  integer; `div(a, b)` and `mod(a, b)` are C's `/` and `%`, which round towards zero (Lua's `//`
  and `%` round down: `classic.div(-7, 2)` is -3, `-7 // 2` is -4); `sar(v, n)` is a right shift
  that keeps the sign (Lua's `>>` shifts zeroes in).

## For OpenCol's code

```c
Script *s = script_new(NULL, seed);                 /* the default limits */
if (script_load(s, "pangaea.lua", text, len) == SCRIPT_OK &&
    script_call(s, "generate", args, nargs) == SCRIPT_OK)
    n = script_result_int(s, 0);
else
    tell_the_player(script_error(s));                /* one line; the log has the stack */
script_close(s);
```

`script_load` runs the script's top level; when it returns a table, `script_call` looks for the
function there first, then among the globals. The results of the last load or call are read
with `script_results` and `script_result_*`. `src/port/README.md` lists the functions, and
`tests/rules/test_script.py` tests every rule on this page (it needs no game:
`python3 tests/rules/test_script.py build/cmake/libport.so`; `tools/ci.py` runs it on each of
its builds).

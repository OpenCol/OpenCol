# Proposal: scripted map generators (OPCOL-3)

**Status:** design, for discussion. Built so far: the Lua runtime and its sandbox
([docs/scripting.md](../scripting.md), OPCOL-4); the seam inside `build_map(0)` with the original's
generation calls for scripts, `classic` (`src/port/mapgen.h`, OPCOL-63), chosen by
`OPENCOL_MAP_GENERATOR` only; **Classic (Lua)** (`MAPGEN/classic/generator.lua`, OPCOL-64), the
original's generator in Lua, proven the same as the C++ for every CUSTOMIZE choice.

A new world today comes from one generator, the original's (`build_map`, `src/game/map/generate.cpp`,
ovl20_64154), steered by the five CUSTOMIZE choices. This proposal lets a player choose another
generator, written as a **Lua script**, while the original stays the default and stays byte for
byte the original's. Later, generators can be downloaded and shared like maps.

## Where it sits in VISION.md

- It is an **Addition**: new content, switched on by choosing it. The default is always
  *Classic (1994)*, the original's code, untouched.
- The gate is not affected: the classic path runs exactly the lines and the `rand()` draws it runs
  today. A scripted generator never runs inside a recording.
- A game made on a scripted map is a normal game afterwards: its map is in its saved game like
  any map, so the script is never needed again to load it.

## The key decision: a generator replaces build_map(0)'s block, and nothing else

The first draft of this proposal made a script's map an in-memory `.MPX`, run through the
loaded-map path (`build_map(1)`). Reading `build_map` closely (OPCOL-3) showed why that is wrong.
A New World and a loaded map differ in more than the block that makes the land:

- `build_map` draws the scenery seed (`g_scenery_seed = rand_range(1, 32767)`) **before** the
  `if (loaded == 0)` block, for both.
- After the block, the four start slots are drawn differently: on a New World the human's is
  `rand_range(1, 2)`, one of the middle two; on a loaded map `rand_range(0, 3)`.
- The Pacific's limit is `w / 2` on a New World and `w - 16` on a loaded map.
- `america_map` and `g_custom_map` also choose the villages (TRIBE.TXT, an `.MPP`, or random), and
  add America's two squares at 21,1 and 43,68.

So a generator replaces **exactly the body of `if (loaded == 0)`**, which is now its own function,
`generate_new_world` (`src/game/map/generate.cpp`), taken out as it was. Everything before and
after it stays the original's C++, for every generator. A generated map therefore plays as a New
World: random villages, the Pacific to `w / 2`, the human's start slot drawn as on a New World. A
generator that wants its own start squares or villages sets them through `map_layers.h`, which
`build_map` and `natives/settle.cpp` already read.

```mermaid
flowchart LR
  A["build_map(0)"] --> S["scenery seed: rand_range(1, 32767)"]
  S --> B{"mapgen_new_world: the generator chosen"}
  B -- original, the default --> C["generate_new_world: the original's block, rand()"]
  B -- classic-cpp --> D["the same block through the interface (its proof)"]
  B -- script.lua --> E["Lua: generate(w, h, c0..c4), the table classic"]
  E -- fails --> C
  C --> R["the frame, continents, the Pacific to w/2, fish, start slots: the original's"]
  D --> R
  E --> R
```

### The interface (`src/port/mapgen.h`)

A generator gets the map's size and the five CUSTOMIZE choices, the planes 0, 1 and 3 (1 and 3
are scratch while it runs, as the original uses them), and the calls the original's block makes:
`map_find_continents` (and `g_region_size`), `water_access`, `build_check`, `ocean`, `on_map`,
`terrain_is_ocean`, `terrain_at`, the planes' fills and copy, and the direction tables.

- **The original's random numbers**, for a generator that must be the original's again: drawn on
  `rand()`'s own state with Microsoft C's LCG and `rand_range`'s formula. The generator takes the
  state at its first draw and hands it back, with its count of draws for the lockstep's
  `g_rand_calls`, before each call into the game and at its end. A generator that does not draw
  this way never touches `rand()`; its chance is its own `rng`.
- **What the original's block leaves in the memory**, which the lockstep compares: `g_land_count`,
  the land's box (`g_x_lo`, `g_y_lo` bytes; `g_x_hi`, `g_y_hi` counts that OpenCol keeps whole on a
  bigger map, their bytes in the data segment), build_map's DOS_LOCAL `x`, and do_rivers' two
  DOS_LOCALs (`move`, `ni`), held where do_rivers keeps them while a copy of it calls `build_check`.
- **Lua's view of it** is the table `classic` ([scripting.md](../scripting.md)), with C's
  integer helpers (`i16`, `i8`, `div`, `mod`, `sar`) a copy of the C code needs.

The proof: the original's block run as a generator through the interface (`classic-cpp`) leaves
the same memory, planes, `rand()` state and count as the original's, for all 243 CUSTOMIZE
choices and several `rand()` states, at 58 x 72 and at 120 x 150 (`tests/rules/test_mapgen.py`).

## Why Lua

| Option | For | Against |
| --- | --- | --- |
| **Lua 5.4** (recommended) | The genre's convention: Civilization V/VI map scripts, Freeciv. ~250 KB of portable C, MIT licence, vendored unmodified in `third_party/` like ymfm. Easy to sandbox (no `io`/`os`/`require`, memory cap via the allocator, instruction budget via a hook). 64-bit integers native. | Floats: see determinism below. |
| Parameters only (JSON presets for the Classic generator) | Trivial, no engine | Not a new generator; cannot make Pangaea, real-Earth, mirrored maps. Worth doing anyway as presets (below). |
| QuickJS / JavaScript | Familiar | Bigger, not the modding convention for this genre. |
| Squirrel, Wren | Small | Few modders know them. |
| Python | Familiar | Far too heavy to embed and sandbox. |
| WebAssembly | Any language | Heavy runtime, hard for hobbyists. |

## The script

A generator is a folder (a zip later), so it can carry a manifest, translations and a preview:

```
MAPGEN/
  pangaea/
    generator.lua
    preview.png        (optional)
```

```lua
-- generator.lua
return {
  api     = 1,                         -- the API version it was written for
  id      = "pangaea",                 -- stable, never reused
  name    = "Pangaea",
  version = "1.0.0",
  author  = "...",
  sizes   = { min = {40, 50}, max = {228, 228} },   -- optional
  params  = {                          -- shown on the setup screen
    { key = "land",  name = "Land mass", type = "choice",
      values = {"Small", "Moderate", "Large"}, default = 2 },
    { key = "lakes", name = "Lakes", type = "int", min = 0, max = 20, default = 5 },
  },
  generate = function(map, rng, p)
    for y = 0, map.h - 1 do
      for x = 0, map.w - 1 do
        local n = map.noise(x, y, 8)              -- 0..1023, deterministic, in C
        if n > 600 - p.land * 60 then
          map:set(x, y, T.GRASSLAND)
        end
      end
    end
    map:river_from(30, 20)                        -- engine helper: flows to the sea
    map:start(NATION.ENGLAND, 55, 14)             -- optional; else the game's own
  end,
}
```

### API v1 (what the script sees)

- **Size and squares:** `map.w`, `map.h`; `map:get(x,y)`, `map:set(x,y,terrain)` with the 18 terrain
  ids (`T.TUNDRA` … `T.RAIN_FOREST`, `T.ARCTIC`, `T.OCEAN`; sea lanes are the engine's); `map:hills(x,y)`, `map:mountains(x,y)`,
  `map:river(x,y,major)`. The script writes **what a player sees**; the engine encodes the plane-0
  byte (`MAP0_HILLY`, `MAP0_RIVER`, the forest bands) so a script can never write an impossible byte.
- **Randomness:** `rng:int(lo,hi)`, `rng:chance(pct)`: a PCG32 of its own, seeded from the
  **map seed**, never the original's `rand()`. The same script, version, parameters, size and
  seed always give the same map, so a seed can be shared ("try seed 48213 on Pangaea").
- **Helpers in C** (fast, and identical on every platform): value/simplex `map.noise(x,y,scale)` in
  integers, `map:flood(x,y)` (a land mass's squares), `map:distance`, `map:coast(x,y)`,
  `map:river_from(x,y)` (downhill to the sea, as the original's rivers join), `map:climate(lat)` helper.
- **Optional layers** (each one, when the script does not set it, comes from the game's own rules,
  as on a `.MP` without it): `map:resource(x,y)`, `map:rumour(x,y)`, `map:start(nation,x,y)`,
  `map:village(tribe,x,y,capital)`.
- `log(...)` to OPENCOL.LOG. Nothing else: no files, no clock, no network.

### Sandbox (a downloaded script is untrusted)

- Only `base` (without `load`, `loadfile`, `dofile`, `collectgarbage`), `string`, `table`, `math`
  (with `math.random` removed), `utf8`. No `io`, `os`, `debug`, `package`, `require`; text chunks
  only (no bytecode, which can escape the VM).
- Memory cap through `lua_newstate`'s allocator (e.g. 64 MB), instruction budget through a count
  hook (e.g. a few hundred million; a 228 x 228 map is ~52 k squares, a typical script needs well
  under a second). Over budget: the script is stopped, the player told.
- The script runs inside `build_map(0)`, in place of the original's block. It reaches the planes
  only through `classic.get`/`set` and the fills, which keep to the planes 0, 1 and 3 and to the
  reach of the original's own reads; the game's code after the block then reads the map as it
  reads the original's.

### Determinism

Integer math and the C helpers are identical everywhere. Lua floats (`+ - * /`, `sqrt`) are
IEEE and identical on x86-64 and ARM64; `math.sin`, `math.exp` etc. come from each platform's libm
and may differ in the last bit, and the 32-bit Windows build may compute with x87 precision.
So: the API offers integer noise and fixed-point helpers, the docs say "a seed reproduces exactly
only with integer math", and bundled generators use only those. This only matters for sharing
seeds and for tests: the game itself keeps the map in its saves.

## Validation and normalising (after the script, before the game)

The game's code assumes things the original's generator always guaranteed. The engine checks and
repairs, or refuses:

- **Repaired silently:** the outer frame (`build_map`'s rest, after the block, already writes the ocean and
  sea-lane frame and the Arctic rows 0 and h-1); any byte the encoder could not produce.
- **Required, else refused with a reason:** high seas reachable along the east edge for the four
  start rows (`start_x` is found by walking west from `w-2` over sea lanes); enough land for 8
  tribes' villages and 4 colonies; land masses and oceans within 15 + 15 regions
  (`map_find_continents`), or the player told the rest share region 15, as on any map.
- **Refused:** a size the program cannot play (`MAP_SIDE_MIN`..`MAP_SIDE_ROOM`, `g_limits.map_cells`).

On refusal: *"This generator could not make a map (reason). Try another seed / Use Classic."*

## Where the player chooses

- **New game:** *Start a game in a NEW WORLD* and *CUSTOMIZE New World* get one more line,
  **Generator: Classic (1994)**, which opens a list of the installed generators. Choosing a script
  replaces the CUSTOMIZE grid with that script's `params`, plus **Map seed** (random, editable).
  *Classic* keeps the original's screen exactly. Any size choice comes with issue #24 (bigger
  maps); a script's `sizes` limits what is offered.
- **Map editor:** *Generate random map* gets the same Generator line, so a scripted map can be
  edited by hand and saved as an `.MPX` (and shared as a map, with no script needed).
- **Settings → Folders** shows where generators are installed.

## What a saved game and a map remember

The map is already in the saved game. A new KEEP (not REQUIRED) chunk `GENR` in `.SVX` and in an
`.MPX` the editor saves records **generator id, version, API version, seed, size, parameters**: shown
in the game's info, written to OPENCOL.LOG, and enough to make the same map again. The original's
`.SAV` is untouched; an older OpenCol skips the chunk.

## Downloadable generators (later phase)

- A generator is a zip of its folder; it is installed by unzipping into `MAPGEN/` in OpenCol's
  own folder (beside saves and maps). Bundled ones ship in the release zip and are read-only.
- The list shows name, author, version, API version; an `api` newer than the game's is listed
  greyed with "needs OpenCol x.y". A script with the same `id` from two places: the user's wins.
- An in-game browser of a community index (as for maps) is a separate decision, with the same
  rules as any download.

## Bundled generators (first release)

1. **Classic (1994):** the original's C++ code, not a script. Default.
2. **Continents** — two or three large continents with an ocean between, islands off the coast.
3. **Pangaea** — one land mass, inland lakes and long rivers.
4. **Archipelago** — many islands, for a naval game.
5. **Classic (Lua)** (built, OPCOL-64: `MAPGEN/classic/generator.lua`) — the original's block
   rewritten in Lua on `classic`, making the *same* map as the original for the same seed and
   choices, and the template modders copy. A variant ("Classic, but wetter") leaves
   `classic.rand_range` for its own `rng`, so the Classic game is never affected
   ([MAPGEN/README.md](../../MAPGEN/README.md): making a variant).

## Plan

1. **The seam** (done, OPCOL-63): `generate_new_world` out of `build_map`, the generators'
   interface and `classic` for Lua, chosen by `OPENCOL_MAP_GENERATOR` (`original`, `classic-cpp`, or
   a script's path). Proven by `classic-cpp`, the original's block through the interface. Gate
   unchanged with the default.
   - **Classic (Lua)** (done, OPCOL-64): the original's block in Lua, one Lua function per C
     function. **Proven**: `tests/rules/test_mapgen_lua.py` runs the C++ and the Lua from the same
     memory for all 243 choices x 20 seeds, at 58 x 72 and at 120 x 150, and finds the same
     planes, `rand()` state and count, land box, regions and the whole 1 MB, the block alone and
     `build_map(0)` whole. It needs no game (a stand-in data segment with the direction tables), so
     `tools/ci.py` runs it; with the game, it also runs on the original's own tables. A map takes
     about 10 ms in Lua at 58 x 72 (1.5 ms in C++), 40 ms at 120 x 150. Two things the port had to
     copy exactly: the original's `ABS` is a macro, so the climate bands' `ABS(... rand_range(1, 16)
     ...)` draws twice a square; and `ha`/`hb`, the hills' chances, carry over from the last
     square on hills and mountains.
2. **Lua and API v1, terrain only:** vendor Lua 5.4 in `third_party/lua` (unmodified), the sandbox,
   the encoder, validation, `GENR`, one bundled generator, the New-game Generator line and the
   params screen. Tests: same seed → same planes hash on every platform in CI; sandbox escapes
   refused; budget exceeded stops cleanly.
3. **Layers and the editor:** resources, rumours, starts, villages from scripts; the editor's
   Generate random map with generators; a preview minimap on the params screen.
4. **Packages:** zips, the user folder, API versioning, the docs for modders
   (`docs/MAPGEN.md`, the API reference, `classic-like.lua`).
5. **Later:** a community index / in-game download.

A cheap win that needs no script, possibly before step 2: **presets for the Classic generator**
(named sets of the five CUSTOMIZE values, including the hidden fifth that sets the hills pass,
which the menu always leaves at 1). Still the original's code and draws.

## Questions for Daniel / the community

1. **Lua 5.4** as the language: agreed? (Lua is the genre's habit: Civ V/VI map scripts.)
2. Is a generator an **Addition** with no `[Rules]` line (the choice is per new game, on the setup
   screen), or should `OPENCOL.INI` also have a `generator=` default?
3. Scripts may set **villages and start squares** (API v1) or only terrain at first?
4. Should the computer players' `map_analysis` stay exactly the original's on scripted maps
   (proposed: yes, it reads any map)?
5. Downloads: only manual install for now, or plan the community index together with the map
   catalogue?

## Checks that need doing when building

- (Settled by the seam's place inside `build_map(0)`: `america_map` and `g_custom_map` stay 0 for
  a generated map, so the Pacific's limit, the random villages and the start slots are a New
  World's, and America's two squares are not added.)
- `random_activate(g_random_seed)` before `build_map`: a script that draws from its own `rng`
  and not `classic.rand_range` leaves `rand()` where the block found it, so the game's later
  draws (villages, start slots, `year_lo`) see a different `rand()` state than on Classic. Fine
  (not Classic anyway), but the map seed must be shown, separate from the game seed.
- `build_check` per row of a script's output keeps the loading screen alive on a big map.

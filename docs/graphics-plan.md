# Plan: switching between DOS and Windows art in the game

Status: **design, for discussion**. Nothing here is implemented.

[Proposal 22](proposals/22-windows-graphics-switch.md) answered issue #22 and stopped at
"research first": nobody knew how the 1995 Windows edition colours its sprites, or which Windows
picture goes with which DOS one. This plan does that research, answers both questions, and turns
the proposal's reading A into a design. It includes the list of decisions the maintainer has to
make and the technical requirements every step must meet.

## In one paragraph

The game keeps drawing its 320 x 200 DOS screen exactly as today. Beside every display port, in
OpenCol's own memory, a **twin** twice the size receives the same draw calls. Each icon, tile or
sprite the game draws into the port is drawn into the twin from an **art pack**. A pack is an
open set of PNGs plus a manifest: one image per DOS item, at twice the size. An importer makes a
pack from the player's own Windows files. Where a pack has no image for an item, the twin
receives the DOS pixels doubled. The window shows either the DOS layer or the twin, and **F12**
switches between them at any moment. The rules never read the twin, so the game cannot tell
which one is shown. The twin is also self-checking: with an empty pack it must equal the DOS
screen doubled, pixel for pixel, at every checkpoint of every recording.

## What it rests on

### The Windows edition draws the DOS game's pieces at 2x

The Windows code is a port of the DOS code. It keeps the DOS icon numbers and adds fixed
offsets. Facts below come from the Windows decompilation (function names as it spells them) and
from the shipped `COLDATA*.DLL` files read with the colwin decoders.

- **The map and its pieces come from one atlas.** At start-up `init_sprites` cuts CVPC 201
  (`COLDATA1`, 1280 x 480) into 32 x 32 cells on a 33-pixel grid. `init_water_sprites` adds the
  rivers and shores from CVPC 204. The public format notes call CVPC 201 "a reference sheet";
  that is wrong, and the notes need correcting.
- **Composition is the DOS one.** `map_draw_square` draws the base square, then up to four seams,
  then forest, hills, mountains, rivers and roads at the DOS bases (forest 0x41+mask, hills 0x31+,
  rivers 0x01+/0x11+, mask N8 S4 W2 E1). Then come the resources, the rumours and the coast
  quarters.
- **The DOS items pair with Windows items by fixed rules.** Each rule below was checked against
  the images, side by side:

  | DOS | Windows | Rule | Size |
  |---|---|---|---|
  | `TERRAIN.SS` item k (12) | atlas cell {0..7, 17, 24, 25, 26}[k] | `tile_index` | exactly 2x |
  | `PHYS0.SS` item i (154) | atlas cell 28 + i | all 154 | 2x; the 8 x 8 coast corners are composites |
  | `ICONS.SS` item i (131) | atlas cell 262 + i | all 131; Windows leaves exactly the DOS empty slots empty | about 2x, cut rectangles with hotspots |
  | `BUILDING.SS` item i (48) | SPRT 351 + i | `pic_id = building + 1` in both; 3 exceptions (16, 46, 47) | 2x wide, about 2.4x tall |
  | `IND{t}A{m}` (32) | SPRT 260 + 4t + m | all 8 tribes | 2x / 2.4x |
  | `MSS0-5`, `MYR0-3` | SPRT 210-215, 220-223 | by image | 2x / 2.4x |
  | `CC-nn` (25 Fathers) | SPRT 700 + nn | by image | about 2.4x |
  | `SCORE01-24`, `WDCUTnn`, `LEVN0001-10`, `REPORT1-8` | CVPC 500-523, 399 + nn, 1200-1209, 300-307 | ranges | different aspect, or framed in 640 x 480 |

  About 400 items follow these five rules. About 50 to 70 must be paired by hand: the King, the
  throne rooms and nation drapes, the full-screen pictures, the calligraphy frames, and the wood
  and parchment pieces. DOS icon numbers start at 1: `draw_icon(n)` draws sheet item n - 1.
- **Colours follow a fixed rule.** Proposal 22 called this the blocking question. The answer:
  - The Windows game has one 256-entry palette, `g_game_palette`.
  - Sprite pixels are absolute indices into it.
  - Each background picture loads its colours into a fixed range of that palette.
  - The in-game range 40-135 is the same on every screen: CVPC 201, 204, 250 and 251 agree,
    96 of 96 colours.

  So:
  - **Map, units, goods and buildings** take CVPC 201's colours at 40-135. They draw only in
    40-129, and are therefore fully known.
  - **Founding Fathers** use CVPC 750's range (16-219). **Woodcut capitals** use CVPC 1305's
    range (187-219).
  - **Portraits** use the colour table whose id equals the portrait's sprite id.
    `Popup_compute_size` calls `CTable_Init(&g_game_palette, id)` with the same id it gives
    `Sprite_Init`:
    - leaders: nation + 0xdc;
    - advisors: + 0xd2;
    - natives: (tribe << 2) + anger + 0x104;
    - the King: sprite 125, table 111.

  The public notes' "heuristic" pairing is the program's rule. `COLDATA6` scored 0 of 4 because
  its buildings and Fathers are never drawn through a colour table. Every sprite's true colours
  can therefore be computed at import time.
- **The Windows screens are not the DOS screens doubled.** The edition uses native window
  coordinates, with no 320 x 200 logical space:
  - the map is a resizable child window of 32-pixel squares at zoom 0;
  - the colony is 640 x 440, with 15 hand-placed building sites;
  - Europe is 640 x 454;
  - popups are real windows with list boxes and buttons;
  - menus are native.

  **Only the per-item art can be carried into the DOS layout**, not the screens.
- **Text is GDI TrueType** (Arial, Times New Roman), measured with `GetTextExtentPoint`. No font
  ships with the edition. Decorative lettering is sprites: drop caps 500-525, and calligraphy
  5000+ in `COLDATA0` (54 px tall, 10 frames per letter).
- **There is no palette cycling.** Windows water does not animate; `palette_rotate` has no
  callers. Fades use `AnimatePalette` in the opening only. Elsewhere the transitions are fizzles
  and wipes.

### What OpenCol draws, and where it can be followed

Measured at bb3707a.

- **Display ports** are ordinary `DosPort` records (`records.h:661`), the same as data ports:
  - display: `g_screen_port`, `g_europe_port`, `g_tmp_port` (the save-under), `g_slide_port`,
    `g_cursor_port`, the texture ports, and the wide-view canvases (`canvas.cpp:21`);
  - data: the map planes (`dgroup.h:476-479`);
  - stack ports used as either: `drag.cpp:16`, `minimap.cpp:16`, `main_menu.cpp:181`.

  Nothing distinguishes the two kinds today. Every primitive already starts with a
  `port_is_canvas` test, the natural place for a twin hook.
- **About 465 draw and present calls** reach roughly twenty primitives:
  - icons: `draw_icon` 97 calls, `draw_icon_scaled` 13, the two `_under` draws, `draw_icon_shadow`;
  - tiles: 4 draws;
  - text: `draw_text`, 25 calls;
  - fills, lines and blits: `primitives.cpp`.

  Two kinds of write bypass the primitives:
  - the minimap writes pixels through `port_pixel`;
  - `load_picture` and `pic_load_181f_044e` read `.PIK` files straight into a port's bits.
- **Read-back draws** (8 call sites): `draw_icon_under`, `draw_icon_scaled_under`,
  `tile_draw_under`, `tile_draw_small_under`, `replace_colour`, `shade_blit`.
  - Four of them compose the map's terrain into `g_europe_port` (`terrain.cpp:259-274`). The
    twin must follow them exactly.
  - Proposal 22 listed `draw_icon_shadow` as a read-back draw. It is not one: it draws a solid
    silhouette.
- **Draws carry no identity.** An icon draw receives the sheet's address and an index. Sheets
  come through `sheet_load` and `pool_load`, and the pool reuses one buffer, so an address
  names different sheets over time. Tiles are a raw array built by `tiles_load` from terrain
  icons. Pictures are bytes in a port.
- **Colour reaches the window only as DAC state** (`machine.cpp:378-400`). That covers the
  fades, the water cycling and the palette changes. `convert` in `sdl.cpp:97-161` maps the
  8-bit frame through the DAC, which is the one place a twin would be presented.
- **The guarantees:**
  - lockstep and golden hash the data segment (every `DosPort` record and `g_mem_request`
    included), the map planes and the far data segment;
  - replays record display settings in their header.

  A twin that lives outside `g_mem` and never allocates through the game is invisible to all
  of them.

The research outputs are kept in `build/graphics-research/` (ignored): the Windows cut table as
data (`win_art_table.json`, 364 entries), the pairing scripts, and DOS/Windows contact sheets.

## Design

### The twin

- **One twin per display port**, kept in a map from the port's bits address to a buffer of
  2W x 2H. Twins are made when a display port is made (`port_create` for the listed ports, and
  `make_canvas`), and dropped when its block is freed.
  - A port without a twin is a data port, and the twin hooks ignore it.
  - A blit **from** a port without a twin **into** one with a twin writes the source's DOS
    pixels doubled. A display port that was forgotten therefore looks like DOS art, never like
    garbage.
- **A twin pixel has two kinds**, kept in a 32-bit word:
  - **indexed:** a DOS palette index. It is shown through the DAC, as today, so fades, water
    cycling and palette changes act on it exactly.
  - **direct:** an RGB colour from the art pack. Each direct pixel also remembers the DOS index
    of the 2 x 2 block it covers. The window shows it as
    `rgb x DAC[dos] / base[dos]`, per channel, where `base` is the palette the game last set.
    A fade or a partial palette change then dims Windows art exactly where it dims the DOS art,
    without knowing what kind of fade it is.
- **Every write goes to both layers, at the same rectangle times two:**
  - `fill_rect`, `port_fill`, `hline`, `vline`, `frame_rect` write indexed pixels;
  - blits copy twin to twin;
  - `.PIK` loads, `port_pixel` and anything else with no art write indexed pixels doubled.
- **Icon, tile and text draws** look up the item in the pack:
  - **found:** the pack image is drawn, clipped to the DOS item's box times two. The clip is a
    requirement, not a choice. The game erases and redraws by DOS rectangles, so art that
    spilled outside the box would leave stale pixels the game never clears.
  - **not found:** the DOS draw's own pixels are copied in, doubled. The twin hook runs after
    the DOS draw and reads the pixels it just wrote.
- **Read-backs ask the DOS layer.** Each DOS pixel stands for a 2 x 2 block of the twin, and
  the DOS layer is the authority for every read-back:
  - an `_under` draw writes a twin block only where the DOS pixel was 0 **before** the DOS draw;
  - `replace_colour` rewrites the blocks whose DOS pixel matched, as indexed pixels;
  - `shade_blit` maps indexed pixels through the shade table. Direct pixels are scaled by
    `base[shade[dos]] / base[dos]`.
- **Identity registry.** The address of every sheet loaded through `sheet_load` or `pool_load`,
  and every font from `ff_load`, maps to (file, index base). The entry is replaced whenever the
  pool reuses the address. `tiles_load` records which terrain item made each tile.
  `load_picture` records which picture now fills which port, for the full-screen art, which
  comes later.

### Art packs

- **The format** is a folder (or zip) of PNG files plus `manifest.txt`. Each line pairs a DOS
  item, as `ICONS.SS:262` or `COLONY.PIK`, with an image and an anchor.
  - Images are RGBA at twice the DOS item's size.
  - A pack declares which DOS release it was made for, and its own licence.
- **The Windows importer** reads the player's `COLDATA*.DLL` files (NE resources: SPRT, CVPC,
  CTAB). It applies the colour rule above and the pairing table, and writes a pack into the
  preferences folder.
  - It runs once, from Settings or `opencol --import-windows DIR`.
  - It is C++ inside OpenCol, with the colwin decoders as its reference, so players need no
    Python.
  - It refuses files it does not recognise, checked by size and hash per known release.
- **The same mechanism serves other art:**
  - a "smooth DOS" pack made by running xBR or hq2x over each DOS sprite, sprite by sprite
    (cleaner than a whole-frame filter, which smears across sprite edges);
  - community art.

  Neither needs the Windows CD.
- **OpenCol ships no art from either edition.** A pack made by the importer stays on the
  player's machine.

### Showing and switching

- `convert` takes the twin when the art view is on, or the DOS frame when it is off. The page
  composition, the dimmed backdrop and the cursor overlay stay as they are, at twice the
  coordinates.
- **F12** switches the view instantly: both layers are always up to date while a pack is
  loaded. Settings, Display gets **Art: DOS / *pack name*** and **Import Windows art...**.
- **OPENCOL.INI** gets `art=` (the pack) and `windows=` (the Windows edition's folder; proposal
  23's CD music can share it).
  `opencol-headless` makes no twin unless a test asks for one.
- **UI scale:** the twin is 2 window pixels per game pixel. At UI scale 2x or 4x it is shown 1:1
  or doubled. At 3x it uses the existing sharp filter. At 1x it is reduced.

## Technical requirements

Each step must meet all of these, and the gate checks each one.

1. **The rules never see the twin.** The twin is not in `g_mem`. It never calls `far_alloc` or
   the DOS heap. It never changes a `DosPort` record, `g_mem_request`, the palette state or the
   number of `rand()` calls. Lockstep and golden pass with the twin on, at every recording, in
   both views.
2. **Identity with an empty pack.** With no pack images, every twin equals its DOS port doubled
   (indexed pixels, 2 x 2), at every checkpoint of every recording and scripted session,
   including wide view and the `switch` runs. This exact test catches any draw, blit or direct
   write the twin misses.
3. **Display follows DOS layout only.** Pack art is clipped to the DOS item's box times two, and
   anchored by the manifest. No pack can move, widen or reorder anything the game lays out. Text
   widths stay the DOS fonts' widths.
4. **Read-backs are decided by the DOS layer.** The twin is never read to make a decision, only
   to present it.
5. **Fades and palette changes reach direct pixels** by the DAC/base ratio of the DOS index
   under them. Checked by a scripted fade with an all-direct test pack: each frame must equal
   the DOS frame's ratio applied to the pack colours.
6. **Missing art falls back, never fails.** Each of the following shows DOS art doubled and logs
   one line: a missing image, a missing or unreadable pack, an unknown file in the Windows
   folder, or a port without a twin.
7. **The importer is exact and refuses what it does not know.** For known releases, the pack's
   colours equal the decoders' reference output (a test with the player's own files, run
   locally like the other game-data tests).
8. **Cost:** at 2x, the twin is four times the DOS pixel work, all in native memory. A late-game
   AI turn in the window must not be measurably slower with the twin on. The present must stay
   within its 16.7 ms frame.
9. **No art in the repository.** Tests use generated packs (solid colours, item numbers drawn
   as digits), never Windows or DOS images.

## Decisions

1. **What the art view covers.**
   - a) the map screen only: terrain, `PHYS0`, `ICONS`;
   - b) a + buildings and portraits (the colony screen, popups, Congress);
   - c) b + the full-screen pictures, decided one by one.

   Suggestion: plan for c, ship a, then b. The full-screen pictures differ most. The Windows
   versions are 640 x 480 compositions with their own layout, the game draws DOS text and icons
   on top at DOS positions, and several cases replace a sprite with a whole scene (the King's
   rooms, the nation drapes). Each needs a verdict from a contact sheet: use it, crop it, or
   keep DOS.
2. **Aspect of screen-space art.** The map pieces are a square 2x. Buildings, portraits,
   calligraphy and pictures are 2x wide and 2.4x tall, because Windows corrected 320 x 200 to
   640 x 480. Options:
   - a) squash them to 2x at import, so the layout is untouched and the twin stays an integer
     2x;
   - b) make the twin 2 x 2.4 (640 x 480 for a page) and stretch the map pieces instead;
   - c) a, and later let the existing `--aspect 4:3` option stretch the whole twin by 1.2,
     which brings the screen art back to its drawn proportions.

   Suggestion: c. An integer twin keeps requirement 2 exact. With 4:3 on, the result matches
   how the Windows art was drawn, and the map squares look as they did on a 1994 monitor.
3. **Text.** Options:
   - a) DOS fonts doubled;
   - b) DOS fonts smoothed once at import (glyph by glyph, same advances);
   - c) a free outline font drawn into each DOS glyph box.

   Arial and Times New Roman cannot be shipped, and the widths are layout.

   Suggestion: a now, b as part of the "smooth DOS" pack. c only if someone draws a font for
   the boxes.
4. **Water.** Windows water does not move; DOS water cycles. Options:
   - a) static, as in Windows;
   - b) keep the animation by drawing water squares as indexed DOS pixels;
   - c) animate Windows water by a per-square overlay.

   Suggestion: a. It is the Windows look and needs nothing. b gives up the Windows water
   entirely.
5. **Windows-only extras:** fog-edge sprites, the 12 x 13 order letters, the 1-bit 32 x 32
   cursors, the drop caps. The twin follows DOS composition, so these appear only where a DOS
   draw maps onto them. Suggestion: none in the first version. The cursor is the one worth a
   later look.
6. **The pack format is the product, with the Windows importer as its first source?**
   Suggestion: yes. It makes the work useful to players without the CD, which today is most of
   them (GOG and Steam sell the DOS game).
7. **When the twin exists.** Options:
   - a) only while a pack is loaded;
   - b) always in the window, so F12 is never a cold start.

   Suggestion: a. With no pack loaded, the twin equals the DOS screen doubled, which the window
   already does.
8. **The map editor.** It has its own primitives and its own frame (`host.cpp`). Suggestion: out
   of scope; it keeps DOS art. If wanted later, it gets the same registry and pack lookup in its
   own `sprite.c`/`tile.c`.
9. **Public format notes.** Three claims are wrong: CVPC 201 as a "reference sheet", "no sprite
   id is involved" for colour tables, and the "heuristic" pairing. Correct them on the docs
   site now, or after the importer proves the rule on every sprite? Suggestion: after. The
   importer's test (requirement 7) is the proof.

## The work, in order

| Step | What | Size |
|---|---|---|
| 0. Finish the research | The pairing table as data: every DOS item to a Windows item or none, with anchors and the 3 building exceptions. The colour source of every family (calligraphy and the CVPC pictures still to confirm). A contact sheet per family, reviewed by eye. Full-screen verdicts (decision 1c). | S-M |
| 1. The identity twin | Registry of display ports; twin buffers; every primitive, blit, `.PIK` load and `port_pixel` mirrored; read-back rules; gate step `twin` (requirement 2) headless on every recording, and lockstep with the twin on (requirement 1). No art yet. | M |
| 2. Presenting it | `convert` from the twin; direct-pixel fades (requirement 5); F12; Settings items; OPENCOL.INI keys. Tested with a generated pack. | S-M |
| 3. Packs | Manifest reader, identity registry (sheets, pool reuse, tiles, fonts), clip and anchor, fallback (requirement 6). | M |
| 4. The Windows importer | NE reader, SPRT/CVPC/CTAB decoders in C++, the colour rule, the pairing table; `--import-windows`; per-release hashes; the local test against the decoders (requirement 7). Map screen first (decision 1a). | M |
| 5. Buildings and portraits | Colony buildings, native and European portraits, advisors, Fathers; the aspect squash (decision 2). | S-M |
| 6. Smooth DOS pack | xBR/hq2x per sprite and per glyph, generated from the player's DOS files at first run. | S |
| 7. Full-screen pictures | By the verdicts of step 0. | M |

Steps 1 and 2 are useful even before any art exists: they prove the layer and give the community
a target format.

## Risks

- **A write the twin does not see.** Requirement 2 finds every one, because a missed write makes
  the twin differ from the doubled DOS screen at the next checkpoint. The risk is coverage:
  recordings that never reach a screen do not test it. The scripted sessions should visit every
  screen at least once.
- **Anchors.** Windows icons are cut rectangles with hotspots, not exact doubles. A wrong anchor
  shifts a unit by a pixel or two, inside its box. This is a cosmetic defect, found by eye on
  contact sheets of whole screens.
- **Pool reuse.** If the registry misses a `pool_load`, an icon would be drawn from the wrong
  sheet's art. Each registry entry records the sheet's size and item count, and a draw whose
  index or box does not fit the entry falls back to DOS.
- **Mixed screens.** Until step 7, pages show Windows pieces on DOS backgrounds. The colony
  screen will be the most visible case (Windows buildings over `COLONY.PIK`). Decision 1 decides
  whether that ships or waits.
- **Rare edition.** Few players own the Windows CD. Decision 6 is the answer.

## Open questions

1. Is the calligraphy (`COLDATA0`) worth carrying? The DOS sheets have 8 or 11 frames, the
   Windows ones 10, so the frame mapping must be chosen by eye.
2. Which Windows releases exist in players' hands (the original CD, the patched
   `COLONIZE.$00`)? Do their `COLDATA` files differ? The importer's hash list depends on it.
3. Should packs be allowed to replace the DOS full-screen pictures with images of a different
   composition (the Windows woodcuts in their black frame), or only same-layout ones?
4. Should "Art" be per-family (Windows map, DOS portraits), or one choice? One choice is
   simpler. Per-family serves players who like one side's units and the other's portraits.

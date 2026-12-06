# Plan: the Sound panel -- music and sound volume, in Settings

The player can turn the original's music and effects on or off (Sound Options), but cannot make
them quieter. This plan puts everything about the game's sound in one place, **SETTINGS ->
SOUND**: a volume for the **Music**, a volume for the **Sound**, and the one switch of the
original's that a volume cannot replace, **Background Music**. The game has no slider: its popups
offer items, checkboxes, text fields and pictures (`popup_create`, `Popup_item`, `Popup_check`,
`Popup_edit`, `Popup_sprite`). So the slider comes first, built from the game's own popup drawing,
so it looks like the rest of the game and later settings can use it too.

Like the rest of Settings, this is `opencol`'s only. `opencol-headless` offers no Settings and
has no sound card, so its menus, its runs and the recordings stay the original's.

## What the player sees

**SETTINGS** gets a Sound item in place of Sound Options:

    SETTINGS                     SOUND
      Display                      Music   [#][#][#][#][#][#][#][#][ ][ ]   80%
      Sound              ->        Sound   [#][#][#][#][#][#][#][#][#][#]  100%
      Game Options                 [X] Background Music
      Colony Report Options        Done
      Back

SOUND is one popup in the game's style: the wood, the frame, the popup font, the title on a
line of its own, the highlight bar on the chosen row. It has four rows:
- **Music**: the volume of every tune, the background music and the event music. At Off no
  tune plays at all.
- **Sound**: the volume of the digitized effects (the guns, the ships, the crowds: COLDIG.BIN's
  samples). At Off no effect plays.
- **Background Music**: checked, a tune plays all the time, and when something happens the
  music's mood changes with the next tune; unchecked, the game is quiet and plays a tune only
  when something happens, at once. Its label is the original's, from the player's GAME.TXT
  (`@SOUNDOPTIONS`, the first option), so it is in the player's language.
- **Done**.

The original's Sound Options dialog is not offered any more: its three switches are all here
(next section).

## The original's three switches, and the volumes

The original's dialog (`game_menu_sound`, GAME.TXT's `@SOUNDOPTIONS`) has three checkboxes. What
each one does, read from the code, is not quite what its label says:

| Checkbox         | The game's flag               | What it does |
|------------------|-------------------------------|--------------|
| Background Music | `g_sound_music` (DGROUP 00a2) | on: `check_music` starts a new tune whenever one ends; off: only an event starts one, and at once (`force_mood`, `g_music_change`) |
| Event Music      | `g_sound_event_music` (00a0)  | **every** tune: `sound_play` sends an id with the music bit (0x20; every tune is 0x20-0x3b) only while it is on. Off: no music at all, the background music included |
| Sound Effects    | `g_sound_effects` (00a4)      | every effect: an id with the effect bit (0x40) is sent only while it is on |

So two of the three are on/off switches that a volume at Off already is: **Event Music is the
Music volume at Off**, and **Sound Effects is the Sound volume at Off**. Background Music is a
different thing, not a loudness but a way to play the music, and stays as a switch.

The panel keeps the game's flags in step with what it shows:
- `g_sound_event_music` = Music above Off; `g_sound_effects` = Sound above Off;
  `g_sound_music` = Background Music; and `g_game.hint_flags`' bits 4, 8 and 2 as the original's
  dialog sets them from those three.
- When the panel closes, it does what the original's dialog does after it closes: the flags
  set, and `sound_control(1)` (the music stopped) if any of them is off. So at Off nothing is
  asked of the driver, as with the original's switches off.
- Between Off and 100% the volume is the window's only: the driver plays what it would play, and
  the samples it makes are scaled on their way to the speakers ("Where the gain goes"). The game
  cannot tell 10% from 100%.

**The player's, not the game's.** The original keeps the three switches in the saved game
(`hint_flags`); the volumes cannot be kept there. So the panel's settings live in OPENCOL.INI
and every game uses them, new or loaded: a new game as `settings_new_game` sets its options
today, a loaded game right after the game reads its own switches from the save (`load_save`
in `game.cpp` sets the three flags from `hint_flags`), where `opencol` sets them from OPENCOL.INI
instead (`settings_loaded_game`). A save still holds the switches as they were when it was saved, so the original can
load it.

This changes no rule: it is what a player of the original could do with Sound Options right
after loading. The flags change only which tunes are asked for and when; the tune is picked on
the music's own random seed (`check_music`: `random_activate(g_music_seed)`, then back to
`g_random_seed`).

### The slider

A row holds the label, the track and the value:

    Music   [#][#][#][#][#][#][#][#][ ][ ]   80%
    ^label  ^ten cells, one per 10%           ^value, right-aligned ("Off" at 0)

In game pixels (320 x 200), the track is ten cells of 5 x 5 with a pixel between them, 59
pixels wide; a filled cell is a solid square in the text colour, an empty one a square outline
in the same colour. (The text's highlight colour was tried first: in the popups' palette it is a
dull grey, darker than the outlines, so a full track read as an empty one.) The row is the popup font's height plus the popup's row gap,
as an item's, so the slider rows and the item rows line up and the highlight bar covers either.
The value's column is as wide as "100%", so the track never moves as the value changes.

Cells, not a knob on a line: at 320 x 200 a 59-pixel track with a knob shows a handful of
positions that are hard to tell apart; ten cells show every step and read at a glance.
Eleven positions, 0 to 100% by 10, are as many as a volume needs.

### The checkbox

Background Music is drawn as the game draws a checkbox (`popup_draw_items`: the item's text
starts `~[ `, and its second character is `[` unchecked, `]` checked, the popup font's two
glyphs). The game's popups make every item a checkbox or none (`Popup_check` sets the popup's
flag 4), so the panel draws the box itself, as it draws the cells.

### Using it

The panel reads like any popup, and adds left and right:
- **Up / Down** move between the rows (the mouse too, while its button is held, as in every
  popup).
- **Left / Right** (and the keypad's - and +) lower and raise the chosen slider by a cell;
  **Home / End** take it to Off and 100%.
- **The mouse**: a click on a cell sets the slider to that cell; holding the button and moving
  along the track follows the mouse; a click left of the first cell sets Off. A click on
  Background Music switches it.
- **Enter** on a slider moves to the next row; on Background Music (Space too) it switches it;
  on Done it closes the panel.
- **Esc** closes the panel too, and keeps what was set. The volumes were heard as they changed,
  so putting them back would be a second change the player did not ask for; and the rest of
  Settings works the same way (Pixels and Screens change at once, and Esc is Back).
- **Between 10% and 100%, Music is heard at once:** the tune that is playing gets louder or
  quieter as the slider moves. **Sound is heard the next time the game plays an effect:** the
  panel plays none itself.
- **Off and Background Music take effect when the panel closes**, with the original's flags and
  its `sound_control(1)`, as its dialog's did on OK. Taking Music to Off and back up while the
  panel is open is then no change at all.
- OPENCOL.INI is written when the panel closes.

From the main menu there is no game: the panel sets OPENCOL.INI only, and the next game uses it.

## Where the gain goes

All the game's sound is made in one place, `fill()` in `src/platform/soundcard.cpp`, which the
audio thread calls for each block of samples. It keeps the two chips apart until the last line:
the OPL2's output (`o.data[0]`, FM) and the DSP's level (`s_dsp.level`, digitized). The two gains
go there, in `mix()`:

    v = opl * music + dsp * (the DSP's playback is a tune's ? music : sound)    (then the clip)

- **Which chip is not which sound** (step 0, measured below): the OPL2 is music, but the DSP plays
  both the effects and the digitized parts of eleven tunes. So each playback on the DSP is a
  tune's or an effect's by what started it. The driver's code runs for one of three reasons: the
  game's request for an id (`sound_control`, the driver's entry 1), the driver's own poll and tick
  (entries 3 and 4, on the timer), or the card's interrupt. A playback started (DSP commands
  10h, 14h, 16h, 17h, 1Ch) in a request for an effect (an id with 0x40) is an effect's; one
  started in another request, or in the poll or the tick, is a tune's; one started in the
  interrupt goes on with the playback before it and stays whose it was.
- The gains are two `std::atomic<int32_t>` in Q15 (32768 = 1.0), set from the game's thread by
  `soundcard_set_volume(music, sound)` and read once per block by the audio thread: no lock,
  no wait for the driver's lock.
- At 100% the gain is exactly 1.0 and the samples are today's (`v * 32768 / 32768`).
- **The curve:** the ear hears loudness logarithmically, so a slider that scales the samples in
  straight proportion does nearly nothing for its top half and everything in its bottom cells.
  The gain is the slider's square: 50% is a quarter of the amplitude (-12 dB), 10% is 1/100
  (-40 dB), Off is 0. The cube was the other candidate (50% = -18 dB), but with eleven steps it
  leaves the bottom cells useless: 10% would be -60 dB, as good as Off, and 20% -42 dB.
- **Later music players** (`docs/music-plan.md`'s file player, CD tracks on a second SDL
  stream) take the same Music gain, by `SDL_SetAudioStreamGain` on their stream.

### Step 0, measured

Instead of listening, a probe (a scratch build, not kept) ran the real driver on the emulated
card after the game's first request (the tunes loaded) and asked for every id 0x20-0x5d and
0x8020-0x8025 in turn, recording the OPL2's and the DSP's output apart, for up to 8 seconds
each, and which of the driver's runs started each DSP playback:

| Ids | What plays |
|-----|-----------|
| tunes 0x20-0x27, 0x32-0x3b; jingles 0x3c, 0x3e, 0x3f; anthems and the rest 0x8020-0x8025 | OPL2 only |
| tunes 0x28-0x31 (the independence and military tunes) and 0x3d (the closing one) | OPL2 **and DSP**: their digitized parts, started by the driver's poll, continued by the interrupt |
| every effect the game asks for, 0x40-0x45, 0x48-0x58, 0x5b, 0x5c | DSP only: started in the game's request, continued by the interrupt |
| 0x46, 0x47, 0x59, 0x5d (effects by their bit) | OPL2 only, but no code of the game asks for them |
| 0x5a | DSP, started by the poll; never asked for |

And an effect asked for while a tune's digitized part plays (0x2d, then 0x4c, 0x48, 0x54): the
driver starts no playback for it at all, so the effects and the tunes never share the DSP; the
rule above has no mixed case. Not checked by ear: the original's Event Music off with Background
Music on is silence (read from the code, `sound_play`).

## The widget: a panel of rows

The slider is one row kind of a small **panel** in `src/port/settings.cpp` (`panel()`): a title
and rows, each a slider (label, value 0 to 10, a function told of each change), a checkbox
(label, value) or an item (label; it closes the panel). It is laid out and drawn by the game's
popup and drawn over by the port:

1. **Layout by the game.** A popup from `popup_create`, the title by `Popup_string` (with `^`,
   as `menu()` does), one `Popup_item` per row: a slider's text is `Label|80%`, so the game draws
   the value right-aligned itself (the item's `|`), a checkbox's `~[ Label`. The popup's width is
   set (`Popup_set_width`) for the widest slider label, the track and "100%"; `popup_layout`
   places every row.
2. **Drawn by the game, then over it.** The panel saves what the popup covers
   (`port_save_under`, as `Popup_exec` does), draws it (`popup_draw`; a change redraws the rows
   with `popup_draw_items`), draws each slider's cells over its row with the game's `fill_rect`
   and `frame_rect`, and shows it (`popup_show`). On closing it puts back what it covered
   (`port_restore_under`).
3. **Its own loop.** The game's `Popup_exec` does not know left and right, and it is the
   original's code, which stays as it is. The panel runs the loop a popup runs: `check_music`,
   `poll_input`, `key_get`, the mouse's place and buttons (`g_mouse_pressed`, `g_mouse_buttons`,
   `g_mouse_clicked`), `sync_frame`.

No new art, no new font, no new colours: the wood, the frame, the highlight bar, the checkbox
glyphs and the text are the popup's. The panel takes any number of rows; a later setting that
wants a slider (a scroll speed, an animation speed) is a row, not a new widget.

## Remembered: OPENCOL.INI

Three lines join `settings-plan.md`'s file; the volumes in percent, so finer steps can come later
without changing it:

    music-volume=80
    sound-volume=100
    background-music=on        (or off)

Read by `settings_enable`, written by `settings_save` as the other lines are; absent means 100,
100 and on, the original's new game. They replace OpenCol 0.5's `sound=0xH` line (the main menu's
Sound Options, a new game's three switches): read once if the new lines are absent (bit 4 off:
Music at Off; bit 8 off: Sound at Off; bit 2: Background Music) and not written again.
`--no-sound` still means no sound card at all and wins over all three.

## How it is proven

1. **The gate is unchanged.** `opencol-headless` has no Settings and no sound card, and sets no
   flag from OPENCOL.INI; every recording replays as now.
2. **The mix** (`tests/rules/test_sound.py`, through `soundcard_mix`, the mix at the volumes
   set): at 100% the output equals the card's for every input pair, a tune's DSP samples follow
   Music, each volume at Off silences its own sound only, 50% is a quarter.
3. **The switches** (`tests/rules/test_sound.py`): a new game takes OPENCOL.INI's (Music 0, Sound
   50, Background Music off: the flags off, off, on and `hint_flags & 0xe` = 8); a game saved
   with all three on and loaded again under another OPENCOL.INI takes that file's, not the
   save's. Without the hook in `load_save` the second test fails (checked).
4. **The panel and the file:** key-script sessions on `opencol` (`OPENCOL_SCRIPT`), from the main
   menu and from the GAME menu in a game: keys (Left three times on Music, Home on Sound, Space on
   Background Music: OPENCOL.INI `music-volume=70`, `sound-volume=0`, `background-music=off`),
   the mouse (a click on a cell, a drag along the track, a click on Done), Esc, and the
   screenshots (the cells, the values, the box, the highlight; what the panel covered put back).
5. **By ear**, still to do: Music at 10% with effects playing, Sound at 10% with music playing,
   both at 100% against the release before; Background Music off: quiet until an event.

## Status

Built, on the branch `volume`: the gain and the rule in `soundcard.cpp`, the panel and SOUND in
`settings.cpp`, the hook in `load_save`, `tests/rules/test_sound.py`. Proof 5 is the player's.

## Decided (2026-10-18)

1. **The names:** "Music" and "Sound"; Background Music keeps the original's label.
2. **Where:** every sound setting in one SOUND panel in SETTINGS; the original's Sound Options
   dialog is no longer offered.
3. **The steps:** 11, from Off to 100% by 10.
4. **The curve:** the square (50% = -12 dB), chosen by the plan: the straight line wastes the
   top half, the cube the bottom cells (above, "Where the gain goes").
5. **Esc:** closes and keeps what was set, chosen by the plan (above, "Using it").
6. **No effect is played** when the Sound slider changes.
7. **The defaults:** both 100%, today's sound; Background Music on.
8. **No mute key** in this plan.
9. **The original's switches:** Event Music and Sound Effects fold into the volumes at Off;
   Background Music stays a checkbox, the only one a volume cannot replace.
10. **Loaded games:** OPENCOL.INI's sound settings override the save's switches; the sound is
    the player's, as the screen is.

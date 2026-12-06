# sound: the music and the sound effects

This folder decides what the player hears: which tune plays next, the music's mood after an event (a battle, a woodcut, meeting the Aztecs or the Incas, the Declaration), and whether a sound the game asks for is played at all. The game asks for a sound by its id (src/include/game/sounds.h): an effect (a musket shot, a cannon, a horse) when something happens on the map, a tune for an event, or a command to the driver. Between tunes, the game's input loops call `check_music`, which picks the next one when the last has ended: at random among the tunes of the current mood, mostly the colonial tunes before independence and the independence tunes after it.

The sound itself is made by the original's sound driver (the file named by CONFIG.COL's card, ASOUND.COL for the Sound Blaster), which `sound_load` loads at start and `sound_shutdown` frees at the end. In OpenCol that driver runs on an emulated Sound Blaster with its AdLib chip, `src/platform/soundcard.cpp`, called through `sound_control` and the driver functions of `src/platform/machine.cpp`; the tests' program has no card, and the game then runs as the original does with no sound card. Start from `sound_play` for a sound, `check_music` for the music, and `force_mood` for an event's music.

## Files

- `music.cpp`: the music: the tune numbers, picking the next tune, the moods (root_029f).
- `sound.cpp`: playing a sound by its switches, the sound card table, loading and freeing the driver (root_02d8, root_105f, root_1063, ovl30_78422).
- `sound.h`: the declarations of the functions the folder defines.

## Main data

- `g_mood`, `g_next_mood`: the mood of the next tune (0 any; 1 to 4 a group of tunes; 5 to 7 one tune: the natives', the Aztecs', the Incas') and of the one after it; written by `set_mood`, `set_next_mood` and `check_music`.
- `g_prev_group`: the mood of the tune playing; written by `check_music`, read by `force_mood`.
- `g_cur_track`: the tune playing; written by `check_music`, and by ui's music menu when the player picks a tune.
- `g_pending_track`: a tune asked for by `force_music`, played next (-1 none).
- `g_music_change`: asks `check_music` for a new tune even with the background music off; set by `force_music` and `force_mood`.
- `g_sound_music`, `g_sound_event_music`, `g_sound_effects`: the three switches of the sound options (background music, event music, sound effects); read here, written by ui's sound options, by start (from the saved game, or all on), by OpenCol's Settings panel (src/port/settings.cpp: the event music and the effects), and by turn (the background music off before the game runs another program).
- `g_sound_slot`: the loaded driver (0 none); written by `sound_load` and `sound_shutdown`.
- `g_snd_recs` (`SndRec[16]`, records.h `SndRec`): the sound cards: a card type and its driver's letter; the original's data, read here.
- `g_sound_device`, `g_sound_letter`: CONFIG.COL's card type and its driver's letter; written by start, the letter through `snd_rec_letter`.
- `g_music_seed`: the music's random seed (set by start; `random_activate` does not use it: see below).

## Functions

### The music (music.cpp)
- `check_music`: when the background music is on (or a change was asked) and the driver says no tune is playing, plays the next tune: the one asked for, or a random one of the current mood's group, never the one just played; records that tune's mood, and the next mood becomes the current one. (start here)
- `music_by_number`: the sound id of the music's number 1 to 26 (other numbers give a default tune).
- `force_music`: asks for one tune next: it stops the playing tune, so that `check_music` plays it.
- `set_mood`, `set_next_mood`: set the mood of the next tune, and of the one after it.
- `force_mood`: sets the mood and, when it is not the playing tune's, stops that tune so the new mood is heard at once. (start here)
- `new_mood`: `force_mood` when only the event music is on, else `set_mood` (the change waits for the tune to end).

### Sounds and the driver (sound.cpp)
- `sound_play`: hands a sound id to the driver when its switch is on: a command (below 0x10) always, a tune (bit 0x20) with the event music, an effect (bit 0x40) with the sound effects. (start here)
- `snd_rec_letter`, `snd_rec_index`: a card type's driver letter ('N' for none), and its place in `g_snd_recs` (-1 for none).
- `sound_load`: frees any driver loaded, loads the driver file whose name takes the card's letter (from the game's data folder unless a command-line switch says otherwise), starts it with CONFIG.COL's port and settings, and hooks it to the timer; returns the driver's slot, 0 when there is none.
- `sound_shutdown`: stops the music, unhooks the driver from the timer, stops it and frees it.

## Careful here

- `check_music` reseeds the game's random numbers: `random_activate` ignores its seed and reseeds rand from the clock (lib/random.cpp), once before the tune's draws and once after. So each tune it picks changes every later draw of the game, and when it runs matters. With no sound card (the tests' program, -C:N) the driver never says a tune is playing, so while the background music is on, every call picks a tune and reseeds. Never add, move or remove a `check_music` call (they are in ui's input loops, popups and menus, the colony and Europe screens, the route editor, the computer players' turns in ai and natives, and OpenCol's Settings panel in src/port/settings.cpp).
- `check_music`'s draws (`rand_range` for the group, then for the tune until it differs from the last) are on that reseeded rand, not on a stream of their own; a new feature that needs chance uses src/port/random_streams.h, not these.
- The switches are not what their names suggest at first: `sound_play` plays every tune only with `g_sound_event_music`, while `g_sound_music` (background music) only lets `check_music` pick tunes by itself. `force_mood` and `force_music` set `g_music_change` when the event music is on and the background music off, so an event's tune still plays.
- Sounds are calls like any other: `sound_play`, `force_mood` and `force_music` sit inside rule code all over the game (combat, natives, europe, start); they reach the driver (`sound_control`), and they must stay in the same order and number.
- DOS_LOCAL locals (stored in the original's memory): `sound_load`'s path and name buffers; never move, reorder or remove them.

## Calls and callers

- Calls: platform (`sound_control` for every sound and the driver's queries, the driver's load, link, init, stop, free and unlink, `timer_poll_sound`: src/platform/machine.cpp, with the card in src/platform/soundcard.cpp), lib (`rand_range`, `random_activate`, `build_data_path`).
- Called by: start (loading and freeing the driver, the moods of a new game), europe, combat, colony, screens (the woodcuts' music, Fame's tune), ai (a first meeting with a tribe, with its own tune for the Aztecs and the Incas; diplomacy and war), natives, turn, politics, units, map, ui (`check_music` in the input loops), port (`check_music` in the Settings panel's loop).

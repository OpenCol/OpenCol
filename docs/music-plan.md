# Plan: switching between DOS and Windows music in the game

Status: **design, for discussion**. Nothing here is implemented.

[Proposal 23](proposals/23-windows-cd-music-switch.md) answered issue #23 and left the key facts
*unverified*: which Windows CD track goes with which tune, what the Windows edition does for the
event tunes, and where players can get the Windows audio at all. This plan settles those from
the Windows decompilation and the shipped files, and turns the proposal's variants A and C into
a design. It lists the decisions the maintainer has to make and the technical requirements
every step must meet. Variant B (the DOS MIDI cards) stays a separate piece of work; see
decision 11.

## In one paragraph

The game keeps choosing *when* music plays and *which tune*, exactly as today. Every id it sends
already passes through one function, `sound_control`. A **router** behind it sends each music id
either to the DOS driver (as today) or to a small **file player** on a second audio stream. The
file player plays the Windows edition's audio: its event tunes (WAV files that every GOG and
Steam copy already holds inside its disc image) and its 26 CD tracks (only on the physical CD,
so only from the player's own rip). Where a Windows piece is missing, the DOS tune plays. The
rules never see the difference, because the game sends the same ids in the same order either
way. The one answer the game reads back, "is music still playing?", comes from whichever source
is playing.

## What it rests on

### The Windows edition plays one CD track per DOS tune id

The Windows code is a port of the DOS code, and the music logic was carried over unchanged:

- **The tune chooser is the same function.** Windows `check_music` and `music_by_number` are
  the DOS ones line for line: the same moods, the same (base, count) ranges, the same
  independence weighting, the same draw-until-different loop, the same `random_activate`
  bracket. Only the "has the tune ended?" test differs. DOS asks the driver (`sound_control(8)`,
  `music.cpp:87`). Windows waits for a flag that the MCI "track finished" notification raises.
- **`sound_play` (1040:89f2) maps each music id to one CD track.** Each arm calls
  `MSPlayCDTrack(n)`, and `MSPlayCDTrack` plays from track n to the next, then notifies. The
  table below was read from the shipped `COLONIZE.EXE`, not from the reconstruction: the
  reconstruction's grader does not compare switch arms, so the two jump tables at 1040:9589 and
  1040:9565 were decoded directly, and the pushed track number was read from each target arm.
- **The game expects a 27-track disc.** `sound_init`, `check_music` and `PlayRandomTrack` all
  test for exactly 27 tracks (`0x1b`): track 1 is data, tracks 2-27 are audio. Any other audio
  CD in the drive gets random tracks of its own instead (a Windows-only feature, decision 13).

| Id | Tune (DOS jukebox name) | CD track | How the game reaches it |
|---|---|---|---|
| 0x20 | Bird Song | 9 | chooser code 1, jukebox |
| 0x21 | Smoky Tune | 6 | code 2, jukebox |
| 0x22 | Cornwall | 13 | code 3, jukebox |
| 0x23 | Shady Grove | 10 | code 4, jukebox |
| 0x24 | Fiddler's Dance | 22 | code 8, jukebox |
| 0x25 | Jine the Cavalry | 3 | code 9, jukebox; also `music_by_number`'s default |
| 0x26 | Joe Clark | 25 | code 10, jukebox |
| 0x27 | Little Fiddle | 19 | code 11, jukebox |
| 0x28 | *(no jukebox name)* | 7 | code 13 (independence mood) |
| 0x29 | Love Forever | **4** | code 14, jukebox |
| 0x2a | York Fusiliers | 20 | code 15, jukebox |
| 0x2b | Washington Artillery March | 23 | code 16, jukebox |
| 0x2c | Road to Boston | 14 | code 17, jukebox |
| 0x2d | Independence Way | **4** | code 18, jukebox |
| 0x2e | The Reveille | 26 | code 19, jukebox |
| 0x2f | Successful Campaign | 11 | code 20, jukebox |
| 0x30 | Morelli's Lesson | 16 | code 21, jukebox |
| 0x31 | To Arms | 21 | code 22, jukebox |
| 0x32 | Indian Victory | 8 | code 24 (debug range only); `force_music(50)` after combat |
| 0x33 | Natives | 5 | code 23, woodcut |
| 0x34 | — | 2 | **never**: no chooser code, no jukebox entry |
| 0x35 | Tenochtitlan | 12 | code 25, woodcut |
| 0x36 | Pizarro at Cuzco | 17 | code 26, woodcut |
| 0x37 | — | 15 | **never** |
| 0x38 | Bonny Morn | **4** | code 7, jukebox |
| 0x39 | Hornpipe | 24 | code 12, jukebox, woodcut |
| 0x3a | Hole In The Wall | **none** | code 5, jukebox: Windows plays nothing |
| 0x3b | Nightingale | 18 | code 6, jukebox |
| 0x3d | *(closing)* | 27 | the closing sequence (not part of OpenCol's game run) |

Three facts in this table matter for the design:

- **Track 4 serves three tunes** (Love Forever, Independence Way, Bonny Morn).
- **Tracks 2 and 15 are never asked for** by the game. Only the Windows CD Player panel's
  next/previous buttons reach them.
- **Hole In The Wall has no track.** In Windows the arm is empty: nothing plays, the
  "finished" flag stays up, and the next `check_music` poll draws another tune.

All 26 audio tracks are used exactly once except track 4. Whether the 1995 table is wrong
(tracks 2 and 15 might be two of the tunes that share track 4) can only be settled by listening
to the disc. See decision 3 and open question 1.

### The Windows event tunes are WAV files, and every copy has them

- Ids 0x3c, 0x3e, 0x3f and 0x8020-0x8024 play a WAV through `PlaySnd`. They close the CD first
  and are gated by the event-music switch:

  | Id | File | Length |
  |---|---|---|
  | 0x3c `SOUND_GOLDCITY` | `goldcity.wav` | 7.6 s |
  | 0x3e `SOUND_MEETKING` | `meetking.wav` | 5.0 s |
  | 0x3f `SOUND_1812` | `1812.wav` | 6.7 s |
  | 0x8020-0x8022 the anthems | `england.wav`, `france.wav`, `spain.wav` | 12.3 / 9.9 / 10.9 s |
  | 0x8023 the Dutch anthem | `dutch.wav` | 9.8 s: Windows never plays it, OpenCol's DOS code does |
  | 0x8024 `SOUND_AMEN` | `amen.wav` | 7.5 s |

  All are 11,025 Hz, mono, 8-bit PCM.
- `LIBERTY.WAV` (5.2 s) and `POMP.WAV` (10.7 s) ship with the edition, but no code names them:
  the EXE holds 33 `.wav` strings, the 32 in `sound_play` and `winflc.wav` (the closing's
  fireworks).
- **Both store releases carry these WAVs** inside their disc image (measured on one copy each):
  - **GOG** `COLONIZE.GOG` is a raw CD image: 17,745 sectors of 2,352 bytes, one data track. Its
    ISO 9660 file system holds the Windows files (`MEETKING.WAV`, `COLDATA1.DLL`, ...).
  - **Steam** `COLONIZE.ISO` is a 2,048-byte-sector image (18,016 sectors) with the Windows
    edition in `INSTALL/`, the WAVs included.
  - **The two hold the same disc.** Their file systems list the same 151 entries with identical
    contents (Steam's ISO spells `COLONIZE.$00` as `COLONIZE._00`). Every WAV equals the one a
    Windows install puts on disk, byte for byte.

### Nobody but CD owners has the CD tracks

Neither store image has an audio track. GOG's file is exactly one data track. Steam's is a plain
ISO, which cannot hold audio. The Steam copy examined holds no separate track files either. So
the 26 CD tracks come only from a physical 1995 CD (or the player's own rip of one). The
Windows *event* tunes, by contrast, are available to every owner.

### Where OpenCol can switch the source

Measured at 120104b.

- **One seam.** `sound_play` (`src/game/sound/sound.cpp:8-25`) applies the original's three
  on/off switches, then calls `sound_control(n)` (`src/platform/machine.cpp:983`). Every id the
  game sends, music, event, effect, stop or query, passes there. Routing after the switches
  means the original's switches keep their meaning.
- **The one read-back is code 8.** `check_music` calls `sound_control(8)` and draws a new tune
  only when it answers 0 (`music.cpp:87`). That answer is all the game takes from the music.
- **Event tunes reach the chooser through `force_music`**, which leaves the id for
  `check_music` to play: the King (`turn.cpp:109`, `combat.cpp:762`), the woodcuts
  (`woodcuts.cpp:58-67`), Indian victories (`combat.cpp:571,1527-1557`). The anthems, the
  1812 and the Amen are played directly (`diplomacy.cpp:830-839`, `independence.cpp:746`,
  `colony_screen.cpp:1655`).
- **One audio stream today**: the sound card's mono 16-bit samples at about 49,716 Hz through
  `SDL_OpenAudioDeviceStream` (`sdl.cpp:1183-1196`). SDL3 mixes several streams on one device
  and converts their rates.
- **No decoder in the tree.** `third_party/` holds libx86emu and ymfm only.
- **The tune draw already reseeds `rand()` from the clock** (`random_activate` →
  `random_seed_now`, `random.cpp:12-26`). When a tune ends therefore already changes the game
  under real time, and a different source changes only *when* tunes end. The tests run with
  `-C:N` and the virtual clock, where none of this runs.
- **The DOS music is the AdLib version.** OpenCol runs `ASOUND.COL` whatever `CONFIG.COL` says
  (`soundcard.cpp:11-12`). The disc ships four drivers: `ASOUND` (AdLib, Sound Blaster),
  `PSOUND` (Pro Audio Spectrum), `RSOUND` (Roland MT-32, LAPC-1, CM-32L) and `GSOUND`
  (General MIDI). GOG's installer chose `G`, so GOG players under DOSBox hear General MIDI, not
  the AdLib music OpenCol plays.

## The design

### The router

A small module in the platform layer (`src/platform/music.cpp`) sits behind `sound_control`
and classifies each id:

| Class | Ids | Goes to |
|---|---|---|
| stop | 0, 1 | both the driver and the file player |
| background | 0x20-0x3b, 0x3d | the file player when `music=windows` and the track exists, else the driver |
| event | 0x3c, 0x3e, 0x3f, 0x8020-0x8024 | the file player when `event-music=windows` and the WAV exists, else the driver |
| query | 8 | the source playing now (see below) |
| everything else | effects 0x40+, driver control codes | the driver, unchanged |

- **Before the file player starts a piece, the driver's music is stopped** (id 1 to the driver),
  as Windows closes the CD before a WAV. Effects continue on the driver.
- **The answer to code 8** is "playing" while the file player has a piece, or while the driver
  is playing one (a fallback tune). It is 0 only when both are silent.
- **The deferred queue** (`DB(0x26c5)`, `machine.cpp:985-996`) is routed at the same place, when
  it is flushed.
- With both settings at `dos`, the router passes every id straight to the driver: today's code
  path, byte for byte.

### The file player

- A second SDL stream on the same device, stereo, 16-bit, at the file's own rate; SDL converts
  it. The decoder runs in the stream's callback, in chunks, so no file is ever loaded whole
  except the event WAVs (0.75 MB in all).
- Decoders, single-file and unmodified in `third_party/`, as the project keeps its other
  libraries: dr_wav (the WAVs, 8-bit 11,025 Hz included), dr_flac, dr_mp3, stb_vorbis. A
  BIN track needs none: CD audio is raw 16-bit stereo 44.1 kHz.
- One piece at a time. A new piece replaces the old one with a short fade (decision 12).
- `opencol-headless` builds the router (it is tested) but never a player.

### Finding the files

The **locator** runs once at start and again from the menu:

- **Event WAVs**, first found wins:
  1. the `windows=` folder (shared with the [graphics plan](graphics-plan.md));
  2. the game folder and its parent: loose `*.WAV`, or *inside* `COLONIZE.GOG` or
     `COLONIZE.ISO`. A small ISO 9660 reader handles both sector sizes (2,048 and raw 2,352),
     so GOG and Steam owners get the Windows event music with no setup at all.
- **CD tracks**, from `cd-audio=` (a folder or a `.cue` file):
  - a folder of `NN`-numbered files in any supported format (`Track02.flac`, `02 - ....mp3`);
  - a CUE sheet with one BIN, or with one file per track.

  Rips of this disc are numbered two ways: 02-27 (the data track counted) or 01-26 (skipped).
  The locator takes 26 files numbered 1-26 as shifted by one, says so in the log, and refuses any
  other count rather than guess.
- What it found is written to the log once: N of 26 tracks, N of 8 event tunes, and where from.

### Settings and switching

- **OPENCOL.INI**: `music=dos|windows`, `event-music=dos|windows`, `windows=FOLDER`,
  `cd-audio=PATH`, and optionally `music-volume=` (decision 12). Unknown lines are already kept
  (`settings.cpp:14`). Nothing goes into the save: the save keeps only the original's three
  switches.
- **Settings menu**, in the main menu and the GAME menu, gets **Music**:
  - Background music: DOS / Windows CD (*n of 26 tracks found*)
  - Event music: DOS / Windows (*found in COLONIZE.GOG*)
  - Find Windows files...
- **Switching takes effect at once** (decision 7): the current piece stops and `g_cur_track`,
  read, never written, is started again from the new source. The game is not told. The next
  code 8 simply sees a piece playing.

## Technical requirements

Each step must meet all of these. The gate checks the first three.

1. **The rules never see the router.** It never writes `g_mem`, never allocates DOS memory and
   never changes the number of `rand()` calls. The driver is loaded exactly as today in every
   mode, so the DOS blocks stay where they are. With both settings at `dos`, the driver receives
   the same calls in the same order as today.
2. **The gate is untouched.** `tools/gate.py` runs headless with `-C:N`, where the router has no
   source. It stays green with no change to any recording or golden hash.
3. **The router is tested on its own.** A unit test feeds id sequences to the router with a
   fake player and a fake driver, and checks where each id went and every code 8 answer: each
   class, every fallback, the stop before a WAV, and the deferred queue.
4. **Code 8 is truthful.** It answers "playing" from the first sample of a piece to its last, in
   either source. It never stays stuck in either state. A missing, unreadable or undecodable
   file falls back to the DOS tune and logs one line, so no tune can make `check_music` draw on
   every poll.
5. **The original's switches keep their meaning.** Routing happens after `sound_play`'s
   gating, so "Background Music", "Event Music" and "Sound Effects" in Sound Options still turn
   their sounds off in both sources.
6. **The audio thread never waits for the game.** The decoder takes no lock the game's thread
   holds. A switch from the menu hands the player its new piece through a queue. The driver's
   own lock (`soundcard.cpp`, `s_lock`) is taken only for the driver's calls, as today.
7. **Latency.** An event WAV starts within one audio buffer of its `sound_control` call.
8. **The replay seam.** The code 8 answer is a value the game takes from the host. The replay
   design logs it at this one place, in both modes ([replay plan](replay-plan.md), *Sound*).
9. **No audio in the repository.** OpenCol ships no Windows audio, no rips and no renders.
   Tests use generated tones and tiny synthetic WAV/FLAC/MP3/OGG/BIN files.
10. **The track table is data, checked against the binary.** The id-to-track table lives in one
    place, and a test checks it against the shipped jump tables when a Windows `COLONIZE.EXE`
    is present (locally, like the other game-data tests).

## Decisions

1. **How many switches?**
   - a) one: "Soundtrack: DOS / Windows";
   - b) two, mirroring the original's own categories: background music and event music;
   - c) b plus sound effects (decision 2).

   Suggestion: b. It matches the switches the game already has. It also matches what players
   own: every copy has the Windows event tunes, only CD owners have the background tracks.
2. **Windows sound effects too?** The edition ships 24 effect WAVs (guns, cannon, horses,
   hammers...). The router already has the class; it is one more item in the menu.
   Suggestion: not in the first version. The DOS effects come from the same driver as the DOS
   music, and the side-by-side comparison has not been done.
3. **The track table: faithful or corrected?** Track 4 plays three tunes, tracks 2 and 15 are
   never asked for, Hole In The Wall has no track.
   Suggestion: faithful by default. Correct it only after someone listens to the disc (open
   question 1), and then as a table change, not code.
4. **Missing pieces.** For a missing Windows piece: play the DOS tune (a mixed soundtrack), or
   stay silent? Suggestion: the DOS tune, per piece. This makes "Windows" safe to choose with a
   partial rip, or with no CD at all.
5. **Hole In The Wall in Windows mode**: skip it (what Windows does) or play the DOS tune?
   Suggestion: the DOS tune, as for any missing piece. It has a jukebox entry, and a jukebox pick
   that plays nothing looks like a bug.
6. **When background music resumes after an event tune.** DOS waits for the event to end. In
   Windows the "finished" flag is raised as the WAV starts, so the next poll may start a CD
   track over it (*unverified*: it depends on when `check_music` is polled during the event's
   popup). Suggestion: DOS timing, with code 8 answering "playing" until the WAV ends.
7. **What a switch does to the current tune.**
   - a) restart the same tune from the other source;
   - b) stop it and let the game draw the next;
   - c) change at the next tune.

   Suggestion: a. It is instant feedback, b and c cost the same, and b adds one more clock
   reseed.
8. **Accepted file sources.** Folders of WAV/FLAC/OGG/MP3, CUE with BIN, CUE with files. A
   physical CD drive: no (SDL3 has no CD audio, and ripping is a solved problem).
   Suggestion: all but the drive.
9. **Read the WAVs from the GOG/Steam image, or ask players to extract them?** Suggestion: read
   them in place. It is about 150 lines of ISO 9660, and it gives every owner the Windows event
   music with no setup.
10. **A hot key.** Graphics took F12. Suggestion: menu only for now. The switch is instant
    anyway (decision 7), and a key is cheap to add once both plans exist.
11. **The DOS side's variants** (proposal 23's variant B): MT-32 through RSOUND + Munt, General
    MIDI through GSOUND + a soundfont or the system's MIDI, Pro Audio Spectrum through PSOUND
    (ymfm has the OPL3, if that is what PSOUND drives, *unverified*).
    Suggestion: a separate plan. Leave room for it now by making `music=` a list of named sources
    (`dos-adlib`, later `dos-mt32`, `dos-gm`, `windows`) rather than a boolean.
12. **Volume.** CD audio and the OPL2 output will hardly be equally loud (*unmeasured*). Options: a fixed trim per
    source, measured once; a music volume item; both. Suggestion: a fixed trim, so a switch does
    not jump in loudness. A volume item can come later for every source together.
13. **Windows-only extras:** the in-game CD Player panel, random tracks from any audio CD, and
    the two unused WAVs (Liberty, Pomp). Suggestion: none in the first version. A "play my own
    music folder" mode is the modern form of the any-CD feature, if anyone asks for it.

## The work, in order

| Step | What | Size |
|---|---|---|
| 0. Finish the research | The driver's code 8 convention (what it returns, and when, after id 1). Whether Steam's depot has anything the examined copy lacks. With the disc: track lengths, and tracks 2, 4 and 15 by ear (decision 3). | S |
| 1. The router | Classification, fallback and code 8 logic behind `sound_control`, with a fake player; the unit test (requirement 3); the gate unchanged (requirement 2). | S |
| 2. Windows event music | Second SDL stream; dr_wav; the locator with the ISO 9660 reader for `COLONIZE.GOG` and `COLONIZE.ISO`; `event-music=`. Useful to every GOG and Steam owner on its own. | S-M |
| 3. Windows CD tracks | dr_flac, dr_mp3, stb_vorbis; CUE and BIN; numbering detection; the track table with its check against the EXE (requirement 10); `music=`, `cd-audio=`. | M |
| 4. Settings and switching | The Music menu, Find Windows files..., the instant switch (decision 7), the volume trim (decision 12). | S |
| 5. Optional: Windows effects | Decision 2. Same router, one more class. | S |

Step 2 ships value before anyone has a rip: the Windows King, anthems, Amen and 1812 on the DOS
background music.

## Risks

- **A wrong code 8 answer.** Too many zeros make `check_music` draw on every poll, reseeding
  `rand()` each time. A stuck "playing" freezes the soundtrack. Requirement 4 and the router
  test cover both. Step 0 pins the driver's own convention first.
- **Rip variety.** Track numbering, gaps, pre-emphasis and odd CUE sheets. The locator refuses
  what it cannot place, logs it, and falls back to DOS per piece. It never guesses a shifted
  table.
- **Mixed sound.** With decision 4's fallback, a partial rip plays a mix of OPL2 and CD audio.
  This is by design, and it shows in the menu as "n of 26 tracks found".
- **Few players own the disc.** Step 2 is the answer: the event tunes reach everyone.
- **Loudness.** Without decision 12 the switch jumps in volume.

## Open questions

1. With the disc in hand: are tracks 2 and 15 the "missing" Love Forever, Independence Way or
   Bonny Morn, and is there a Hole In The Wall anywhere on it? Is tune 0x28, the independence
   mood's unnamed tune, a known piece?
2. Do the patched Windows releases (`COLONIZE.$00`) or the Mac edition change the table? The Mac
   edition's `sound_play` is the same function and can be checked the same way.
3. Should `LIBERTY.WAV` and `POMP.WAV` be given a use (the Liberty Bell, the Continental Army)?
   That is a feature, not a port, and belongs in its own proposal.
4. Is the Windows event timing (decision 6) what Windows players remember? Someone who played
   it could say.

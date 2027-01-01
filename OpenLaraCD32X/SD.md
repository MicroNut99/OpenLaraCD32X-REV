# OpenLara32X_SDFX: the game from the SD card (SD-1)

OpenLara CD32X v1.8 with **no Sega CD and no boot stack**: one 4 MB `.32x` started from the Mega EverDrive PRO's menu,
and a folder on the SD card. The levels, the pictures, the movies, the music and the saves come from the card while
the game runs. Built on the findings of SDCard-DeepStorage (`medpro/`, `doom32xsd/`).

**State: V4 (the PRO: the music streamed, stereo at 44,100 Hz, kit 6) runs on the console - 25 Dec 2026: City of Vilcabamba from the card with its music, 10-16 frames a second, 15-18 ms a second for the music, 0 samples held, a save kept over a power-off. V5 (8-bit music, kit 7) runs on the console too (27 Dec 2026: below). The X series (X V2, for the X5 and X7): the ares emulator only.**

```
VERSION=V1 bash build_sd.sh             ->  sd_out/OpenLara32X_SDFX/      the Mega EverDrive PRO
SDCART=X5 VERSION=V5 bash build_sd.sh   ->  sd_out_x5/OpenLara32X_SDFX_X5/  the Mega EverDrive X5 (below)
SDCART=X7 VERSION=V5 bash build_sd.sh   ->  sd_out_x7/OpenLara32X_SDFX_X7/  the Mega EverDrive X7
```
Copy the folder to the card's root.

## The card

```
/OpenLara32X_SDFX/                 the name is fixed: the game opens /OpenLara32X_SDFX/<file>
    OpenLara32X_SDFX_V1.32x        start this from the EverDrive's menu
    mega-pro.rbf                   the sound core, kit 6 (DOOM32X_SDFX V18's: fpga/doomsfx6 here)
    TITLE.PKD ... END2.PKD         the levels, with their sound banks (as on the disc)
    IMAGE17.RAW ...                the loading pictures and the credits
    CORE.ROQ ...                   the movies
    MUS02.BIN ... MUS59.BIN        the music: game track N = MUSNN.BIN (tools/ol_sd_music.py)
    OPENLARA.SAV                   the saves (192 KB; build_sd.sh makes an empty one only if there is none)
```
No `.cue` beside the `.32x`: with one the EverDrive turns MD+ on and its MCU stops answering the card's commands.

## How it works

The engine is the CD32X one, built with `make CD32X=1 SD=1`. It still asks for everything with the CD32X command
numbers in COMM0 - but the game's **own 68000 program** answers them (`sd/ol_sd.c`, installed as
`OpenLara-src/src/platform/32x/src-md/ol_sd.c`), from the card, through the cart's MCU.

| Command | On the disc | Here |
|---|---|---|
| 38 open a file | the Sub-CPU's file table | the same numbers -> a name in the folder: FINFO, FOPN |
| 46 a 32 KB chunk into the cart | CD read, the 68000 copies | **the MCU copies it itself** (FPTR, FRD_MEM): about 8 ms |
| 46 in ring mode (a movie that streams) | the same, 4 KB pieces | the same call, the chunk into its ring slot |
| 45 / 54 music | CD audio | `MUSnn.BIN` into the sound core's memory, the core plays it (below) |
| 48 the pad | the Sub-CPU's copy | the 68000's own vblank reading |
| 57 / 58 / 61 / 62 the saves | the cart, or the EverDrive's bank 31 | `OPENLARA.SAV` (below) |
| 52 the Genesis display | | the same |
| 53 the PCM pack, 68 the page | | answered, nothing to do (the effects are the 32X PWM mixer's, SFX-2) |
| 60 | | the 68000's last failure (which command, what the MCU said) |

**The rules** (console findings, SDCard-DeepStorage): the MCU's registers answer only with RV = 1, and with RV = 1
nothing may read the cart - on this cart an SH2 read then returns garbage, a 68000 read never ends.

- All of `ol_sd.c` is in the 68000's work RAM, with no string, table or library call in the cart.
  `tools/ol_sd_lint.py` checks the linked program and stops the build.
- **Both SH2s wait in SDRAM while the MCU is used.** The 68000 raises the 32X command interrupt; each SH2 answers
  with its byte of COMM14 (A5 master, 5A slave) and stays in its handler, interrupts masked, until the 68000 clears
  COMM14. So a park works whatever the SH2s were doing - also in the middle of a movie.
- **The sound does not stop in a park.** The slave's wait (`sdParkSlave`, in SDRAM) starts the next PWM block when
  one ends: the movie's next ready block, or the effects' other block (the ended one is mixed after the park).
  Measured in ares with the cafe movie: without this the movie's sound fell 356 ms behind in 50 s (held samples);
  with it 19 ms, a steady drift (the PWM's rate against 22,050 Hz), no steps.

## The X series' effects on the Sega CD, and the sounds the PC game never plays (V14, X5 V5, X7 V5; AUDIO-2, 31 Dec 2026)

The owner: "X5 and X7 < use the SegaCD for sound effect and cdda", "Sounds the original PC game never plays, < add all the audio", and
of the loading bars: "there shouldnt be any".

**The Sega CD's PCM chip (X5, X7).** `tools/ol_sfx_scd.py` makes `<LEVEL>.PCM` (the card's folder `PCM/`), 704 KB at most, one rate for a level -
the highest that fits: 8,916 Hz (The Great Pyramid) to 22,045 (Lara's Home), 10,500 to 14,000 in most, where the 32X's banks have 6,000 to 8,000. The 68000 reads it
from the card into the Word RAM, 32 KB a command (85), and the Sub-CPU copies the first 448 KB into its program memory from 0x10000 on; the
last 256 KB stay in the Word RAM, which for the Sub-CPU follows at 0x80000. Command 86 carries one or two 32-bit requests, the same words the 32X's
mixer takes. `sd/ol_scd.s`, in the small Sub-CPU program that plays the CD (`cd.s`): 8 voices, each with 8 KB of the chip's memory as a ring, kept
2 KB ahead by the timer's interrupt every 7.8 ms; loops go round in the ring by themselves. The slave SH2 mixes nothing then. No Sega
CD, or no `.PCM` file: the 32X's mixer as before. Commands 85 and 86 are this program's own, not the CD32X stack's.
- The loudness: matched in ares to the 32X mixer's, which was set on the console beside the disc's music (the samples x 1.35, the chip's envelope at 255).
  **How the chip sits beside CD audio on the console is not known yet.**
- The sounds load with the level, under its picture. Coming back to the title with Caves still in the cart shows the picture while they load.

**Never played by the PC game** (`tools/ol_sfx_add.py` `EDITS`, 55 animation commands; which ones are silent, and most of the frames, from TRX's fixes):
the death cries of Larson, Pierre and Natla (158-160); the puma's, the skater's and the crocodile's, which sit on a death's first frame, never played;
doors without a sound in Vilcabamba, Qualopec, the Sanctuary, Atlantis and the Stronghold, trapdoors in Natla's Mines, Atlantis and The Great Pyramid (161 and 162, from Vilcabamba's file); the last
push of the Mines' blocks. Without a model to follow: the bear's feet (12), two a stride, and Qualopec's rolling blocks (63). In
the engine: Larson's own ricochet (78), and Lara's line from the sound setup (205), when SFX is switched on in the title.

**The PRO's title was silent since V6**: the title runs on Caves' level file, and its effects came from `TITLE.SFX`, which has other sounds under those numbers.
It uses `LEVEL1.SFX` now. **The loading bars** are gone from the X series (the PRO has had none since V2).

**Measured, in ares**: the test build of V13 with the new animations played, in 9 levels; X5 with the music disc (test tones: the title's and the Caves' track with the
effects over them), without a Sega CD (the 32X's mixer); the PRO with and without the disc. No trap. **Not on a console yet.**

## Every sound of the original (V13, X5 V4, X7 V4; AUDIO-1, 31 Dec 2026)

The owner: "I want ALL of the missing audio added. Nothing should be missing". Every level file of the original (20 levels, 4 cut-scenes,
the title) was read for the sounds it has, what its animations call, its sound spots and its floor triggers, and each was compared with
the engine and with TRX's source (the original game's rules). What was silent, and is not now:

| Sound | Was |
|---|---|
| 71 sound spots in six levels (79, 80 waterfall, 148 lava, 154, 155, 167) | in the files, never read: `game.h` `updateSoundSources` |
| the hum under water (60), 19 levels | left out by the packer: `tools/ol_sfx_add.py` puts it back into the copies of the levels |
| trigger effects: raising block (117), sand (118, 161), chain block (172, 33) | no code |
| the explosion in Natla's Mines (170), the earthquake (99, 147, 70), the flood (81) | other sounds in their place; the flood once, not for four seconds |
| a shot or shard that hits Lara (50), one that misses (10), Natla's shots (123), a falling block's landing (70) | no code |
| mutants', centaurs' and the Torso's death (171, 104) | no code |
| the skater's line (track 56) and Natla's (54) | no code: the other four come from floor triggers |
| the cue in The Great Pyramid's first room (track 8) | the trigger has no "once", so the track started again every tick - 5,710 times in one run. Now as the original: the cue that played last is not started again |

**Found by the test, and more than a sound**: the Torso came out of its egg and hung in the air over its arena, 5,000 units up, for good -
an enemy more than a step above the floor was put back each tick, also when it fell. Natla, fainting in the air, the same; and fainting
anywhere she was taken for a corpse and hidden, so her second half was never played. Both fight now. Atlantis' "flicker" trigger flips
its rooms (and with them their sound spots), as in the original.

**Loops** (`sound.cpp` `sndLoopsUpdate`): a looping sound is asked for each time by every spot that has it, plays once at the loudest, and
stops when nobody asks - as the original. The 32X's mixer loops the sample. The sound core's voices cannot loop, and its
firmware is not changed: `tools/ol_sfx_fx.py` writes such a sound as 65,535 samples of it over and over with its ends faded, and
`sfx.inc` `fxLoop` starts the next voice a quarter of a second before the last one ends.

**Room**: the banks of the X series are as good as before or better in all levels but one (The Hive: 8,000 to 7,500 Hz), because the
samples nothing plays are left out of them: the six spoken lines (music tracks here), and three the original has and never plays - Larson's,
Pierre's and Natla's death cries (158-160).

**Measured, in ares**: a test build that stands at every sound spot, starts every trigger effect and shoots every kind of enemy, in 12 levels
on the PRO and two on the X5: each sound above was asked for and played, no trap. The lava's loop on the PRO: no gap in 12 s
(the quietest 25 ms as loud as the sample's own quietest). Every sample of the PRO's 25 banks against the original's: 1,850 the same. 20 frames a second
in the same place as V12. **Not on a console yet.**

Your own build needs the hum's sample: `python3 tools/ol_sfx_add.py --wav <LEVEL2.PHD> gba/packer/out32x/UNDERWATER.WAV`.

## The music from the disc again, beside the SD card's (V12, 29 Dec 2026)

The owner: "the game is designed to use both", "the pro version started out loading everything from the disk and then playing music" -
the EDCD version of October did; the SD card versions V1-V11 never started the Sega CD. V12 does, as DOOM32X_SDFX on the PRO:

- With **the music disc in a Sega CD** the music is the disc's (Mode 1, CD audio: `src-md/main.c` `InitCD`, `cd.s`, as on the X series),
  and nothing of a track is read from the SD card. With no Sega CD, an empty tray or another disc it is the SD card's, as before.
- The disc is known by its tracks: the first is 1, the last 58 or more - `tools/make_music_cd.py`'s and the CD32X game's own have 59, DOOM's
  music disc 26.
- `sd/ol_sd.c`: 45 with bit 10 plays the disc's track, 54 stops it, 49 gives the drive's state and the disc's first and last track.
  `sound.cpp` asks 49 before each track. A track asked for while the drive still starts waits (`sndCdPoll`), then plays from the disc, or
  from the SD card if there is none.
- Sound > Music has **CD** after High when the disc is there; another choice keeps to the SD card (`gSettings.audio_cdoff`, a spare bit).
- In ares: no Sega CD, an empty tray and DOOM's disc - the SD card's music; the music disc (test tones) - the title, Caves, three more
  levels, a cut-scene and Lara's Home from the disc, no `MUSnn.BIN` opened; the Music row through all five both ways.
  **Not on the console yet**: how loud the CD is beside the effects can only be heard there.

## The music plays on, and costs next to nothing (V11, 29 Dec 2026)

The cart's 512 KB SRAM chip, where the music's ring is, is not the game's memory: while the MCU copies into it both SH2s can
read the cart. Measured first, on the console, with a test program and this game's sound core (SDCard-DeepStorage `writeprobe/`,
`TRMUSIC1`, run 5E40): 0 of 25 million words wrong, the ring right, 0 samples held, 1 to 4 ms a second in place of 33; and the
music played through 2 MB loaded as a level is, with 442 KB still ahead.

- `sd/ol_sd.c` `m_piece`: the 68000 gives the MCU the next piece and lets the SH2s go at once; whatever is asked of the MCU next
  waits for that copy first (`ed_cmd`, `ed_done`). A piece is 16 KB (it was 8: one a frame is then enough from 6 frames a second on).
- The music is not stopped before a level load any more (`main.cpp`; it was, as for the CD drive). The ring holds 5 seconds and a load
  takes two or three, so nothing is asked for meanwhile; under 1.5 s it is filled again (`sound.cpp` `sndLoadFeed`). The level's
  own track starts when the level does. A level with none (Lara's Home) ends the last one's (`sndCarry`). Movies stop it, as before.
- **A fault of V4-V10 that went with it**: a load stopped the music but not the engine's note of what plays, so a level with the
  same ambience as the one before got none: City of Vilcabamba, Lost Valley and Tomb of Qualopec were silent when reached from
  the level before. In ares, V10 and V11 with the same buttons: from Caves to the cut-scene V10 has 13 s of music, then 45 s of silence;
  V11 has it all the way, not one 20 ms window under the tone's level through three loads.
- In ares: the numbers under the frame counter 1 to 4 and 0 (V10: 15 to 42 and 0), the title music through a loading picture, a save
  written while the music plays, Lara's Home silent after its greeting. **Not on the console yet.**

## The movies' sound (V10, 27 Dec 2026)

The owner: "Sometimes... the audio from a video is scratchy" - the CORE video. Put beside the PC game's movie
(`FMV/CORE.RPL`: 8-bit PCM), the sound in `CORE.ROQ` was at 2.05 times its level and cut off flat at the 16-bit limit
(1,382 samples); the error was larger than the signal. All 11 movies were so (1.91 to 2.13 times), since they were
first made, on the CD version's disc too. The player was not at fault: ares' output matched the file. The cause is
ffmpeg's `roq_dpcm` encoder in 4.4.2 (the build PC's): the same command gives the shipped file byte for byte there, and
a file 41 dB from the original with ffmpeg 6.1.1.

- `tools/roq_snd.c`: `check <ROQ> <sound.raw>` says a movie's level and error against the original; `fix` encodes every
  sound chunk again from the original (the decoder's own arithmetic, the nearest step each sample, each chunk's first
  predictor the encoder's own), every chunk at its size - the pictures, the layout and the file's length do not change.
- `tools/fix_fmv_sound.sh <FMV folder> <ROQ folder> <out>` does that for a folder of movies; `tools/make_fmv.sh` now
  runs `roq_snd fix` after ffmpeg, so new movies do not depend on ffmpeg's version.
- After: level 1.00 in all 11, the error 35 dB (CAFE) to 54 dB (PYRAMID) under the signal. The movies play at the
  original's level, half of what they were. In ares: CORE and CAFE play with the new sound, no RV read. Not on the
  console yet.

## The music at three qualities (V9, 27 Dec 2026)

The owner: "Giving the player a choice of audio quality vs fps performance", "Music: Low / Medium or High" - as
DOOM32X_SDFX V22. No new core: kit 7 plays all three. Sound > Music steps Off, Low, Medium, High (it was On / Off);
the three are sets of the same tracks on the card: `MUS/` (as made: 8-bit, the source's rate), `MUM/` (8-bit, a
44,100 Hz track at 22,050 Hz: half the data), `MUL/` (4-bit at 22,050 Hz: a quarter). `tools/ol_sd_music.py --22k`
(a 95-tap low-pass at 10 kHz, every other sample), `--22k --4bit`; `build_sd.sh` makes both (`MUSSETS=0`: not).

- `sd/ol_sd.c`: command 45 with COMM2 = 0x3FFE asks which sets are on the card (`c_sets`: one of `MUS02-09.BIN` in
  each folder; COMM12 = 0x4D00 + bit 0 high, 1 medium, 2 low); a track's set is bits 9-8 of its COMM2.
- `sound.cpp`: `sndSets()` asks once; `sndStart` adds the set (`gSettings.audio_musq`, two spare bits of the saved
  settings: 0 high, an older save's value); `sndSetChanged()` starts the playing track again in the new set.
- `inventory.h`: the Music row is an `OPT_VALUE` (0 Off, 1 Low, 2 Medium, 3 High) when the card has a set, the old
  switch when it has none; a set not on the card is stepped over.
- In ares, at the title: the row stepped through all four, each set from its own folder, no RV read; the stream's
  cost under the frame counter 30, 16 and 7 ms a second (test tones as tracks); with `MUM/` off the card Medium was
  not offered, with only `MUS/` the row is Off / High. Not tried: the change during a level, the choice over a
  power-off. Not on the console yet.

## The card's folder in folders (V8, 27 Dec 2026)

The owner: "move the files using their file extensions, to thier respective three letter folder names. Except music
files .bin. Move those to a folder called: mus". On the PRO `OpenLara32X_SDFX/` holds the `.32x`, `mega-pro.rbf` and
`OPENLARA.SAV`, and `PKD/` (the levels), `SFX/` (their effects), `MUS/` (`MUSnn.BIN`), `ROQ/` (the movies), `RAW/`
(the pictures). `sd/ol_sd.c`: `f_name` sets the file's folder (`f_sub`), `name_to` puts it before the name;
`build_sd.sh` moves the files. Nothing else changed; the X series build reads the one folder as before. V8 does not
read V7's flat folder. In ares: the logo movie, the menu, a new game (CAFE, SNOW, the Caves with music and effects),
City of Vilcabamba with its loading picture, all from the new folders, no RV read. Not on the console yet.

## The movies at their places, the alpha page gone (V7, 27 Dec 2026)

The owner: "Start it using the CORE Video, then go into the game menu. Make sure all of the videos start like they
are suppose too with each new game/stage. Make sure The moves are skippable with a button press."

- **The start**: `main.cpp` plays movie 0 (`CORE.ROQ`, Core Design's logo) before `gameInit()`, out of black (no
  loading picture, `gFmvQuiet`), then the title menu comes. No `CORE.ROQ` on the card: straight to the menu.
- **The places** (`fmv.inc` `osStoryMovies`, `game.h`), unchanged, now each seen starting in ares: CAFE then SNOW
  before the Caves on a new game (Caves picked in the passport at the title), MANSION before Lara's Home, LIFT before
  St. Francis' Folly, VISION before City of Khamoon, CANYON before Natla's Mines, PYRAMID before Atlantis, PRISON
  before the last cut-scene, END after the Great Pyramid, then the credits and the title. A level picked in the
  passport or a loaded save starts without a movie, as before. ESCAPE is in the passport's movie list only.
- **Skipping**: A, B, C or Start ends a movie (after its first 5 pictures), as before. Tried in ares with Start (CORE),
  B (CAFE, MANSION), C (SNOW), A (the others).
- **A fault found on the way** (`game.h` `nextLevel`): the engine still had the GBA demo's end - City of Vilcabamba
  finished, "Thanks for playing the OpenLara alpha demo!", then the title. Lost Valley could only be reached from
  the passport. Out for every CD32X build (`#ifndef CD32X`); it is in v1.8's disc build too, which is not rebuilt here.
- How it was tried: a test build (`EXTRA="-DCD32X_TESTEND=150"`, `game.h`: every level ends by itself after 5 s; never
  in a release) run in ares from Tomb of Qualopec to the title, a key every 400 frames: the card's files were opened in
  the game's order, each movie between its two levels, each level's `.SFX` after its level, no RV read. Then V7 itself:
  the start, the new game, Lara's Home. Not on the console yet.

## The effects through the sound core (V6, 27 Dec 2026)

The owner: "Yes go on improving the effects". Until V5 the effects were the CD version's: the 32X PWM mixer on the
slave SH2, from a bank in the level file at 6,000 to 8,000 Hz (what fits in the cart beside the level). The game's own
samples are 8-bit at 22,050 Hz. On the PRO they now play through the sound core's 6 voices (`sfx.inc` `fxStart`,
`fxPlay`), at their own rate:

- `tools/ol_sfx_fx.py` writes each level's sounds as the core's bank, `<LEVEL>.SFX` (16-bit words; 0.1 to 3.2 MB), beside
  the level on the card. A voice's place is 16.16 in samples, so a sound holds 65,535 samples at most: more than 2.9 s
  goes at 11,025 Hz, more than 5.8 s at 8,000 Hz (four sounds in the whole game). The tool and the game take a sound's
  length from the level file's PWM bank, by the same sum, so they agree on each sound's pitch.
- When a level comes, the game copies its `.SFX` to the cart's second memory chip (cart 0x800000: nothing else uses
  it) with the level load's own commands 38 and 46 - file 400 + the level's number (`ol_sd.c` `f_name`); about a second
  more a level. The music's stream is fed between the chunks.
- A sound is a few cart reads from the master (PLAY: the voice, the sound, the volume, the pitch). The engine's modes
  as in the mixer; with all 6 voices busy the quietest gives way to a louder sound (the mixer had 8 channels).
  The PWM mixer is not started, so the slave has its 3 % back.
- Levels: a voice at the engine's full volume is 24 of the core's 127, the music 80 (V5: 100). In ares that puts the
  effects where the PWM mixer had them beside the music (-0.5 dB) and the music 1.9 dB lower: the core's mix clamps, as
  DOOM32X_SDFX V18 showed on the console.
- No `.SFX` on the card, an older core or none: the PWM mixer plays, as before. The X series build is unchanged.
- In ares (Caves): the effects play through the core, 17-18 frames a second (V5: 16), 31 ms a second for the music,
  0 samples held, no RV read. Not tried there: a second level's bank after the first, the effects after a movie.
  **On the console (27 Dec 2026, the owner's clip of the Caves, guns drawn and fired): it runs - 9-15 frames a second,
  27-39 ms a second for the music, 0 samples held. How the effects sound there is the owner's to say: the clip's sound
  is too quiet to judge.**

## The music

**V5 (26 Dec 2026): 8 bits a sample.** The core is kit 7 (`fpga/doomsfx7`, DOOM32X_SDFX V20's: the same `mega-pro.rbf`).
A track's samples are 8-bit codes in place of IMA's 4 (`fpga/doomsfx7/model/doomsfx.h` `SFX_MUSIC_8BIT`;
`tools/ol_sd_music.py`, `--4bit` for V4's files): on two of the owner's tracks the error is 55-57 dB under the music
where IMA's is 34. A stereo 44,100 Hz track is 88 KB a second, so the feeder takes two pieces a call while less than
256 KB is ahead. The game asks for kit 7. In ares: 31 ms a second for the stream in Caves (V4: 14-16), 16 frames a
second, 0 samples held. **On the console (27 Dec 2026, the owner's clip of the Caves, with the core he built: `mega-pro.rbf` md5
`b7ae805f086fd30e15fbb2bd1fc0f710`): 9-14 frames a second, 34-39 ms a second for the stream, 0 samples held.**

**V4 (25 Dec 2026): streamed, 44,100 Hz.** The core is kit 6 (`fpga/doomsfx`, DOOM32X_SDFX V18 / V19: the same
`mega-pro.rbf`). A track is `MUSnn.BIN`, stereo, IMA ADPCM at the source's rate (`tools/ol_sd_music.py`: a 44,100 Hz
track every sample - 44,100 bytes a second, a quarter of the disc's data), of any length. Command 45 opens it and
puts its first pieces into the cart's 512 KB SRAM chip (the MCU's 0x1000000: a ring the core plays from through a
queue of its own; nothing else uses that chip) - 384 KB for the title and a looping track (a level's ambience), 64 KB
for a track that plays once (it starts in play: about 25 ms); the core plays at once. After every pad command, and
before every chunk a load reads, the SH2 asks for the next 8 KB (command 47) while the ring has room (two a frame
until 128 KB are ahead; V11: 16 KB, and during a load only when little is left). The track's file stays open on the card between pieces; a level's or the save's file takes
the MCU's one handle and the next piece opens the track again. If the core ever passes what the ring holds, the track
starts again. **Under the frame counter (Detail > FPS) two numbers show while a track streams: the milliseconds a
second both SH2s stood still for the music (the 68000 times each piece by the Genesis' lines), and the samples the
core held this track (0 when all is well).** In ares: 14-16 ms a second in Caves (17 frames a second), 0 held, the
ambience looping a minute with its left and right tones apart. The game asks the core for its kit: below 6, no music.

What follows is V3 (kit 4: the whole file in the cart's second chip before it plays), kept for its findings.

The cart's FPGA sound core has one music voice: a file of IMA ADPCM at 22,050 Hz in the cart's second memory chip.
A track is `MUSnn.BIN`.

**Kit 4 (V3): the voice plays stereo.** DOOM32X_SDFX's core (kit 3) plays mono files from a 4 MB room beside its
effects bank. Kit 4 (`fpga/doomsfx4`) adds: a stereo file (its header's word 1 bit 0: a byte a frame, the left
sample's nibble high, the right one's low, a decoder a side), and MUSIC's flags bit 1: the file at the start of the
chip (cart 0x800000) - OpenLara has no effects bank, so a track has 6 MB (4 minutes 45 s in stereo; the longest
track is 3 minutes 15 s). A mono file plays as in kit 3, sample for sample, so the same `.rbf` serves DOOM.
In Verilator the core equals the C model (`fpga/doomsfx4/model`), 0 samples different: stereo at both places, mono,
no music. **Not built with Quartus yet, not on the console**: `fpga/doomsfx4/quartus/build_doomsfx.bat`.
The game asks the core for its kit: below 4 it plays no music (a stereo file would be noise on kit 3).

- On the title the whole file is copied at once (the theme: 4.3 MB in stereo, about a second).
- In a level the file is opened and **two 32 KB pieces come with every pad command** (once a frame), each in a park
  of its own: the game never stops for a track. The ambience (2.6 MB in stereo) plays 2-3 s after it was asked
  for; a cue of 5 s at once.
- The engine stops the music before every level, picture and movie load, as it did for the CD drive: the MCU never
  copies while the core plays. (Until V10; V11: only before a movie.)
- Without the `.rbf` the game runs with effects and no music.

## The saves

`OPENLARA.SAV` is the 64 KB save area (settings, records) and the 16 slots, laid out as the EDCD launcher's save bank.

- At the start the MCU copies it into the cart's bank 15; reads come from there.
- A save writes its 4 KB piece into the bank, reads it back, then writes the file in place (FOPN read + write, FPTR,
  FWR, FCLOSE). The file's size never changes: nothing is created or grown on the card.
- A piece that did not change is not written. The record "this level is in the cart" (piece 14) stays in the bank.
- No file on the card: saves work until the power goes.
- The EverDrive's own save bank (31) is not used, and the header declares no save RAM (with one, the MCU did not
  answer in DOOM32X_SDFX's console runs).

**New on the console with this build: FWR (a file write).** Everything else here is what DOOM32X_SDFX does on the
console already. If FWR fails there, the save still holds for the session and command 61 answers with bit 10 set.

## Screens that mean something

- **Blue**: the cart's MCU never answered - not a Mega EverDrive PRO, or a `.cue` beside the ROM.
- **Red**: a level file is not in `/OpenLara32X_SDFX/`.

## The cart's memory

| Where | What |
|---|---|
| bank 0 (cart 0x000000) | the game (320 KB) |
| 0x080000-0x1FFFFF | Caves (the title's level), as on the RAM cart |
| 0x200000-0x3FFBFF | the level slot; a movie's ring; the pictures |
| 0x3FFC00-0x3FFFFF | the sound core's window: a read there is a command. Nothing is loaded over it |
| bank 15 (FCI 0x780000) | the saves' copy |
| the second chip, 0x800000-0xDFFFFF | the sound core's music (6 MB) |
Banks 28-31 are never used.

## Files

| | |
|---|---|
| `build_sd.sh` | the build (applies `openlara-sd.patch` once; everything in it is behind `SD=1`) |
| `openlara-sd.patch` | the engine's changes: `fixed/game.h`, `fixed/common.h`, `fixed/inventory.h`, `fixed/draw.h`, `main.cpp`, `sound.cpp`, `fmv.inc`, `sfx.inc`, `crt0.s`, `Makefile`, `src-md/crt0.s`, `src-md/main.c`, `src-md/Makefile` |
| `sd/ol_sd.c` | the 68000's answers (the PRO; the X series under `OLSDX`) |
| `sd/ol_x7.h` | the X series' card: SPI, the sector stream, FAT32 |
| `sd/sdfx.h` | the sound core's commands |
| `tools/ol_sd_rom.py` | the 4 MB cartridge and its header |
| `tools/ol_sd_music.py`, `tools/ol_ima_enc.c` | the music files |
| `tools/make_music_cd.py` | the X series' music disc |
| `PLAYERS_README.md`, `PLAYERS_README_X.md` | the player's readmes, copied into the card's folder |
| `tools/ol_sd_lint.py` | the build check |

The disc build (`build.sh`) is as before: with the patch applied it builds the same game (checked in ares: the EDCD
launcher reaches the title).

## The Mega EverDrive X series, X5 and X7 (`SDCART=X5`, `SDCART=X7`)

**X5 V3 and X7 V3 (29 Dec 2026)**, the owner: "there should be two versions", "This is the name convention for the project. each is tied to
a switch": `OpenLara32X_SDFX` is the PRO's, `OpenLara32X_SDFX_X5` and `OpenLara32X_SDFX_X7` the others'. The switch gives the
`.32x`, the title picture, the ROM's name and **the folder the game opens on the card** (`sd/ol_sd.c` `sd_folder`) their cart's name; the
program is otherwise one. X V2 was one build for both, in the PRO's folder name.
- **The silent levels** (V11, above) were in X V2 too: Vilcabamba, Lost Valley and Qualopec had no music when reached from the level
  before. The load stops the CD; now the engine is told so (`main.cpp` `sndForgetTrack`). In ares with test tones, the same buttons: X V2
  silent from 50 s to 104 s, V3 with each level's track. The disc build (`build.sh`) has the same lines and is not changed.
- In ares, both: the logo movie, the title, a new game, a save written to a FAT32 image and loaded after a fresh start.
  **Not on the console yet.**

These carts have no MCU for a game and no FPGA core a game can load. The same engine, the same commands; the 68000
answers them another way (`sd/ol_sd.c` under `OLSDX`, `sd/ol_x7.h`). **One `.32x` for both carts**: it uses the game's own
4 MB (banks 0-7) and nothing above, and the two carts have the same registers (SDCard-DeepStorage `xseries/x5probe`, the
owner's X5, 29 Dec 2026).

| | The PRO | The X series |
|---|---|---|
| The card | the MCU's file commands | **SPI, FAT32 by the game** - DOOM32X_SDFX's X7 code. The fast loop: 829 KB/s on the owner's X5; not measured on an X7 (its probe's slower loop: 202 KB/s) |
| A 32 KB chunk into the cart | the MCU's own copy, 8 ms | 64 sectors read straight into the cart (window 1, W on) |
| A level | about 2 s | about 3.5 s in ares |
| Movies | all, streamed | all, streamed (X V2) |
| Music | the sound core | **CD audio from a Sega CD** (Mode 1: the engine's own `InitCD` and `cd.s`), disc track N = game track N. No Sega CD or no disc: no music |
| Effects | the sound core's voices | the Sega CD's PCM chip (V5); without a Sega CD the 32X's PWM mixer |
| Saves | `OPENLARA.SAV` through the MCU | `OPENLARA.SAV`'s own sectors: read when asked, written in place - only a sector that changed, then read back. The file must carry its mark at 0xF000 (`tools/ol_sd_rom.py --sav`), or nothing is written |
| Header | `J6`, no save RAM entry | `J6CM` and the 32 KB save RAM entry, as the probes that ran on the X7 and the X5 |
| CTRL0 | 0x8000 / 0xA000 | 0xC000 / 0xE000 (the X bit) |

**The music disc** (`tools/make_music_cd.py <music_map.txt> <soundtrack_wav> <out>`): a plain audio CD, `.cue` + `.bin`, 59
tracks, no data track (the game is on the sdcard). Track 1 is 4 s of silence so that the numbers fit. `--check <cue> <the
CD32X game's cue>` compares it with the game disc: the owner's, 35:43 long, has all 58 tracks sample for sample as his v1.8
disc, which runs on the console. The v1.8 disc itself does as well.

**X V2 (29 Dec 2026)**, the owner: "for open lara we should prepare X5 and X7 versions with proper CDDA music isos for the
SegaCD". What is new since X V1:

- V7's logo movie at the start and the alpha page gone, V8's folders (`PKD/`, `ROQ/`, `RAW/`; X V1's flat folder works too),
  V10's movie sound.
- **Every movie plays**: ring mode for command 46. The movies need 85-122 KB/s (165 at most over 4 s). In ares, CAFE and
  SNOW whole before the Caves; the sound's delay in CAFE grows by 0.8 ms a second, steadily, as on the PRO.
- The read loop is also tried the way a level goes, from the port straight into the cart, and read back
  (`x_calibrate`): the probes had measured it into work RAM only. A loop that is wrong there is not used.
- The loading bar moves every 8th chunk: its two page swaps took longer than the chunk.
- **A fault found with the logo movie**: it stops "the music" while the drive still spins up and reads the disc's table of
  contents (the BIOS' DRVINIT), which cancels that - in ares the title had its music 10 s late with the audio disc and never
  with the game disc. Now nothing is stopped that was not started, and a track waits until the drive says it is ready
  (`cd_next`). A disc put in later is read and plays.
- In ares (its X7 model, a Sega CD in Mode 1, test tones as tracks): the title's music right after the logo movie, the
  Caves' and Vilcabamba's own track, looping; a save written (6 sectors), and loaded after a fresh start from the card's
  image; with no Sega CD at all the game runs without music. ares gives a sector at once, so its times are the 68000's only.

**New on the console with the X build:** the Sega CD started in Mode 1 by the engine's own code, the card read straight into
the cart's memory, a movie streamed by SPI. (A sector write ran right on the X5: x5probe.)

## Not done

- Uncompressed CD audio on the PRO (V4: 44,100 Hz stereo, 4-bit ADPCM - a quarter of the disc's data).

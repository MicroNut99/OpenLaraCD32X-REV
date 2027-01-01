# OpenLara for the Sega 32X

Tomb Raider (1996) on a real **Sega Genesis + 32X**, built on XProger's [OpenLara](https://github.com/XProger/OpenLara).
The whole game: all 15 levels, Lara's Home, the four **Unfinished Business** levels, the cut-scenes, all eleven movies, and the music.

> **This branch, `main`, is version 1.4** (October 2026, the disc version). **The newer versions and their source, v1.8 and the SD card versions, are on
> the branch [`sdcard`](https://github.com/MicroNut99/OpenLaraCD32X-REV/tree/sdcard)**, and this page describes those. Version 1.4's own
> page: [docs/README_v1.4.md](docs/README_v1.4.md).

> **No game data is in this repository.** The game is built from your own Tomb Raider (PC) files and your own soundtrack.

## The versions

| Version | Needs | Loads from | Music | State |
|---|---|---|---|---|
| `OpenLara32X_SDFX` | 32X, Mega EverDrive **PRO** | the SD card | the SD card, or the music disc in a Sega CD | V10 runs on the console; V14 in the ares emulator only |
| `OpenLara32X_SDFX_X5` | 32X, Mega EverDrive **X5**, a Sega CD for the music and the effects | the SD card | the music disc | V5: in the ares emulator only |
| `OpenLara32X_SDFX_X7` | 32X, Mega EverDrive **X7**, a Sega CD for the music and the effects | the SD card | the music disc | V5: in the ares emulator only |
| The disc version, v1.8 | 32X, Sega CD, a RAM cart of 4 MB | the disc | the disc | [docs/README_v1.8.md](https://github.com/MicroNut99/OpenLaraCD32X-REV/blob/sdcard/docs/README_v1.8.md) |

The PRO plays everything with or without a Sega CD. The X5 and X7 versions run without one too: no music, and the effects from the 32X.

To play: [the PRO's readme](https://github.com/MicroNut99/OpenLaraCD32X-REV/blob/sdcard/OpenLaraCD32X/PLAYERS_README.md), [the X5's and X7's](https://github.com/MicroNut99/OpenLaraCD32X-REV/blob/sdcard/OpenLaraCD32X/PLAYERS_README_X.md).

## What is in the game

- **Levels**: Caves to the Great Pyramid, and Lara's Home. Play them through, or pick any from the passport.
- **Unfinished Business**: Return to Egypt, Temple of the Cat, Atlantean Stronghold and The Hive, in the passport's list after the Great
  Pyramid. They are there when the card or the disc has their files.
- **Every enemy, trap and moving object**, with the rooms that change during a level.
- **Sound effects**: every sound the original game plays, from the original's own samples - Lara, the animals and creatures, the traps, and
  the places themselves (waterfalls, lava, machines, the hum under water) - and the ones the PC game has but never plays: three bosses' death cries, silent
  doors and blocks, the bear's feet. Checked level by level against the original files, 31 Dec 2026.
  On the PRO they play through the cart's FPGA, six at once at 22,050 Hz; on the X5 and X7 through the Sega CD's PCM chip, eight at once at
  9,000 to 22,000 Hz; on the disc version through the 32X.
- **Music**, with the story's cues and voices if you supply them. On the PRO: Sound > Music has Off, Low, Medium, High, and CD when the disc is in.
- **Movies** at their places in the story, and in the title's passport. A, B, C or Start ends one.
- **16 save slots** and your settings, in a file on the SD card (`OPENLARA.SAV`), or in the RAM cart with the disc version.

## Controls (6-button pad)

| Button | Action |
|---|---|
| D-pad | move, turn |
| A | action: grab, climb, pull, pick up, shoot |
| B | jump |
| C | draw or put away the weapons |
| X | walk (hold) |
| Y | roll |
| Z | look (hold) |
| Start or Mode | inventory |

A 3-button pad has no walk, roll and look.

## Known limitations

- 9 to 16 frames a second in the levels, as measured on the console. The cart changes the loading and the sound, not the drawing.
- On the X5 and X7 the secrets' chime and the spoken lines are on the music disc: without it they are not heard.
- Mutants, centaurs and the giant fall when they die; in the original they burst into pieces.
- The darts and bullets of human enemies hit at once, with nothing to see in flight. An enemy may now and then shoot through a thin wall.
- Lara does not turn to gold on Midas' hand; she does die.
- The disc version v1.8 is older than these sounds: it has no waterfalls, lava or hum under water, and the two Great Pyramid bosses do not
  fight properly in it.
- The disc version: a big movie waits about 16 seconds before it starts, and a cut-scene's sound can start a moment late.

## Building

From the branch `sdcard`:

You need your Tomb Raider 1 PC files (`DATA`, `FMV`), the soundtrack as WAV files (44,100 Hz, 16-bit, stereo), a loading picture,
Chilly Willy's Sega toolchain (`/opt/toolchains/sega`), Python 3 with Pillow, MinGW and ffmpeg, on Linux or WSL. For Unfinished Business
add `EGYPT.PHD`, `CAT.PHD`, `END.PHD` and `END2.PHD` from Tomb Raider Gold.

1. Clone OpenLara (`3b268ca`) into `OpenLaraCD32X/OpenLara-src` and apply [engine/openlara-cd32x.patch](https://github.com/MicroNut99/OpenLaraCD32X-REV/blob/sdcard/engine/README.md).
2. Convert the levels, the movies and the music: [docs/OPENLARA_CD32X_HANDOFF.md](https://github.com/MicroNut99/OpenLaraCD32X-REV/blob/sdcard/docs/OPENLARA_CD32X_HANDOFF.md),
   [docs/CONTENT.md](https://github.com/MicroNut99/OpenLaraCD32X-REV/blob/sdcard/docs/CONTENT.md).
3. The hum under water, from one of your level files: `python3 tools/ol_sfx_add.py --wav LEVEL2.PHD gba/packer/out32x/UNDERWATER.WAV`.
4. In `OpenLaraCD32X`:

| Command | Makes |
|---|---|
| `VERSION=V14 bash build_sd.sh` | the PRO's folder for the SD card |
| `SDCART=X5 VERSION=V5 bash build_sd.sh` | the X5's |
| `SDCART=X7 VERSION=V5 bash build_sd.sh` | the X7's |
| `python3 tools/make_music_cd.py music_map.txt soundtrack_wav <out>` | the music disc |
| `bash build.sh` | the disc version |

On the PRO's card put **no `.cue`** beside the `.32x`: with one, the cart leaves the game's file commands unread.

## How it works, and its history

- [OpenLaraCD32X/SD.md](https://github.com/MicroNut99/OpenLaraCD32X-REV/blob/sdcard/OpenLaraCD32X/SD.md): the SD card versions, every round with what was measured
- [docs/README_v1.8.md](https://github.com/MicroNut99/OpenLaraCD32X-REV/blob/sdcard/docs/README_v1.8.md), [docs/OPENLARA_CD32X_RELEASE.md](https://github.com/MicroNut99/OpenLaraCD32X-REV/blob/sdcard/docs/OPENLARA_CD32X_RELEASE.md): the disc version, the frame rate work
- [docs/README_v1.4.md](https://github.com/MicroNut99/OpenLaraCD32X-REV/blob/sdcard/docs/README_v1.4.md): this page as it was before, out of date
- [SDCard-DeepStorage](https://github.com/MicroNut99/SDCard-DeepStorage): how a game reads a flash cart's SD card

## Credits
- **OpenLara** – Timur "XProger" Gagiev and contributors: https://github.com/XProger/OpenLara (BSD 2-Clause,
  `licenses/OpenLara-LICENSE`). The fixed-point engine this port runs (`src/fixed`, made for the GBA, the 3DO and the
  32X) and its original 32X platform code are his too
- **Doom 32X: Resurrection** – Victor Luchits (viciious): the RoQ movie decoder (`roq_read.c`,
  `roq.h`, MIT) and the way its player feeds the PWM; it is also how we knew the 32X can play FMV
- **RoQ decoder** – Dr. Tim Ferguson (2001)
- **Sega CD / 32X boot and command framework** – from the Kobo Deluxe CD32X project, built on
  Chilly Willy's Sega CD and 32X examples and toolchain – the CD32X loader started as its CD-boot loader
- **4MB 32X RAM cart** Victor Luchits, Joseph Fenton, Leo Oliveira, Tiido priimägi and Eric Witt. 
- **Mega EverDrive PRO** (the SD card builds) – krikzz: the cart, its SD card commands and its FPGA mapper (`map_ssf`,
  MIT, https://github.com/krikzz/mega-ed-pub); the sound core (`OpenLaraCD32X/fpga`) is built around that mapper
- **Sega CD BIOS research** – DarkMorford (`scd-bios-disassembly`) and drojaazu (`megadev`): the v1.8 CD loading changes
- **ares** – Near and the ares team, in the [ares_android](https://github.com/MicroNut99/ares_android) build, for every test run
- OpenLara port – MicroNut99; much of the code and the notes were written with Claude (Anthropic's AI)
- The player's credits on the SD card: `OpenLaraCD32X/sd/CREDITS.TXT`
- **Tomb Raider** (1996) – Core Design / Eidos (now Crystal Dynamics / Embracer); Lara Croft created by Toby Gard,
  lead programmer Paul Douglas, music by Nathan McCree. Tomb Raider is their
  trademark; this project contains none of their data and is not affiliated with them.

Licences: see `licenses/` and each upstream project's own licence.

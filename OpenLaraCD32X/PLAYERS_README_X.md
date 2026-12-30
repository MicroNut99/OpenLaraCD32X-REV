# OpenLara32X_SDFX X @VERSION@ - player's readme

OpenLara (Tomb Raider) for the Sega 32X, played from the SD card of a **Mega EverDrive X5 or X7**. The music comes as
real CD audio from a Sega CD.

## What you need

- A Sega Genesis / Mega Drive, a 32X and a Mega EverDrive **X5 or X7**: the same `.32x` runs on both. (An X3 should do;
  nobody has tried it. For the Mega EverDrive PRO there is a version of its own.)
- For the music: a Sega CD / Mega CD and the music disc. **Without them the game runs with its sound effects and no
  music.**

## Setup

1. Copy this folder, `OpenLara32X_SDFX`, to the root of the SD card. Keep its folders as they are.
2. Burn the music disc: open `OpenLara32X_MUSIC_CD.cue` (not the `.bin`) in your burning program, a CD-R, a slow speed.
   It is a plain audio CD: 59 tracks, and it plays in any CD player. Track 1 is silent on purpose.
3. Put the disc in the Sega CD, switch on, and start `@ROM@` from the EverDrive's menu.

Your OpenLara CD32X game disc works as the music disc too.

## What is in the folder

| | |
|---|---|
| `@ROM@` | the game |
| `OPENLARA.SAV` | your saves and settings |
| `PKD\` | the levels |
| `ROQ\` | the movies |
| `RAW\` | the pictures |
| `CREDITS.TXT` | who made what |

## Playing

- Core Design's logo movie plays first, then the menu. **A, B, C or Start ends any movie.**
- **New game**: Game (the passport) > Caves in the list. A saved game, when there is one, is the line above the list.
- The story's movies play before their levels. A level picked from the list, or a loaded save, starts without one.
- **Saves** go to `OPENLARA.SAV` on the SD card at once: the cart's reset button is not needed. To keep them when you
  update, copy that file into the new folder.

## Sound

- **Music**: CD audio, 44,100 Hz stereo, from the disc. The drive takes a second or two to find a track. Sound > Music
  turns it on and off.
- **Sound effects**: from the 32X.

Source: https://github.com/MicroNut99/OpenLaraCD32X-REV (branch `sdcard`)

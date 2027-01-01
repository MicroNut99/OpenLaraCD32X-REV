# OpenLara32X_SDFX_@CART@ @VERSION@ - player's readme

OpenLara (Tomb Raider) for the Sega 32X, played from the SD card of a **Mega EverDrive @CART@**. The music and the sound effects come
from a Sega CD: CD audio, and its PCM chip.

## What you need

- A Sega Genesis / Mega Drive, a 32X and a Mega EverDrive **@CART@**. (The X5, the X7 and the PRO each have a version of
  their own.)
- A Sega CD / Mega CD with the music disc. Without the disc there is no music. Without a Sega CD there is no music, and the
  sound effects come from the 32X, at a lower quality.

## Setup

1. Copy this folder, `OpenLara32X_SDFX_@CART@`, to the root of the SD card. Keep its folders as they are.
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
| `PCM\` | the levels' sound effects, for the Sega CD |
| `ROQ\` | the movies |
| `RAW\` | the pictures |
| `CREDITS.TXT` | who made what |

## Playing

- Core Design's logo movie plays first, then the menu. **A, B, C or Start ends any movie.**
- **New game**: Game (the passport) > Caves in the list. A saved game, when there is one, is the line above the list.
- **Unfinished Business**: its four levels, Return to Egypt to The Hive, are in the same list, after The Great Pyramid.
- The story's movies play before their levels. A level picked from the list, or a loaded save, starts without one.
- **Saves** go to `OPENLARA.SAV` on the SD card at once: the cart's reset button is not needed. To keep them when you
  update, copy that file into the new folder.

## Sound

- **Music**: CD audio, 44,100 Hz stereo, from the disc. The drive takes a second or two to find a track. Sound > Music
  turns it on and off.
- **Sound effects**: from the Sega CD's PCM chip, eight at once, disc or no disc. The places have their own sounds too: waterfalls, lava, machines, and the hum under water.
  The secret's chime and the spoken lines are on the music disc, so without it they are not heard.

Source: https://github.com/MicroNut99/OpenLaraCD32X-REV (branch `sdcard`)

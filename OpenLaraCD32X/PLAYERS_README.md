# OpenLara32X_SDFX @VERSION@ - player's readme

OpenLara (Tomb Raider) for the Sega 32X, played from the Mega EverDrive PRO's SD card. No disc and no Sega CD needed;
with the music disc in a Sega CD the music is real CD audio.

## What you need

A Sega Genesis / Mega Drive, a 32X and a **Mega EverDrive PRO**. Only that cart: the game uses its SD card commands
and its FPGA.

If you like, a Sega CD / Mega CD with the music disc (`OpenLara32X_MUSIC_CD.cue`, or your OpenLara CD32X game disc) in it.

## Setup

1. Copy this folder, `OpenLara32X_SDFX`, to the root of the SD card. Keep its folders as they are.
2. Start `@ROM@` from the EverDrive's menu.

Keep `mega-pro.rbf` and `OPENLARA.SAV` beside the `.32x`. Put no `.cue` file beside it.

## What is in the folder

| | |
|---|---|
| `@ROM@` | the game |
| `mega-pro.rbf` | the sound core for the cart's FPGA |
| `OPENLARA.SAV` | your saves and settings |
| `PKD\` | the levels |
| `SFX\` | the levels' sound effects |
| `MUS\` | the music, high quality |
| `MUM\` | the music, medium quality |
| `MUL\` | the music, low quality |
| `ROQ\` | the movies |
| `RAW\` | the pictures |
| `CREDITS.TXT` | who made what |

Each folder has its own `README.TXT`.

## Playing

- Core Design's logo movie plays first, then the menu. **A, B, C or Start ends any movie.**
- **New game**: Game (the passport) > Caves in the list. A saved game, when there is one, is the line above the list.
- **Unfinished Business**: its four levels, Return to Egypt to The Hive, are in the same list, after The Great Pyramid.
- The story's movies play before their levels. A level picked from the list, or a loaded save, starts without one.
- **Saves** go to `OPENLARA.SAV`. To keep them when you update, copy that file into the new folder.

## Sound

- **Music**, playing on while a level loads. Sound > Music, left and right:

  | Choice | What plays |
  |---|---|
  | CD | the music disc in the Sega CD. Offered, and chosen by itself, when that disc is in the drive |
  | High | `MUS\`: stereo, 44,100 Hz, 8-bit ADPCM, from the SD card through the cart's FPGA |
  | Medium | `MUM\`: the same tracks at 22,050 Hz, 8-bit ADPCM - half the data |
  | Low | `MUL\`: the same tracks at 22,050 Hz, 4-bit ADPCM - a quarter of the data |
  | Off | no music |

  A set whose folder is not on the card is not offered. You can leave `MUM\` and `MUL\` off the card.
- **Sound effects** through the same FPGA core, at their full 22,050 Hz, six at once. The places have their own sounds too:
  waterfalls, lava, machines, and the hum under water.

## Good to know

- With the frame counter on (Detail > FPS) two more numbers show under it while music plays from the SD card: the milliseconds a
  second the game gave to the music, and a counter that should stay at 0.
- A PC cannot play the `.BIN` music files. To make your own from WAV files:
  https://github.com/MicroNut99/SDCard-DeepStorage/blob/main/rbf/MUSIC.md

Source: https://github.com/MicroNut99/OpenLaraCD32X-REV (branch `sdcard`)

# Release layout (mirrors the sega/ folder of the original build machine)

| Folder | What |
|---|---|
| `OpenLaraCD32X/` | the CD32X project: build.sh, SH2 loader (`sh2/`), Sub-CPU + 68000 (`subcpu/`), tools, level converter source |
| `Demo/`, `d32xr-master/` | the ORIGINAL CD32X framework files the project was made from (unmodified, only what their builds need) |
| `include/` (if present) | shared headers the Makefiles include |
| `engine/` | the OpenLara engine changes as a patch (clone upstream next to `OpenLaraCD32X/` as `OpenLara-src`) |
| `docs/`, `licenses/` | handoff document, licences |

## Branch `sdcard`

| Folder | What |
|---|---|
| `OpenLaraCD32X/build_sd.sh`, `SD.md` | the SD card builds (OpenLara32X_SDFX) and their document |
| `OpenLaraCD32X/sd/` | the 68000's SD access for the Mega EverDrive PRO (its MCU) and the X series (SPI, FAT32), and the SH2's header for the sound core |
| `OpenLaraCD32X/fpga/doomsfx7/` | the PRO's sound core, kit 7 (V5: 8-bit music; source: model, RTL, mapper wrapper, Quartus project, test bench; the built file: SDCard-DeepStorage `rbf/kit7/`). Kit 6, which V4 uses on the console: this branch's history. The built `mega-pro.rbf` is in [SDCard-DeepStorage](https://github.com/MicroNut99/SDCard-DeepStorage), `rbf/kit6/` |
| `OpenLaraCD32X/openlara-*.patch` | the SD part of the engine alone, and the options `build.sh` switches |
| `docs/` | v1.8's documents |

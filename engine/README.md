# Engine changes (branch `sdcard`: v1.8 + the SD card builds)

`openlara-cd32x.patch` = every change to OpenLara (XProger) in this branch, against upstream commit `3b268ca`
(https://github.com/XProger/OpenLara): OpenLara CD32X v1.8 (with the EverDrive save patch in, as the SD builds need
it) and the SD card changes on top. Source files only. `main` has v1.4's patch.

`build.sh` and `build_sd.sh` expect the engine inside the project folder:

```bash
cd OpenLaraCD32X
git clone https://github.com/XProger/OpenLara OpenLara-src
cd OpenLara-src
git checkout -b cd32x 3b268ca
git apply -p1 ../../engine/openlara-cd32x.patch
```

- `make CD32X=1`: the CD32X build (the disc; `OpenLaraCD32X/build.sh`).
- `make CD32X=1 SD=1` / `SD=X5` / `SD=X7`: the SD card builds (`OpenLaraCD32X/build_sd.sh`, which also installs
  `OpenLaraCD32X/sd/ol_sd.c`, `ol_x7.h` and `sdfx.h` into the engine). Everything of them is behind `CD32X_SD` /
  `CD32X_SDX`.
- `OpenLaraCD32X/openlara-sd.patch` is the SD part alone (v1.8 -> this branch), for reading; it is already in the
  patch above. The other `openlara-*.patch` files there are the options `build.sh` switches (the cart tests, the
  EverDrive save).

Files changed:
```
 src/fixed/camera.h                  |   40 +
 src/fixed/common.h                  |   60 +
 src/fixed/draw.h                    |   13 
 src/fixed/enemy.h                   | 1626 ++++++++++++++++++++++++++++++++++-
 src/fixed/fmt/pkd.h                 |   11 
 src/fixed/game.h                    |   92 ++
 src/fixed/inventory.h               |  213 ++++-
 src/fixed/item.h                    |   72 +-
 src/fixed/lang/en.h                 |   23 
 src/fixed/lara.h                    |    5 
 src/fixed/level.h                   |    4 
 src/fixed/nav.h                     |   34 +
 src/fixed/object.h                  |   17 
 src/fixed/room.h                    |   80 ++
 src/fixed/traps.h                   | 1605 ++++++++++++++++++++++++++++++++++
 src/platform/32x/32x.h              |   59 +
 src/platform/32x/Makefile           |   63 +
 src/platform/32x/asm/block_render.s |   10 
 src/platform/32x/asm/data.s         |   29 -
 src/platform/32x/asm/rasterizeFT.i  |   54 +
 src/platform/32x/asm/rasterizeGT.i  |   54 +
 src/platform/32x/bench.inc          |   41 +
 src/platform/32x/carttest.inc       |  357 ++++++++
 src/platform/32x/crt0.s             |   53 +
 src/platform/32x/fmv.inc            |  773 ++++++++++++++++
 src/platform/32x/main.cpp           | 1648 +++++++++++++++++++++++++++++++++++
 src/platform/32x/rasterizer.h       |   27 -
 src/platform/32x/render.cpp         |  626 +++++++++++++
 src/platform/32x/roq.h              |  129 +++
 src/platform/32x/roq_read.c         |  593 +++++++++++++
 src/platform/32x/sfx.inc            |  334 +++++++
 src/platform/32x/sound.cpp          |  393 ++++++++
 src/platform/32x/src-md/Makefile    |   11 
 src/platform/32x/src-md/crt0.s      |   34 +
 src/platform/32x/src-md/main.c      |    4 
 35 files changed, 9095 insertions(+), 92 deletions(-)
```

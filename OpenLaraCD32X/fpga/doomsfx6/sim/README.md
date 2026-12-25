# sim - the core against the model

    verilator --cc --exe --build -O3 -Wno-fatal -Wno-WIDTH -Wno-lint ../rtl/doomsfx_core.sv tb_doomsfx.cpp ../model/doomsfx.c -o tb_doomsfx
    ./obj_dir/tb_doomsfx SFXBANK.BIN 3 out.wav          # random commands 20 times a second
    ./obj_dir/tb_doomsfx SFXBANK.BIN 3 - burst          # also six sounds started between two samples

21 Dec 2026 (the owner's SOUNDS.WAD, CARTSD V4's): 132,300 samples each run, **0 different** (55 commands, 6 bad bytes
counted alike; burst: 208 commands); status words equal. Six bank lookups in one sample period fit (burst).

24 Dec 2026, kit 4 and kit 5 (`tb_doomsfx <bank> <seconds> <wav|-> <burst|x> <MUSnn.BIN> [low|stream]`; `MUSMORE=1`: a music
command at a third of the events; `STARVE=1`: the stream's feeder late for a second): **0 samples different** in each -
a stereo file beside the bank (18 music starts in 5 s), a stereo file at the chip's start (`low`, 18 and 13 starts), a
mono kit 3 file (13 starts), the stream (`stream`: the file fed into the SRAM ring 8 KB at a time with the chip busy for
330 samples a piece - 387 pieces, 7 starts in 10 s; with `STARVE`: 195 pieces), bursts without music; status words equal,
the ring's place (word 8) too.

24 Dec 2026, kit 6 (a 44,100 Hz file: the header's word 1 bit 1; status word 9, the samples held): **0 samples
different** in each - a 44,100 Hz stereo file streamed for 8 s (269 pieces, 5 starts; the same with `STARVE`), the same
file beside the bank (4 s), kit 5's 22,050 Hz file streamed with `MUSMORE` (399 pieces, 14 starts); status words equal,
word 9 too.

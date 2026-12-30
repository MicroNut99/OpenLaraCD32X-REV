/* sdfx.h - OpenLara32X_SDFX (make CD32X=1 SD=1): the Mega EverDrive PRO's FPGA sound core (fpga/doomsfx kit 6: DOOM32X_SDFX V18's,
   the mega-pro.rbf beside the ROM) as the music player.  The SH2s cannot write the cart, so a command byte b is a READ of
   cart 0x3FFC00 + 2b, past the cache; the core's status words are at 0x3FFE00 ('SF', the kit, what plays).
   V4: a track is MUSnn.BIN (stereo, 44,100 Hz), STREAMED: the 68000 has the cart's MCU copy it piece by piece into
   the cart's SRAM chip (a ring: commands 45 and 47, src-md/ol_sd.c) and the core plays it from there (MUSIC's flags
   bit 2).  V11: while the MCU copies a piece the SH2s run on, and a level's load leaves the music playing (that chip is
   not the game's memory).  Status word 8: the ring's word the core fetches next, / 4; word 9: the samples it held for an empty queue. */
#ifndef SDFX_H
#define SDFX_H
#ifdef CD32X_SD
#define FX_CART(o)      (*(volatile uint16 *)(0x22000000 + (o)))
#define FX_MUSIC_VOL    80              /* 0-127 (V5: 100).  V6: the effects play through the core too, and the core's
                                           mix clamps (DOOM32X_SDFX V18 on the console: six voices and a track, each at
                                           full scale, crackled) - so the music a little lower, and */
#define FX_SFX_VOL      24              /* a voice at the engine's full volume, 0-127: in ares this is the level the PWM
                                           mixer's effects had beside the music (SFX_GAIN 2, right on the console) */
#define FX_PIECE_CMD    47
static inline void fxB(int32 b)         { (void)FX_CART(0x3FFC00 + 2 * b); }
/* kit 6 on: the stream, 44,100 Hz files */
static inline bool fxThere()            { return FX_CART(0x3FFE00) == 0x5346 && FX_CART(0x3FFE02) >= 7 && FX_CART(0x3FFE02) < 16; }    /* (V5: kit 7, 8-bit music files) */
static inline void fxMusicOff()         { fxB(0xE0); }
static inline void fxMusicOn(int32 vol, bool loop) { fxB(0xD0); fxB(vol & 127); fxB(loop ? 5 : 4); }
static inline uint16 fxRing()           { return FX_CART(0x3FFE10); }
static inline uint16 fxHeld()           { return FX_CART(0x3FFE12); }
static inline bool fxMusicPlaying()     { return (FX_CART(0x3FFE04) & 0x100) != 0; }
#endif
#endif

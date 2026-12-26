/* doomsfx.h - DOOM CD32X's sound-effects core for the Mega EverDrive PRO: its interface and its C model.
   This model is the definition: the RTL (fpga/doomsfx/rtl/doomsfx_core.sv) and the ares model give the same
   samples, word for word. MIT licence. */
#ifndef DOOMSFX_H
#define DOOMSFX_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* ---- the cart (EverDrive addresses; an SH2 reads cart A at 0x22000000 + A) ------------------------------------
   Commands are READS (the SH2s cannot write the cart; kit 1 on the console: every read reaches the core):
   a read at SFX_CMD + 2b sends the byte b (0-255). Status words at SFX_STATUS + 2k. The game's ROM must end below
   SFX_CMD (build.sh checks). */
#define SFX_CMD      0x3FFC00
#define SFX_STATUS   0x3FFE00
#define SFX_KIT      0x0007      /* kit 3: the music voice; kit 4: stereo files, and from the bank's place; kit 5: a
                                    track of any length, streamed through the cart's 512 KB SRAM chip; kit 6: a file
                                    at 44,100 Hz (the header's word 1 bit 1), status word 9; kit 7: 8-bit codes
                                    (word 1 bit 2), a queue of 256 words filled 4 words a sample */
/* status words */
enum { SFXS_MAGIC = 0, SFXS_KIT, SFXS_ACTIVE, SFXS_CMDS, SFXS_BAD, SFXS_TICKS, SFXS_LASTOP, SFXS_COUNT, SFXS_RING, SFXS_HELD, SFXS_N };
/* SFXS_HELD (word 9, kit 6): the samples the stream held because its queue was empty, since the track began (to 65535) */
/* SFXS_RING (word 8, kit 5): the stream's place - the ring's word the core fetches next, / 4 (0-65535) */
#define SFX_MAGIC    0x5346      /* 'SF' */

/* ---- the command bytes: a byte with bit 7 set starts a command, its data bytes are 0-127 -----------------------
   A data byte with no command open, or a command byte before the last one had all its data, is counted as bad
   (SFXS_BAD) and the open command dropped. */
#define SFX_OP_PLAY   0x80  /* | voice (0-5): id, vol_l, vol_r, pitch_hi, pitch_lo, muffle, reverb (7 bytes) */
#define SFX_OP_UPDATE 0x90  /* | voice: vol_l, vol_r, pitch_hi, pitch_lo, muffle, reverb (6 bytes) */
#define SFX_OP_STOP   0xA0  /* | voice */
#define SFX_OP_ROOM   0xB0  /* size, mix (2 bytes): the reverb's delay and how much of it is heard */
#define SFX_OP_ALLOFF 0xC0  /* every voice stopped (the reverb's tail dies away by itself) */
#define SFX_OP_MUSIC  0xD0  /* vol, flags (2 bytes): the music from its start (kit 3).  Flags bit 0: loop; bit 1 (kit 4):
                               the file is at the chip's start (cart 0x800000, 6 MB at most) - for a game with no bank */
#define SFX_OP_MUSOFF 0xE0  /* the music stopped */
#define SFX_OP_MUSVOL 0xF0  /* vol (1 byte): the music's volume, playing on */
#define SFX_VOICES    6
/* pitch: 14 bits, source samples per output sample in 1/4096 (the sounds are at 11,025 Hz, the output at 44,100 Hz:
   1024 is the sound's own pitch). vol: 0-127 (127 = x 127/128). muffle: 0-127 (a one-pole low-pass, 0 = none).
   reverb: 0-127, the voice's send. room size 0-127: delay 2048 + 56 x size samples (46-254 ms); mix 0-127. */
#define SFX_PITCH_1   1024

/* ---- the bank (SFXBANK.BIN, tools/make_sfxbank.py), copied to the second PSRAM (cart 0x800000) ----------------
   16-bit words, big-endian: word 0 'SB' (0x5342), word 1 the sounds' count n; then n entries of 4 words: the first
   sample's word (32 bits, from the bank's start), the length in samples (32 bits); then the samples: signed 16-bit,
   mono, 11,025 Hz. */
#define SFX_BANK_CART 0x800000
#define SFX_BANK_MAGIC 0x5342
#define SFX_LINE      16384      /* the reverb's line, 16-bit samples */
/* ---- the music (kit 3): MUSxx.BIN (tools/make_music.py), copied to the second PSRAM at cart 0xA00000 (word 0x100000
   of the chip; at most 4 MB: banks 28-31 are never used). Words, big-endian: 'MU' (0x4D55), 0, the samples' count
   (32 bits); then IMA ADPCM, mono, 22,050 Hz: byte b holds sample 2b in its high nibble, 2b + 1 in its low one; the
   decoder starts at predictor 0, index 0 (and again at each loop). A sample every other output sample, the one between
   the mean of its two neighbours; out = sample x vol >> 7 into both sides (not the reverb).
   Kit 4 - stereo: word 1 bit 0 set.  The count is then in frames (a left and a right sample); byte b holds frame b: the
   left sample in its high nibble, the right one in its low nibble; each side its own decoder, both from predictor 0,
   index 0; the left one into the left output, the right one into the right.  A mono file (word 1 = 0) plays as in
   kit 3, sample for sample. */
#define SFX_MUSIC_WORD 0x100000
#define SFX_MUSIC_MAGIC 0x4D55
#define SFX_MUSIC_STEREO 0x0001   /* word 1 */
#define SFX_MUSIC_44K    0x0002   /* word 1 (kit 6): 44,100 Hz - a sample (frame) every output sample, none made between */
#define SFX_MUSIC_8BIT   0x0004   /* word 1 (kit 7): 8 bits a sample in place of IMA's 4 (the owner, 26 Dec 2026: "8-bit Go").
   A stereo frame is a word: the left sample's byte high, the right one's low; a mono file has two samples a word, the
   first high.  A byte c: bit 7 the sign, m = c & 127 the size -
       val  = m < 64 ? m : (8 + (m & 7)) << (((m - 64) >> 3) + 3)        (0-63, then 64 ... 15360, 8 steps an octave)
       q    = ((2 val + 1) x step[index]) >> 4, 65535 at most             (step: IMA's table)
       pred = pred -/+ q, held in 16 bits;  index += {-1, 0, 1, 3, 6, 9, 11, 12}[m >> 4], held in 0-88
   each side its own decoder from predictor 0, index 0 (and again at a loop).  On four music tracks the error is 19-22 dB
   under IMA's (46-48 dB under the music where IMA has 28, 55-57 where IMA has 34). */
#define SFX_MUSF_LOOP   0x01     /* MUSIC's flags */
#define SFX_MUSF_LOW    0x02
#define SFX_MUSF_STREAM 0x04
/* ---- the stream (kit 5): MUSIC with flags bit 2.  The file is not in the PSRAM: the game feeds it, in order, into
   the cart's SRAM chip (512 KB: the MCU's address 0x1000000, a chip krikzz's SSF mapper does not use) as a ring -
   the file's first bytes at the ring's start, on and round.  The core reads the ring a word at a time into a queue of
   SFX_MFIFO words, a word a sample at most and none while the MCU has the chip (its copy of the next piece: the queue
   plays on meanwhile: 128 words are 11 ms of a stereo track, so a piece is 16 KB - about 4 ms of the MCU's copy), takes the header's four words from the queue, then the samples.  Empty queue: the last sample
   held.  At the file's end with loop: the decoders start again and the samples go on with the ring's next word - the
   game feeds the file's samples (from byte 8, the words they fill) again.  SFXS_RING tells the game where the core
   is: it may write up to just behind that. */
#define SFX_RING_WORDS 0x40000
#define SFX_PF_MAX     4        /* kit 7: the ring's words into the queue, a sample at most (kit 5, 6: 1) - an 8-bit stereo
                                   44,100 Hz track takes a word a sample */
#define SFX_MFIFO      256      /* (in logic: the first build, with 512 words meant for block RAM, did not fit - the
                                   owner's Quartus, 24 Dec 2026: 15,474 of 15,408 LEs, the memory bits unchanged.
                                   Kit 5, 6: 128 words; kit 7: 256 - 5.8 ms of an 8-bit stereo 44,100 Hz track, as 128
                                   were of a 4-bit one) */

typedef struct {
    uint8_t  on, look;           /* look: the bank entry still to read (PLAY) */
    uint8_t  id, vl, vr, muffle, send;
    uint16_t pitch;
    uint32_t start, len, pos;    /* pos: 16.16, in source samples */
    int32_t  y;                  /* the low-pass's state */
} sfx_voice_t;

typedef struct {
    sfx_voice_t v[SFX_VOICES];
    uint8_t  op, need, got, args[7];
    uint8_t  room, mix;
    int16_t  line[SFX_LINE];
    uint16_t w;
    uint16_t st[SFXS_N];
    uint16_t count;              /* the bank's sound count, read with every lookup */
    uint8_t  m_on, m_loop, m_vol, m_phase, m_start;
    int16_t  m_idx;
    int32_t  m_pred, m_prev;
    uint8_t  m_st, m_low;        /* kit 4: a stereo file; at the chip's start */
    uint8_t  m_hi;               /* kit 6: the file is 44,100 Hz */
    uint8_t  m_w8;               /* kit 7: 8-bit codes */
    uint16_t m_held;             /* kit 6: SFXS_HELD */
    uint8_t  m_stream, m_sact, m_hc;     /* kit 5: a stream; it runs (header or samples); header words taken */
    uint16_t m_magic, m_lenhi, m_cw;
    uint16_t mf[SFX_MFIFO], mf_r, mf_w, mf_n;
    uint32_t m_rp;               /* the ring's next word */
    const uint16_t *ring;        /* the host's: the SRAM chip's words (SFX_RING_WORDS), 0 = none */
    uint8_t  ring_busy;          /* the host's: the MCU has the chip during this sample */
    int16_t  m_idxr;
    int32_t  m_predr;
    uint32_t m_pos, m_len;
} sfx_t;

void    sfx_reset(sfx_t *s);
void    sfx_byte(sfx_t *s, uint8_t b);                       /* a command read */
uint16_t sfx_status(const sfx_t *s, int k);
/* one output sample (44,100 Hz); bank: the bank's words as the PSRAM holds them (host order), nwords long */
void    sfx_tick(sfx_t *s, const uint16_t *bank, uint32_t nwords, int16_t *l, int16_t *r);

#ifdef __cplusplus
}
#endif
#endif

/*
 * OpenLara32X_SDFX: the 68000's side of the game with no Sega CD.  The master SH2 asks in COMM0 exactly as it asks
 * the CD32X stack's Sub-CPU (the same command numbers, the same registers); here the Genesis answers them itself from
 * the Mega EverDrive PRO's SD card, through the cart's MCU (krikzz's edio protocol, MIT - SDCard-DeepStorage, medpro/).
 *
 *   38  COMM2 = file -> its length in COMM8 (0: not on the card); the file is the one 46 reads
 *   46  COMM2 = 32 KB chunk (bit 14: ring mode, bit 13: the ring's guard slot) -> the cart, copied by the MCU itself
 *   45  COMM2 = game track -> MUSnn.BIN into the sound core's music memory (bit 14: all of it now; else 32 KB with
 *       every command 48, so the game never stops for it); COMM12 = 0 found
 *   48  the pad in COMM8          52  the Genesis display on / off          53  nothing to do here
 *   49 / 54  the Sega CD's drive and disc / its music stopped (V12)
 *   57 / 58  a word of the 4 KB save buffer out / in (COMM2 = word, COMM8 = value)
 *   61 / 62  the buffer to / from a save piece: OPENLARA.SAV on the card (below: "the saves")
 *
 * The rules (console, SDCard-DeepStorage): the MCU's registers answer only with RV = 1, and with RV = 1 nothing may
 * read the cart.  So everything here is in work RAM (.data), uses no table or string from the cart, runs the MCU with
 * the 68000's interrupts off, and both SH2s wait in SDRAM meanwhile (ol_park: the command interrupt, crt0.s of the
 * 32X side).  tools/rvlint.py checks the linked program.
 */
#include <stdint.h>

typedef volatile uint8_t  vu8;
typedef volatile uint16_t vu16;
typedef volatile uint32_t vu32;

#define SD_ATTR __attribute__((section(".data"), aligned(2), noinline))

#define COMM0    (*(vu16 *)0xA15120)
#define COMM2    (*(vu16 *)0xA15122)
#define COMM8    (*(vu16 *)0xA15128)
#define COMM8L   (*(vu32 *)0xA15128)
#define COMM10   (*(vu16 *)0xA1512A)
#define COMM12   (*(vu16 *)0xA1512C)
#define COMM14   (*(vu16 *)0xA1512E)
#define MARS_INT (*(vu16 *)0xA15102)

#define ED_DATA   (*(vu8  *)0xA130D1)
#define ED_FSTAT  (*(vu16 *)0xA130D2)
#define ED_SYS    (*(vu16 *)0xA130D4)
#define ED_TIMER  (*(vu16 *)0xA130D6)
#define CTRL0     (*(vu16 *)0xA130F0)
#define CTRL1     (*(vu16 *)0xA130F2)

#define RV_ON(sr)  __asm__ volatile("move.w %%sr,%0\n\tmove.w #0x2700,%%sr\n\tmove.b #1,0xA15107" : "=d"(sr) : : "memory", "cc")
#define RV_OFF(sr) __asm__ volatile("move.b #0,0xA15107\n\tmove.w %0,%%sr" : : "d"(sr) : "memory", "cc")

#define WAIT_LIMIT  600000UL

#define SFX_SLOT    64                  /* V6: 0x800000, the cart's second memory chip - the sound core's bank */
#define SLOT_SHIFT  17                  /* a file's place in the cart: slot x 128 KB, as on the disc */
#define LEVEL_SLOT  16                  /* 0x200000 */
#define CAVES_SLOT  4                   /* 0x080000 */
#define MUSIC_FCI   0x800000UL          /* the sound core's memory: the game has no effects bank, so a track has the
                                           bank's place too (kit 4, MUSIC's flags bit 1): 6 MB, up to bank 27 */
#define MUSIC_MAX   0x600000UL

extern vu16 ol_pad;                     /* crt0.s: the vblank's pad 1 */

/* ---- data (all of it in work RAM: SD_DATA, or gcc puts what is never written into the cart) ---- */
#define SD_DATA __attribute__((section(".data.olsd")))
static char sd_root[] SD_DATA = "/";
static char sd_path[40] SD_DATA = "/OpenLara32X_SDFX/";
#define SD_FOLDERLEN 18
static char n_level[25][13] SD_DATA = {
    "TITLE.PKD", "GYM.PKD", "LEVEL1.PKD", "LEVEL2.PKD", "LEVEL3A.PKD", "LEVEL3B.PKD", "CUT1.PKD", "LEVEL4.PKD",
    "LEVEL5.PKD", "LEVEL6.PKD", "LEVEL7A.PKD", "LEVEL7B.PKD", "CUT2.PKD", "LEVEL8A.PKD", "LEVEL8B.PKD", "LEVEL8C.PKD",
    "LEVEL10A.PKD", "CUT3.PKD", "LEVEL10B.PKD", "CUT4.PKD", "LEVEL10C.PKD", "EGYPT.PKD", "CAT.PKD", "END.PKD", "END2.PKD" };
static char n_fmv[11][13] SD_DATA = {
    "CORE.ROQ", "MANSION.ROQ", "CAFE.ROQ", "SNOW.ROQ", "LIFT.ROQ", "VISION.ROQ", "CANYON.ROQ", "PYRAMID.ROQ",
    "PRISON.ROQ", "ESCAPE.ROQ", "END.ROQ" };
static char n_image[13] SD_DATA = "IMAGE00.RAW";
static char n_image0[13] SD_DATA = "IMAGE.RAW";
static char n_mus[13] SD_DATA = "MUS00.BIN";
static char n_sfx[13] SD_DATA = "LEVEL00X.SFX";      /* V6: a level's effects for the sound core (its name with .SFX) */
static char n_sav[13] SD_DATA = "OPENLARA.SAV";
/* V8 (the owner: "move the files using their file extensions, to thier respective three letter folder names.  Except
   music files .bin.  Move those to a folder called: mus"): PKD, SFX, ROQ, RAW and MUS (MUSnn.BIN) in the card's folder;
   the .32x, mega-pro.rbf and OPENLARA.SAV stay beside them.  The PRO only: the X series reads the one folder (OLSDX) */
static char d_pkd[8] SD_DATA = "PKD/";
static char d_sfx[8] SD_DATA = "SFX/";
static char d_movies[8] SD_DATA = "ROQ/";
static char d_pics[8] SD_DATA = "RAW/";
static char d_music[8] SD_DATA = "MUS/";       /* V9: "MUS/" high, "MUM/" medium, "MUL/" low - the letter set by c_music */
static char d_none[2] SD_DATA = { 0, 1 };
static const char *f_sub = d_none;      /* the folder of the file f_name named last */
#ifdef OLSDX
static char n_mark[16] SD_DATA = "OLSV SAVE FILE";     /* at 0xF000 of OPENLARA.SAV (the X series writes sectors) */
#endif

#ifndef OLSDX
static uint8_t  ol_ready = 0;           /* the MCU answered once */
static uint8_t  ol_dead = 0;            /* ... or never did */
static int8_t   ol_open = 0;            /* the MCU's one file: 1 the one in f_path, -1 the music's, 0 none */
static char     f_path[48];             /* the file 38 named */
#endif
static uint32_t f_len = 0;
static uint32_t f_base = 0;             /* where it goes in the cart */
uint16_t ol_diag[4] = { 0, 0, 0, 0 };   /* the last failure: command, step, the MCU's answer */
static uint8_t  sv_buf[4096] __attribute__((aligned(2))) = { 1 };   /* the save buffer (initialised: .data, not a cart address) */

static void ol_park(void) SD_ATTR;
static void ol_unpark(void) SD_ATTR;
#ifndef OLSDX
static void put16(uint16_t v) SD_ATTR;
static void put32(uint32_t v) SD_ATTR;
static void ed_str(const char *s) SD_ATTR;
static int ed_rd(void *p, uint16_t n) SD_ATTR;
static void ed_cmd(uint8_t c) SD_ATTR;
static void ed_flush(void) SD_ATTR;
static int ed_status(void) SD_ATTR;
static int ed_finfo(const char *p, uint32_t *size) SD_ATTR;
static int ed_go(uint32_t dest, uint32_t size) SD_ATTR;
static int ed_init(void) SD_ATTR;
static int m_piece(uint32_t fpos, uint32_t n, uint8_t *hdr) SD_ATTR;
static uint32_t m_next(void) SD_ATTR;
static uint16_t m_line(void) SD_ATTR;
static void c_next(void) SD_ATTR;
static void m_drop(void) SD_ATTR;
static void sv_load(void) SD_ATTR;
static int sv_store(uint32_t off) SD_ATTR;
#endif
static void name_to(char *dst, const char *sub, const char *name) SD_ATTR;
static uint16_t tens(uint16_t v) SD_ATTR;
static uint16_t mod60(uint16_t v) SD_ATTR;
static void fail(uint16_t cmd, uint16_t step, int r) SD_ATTR;
static const char *f_name(uint16_t f, uint16_t *pslot) SD_ATTR;
static void c_open(void) SD_ATTR;
static void c_chunk(void) SD_ATTR;
static void c_music(void) SD_ATTR;
static void c_sets(void) SD_ATTR;
static void c_piece(uint16_t write) SD_ATTR;
void ol_cmd(uint16_t c) SD_ATTR;

/* both SH2s into their SDRAM loop: the command interrupt, each answers with its byte of COMM14 (A5 master, 5A slave) */
static void ol_park(void)
{
    uint32_t n;
    MARS_INT = 3;
    for (n = 0; n < 2000000UL; n++)
        if (COMM14 == 0xA55A && COMM14 == 0xA55A)
            return;
    ol_diag[3]++;                       /* an SH2 never came (its interrupts masked?) */
}
static void ol_unpark(void) { COMM14 = 0; }

#ifndef OLSDX
static void put16(uint16_t v) { ED_DATA = (uint8_t)(v >> 8); ED_DATA = (uint8_t)v; }
static void put32(uint32_t v) { put16((uint16_t)(v >> 16)); put16((uint16_t)v); }
static void ed_str(const char *s) { uint16_t n = 0; while (s[n]) n++; put16(n); while (*s) ED_DATA = (uint8_t)*s++; }
static uint8_t ms_busy = 0;             /* V11: the MCU was given a copy that nobody waited for (m_piece) */
static void ed_done(void) SD_ATTR;
static void ed_cmd(uint8_t c) { if (ms_busy) ed_done(); ED_DATA = '+'; ED_DATA = (uint8_t)('+' ^ 0xFF); ED_DATA = c; ED_DATA = (uint8_t)(c ^ 0xFF); }

static int ed_rd(void *p, uint16_t n)
{
    uint8_t *d = p;
    while (n) {
        uint32_t w = 0;
        uint16_t k;
        while (((k = ED_FSTAT) & 0x8000) || (k & 0x7FF) == 0)
            if (++w > WAIT_LIMIT)
                return -1;
        k &= 0x7FF;
        if (k > n)
            k = n;
        n -= k;
        while (k--)
            *d++ = ED_DATA;
    }
    return 0;
}

static void ed_flush(void)
{
    uint32_t i;
    uint16_t t0;
    if (ms_busy) ed_done();
    ED_DATA = 0;
    ED_DATA = 0;
    t0 = ED_TIMER;
    for (i = 0; i < 400000 && (uint16_t)(ED_TIMER - t0) < 10; i++) { }
    for (i = 0; i < 8192 && !(ED_FSTAT & 0x8000); i++)
        (void)ED_DATA;
}

static int ed_status(void)
{
    uint8_t s[2];
    ed_cmd(0x10);
    if (ed_rd(s, 2))
        return -1;
    if (s[0] != 0xA5 && s[0] != 0x5A)
        return -1;
    return s[1];
}

static int ed_finfo(const char *p, uint32_t *size)
{
    uint8_t r, inf[9];
    uint16_t n;
    ed_cmd(0xD0);
    ed_str(p);
    if (ed_rd(&r, 1))
        return -1;
    if (r)
        return r;
    if (ed_rd(inf, 9) || ed_rd(&n, 2))
        return -1;
    while (n) {
        uint8_t x;
        if (ed_rd(&x, 1))
            return -1;
        n--;
    }
    *size = (uint32_t)inf[0] << 24 | (uint32_t)inf[1] << 16 | (uint32_t)inf[2] << 8 | inf[3];
    return 0;
}

/* FRD_MEM: size bytes of the open file, from its place, straight into the cart's memory at dest (the MCU's copy,
   about 5 MB/s): krikzz's ed_halt_app - SYSSTAT 2, the go byte, then SYSSTAT's strobe with busy clear */
static int ed_go(uint32_t dest, uint32_t size)
{
    uint16_t s;
    uint32_t n;
    ed_cmd(0xCB); put32(dest); put32(size);
    ED_SYS = 0x02;
    ED_DATA = 0;
    for (n = 0; n < 9000000UL; n++) {
        s = ED_SYS; if ((s & 0xFFF8) != 0x55A8) continue;
        s = ED_SYS; if ((s & 0xFFF8) != 0x55A0) continue;
        if (!(s & 0x02))
            return 0;
    }
    return 0x300;
}

/* V11: the music's piece the MCU copies while the game runs on: over?  (RV = 1; every command asks this first) */
static void ed_done(void)
{
    uint16_t s;
    uint32_t n;
    ms_busy = 0;
    for (n = 0; n < 9000000UL; n++) {
        s = ED_SYS; if ((s & 0xFFF8) != 0x55A8) continue;
        s = ED_SYS; if ((s & 0xFFF8) != 0x55A0) continue;
        if (!(s & 0x02))
            return;
    }
}

/* once (RV = 1): the MCU's status - its first one after a game starts may not answer (the probe on the console),
   so up to four tries - then the card mounted */
static int ed_init(void)
{
    int k, ok = 0;
    uint8_t args = 0;
    if (ol_ready)
        return 0;
    if (ol_dead)
        return -1;                      /* it did not answer before: not asked again (each try is seconds) */
    if ((ED_SYS & 0xFFF0) != 0x55A0) {  /* the MCU's registers are not there at all (open bus): no tries */
        ol_dead = 1;
        return -1;
    }
    {                                   /* ... or its millisecond timer stands still */
        uint32_t i;
        uint16_t t0 = ED_TIMER;
        for (i = 0; i < 200000UL && ED_TIMER == t0; i++) { }
        if (i == 200000UL) {
            ol_dead = 1;
            return -1;
        }
    }
    for (k = 0; k < 4 && !ok; k++) {
        uint8_t s2[2];
        ed_flush();
        ed_cmd(0x10);
        if (ed_rd(s2, 2) == 0)
            ok = s2[0] == 0xA5 || s2[0] == 0x5A;
    }
    if (!ok) {
        ol_dead = 1;
        return -1;
    }
    ed_flush();
    ed_cmd(0xC5);                       /* DIR_LD "/": is the card mounted? */
    ED_DATA = args;
    ed_str(sd_root);
    if (ed_status() != 0) {
        ed_cmd(0xC0);                   /* DISK_INIT if not */
        (void)ed_status();
    }
    ol_ready = 1;
    return 0;
}

#endif /* !OLSDX */

static void name_to(char *dst, const char *sub, const char *name)
{
    uint16_t i;
    for (i = 0; i < SD_FOLDERLEN; i++)
        dst[i] = sd_path[i];
    while (*sub)
        dst[i++] = *sub++;
    while (*name)
        dst[i++] = *name++;
    dst[i] = 0;
}

/* (no / or % here: on a 68000 they are library calls, and the library is in the cart) */
static uint16_t tens(uint16_t v) { uint16_t t = 0; while (v >= 10) { v -= 10; t++; } return t; }
static uint16_t mod60(uint16_t v) { while (v >= 60) v -= 60; return v; }

static void fail(uint16_t cmd, uint16_t step, int r)
{
    ol_diag[0] = cmd; ol_diag[1] = step; ol_diag[2] = (uint16_t)r;
}

/* a file's name and its place in the cart (slot x 128 KB) by its number, as the Sub-CPU's table (subcpu/main.c) */
static const char *f_name(uint16_t f, uint16_t *pslot)
{
    const char *name;
    uint16_t slot = LEVEL_SLOT;
    if (f >= 100 && f < 125)        name = n_level[f - 100];
    else if (f >= 200 && f < 225) { name = n_level[f - 200]; slot = CAVES_SLOT; }
    else if (f >= 300 && f < 311)   name = n_fmv[f - 300];
    else if (f >= 400 && f < 425) {     /* (the X series: <LEVEL>.PCM, for the Sega CD's PCM chip: c_scd)  V6: <LEVEL>.SFX, the level's sound effects as the sound core's bank
                                           (fpga/doomsfx 'SB': tools/ol_sfx_fx.py) - to the cart's second chip, 0x800000 */
        const char *s = n_level[f - 400];
        uint16_t i = 0;
        while (s[i] && s[i] != '.' && i < 8) { n_sfx[i] = s[i]; i++; }
#ifdef OLSDX
        n_sfx[i++] = '.'; n_sfx[i++] = 'P'; n_sfx[i++] = 'C'; n_sfx[i++] = 'M'; n_sfx[i] = 0;
#else
        n_sfx[i++] = '.'; n_sfx[i++] = 'S'; n_sfx[i++] = 'F'; n_sfx[i++] = 'X'; n_sfx[i] = 0;
#endif
        name = n_sfx; slot = SFX_SLOT;
    }
    else if (f >= 1 && f < 32) {
        uint16_t t10 = tens(f);
        n_image[5] = (char)('0' + t10);
        n_image[6] = (char)('0' + (f - (t10 << 3) - (t10 << 1)));
        name = n_image; slot = f;
        if (f < 10) {                   /* IMAGE7.RAW: no leading 0 on the disc either */
            n_image[5] = (char)('0' + f);
            n_image[6] = '.'; n_image[7] = 'R'; n_image[8] = 'A'; n_image[9] = 'W'; n_image[10] = 0;
        } else {
            n_image[7] = '.'; n_image[8] = 'R'; n_image[9] = 'A'; n_image[10] = 'W'; n_image[11] = 0;
        }
    }
    else { name = n_image0; slot = 0; }
    f_sub = (f >= 300 && f < 311) ? d_movies : (f >= 400 && f < 425) ? d_sfx : (f >= 100 && f < 225) ? d_pkd : d_pics;
    *pslot = slot;
    return name;
}

extern uint16_t cd_ok;                  /* main.c: the Sega CD answered */
static void cd_do(uint8_t c) SD_ATTR;
/* a command to the Sega CD's Sub-CPU program (cd.s): wait until it is ready, the command, its answer, acknowledged.
   Two commands in a row with no answer: it is gone, no more music (each wait has its limit, about two seconds) */
static uint8_t  cd_late = 0;
static void cd_do(uint8_t c)
{
    uint32_t n;
    for (n = 0; n < 400000UL && *(vu8 *)0xA1200F; n++) { }
    *(vu8 *)0xA1200E = c;
    for (n = 0; n < 400000UL && !*(vu8 *)0xA1200F; n++) { }
    *(vu8 *)0xA1200E = 0;
    if (n < 400000UL)
        cd_late = 0;
    else if (++cd_late > 1)
        cd_ok = 0;
}

#ifndef OLSDX
/* ======== the Mega EverDrive PRO: the card through the cart's MCU ======== */
/* 38: COMM2 = the file's number */
static void c_open(void)
{
    uint16_t sr, f = COMM2;
    uint32_t size = 0;
    int r;
    const char *name;
    uint16_t slot;

    name = f_name(f, &slot);
    name_to(f_path, f_sub, name);
    f_base = (uint32_t)slot << SLOT_SHIFT;
    f_len = 0;

    ol_park();
    RV_ON(sr);
    r = ed_init();
    if (!r) {
        if (ol_open) {
            ed_cmd(0xCE);               /* FCLOSE */
            (void)ed_status();
            ol_open = 0;
        }
        m_drop();
        r = ed_finfo(f_path, &size);
        if (!r) {
            ed_cmd(0xC9); ED_DATA = 0x01; ed_str(f_path);   /* FOPN, FA_READ */
            r = ed_status();
        }
        if (r)
            ed_flush();
    }
    RV_OFF(sr);
    ol_unpark();
    if (r) {
        fail(38, f, r);
        size = 0;
    } else {
        ol_open = 1;
        f_len = size;
    }
    COMM8L = size;
}

/* 46: COMM2 = the 32 KB chunk (bit 15: no read-back - there is none here; bit 14: ring mode, the chunk goes to ring
   slot chunk % 60 of the level slot, or with bit 13 to slot 60).  COMM12 = 0 done, 1 failed (+ 0x100: ring mode) */
static void c_chunk(void)
{
    uint16_t sr, c = COMM2, bad = 0;
    uint16_t ring = c & 0x4000, guard = c & 0x2000;
    uint32_t off, n = 0, dest;
    int r = 0;

    c &= ring ? 0x1FFF : 0x7FFF;
    off = (uint32_t)c << 15;
    if (off < f_len) {
        n = f_len - off;
        if (n > 32768)
            n = 32768;
    }
    dest = f_base + (ring ? (uint32_t)(guard ? 60 : mod60(c)) << 15 : off);
    if (n && !ring && (f_base < 0x400000UL ? f_base + off + n > 0x3FFC00UL       /* never over the sound core's window */
                                           : f_base + off + n > 0xE00000UL))     /* (V6: the second chip - never banks 28-31) */
        n = 0, bad = 1;
    if (n) {
        ol_park();
        RV_ON(sr);
        if (ol_open < 0) {              /* the music's file is open: this one takes the handle */
            ed_cmd(0xCE);
            (void)ed_status();
            ol_open = 0;
            m_drop();
        }
        if (!ol_open) {                 /* (the music's file was opened since) */
            ed_cmd(0xC9); ED_DATA = 0x01; ed_str(f_path);
            r = ed_status();
            if (!r)
                ol_open = 1;
        }
        if (!r) {
            ed_cmd(0xCF);               /* FPTR */
            put32(off);
            r = ed_status();
        }
        if (!r)
            r = ed_go(dest, n);
        if (r)
            ed_flush();
        RV_OFF(sr);
        ol_unpark();
        if (r) {
            fail(46, c, r);
            bad = 1;
        }
    }
    COMM12 = bad | (ring ? 0x100 : 0);
}

/* 45 (V4: fpga/doomsfx kit 6, the track STREAMED - as DOOM32X_SDFX V18): COMM2 = the game's track (bit 15: it plays
   once) -> MUSnn.BIN opened, its header read, and its first pieces put at the start of the cart's 512 KB SRAM chip (the
   MCU's 0x1000000: a ring the core plays from through a queue of its own; krikzz's mapper does not use that chip).
   Bit 14: 384 KB before it plays (the title, a level's start: a load may follow), else 64 KB (a track started in
   play: 1.5 s of it, about 25 ms - the SH2 asks for the rest a piece a frame).  COMM12 = 0: the file is there, and
   COMM8 (32 bits) = the bytes in the ring.
   47: the next piece (16 KB, or what is left before the ring's or the file's end) after the last, round the ring; at
   the file's end a looping track goes on with its samples from byte 8.  V11: the MCU is only given the copy (m_piece): the
   SRAM chip is not the game's memory, so both SH2s run on while it works - console, 29 Dec 2026 (SDCard-DeepStorage
   writeprobe, TRMUSIC1, run 5E40: 0 of 12.5 million words wrong, the ring right, 1 ms a second in place of 33).  Whatever
   is asked of the MCU next waits for that copy first (ed_cmd).  COMM8 (32 bits) = the Genesis' lines the SH2s
   stood still for it << 16 | its size (0: the track is over, or the card failed).
   The MCU has one file open: the track's stays open from piece to piece (ol_open -1) until a level's or a save's file
   takes the handle; the next piece then opens it again and sets its place. */
#define MS_RING   0x80000UL
#define MS_PIECE  0x4000UL              /* V11: 16 KB (V4-V10: 8) - the core's queue lasts 5.8 ms, this copy about 3.5 */
#define MS_FCI    0x1000000UL
static uint8_t  ms_on = 0, ms_loop = 0;
static uint32_t ms_pos = 0, ms_w = 0, ms_end = 0;      /* the file's place, the ring's, the end of the file's samples */
static uint32_t ms_fp = 0;                              /* where the MCU's file pointer is (with ol_open -1) */
static char     m_path[48] SD_DATA = { 1 };

static void m_drop(void) { }            /* (V3: a load in the background was dropped here; a stream opens its file again) */

/* (both SH2s parked, RV = 1) n bytes of the track from fpos into the ring at ms_w; hdr: the file opened and its 8
   header bytes read first */
static int m_piece(uint32_t fpos, uint32_t n, uint8_t *hdr)
{
    int r = 0;
    uint8_t r1 = 0;
    if (ol_open != -1 || hdr) {
        if (ol_open) {
            ed_cmd(0xCE);
            (void)ed_status();
            ol_open = 0;
        }
        ed_cmd(0xC9); ED_DATA = 0x01; ed_str(m_path);
        r = ed_status();
        ms_fp = 0;
        if (!r)
            ol_open = -1;
    }
    if (!r && hdr) {
        ed_cmd(0xCA); put32(8);         /* FRD: the header */
        if (ed_rd(&r1, 1) || r1 || ed_rd(hdr, 8))
            r = 0x500;
        ms_fp = 8;
    }
    if (!r && n && ms_fp != fpos) {
        ed_cmd(0xCF); put32(fpos);      /* FPTR */
        r = ed_status();
    }
    if (!r && n) {                      /* V11: begun, not waited for */
        ed_cmd(0xCB); put32(MS_FCI + ms_w); put32(n);
        ED_SYS = 0x02;
        ED_DATA = 0;
        ms_busy = 1;
        ms_fp = fpos + n;
    }
    if (r) {
        ed_cmd(0xCE);
        (void)ed_status();
        ed_flush();
        ol_open = 0;
    }
    return r;
}

/* the next piece; its size (0: none) */
static uint32_t m_next(void)
{
    uint16_t sr;
    uint32_t n;
    int r;
    if (!ms_on)
        return 0;
    n = ms_end - ms_pos;
    if (n > MS_PIECE) n = MS_PIECE;
    if (n > MS_RING - ms_w) n = MS_RING - ms_w;
    ol_park();
    RV_ON(sr);
    r = m_piece(ms_pos, n, 0);
    RV_OFF(sr);
    ol_unpark();
    if (r) {
        fail(47, 0, r);
        ms_on = 0;
        return 0;
    }
    ms_pos += n;
    ms_w = (ms_w + n) & (MS_RING - 1);
    if (ms_pos >= ms_end) {
        if (ms_loop) ms_pos = 8;        /* the samples again (the core's decoders start again there) */
        else ms_on = 0;
    }
    return n;
}

/* the line the Genesis' VDP draws, from its V counter (NTSC: 0x00-0xEA then 0xE5-0xFF; a value that comes twice is
   taken as its first time) */
static uint16_t m_line(void)
{
    uint16_t v = *(volatile uint8_t *)0xC00008;
    if (*(volatile uint8_t *)0xA10001 & 0x40)       /* PAL */
        return v;
    return v > 0xEA ? v + 6 : v;
}

static void c_next(void)
{
    uint16_t pal = *(volatile uint8_t *)0xA10001 & 0x40, a = m_line(), b, d;
    uint32_t n = m_next();
    b = m_line();
    if (b >= a) d = b - a;
    else d = b + (pal ? 313 : 262) - a;
    COMM8L = ((uint32_t)d << 16) | n;
}

/* V9 (27 Dec 2026, the owner: the music at three qualities, as DOOM32X_SDFX V22): the same tracks in MUS/ (as made),
   MUM/ (8-bit, 22,050 Hz) and MUL/ (4-bit, 22,050 Hz).  COMM2 = 0x3FFE asks which are on the card: COMM12 = 0x4D00 +
   bit 0 MUS/, bit 1 MUM/, bit 2 MUL/ - a set is there when one of its MUS02-09.BIN is */
static char q_path[48] SD_DATA = { 1 };     /* (not m_path: that is the playing track's, opened again for its pieces) */
static void c_sets(void)
{
    uint16_t sr, q, t, mask = 0;
    uint32_t size;
    ol_park();
    RV_ON(sr);
    if (!ed_init()) {
        if (ol_open) {
            ed_cmd(0xCE);
            (void)ed_status();
            ol_open = 0;
        }
        for (q = 0; q < 3; q++) {
            d_music[2] = q == 0 ? 'S' : q == 1 ? 'M' : 'L';
            n_mus[3] = '0';
            for (t = 2; t < 10; t++) {
                n_mus[4] = (char)('0' + t);
                name_to(q_path, d_music, n_mus);
                size = 0;
                if (!ed_finfo(q_path, &size) && size) { mask |= (uint16_t)(1 << q); break; }
            }
        }
    }
    RV_OFF(sr);
    ol_unpark();
    COMM12 = 0x4D00 | mask;
}

/* V12 (the owner, 29 Dec 2026: the PRO's first version loaded everything from the disc and then played its music; the game
   is to use both): the music from a disc in the Sega CD, started in Mode 1 at the power-on (main.c InitCD, cd.s - as on the X
   series).  The SH2 asks for the drive's state (49) before it asks for a track (45 with bit 10), so nothing waits here:
     49  COMM12 = the BIOS status word's high byte (80 not ready yet, 40 open, 10 no disc, 01 playing, FF no Sega CD),
         COMM8 = the disc's first and last track
     54  the disc stopped, if it was started */
static uint8_t cd_on = 0;
static void c_disc(void) SD_ATTR;
static void c_stop(void) SD_ATTR;
static void c_status(void) SD_ATTR;
static void c_disc(void)
{
    if (!cd_ok) { COMM12 = 0x8000; return; }
    *(vu16 *)0xA12010 = COMM2 & 0xFF;
    *(vu8 *)0xA12012 = (COMM2 & 0x8000) ? 0 : 1;            /* once / repeat */
    cd_do('P');
    cd_on = 1;
    COMM12 = 0;
}
static void c_stop(void)
{
    if (cd_ok && cd_on)
        cd_do('S');
    cd_on = 0;
}
static void c_status(void)
{
    if (cd_ok) cd_do('D');
    COMM8 = cd_ok ? *(vu16 *)0xA12022 : 0;
    COMM12 = cd_ok ? *(vu8 *)0xA12020 : 0xFF;
}

static void c_music(void)
{
    uint16_t sr, t = COMM2 & 0xFF, q = (COMM2 >> 8) & 3, now = COMM2 & 0x4000, once = COMM2 & 0x8000;
    uint32_t got = 0, n, want = now ? 0x60000UL : 0x10000UL;
    uint8_t h[8];
    int r;

    ms_on = 0;
    COMM8L = 0;
    if ((COMM2 & 0x3FFF) == 0x3FFE) { c_sets(); return; }
    if (COMM2 & 0x0400) { c_disc(); return; }               /* V12: from the disc in the Sega CD */
    if (t > 99) { COMM12 = 0x400; return; }
    d_music[2] = q == 1 ? 'M' : q == 2 ? 'L' : 'S';         /* the set: bits 9-8 of the track */
    {
        uint16_t t10 = tens(t);
        n_mus[3] = (char)('0' + t10);
        n_mus[4] = (char)('0' + (t - (t10 << 3) - (t10 << 1)));
    }
    name_to(m_path, d_music, n_mus);

    ol_park();
    RV_ON(sr);
    r = ed_init();
    if (!r)
        r = m_piece(0, 0, h);
    RV_OFF(sr);
    ol_unpark();
    if (!r && (h[0] != 'M' || h[1] != 'U'))
        r = 0x600;
    if (r) {
        fail(45, t, r);
        COMM12 = (uint16_t)((r & 0xFF) | 0x8000);
        return;
    }
    {   /* a word: two stereo frames, or four mono samples */
        uint32_t len = (uint32_t)h[4] << 24 | (uint32_t)h[5] << 16 | (uint32_t)h[6] << 8 | h[7];
        /* V5, kit 7: 8-bit codes (word 1 bit 2) - a word is a stereo frame, or two mono samples */
        uint32_t words = (h[3] & 4) ? ((h[3] & 1) ? len : (len + 1) >> 1)
                                    : ((h[3] & 1) ? (len + 1) >> 1 : (len + 3) >> 2);
        if (!words) { COMM12 = 0x8600; return; }
        ms_end = 8 + (words << 1);
    }
    ms_pos = 0; ms_w = 0; ms_loop = once ? 0 : 1; ms_on = 1;    /* (the header first: the core reads it from the ring) */
    while (got < want && (n = m_next()) != 0)
        got += n;
    COMM8L = got;
    COMM12 = 0;
}

/* ---- the saves ----------------------------------------------------------------------------------------------
   The settings, the records and the 16 save slots are one file on the card, OPENLARA.SAV (192 KB: the 64 KB save area,
   then the slots - the layout of the EDCD launcher's save bank), shipped with the game so its size never changes: a
   save rewrites 4 KB of it in place, nothing is created or grown.
     - at the first save command the MCU copies the file into the cart's bank 15 (FCI 0x780000; free: the game is banks
       0-7, the sound core has the second chip), and every read comes from there, through window 1 with RV = 1;
     - a write goes into the bank (W on for the copy only), is read back, and then into the file at the same place
       (FOPN read + write, FPTR, FWR in the MCU's 1 KB blocks, FCLOSE).
   Piece 14 (the records of what is loaded in the cart) stays in the bank: it is true only while the power is on.
   No file on the card: the game still saves, into the bank - until the power goes.  The EverDrive's own save bank
   (31) is not used.  COMM12: 1 done, + 0x100 the save slots are there, + 0x200 the saves are not in the cart's game
   area (read them with 62), + 0x400 this piece did not reach the card */
#define SV_BANK     15
#define SV_FCI      0x780000UL
#define SV_SIZE     0x30000UL
static uint8_t sv_asked = 0;            /* the file was looked for */
static uint8_t sv_file = 0;             /* ... and is there, the right size */
static char    sv_path[40] SD_DATA = { 1 };

static void sv_load(void)
{
    uint16_t sr;
    uint32_t size = 0;
    int r;
    if (sv_asked)
        return;
    sv_asked = 1;
    name_to(sv_path, d_none, n_sav);
    ol_park();
    RV_ON(sr);
    r = ed_init();
    if (!r) {
        if (ol_open) {
            ed_cmd(0xCE);
            (void)ed_status();
            ol_open = 0;
        }
        m_drop();
        r = ed_finfo(sv_path, &size);
        if (!r && size != SV_SIZE)
            r = 0x400;
        if (!r) {
            ed_cmd(0xC9); ED_DATA = 0x01; ed_str(sv_path);
            r = ed_status();
            if (!r) {
                r = ed_go(SV_FCI, SV_SIZE);
                ed_cmd(0xCE);
                (void)ed_status();
            }
        }
        if (r)
            ed_flush();
    }
    RV_OFF(sr);
    ol_unpark();
    if (r)
        fail(62, 0, r);
    else
        sv_file = 1;
}

/* (RV = 1) the buffer into the file at off: 0 = on the card */
static int sv_store(uint32_t off)
{
    uint16_t b, k;
    uint8_t resp;
    int r;
    ed_cmd(0xC9); ED_DATA = 0x03; ed_str(sv_path);     /* FOPN: read + write, the file as it is */
    r = ed_status();
    if (r)
        return 0x100 | r;
    ed_cmd(0xCF); put32(off);
    r = ed_status();
    if (!r) {
        ed_cmd(0xCC); put32(4096);                      /* FWR: an answer, then 1 KB, four times */
        for (b = 0; b < 4 && !r; b++) {
            if (ed_rd(&resp, 1))
                r = 0x2FF;
            else if (resp)
                r = 0x200 | resp;
            else
                for (k = 0; k < 1024; k++)
                    ED_DATA = sv_buf[(b << 10) + k];
        }
        if (!r) {
            r = ed_status();
            if (r)
                r |= 0x300;
        }
    }
    ed_cmd(0xCE);                                       /* FCLOSE: the card has it */
    if (ed_status() && !r)
        r = 0x400;
    return r;
}

static void c_piece(uint16_t write)
{
    uint16_t sr, p = COMM2, k, ok = 1, card = 0, same = 0;
    uint32_t off;
    vu8 *m;
    int r = 0;

    sv_load();
    if (!write && p == 0x8000) { COMM12 = 0x301; return; }
    off = (p & 0x100) ? 0x10000UL + ((uint32_t)(p & 31) << 12) : (uint32_t)(p & 15) << 12;
    m = (vu8 *)(0x080000UL + off);
    ol_park();
    RV_ON(sr);
    CTRL1 = SV_BANK;
    if (write) {
        for (k = 0; k < 4096; k++)
            if (m[k] != sv_buf[k])
                break;
        if (k == 4096)
            same = 1;                   /* nothing changed: nothing is written, here or on the card */
        else {
            CTRL0 = 0xA000;             /* W on, for the copy only */
            for (k = 0; k < 4096; k++)
                m[k] = sv_buf[k];
            CTRL0 = 0x8000;
            for (k = 0; k < 4096; k++)
                if (m[k] != sv_buf[k]) { ok = 0; break; }
        }
    } else {
        for (k = 0; k < 4096; k++)
            sv_buf[k] = m[k];
    }
    CTRL1 = 1;
    if (write && ok && (p == 14 || same))
        card = 1;                       /* piece 14 is only "this level is in the cart": true until the power goes */
    else if (write && ok && sv_file) {
        if (ol_open) {
            ed_cmd(0xCE);
            (void)ed_status();
            ol_open = 0;
        }
        m_drop();
        r = sv_store(off);
        if (r)
            ed_flush();
        else
            card = 1;
    }
    RV_OFF(sr);
    ol_unpark();
    if (!write) { COMM12 = 0x301; return; }
    if (!ok)
        fail(61, p, 0);
    else if (!card)
        fail(61, p, sv_file ? r : 0x7FF);
    COMM12 = ok ? (uint16_t)(0x201 | ((p & 0x100) ? 0x100 : 0) | (card ? 0 : 0x400)) : 0;
}

#else /* OLSDX */
/* ======== the Mega EverDrive X series: the card by SPI, FAT32 by the game (ol_x7.h); the music from a Sega CD ========
   No MCU and no FPGA core for a game on these carts.  The same commands:
     38  the file found in its folder (its first cluster, its size).  X V2: PKD/, ROQ/, RAW/ as on the PRO; a file that
         is not there is looked for beside the .32x (X V1's flat folder)
     46  the chunk's 64 sectors read straight into the cart (window 1 with W on).  X V2: ring mode too, so every movie
         streams: the fast read loop does 829 KB/s on the owner's X5 (SDCard-DeepStorage xseries/x5probe, 29 Dec 2026),
         the movies need 85-122 KB/s, 165 at most over 4 s.  X V1 had only the X7 probe's 202 KB/s to go by
     45 / 54 / 49  CD audio through the Sega CD (Mode 1: src-md/main.c InitCD, cd.s - the engine's own, as XProger's
         OpenLara 32X): play track (bit 15: once), stop, the drive's status.  Disc track N = game track N: the
         OpenLara CD32X disc in the drive.  No Sega CD, or no disc: no music
     61 / 62  the saves: OPENLARA.SAV's own sectors, read and written in place - below */
/* the owner's names, 29 Dec 2026: a folder for each cart, so a card says which version is on it */
#ifdef OLSDX5
static char sd_folder[] SD_DATA = "/OpenLara32X_SDFX_X5";
#else
static char sd_folder[] SD_DATA = "/OpenLara32X_SDFX_X7";
#endif
#include "ol_x7.h"

static int8_t   x_ready = 0;            /* 1 the card and the folder are there, -1 they are not */
static uint32_t f_clu = 0;              /* the open file's first cluster */
static uint32_t x_subs[4] = { 0, 0, 0, 0 };     /* X V2: the clusters of PKD, ROQ, RAW (0: not on the card); X5/X7 V5: PCM */
static char x_n3[4][4] SD_DATA = { "PKD", "ROQ", "RAW", "PCM" };
static uint16_t x_tmp[2048] = { 1 };    /* 8 sectors: the read loop's test, a save sector's read-back */
static uint8_t  p14[4096] = { 1 };      /* save piece 14 (what is loaded in the cart): true only while the power is on */

static int x_start(void) SD_ATTR;
static void c_status(void) SD_ATTR;
static void c_stop(void) SD_ATTR;
static void sv_find(void) SD_ATTR;

static int x_start(void)                /* (both SH2s parked) */
{
    uint16_t i;
    if (x_ready)
        return x_ready > 0 ? 0 : -1;
    x_ready = -1;
    if (x_init())
        return -1;
    if (x_mount())
        return -2;
    x_calibrate(x_lba(x_dir), (uint16_t *)sv_buf, x_tmp);
    for (i = 0; i < 4; i++)
        x_subs[i] = x_find(x_dir, x_n3[i], 1) == 0 ? xn_clu : 0;
    g_close();
    for (i = 0; i < 4096; i++)
        p14[i] = 0;
    x_ready = 1;
    return 0;
}

static void c_open(void)
{
    uint16_t f = COMM2, slot;
    const char *name = f_name(f, &slot);
    uint32_t size = 0;
    int r;

    f_base = (uint32_t)slot << SLOT_SHIFT;
    f_len = 0;
    ol_park();
    r = x_start();
    if (!r) {
        uint32_t sub = x_subs[f_sub == d_pkd ? 0 : f_sub == d_movies ? 1 : f_sub == d_sfx ? 3 : 2];
        r = sub ? x_find(sub, name, 0) : 4;
        if (r)
            r = x_find(x_dir, name, 0);
        g_close();
    }
    ol_unpark();
    if (r) {
        fail(38, f, r);
        size = 0;
    } else {
        f_clu = xn_clu;
        xf_first = f_clu;
        xe_n = 0;
        size = xn_size;
        f_len = size;
    }
    COMM8L = size;
}

static void c_chunk(void)
{
    uint16_t c = COMM2, bad = 0, n = 0, k;
    uint16_t ring = c & 0x4000, guard = c & 0x2000;
    uint32_t off, dest, sec;

    c &= ring ? 0x1FFF : 0x7FFF;
    off = (uint32_t)c << 15;
    if (off < f_len) {
        uint32_t left = f_len - off;
        n = left >= 32768 ? 64 : (uint16_t)((left + 511) >> 9);
    }
    dest = f_base + (ring ? (uint32_t)(guard ? 60 : mod60(c)) << 15 : off);
    if (dest + 32768UL > 0x400000UL || !f_len)
        n = 0, bad = 1;
    if (n) {
        ol_park();
        sec = off >> 9;
        xf_first = f_clu;
        for (k = 0; k < n && !bad; k++) {
            uint32_t l = x_map(sec + k);        /* (the FAT is read only where the file's pieces change) */
            if (!l || g_cart(l, (uint16_t)(dest >> 19), (dest & 0x7FFFFUL) + ((uint32_t)k << 9), 1))
                bad = 1;
        }
        g_close();
        ol_unpark();
        if (bad)
            fail(46, c, k);
    }
    COMM12 = bad | (ring ? 0x100 : 0);
}

/* X5/X7 V5 (the owner, 31 Dec 2026: "use the SegaCD for sound effect and cdda"): the level's effects on the Sega CD's PCM chip.
   85: COMM2 = a 32 KB chunk of the open file (<LEVEL>.PCM, 22 chunks at most), in order from 0: read from the card into the
       Word RAM, given to the Sub-CPU after chunk 7 and 13 (it copies them into its program memory, 0x10000 and 0x50000) and
       after the last (from 14 on they stay in the Word RAM, its 0x80000), which starts the effects.  COMM12 0 done, 1 not
       (no Sega CD, a file too long, the card): the 32X plays the effects then
   86: one or two requests for the effects (the high byte: how many): COMM2 and COMM12 the first's two halves, COMM8L the
       second.  sd/ol_scd.s has the rest
   Local to this program: on the CD32X stack 85 and 86 are free (the ledger) */
static void c_scd(void) SD_ATTR;
static void c_fx(uint16_t n) SD_ATTR;
static void cd_do(uint8_t c);

static void c_scd(void)
{
    uint16_t c = COMM2, n = (uint16_t)((f_len + 32767) >> 15), g, k, bad = 0;
    uint32_t off = (uint32_t)c << 15, left, i;

    if (!cd_ok || !f_len || n > 22 || c >= n) { COMM12 = 1; return; }
    g = c < 8 ? 0 : c < 14 ? 8 : 14;
    if (c == g) {                       /* the Word RAM, please */
        cd_do('W');
        for (i = 0; i < 400000UL && !(*(vu8 *)0xA12003 & 1); i++) { }
        if (!(*(vu8 *)0xA12003 & 1)) { fail(85, c, 1); COMM12 = 1; return; }
    }
    left = f_len - off;
    k = left >= 32768 ? 64 : (uint16_t)((left + 511) >> 9);
    ol_park();
    xf_first = f_clu;
    for (i = 0; i < k && !bad; i++) {
        uint32_t l = x_map((off >> 9) + i);
        if (!l || g_words(l, 0, (uint16_t *)(uintptr_t)(0x600000UL + ((uint32_t)(c - g) << 15) + (i << 9)), 256))
            bad = 1;
    }
    g_close();
    ol_unpark();
    if (bad) { fail(85, c, 2); COMM12 = 1; return; }
    if (c == 7 || c == 13 || c + 1 == n) {
        *(vu8 *)0xA12003 = 2;           /* DMNA: back to the Sub-CPU */
        *(vu16 *)0xA12010 = g == 0 ? 1 : g == 8 ? 5 : 0;
        *(vu16 *)0xA12012 = (uint16_t)(c - g + 1);
        cd_do('L');
        if (c + 1 == n)
            cd_do('G');
    }
    COMM12 = cd_ok ? 0 : 1;
}

static void c_fx(uint16_t n)
{
    if (!cd_ok) return;
    *(vu16 *)0xA12010 = n;
    *(vu16 *)0xA12014 = COMM2;
    *(vu16 *)0xA12016 = COMM12;
    *(vu16 *)0xA12018 = COMM8;
    *(vu16 *)0xA1201A = COMM10;
    cd_do('X');
}

/* X V2: the drive needs some seconds after the power comes on (DRVINIT: it spins the disc up and reads its table of
   contents), and a stop or a play in that time cancels it - the logo movie at the start stops "the music" just then, and
   the title had no music at all (ares, 29 Dec 2026).  So nothing is stopped that was not started, and a track waits here
   until the drive says it is ready: asked at once, then with every 8th pad command.  No disc, or the door open: the track
   goes on waiting, and a disc put in later is read (the BIOS' DRVINIT again) and plays */
static uint16_t cd_want = 0;            /* the track that waits, as in COMM2; 0 none */
static uint8_t  cd_on = 0, cd_gone = 0, cd_ask = 0;
static uint8_t cd_state(void) SD_ATTR;
static void cd_next(void) SD_ATTR;

static uint8_t cd_state(void)           /* the BIOS status word's high byte: 80 not ready, 40 open, 10 no disc */
{
    cd_do('D');
    return cd_ok ? *(vu8 *)0xA12020 : 0xFF;
}

static void cd_next(void)
{
    uint8_t st = cd_state();
    if (st == 0xFF)
        return;
    if (st & 0x80)
        return;                         /* on its way */
    if (st == 0x40 || st == 0x10) {
        cd_gone = 1;
        return;
    }
    if (cd_gone) {                      /* there is a disc now */
        cd_gone = 0;
        cd_do('C');
        return;
    }
    *(vu16 *)0xA12010 = cd_want & 0x7FFF;
    *(vu8 *)0xA12012 = (cd_want & 0x8000) ? 0 : 1;      /* once / repeat */
    cd_do('P');
    cd_want = 0;
    cd_on = 1;
}

static void c_music(void)
{
    if (!cd_ok) { COMM12 = 0x8000; return; }
    cd_want = COMM2;
    cd_ask = 0;
    cd_next();
    COMM12 = 0;
}

static void c_stop(void)                /* 54 */
{
    cd_want = 0;
    if (cd_ok && cd_on)
        cd_do('S');
    cd_on = 0;
}

/* 49: the drive's status in COMM12 (the BIOS status word's high byte: 01 playing, 03 scanning, 08 seeking; FF none).
   A track that waits for a drive on its way counts as playing */
static void c_status(void)
{
    if (!cd_ok) { COMM12 = 0xFF; return; }
    COMM12 = cd_state();
}

/* ---- the saves ----------------------------------------------------------------------------------------------
   OPENLARA.SAV on the card (192 KB: the 64 KB save area, then the 16 slots), shipped with the game.  A piece is 8 of
   the file's own sectors: read from the card when the engine asks (62), written in place (61) - only a sector that
   changed, and read back.  Nothing is created, grown or moved: the FAT is only read.
   The file must carry its mark at 0xF000 (piece 15, which the game never uses): tools/ol_sd_rom.py's "OLSV SAVE FILE".
   Without the file, or without the mark, nothing is written to the card and a save fails.
   Piece 14 (what is loaded in the cart) is kept in work RAM. */
static uint8_t  sv_asked = 0, sv_file = 0;
static uint32_t sv_clu = 0;

static void sv_find(void)               /* (both SH2s parked) */
{
    uint16_t i;
    uint32_t l;
    if (sv_asked)
        return;
    sv_asked = 1;
    if (x_start() || x_find(x_dir, n_sav, 0) || xn_size != 0x30000UL) {
        g_close();
        fail(62, 0, 1);
        return;
    }
    sv_clu = xn_clu;
    xf_first = sv_clu; xe_n = 0;
    l = x_map(0xF000UL >> 9);
    if (l && !g_words(l, 0, x_tmp, 8)) {
        sv_file = 1;
        for (i = 0; i < 14; i++)
            if (((uint8_t *)x_tmp)[i] != (uint8_t)n_mark[i])
                sv_file = 0;
    }
    g_close();
    xf_first = f_clu; xe_n = 0;
    if (!sv_file)
        fail(62, 0, 2);
}

static void c_piece(uint16_t write)
{
    uint16_t p = COMM2, k, i, ok = 1;
    uint32_t off;

    if (!write && p == 0x8000) { COMM12 = 0x301; return; }
    off = (p & 0x100) ? 0x10000UL + ((uint32_t)(p & 31) << 12) : (uint32_t)(p & 15) << 12;
    if (p == 14) {                      /* in work RAM */
        for (i = 0; i < 4096; i++)
            if (write) p14[i] = sv_buf[i]; else sv_buf[i] = p14[i];
        COMM12 = write ? 0x201 : 0x301;
        return;
    }
    ol_park();
    sv_find();
    if (!sv_file || p == 15) {          /* no file: nothing there, nothing kept.  Piece 15 is the mark's */
        if (!write)
            for (i = 0; i < 4096; i++)
                sv_buf[i] = 0;
        ok = (write && p != 15) ? 0 : 1;
    } else {
        xf_first = sv_clu; xe_n = 0;
        for (k = 0; k < 8 && ok; k++) {
            uint32_t l = x_map((off >> 9) + k);
            uint16_t *b = (uint16_t *)(sv_buf + ((uint32_t)k << 9));
            if (!l) { ok = 0; break; }
            if (!write) {
                if (g_words(l, 0, b, 256)) ok = 0;
                continue;
            }
            if (g_words(l, 0, x_tmp, 256)) { ok = 0; break; }
            for (i = 0; i < 256 && x_tmp[i] == b[i]; i++) { }
            if (i == 256)
                continue;               /* this sector did not change */
            if (g_write(l, b) || g_words(l, 0, x_tmp, 256)) { ok = 0; break; }
            for (i = 0; i < 256; i++)
                if (x_tmp[i] != b[i]) { ok = 0; break; }
        }
        g_close();
        xf_first = f_clu; xe_n = 0;
    }
    ol_unpark();
    if (!write) { COMM12 = 0x301; return; }
    if (!ok)
        fail(61, p, sv_file);
    COMM12 = ok ? (uint16_t)(0x201 | ((p & 0x100) ? 0x100 : 0)) : 0;
}
#endif /* OLSDX */

/* crt0.s main_loop: COMM0 was not 0 */
void ol_cmd(uint16_t c)
{
    uint16_t lo = c & 0xFF;
    if (lo == 48) {
#ifndef OLSDX
        COMM10 = 0;
#endif
        COMM8 = ol_pad;
#ifdef OLSDX
        if (cd_want && !(++cd_ask & 7))
            cd_next();
#endif
    }
    else if (c == 54)
        c_stop();
    else if (c == 49)
        c_status();
    else if (c == 38)
        c_open();
    else if (c == 46)
        c_chunk();
    else if (c == 45)
        c_music();
#ifndef OLSDX
    else if (c == 47)
        c_next();
#endif
#ifdef OLSDX
    else if (lo == 86)
        c_fx(c >> 8);
    else if (c == 85)
        c_scd();
#endif
    else if (c == 57)
        COMM8 = (uint16_t)(sv_buf[(COMM2 & 0x7FF) << 1] << 8 | sv_buf[((COMM2 & 0x7FF) << 1) + 1]);
    else if (c == 58) {
        uint16_t w = (COMM2 & 0x7FF) << 1, v = COMM8;
        sv_buf[w] = (uint8_t)(v >> 8);
        sv_buf[w + 1] = (uint8_t)v;
    }
    else if (c == 61)
        c_piece(1);
    else if (c == 62)
        c_piece(0);
    else if (c == 52)
        *(vu16 *)0xC00004 = (COMM2 & 1) ? 0x8174 : 0x8134;
    else if (c == 53 || c == 68)
        COMM12 = 0;
    else if (c == 60) {                 /* (diagnostic) the last failure */
        COMM8L = (uint32_t)ol_diag[0] << 16 | ol_diag[1];
        COMM12 = ol_diag[2];
    }
    COMM0 = 0;
}

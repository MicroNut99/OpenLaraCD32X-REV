/* ol_x7.h - OpenLara32X_SDFX on the Mega EverDrive X series: the SD card read (and the save file's sectors written) by
 * the game itself.  From DOOM32X_SDFX's x7_sd.h (D32XR_FX, src-md), which ran on the owner's X7: the SPI port, the sector
 * stream, FAT32.  Without DOOM's sector cache; here EVERY function is in work RAM (SD_ATTR), so the one check of
 * tools/ol_sd_lint.py covers them all.
 *
 * The X series has no MCU for the game: the card is on an SPI port of the cart's FPGA (krikzz's extended_ssf-v2.txt;
 * measured on the owner's X7: SDCard-DeepStorage xseries/x7sd, run 5D06 - 202 KB/s, the data right):
 *   0xA130E0 data, 0xA130E6 config: bit 0 the card not selected, bits 1 + 2 the 16-bit auto-read mode.
 * On the owner's X5 the same registers, the fast loop (x_fast 3: 829 KB/s) and a sector write (CMD24) ran right (xseries/x5probe, 29 Dec 2026).
 * RULES (each one learned on the console): the port answers with RV = 1 only, the 68000's interrupts off, both SH2s
 * parked; with RV = 1 NOTHING may read the cart; every wait has a limit; W (CTRL0 0xE000) is on only inside one call.
 * One stream of sectors (CMD18) serves everything: st_seek(sector, word) goes on from where it is when it can.
 */
#define X_W(v)   (*(vu16 *)0xA130E0 = (uint16_t)(v))
#define X_R()    (*(vu16 *)0xA130E0)
#define X_CFG(v) (*(vu16 *)0xA130E6 = (uint16_t)(v))
#define X_CTRL0(v) (*(vu16 *)0xA130F0 = (uint16_t)(v))

#define X_EOC 0x0FFFFFF8UL
#define X_CTRL1(b) (*(vu16 *)0xA130F2 = (uint16_t)(b))

#define X_NEXT 12                       /* extents kept of the open file */

static uint16_t x_cfg = 1;
static uint8_t x_hc, x_fast;            /* a high-capacity card; the read loop (0 bytes .. 3 the fastest), x_calibrate */
static uint8_t x_spc;                   /* log2 of the sectors in a cluster */
static uint32_t x_fat, x_data, x_dir;   /* the FAT's and the data's first sector, the folder's first cluster */
/* the stream */
static uint8_t st_on, st_tok;           /* CMD18 running; inside a sector's data */
static uint16_t st_w;                   /* the next word of the sector (0-256) */
static uint32_t st_lba;                 /* the sector the stream is at */
static uint16_t x_held;                 /* the last word st_words1 took (x_read: a read that goes on at its second byte) */
/* the open file */
static uint32_t xf_first;               /* its first cluster */
static uint32_t xf_pos;
static uint32_t xe_base, xe_next;       /* the file's sector where xe[0] starts; the cluster after the last extent */
static uint8_t xe_n;
static struct { uint32_t lba, n; } xe[X_NEXT];
/* the last name found */
static uint32_t xn_clu, xn_size;

static void x_cs(int on) SD_ATTR;
static uint8_t x_spi(uint8_t b) SD_ATTR;
static uint8_t x_cmd(uint8_t c, uint32_t arg, uint8_t crc) SD_ATTR;
static int x_init(void) SD_ATTR;
static void st_close(void) SD_ATTR;
static int st_need(void) SD_ATTR;
static int st_words(uint16_t *d, uint16_t n) SD_ATTR;
static int st_skip(uint16_t n) SD_ATTR;
static int st_seek(uint32_t lba, uint16_t w) SD_ATTR;
static uint32_t x_lba(uint32_t c) SD_ATTR;
static uint32_t x_fatnext(uint32_t c) SD_ATTR;
static uint16_t x_le16(const uint8_t *p) SD_ATTR;
static uint32_t x_le32(const uint8_t *p) SD_ATTR;
static char x_up(char c) SD_ATTR;
static int x_find(uint32_t c, const char *name, int folder) SD_ATTR;
static int xe_fill(uint32_t clu, uint32_t base) SD_ATTR;
static uint32_t x_map(uint32_t sec) SD_ATTR;
static int x_mount(void) SD_ATTR;
static int x_wsec(uint32_t lba, const uint16_t *src) SD_ATTR;
/* RV = 1 inside these only */
static uint8_t g_cmd(uint8_t c, uint32_t arg, uint8_t crc, uint8_t *resp) SD_ATTR;
static void g_idle(void) SD_ATTR;
static void g_close(void) SD_ATTR;
static int g_words(uint32_t lba, uint16_t w, uint16_t *d, uint16_t n) SD_ATTR;
static int g_write(uint32_t lba, const uint16_t *src) SD_ATTR;

static void x_cs(int on) { x_cfg = on ? 0 : 1; X_CFG(x_cfg); }
static uint8_t x_spi(uint8_t b) { X_W(b); return (uint8_t)X_R(); }

/* a command; the card stays selected (the caller goes on, then x_cs(0)); its R1, 0xFF = no answer */
static uint8_t x_cmd(uint8_t c, uint32_t arg, uint8_t crc)
{
    uint16_t i;
    uint8_t r = 0xFF;
    x_cs(1);
    x_spi(0xFF);
    x_spi((uint8_t)(0x40 | c));
    x_spi((uint8_t)(arg >> 24)); x_spi((uint8_t)(arg >> 16)); x_spi((uint8_t)(arg >> 8)); x_spi((uint8_t)arg);
    x_spi(crc);
    if (c == 12)
        x_spi(0xFF);                    /* CMD12's stuff byte */
    for (i = 0; i < 1024 && ((r = x_spi(0xFF)) & 0x80); i++)
        ;
    return r;
}

/* the stream stopped: the auto-read mode off, CMD12, the card's busy time */
static void st_close(void)
{
    uint32_t i;
    if (!st_on)
        return;
    if (x_cfg & 6) { x_cfg &= (uint16_t)~6; X_CFG(x_cfg); }
    st_on = 0;
    st_tok = 0;
    x_cmd(12, 0, 0x61);
    for (i = 0; i < 200000 && x_spi(0xFF) != 0xFF; i++)
        ;
    x_cs(0); x_spi(0xFF);
}

/* at a word to read: past a sector's end (its CRC), the next one's token waited for.  0 = right */
static int st_need(void)
{
    uint32_t i;
    if (st_tok && st_w >= 256) {
        if (x_fast) { x_cfg &= (uint16_t)~6; X_CFG(x_cfg); }     /* (that mode has taken the CRC already) */
        else { x_spi(0xFF); x_spi(0xFF); }
        st_tok = 0; st_w = 0; st_lba++;
    }
    if (!st_tok) {
        for (i = 0; i < 60000 && x_spi(0xFF) != 0xFE; i++)
            ;
        if (i == 60000)
            return -1;
        st_tok = 1; st_w = 0;
        if (x_fast) { x_cfg |= 6; X_CFG(x_cfg); (void)X_R(); }   /* the first read starts the mode (krikzz's sample) */
    }
    return 0;
}

/* n words of the current sector into d */
static int st_words(uint16_t *d, uint16_t n)
{
    st_w += n;
    if (x_fast >= 2) {
        volatile uint16_t *port = (volatile uint16_t *)0xA130E0;
        uint16_t k = n >> 4, t;
        if (k) {
            k--;
            if (x_fast == 3)
                __asm__ volatile("1:\n\t"
                    ".rept 16\n\tmove.w (%1),(%0)+\n\t.endr\n\t"
                    "dbra %2,1b" : "+a"(d), "+a"(port), "+d"(k) : : "memory", "cc");
            else
                __asm__ volatile("1:\n\t"
                    ".rept 16\n\tmove.w (%1),%3\n\tmove.w %3,(%0)+\n\t.endr\n\t"
                    "dbra %2,1b" : "+a"(d), "+a"(port), "+d"(k), "=&d"(t) : : "memory", "cc");
        }
        n &= 15;
        while (n--) *(volatile uint16_t *)d++ = *port;
        return 0;
    }
    if (x_fast) { while (n--) *(volatile uint16_t *)d++ = X_R(); return 0; }
    while (n--) {
        uint8_t hi = x_spi(0xFF), lo = x_spi(0xFF);
        *(volatile uint16_t *)d++ = (uint16_t)(hi << 8 | lo);
    }
    return 0;
}

static int st_skip(uint16_t n)
{
    st_w += n;
    if (x_fast) while (n--) (void)X_R();
    else while (n--) { x_spi(0xFF); x_spi(0xFF); }
    return 0;
}



/* the stream at word w of sector lba: goes on when that is ahead and near, else CMD18 there */
static int st_seek(uint32_t lba, uint16_t w)
{
    if (st_on && st_tok && st_w >= 256 && lba > st_lba && st_need())
        goto fail;
    if (st_on && (lba < st_lba || lba - st_lba > 2 || (lba == st_lba && st_tok && st_w > w)))
        st_close();
    if (!st_on) {
        uint8_t r = x_cmd(18, x_hc ? lba : lba << 9, 0xFF);
        if (r) { x_cs(0); x_spi(0xFF); return -1; }
        st_on = 1; st_tok = 0; st_w = 0; st_lba = lba;
    }
    while (st_lba < lba) {
        if (st_need()) goto fail;
        if (st_lba < lba) { st_skip((uint16_t)(256 - st_w)); if (st_need()) goto fail; }
    }
    if (st_need()) goto fail;
    if (st_w < w) st_skip((uint16_t)(w - st_w));
    return 0;
fail:
    st_on = 1;
    st_close();
    return -1;
}

/* one sector written (CMD24) from src.  0 = the card took it */
static int x_wsec(uint32_t lba, const uint16_t *src)
{
    uint32_t i;
    uint8_t r;
    st_close();
    if (x_cmd(24, x_hc ? lba : lba << 9, 0xFF)) { x_cs(0); x_spi(0xFF); return -1; }
    x_spi(0xFF);
    x_spi(0xFE);
    for (i = 0; i < 256; i++) { x_spi((uint8_t)(src[i] >> 8)); x_spi((uint8_t)src[i]); }
    x_spi(0xFF); x_spi(0xFF);
    r = x_spi(0xFF);
    for (i = 0; i < 400000 && x_spi(0xFF) != 0xFF; i++)
        ;
    x_cs(0); x_spi(0xFF);
    return (r & 0x1F) == 5 && i < 400000 ? 0 : -1;
}

/* a command by itself, resp: 4 bytes after its R1 (when that is no error) */
static uint8_t g_cmd(uint8_t c, uint32_t arg, uint8_t crc, uint8_t *resp)
{
    uint16_t sr;
    uint8_t r, k;
    RV_ON(sr);
    r = x_cmd(c, arg, crc);
    if (resp && !(r & 0x84)) for (k = 0; k < 4; k++) resp[k] = x_spi(0xFF);
    x_cs(0); x_spi(0xFF);
    RV_OFF(sr);
    return r;
}

static void g_idle(void)
{
    uint16_t sr, i;
    RV_ON(sr);
    X_CTRL0(0xC000);                    /* P + X (32X mode), W off */
    x_cs(0);
    for (i = 0; i < 20; i++) x_spi(0xFF);
    RV_OFF(sr);
}

static void g_close(void)
{
    uint16_t sr;
    RV_ON(sr);
    st_close();
    RV_OFF(sr);
}

/* n words from word w of sector lba (inside that sector) */
static int g_words(uint32_t lba, uint16_t w, uint16_t *d, uint16_t n)
{
    uint16_t sr;
    int r;
    RV_ON(sr);
    r = st_seek(lba, w);
    if (!r) r = st_words(d, n);
    RV_OFF(sr);
    return r;
}


static int g_write(uint32_t lba, const uint16_t *src)
{
    uint16_t sr;
    int r;
    RV_ON(sr);
    r = x_wsec(lba, src);
    RV_OFF(sr);
    return r;
}




/* ---- from here on: from the cart, RV = 0 ---- */

static int x_init(void)
{
    uint16_t n;
    uint8_t r = 0xFF, o[4];
    st_on = 0;
    g_idle();
    for (n = 0; n < 8 && r != 1; n++) r = g_cmd(0, 0, 0x95, 0);
    if (r != 1)
        return -1;
    (void)g_cmd(8, 0x1AA, 0x87, o);
    for (n = 0; n < 6000; n++) {
        (void)g_cmd(55, 0, 0x65, 0);
        r = g_cmd(41, 0x40000000UL, 0x77, 0);
        if (r == 0) break;
    }
    if (r)
        return -1;
    o[0] = 0;
    (void)g_cmd(58, 0, 0xFD, o);
    x_hc = (o[0] & 0x40) ? 1 : 0;
    if (!x_hc) (void)g_cmd(16, 512, 0xFF, 0);
    return 0;
}

static uint16_t x_le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t x_le32(const uint8_t *p) { return (uint32_t)x_le16(p) | (uint32_t)x_le16(p + 2) << 16; }
static uint32_t x_lba(uint32_t c) { return x_data + ((c - 2) << x_spc); }
static char x_up(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }

static uint32_t x_fatnext(uint32_t c)
{
    uint16_t w[2];
    if (g_words(x_fat + (c >> 7), (uint16_t)((c & 127) << 1), w, 2))
        return 0x0FFFFFFF;
    return x_le32((uint8_t *)w) & 0x0FFFFFFF;
}

/* name (up to 26 letters, '/' or 0 at its end) in the folder at cluster c: xn_clu, xn_size; 0 = found.
   Its long name when it has one, else its 8.3 name */
static int x_find(uint32_t c, const char *name, int folder)
{
    uint16_t ew[16], i, s, n = 0, clusters = 0;
    uint8_t *e = (uint8_t *)ew;
    uint8_t lm = 0, ln = 0;             /* the long name matches so far; the piece expected next */
    while (name[n] && name[n] != '/') n++;
    while (c >= 2 && c < X_EOC && clusters++ < 64) {
        for (s = 0; s < (1u << x_spc); s++)
            for (i = 0; i < 16; i++) {
                if (g_words(x_lba(c) + s, (uint16_t)(i << 4), ew, 16))
                    return -1;
                if (e[0] == 0)
                    return 4;
                if (e[0] == 0xE5) { lm = 0; ln = 0; continue; }
                if (e[11] == 0x0F) {
                    uint8_t o = e[0] & 0x1F, k;
                    uint16_t p;
                    if (e[0] & 0x40) { lm = 1; ln = o; }
                    if (!o || o != ln) { lm = 0; ln = 0; continue; }
                    ln--;
                    p = (uint16_t)((o - 1) * 13);
                    for (k = 0; k < 13; k++, p++) {
                        uint8_t at = k < 5 ? (uint8_t)(1 + k * 2) : k < 11 ? (uint8_t)(14 + (k - 5) * 2) : (uint8_t)(28 + (k - 11) * 2);
                        char want = p < n ? x_up(name[p]) : 0;
                        if (p > n) break;
                        if (e[at + 1] || x_up((char)e[at]) != want) { lm = 0; break; }
                    }
                    if ((e[0] & 0x40) && p < n) lm = 0;         /* the name goes on past the last piece */
                    continue;
                }
                if (!(e[11] & 0x08) && ((e[11] & 0x10) != 0) == (folder != 0)) {
                    int hit = lm && !ln;
                    if (!hit) {
                        char f[13];
                        uint8_t k, q = 0;
                        for (k = 0; k < 8 && e[k] != ' '; k++) f[q++] = (char)e[k];
                        if (e[8] != ' ') { f[q++] = '.'; for (k = 8; k < 11 && e[k] != ' '; k++) f[q++] = (char)e[k]; }
                        hit = q == n;
                        for (k = 0; hit && k < q; k++) if (x_up(name[k]) != x_up(f[k])) hit = 0;
                    }
                    if (hit) {
                        xn_clu = (uint32_t)x_le16(e + 20) << 16 | x_le16(e + 26);
                        xn_size = x_le32(e + 28);
                        return 0;
                    }
                }
                lm = 0; ln = 0;
            }
        c = x_fatnext(c);
    }
    return 4;                           /* (FatFs' FR_NO_FILE) */
}

/* the extents from cluster clu (the file's sector base) on: runs of clusters that follow each other */
static int xe_fill(uint32_t clu, uint32_t base)
{
    uint32_t run = 1u << x_spc;
    xe_base = base;
    xe_n = 0;
    while (clu >= 2 && clu < X_EOC && xe_n < X_NEXT) {
        uint32_t next;
        xe[xe_n].lba = x_lba(clu);
        xe[xe_n].n = run;
        while ((next = x_fatnext(clu)) == clu + 1) { clu = next; xe[xe_n].n += run; }
        xe_n++;
        clu = next;
    }
    xe_next = clu;
    return xe_n ? 0 : -1;
}

/* the card's sector of the open file's sector sec; 0 = past its end */
static uint32_t x_map(uint32_t sec)
{
    uint8_t i;
    if (!xe_n || sec < xe_base)
        if (xe_fill(xf_first, 0)) return 0;
    for (;;) {
        uint32_t b = xe_base;
        for (i = 0; i < xe_n; i++) {
            if (sec - b < xe[i].n) return xe[i].lba + (sec - b);
            b += xe[i].n;
        }
        if (xe_next < 2 || xe_next >= X_EOC || xe_fill(xe_next, b)) { xe_n = 0; return 0; }
    }
}


/* the FAT32 volume and the folder (sd_folder's name) in its root, or in a folder of its root.  0 = found */
static int x_mount(void)
{
    uint16_t b[20];
    uint8_t *e = (uint8_t *)b, nf;
    uint32_t part = 0, fs, root, c;
    uint16_t s, i, tries = 0;
    int k;
    /* sector 0: a volume by itself, or an MBR whose first partition is one */
    for (k = 0; k < 2; k++) {
        if (g_words(part, 0x52 >> 1, b, 2)) return -2;
        if (e[0] == 'F' && e[1] == 'A' && e[2] == 'T') break;
        if (k) return -3;
        if (g_words(0, 0x1C6 >> 1, b, 2)) return -2;
        part = x_le32(e);
    }
    g_close();
    if (g_words(part, 0x0C >> 1, b, 18)) return -2;          /* 0x0C-0x2F */
    if (!e[1]) return -3;
    for (x_spc = 0; (1u << x_spc) < e[1] && x_spc < 7; x_spc++)
        ;
    x_fat = part + x_le16(e + 2);
    nf = e[4];
    fs = x_le32(e + 0x18);
    root = x_le32(e + 0x20);
    x_data = x_fat;
    while (nf--) x_data += fs;
    if (x_find(root, sd_folder + 1, 1) == 0) { x_dir = xn_clu; return 0; }
    /* each folder of the root (at most 40) */
    c = root;
    while (c >= 2 && c < X_EOC) {
        for (s = 0; s < (1u << x_spc); s++)
            for (i = 0; i < 16; i++) {
                if (g_words(x_lba(c) + s, (uint16_t)(i << 4), b, 16)) return -2;
                if (e[0] == 0) return -4;
                if (e[0] == 0xE5 || e[0] == '.' || e[11] == 0x0F || !(e[11] & 0x10)) continue;
                if (++tries > 40) return -4;
                if (x_find((uint32_t)x_le16(e + 20) << 16 | x_le16(e + 26), sd_folder + 1, 1) == 0) { x_dir = xn_clu; return 0; }
            }
        c = x_fatnext(c);
    }
    return -4;
}

/* the fastest read loop this cart and card do right: 32 sectors from lba read slowly, then with each loop, compared
   (in the music's 32 KB buffer: nothing plays yet) */



/* n sectors from lba straight into the cart: bank (512 KB) through window 1, from byte off of it; W on for this only */
static int g_cart(uint32_t lba, uint16_t bank, uint32_t off, uint16_t n) SD_ATTR;
static int g_cart(uint32_t lba, uint16_t bank, uint32_t off, uint16_t n)
{
    uint16_t sr;
    int r = 0;
    RV_ON(sr);
    X_CTRL1(bank);
    X_CTRL0(0xE000);
    while (n-- && !r) {
        r = st_seek(lba++, 0);
        if (!r)
            st_words((uint16_t *)(uintptr_t)(0x080000UL + off), 256);
        off += 512;
    }
    X_CTRL0(0xC000);
    X_CTRL1(1);
    RV_OFF(sr);
    return r;
}

/* X V2: n words of the cart (window 1 = bank, from byte off of it) against a: 1 the same */
static int g_same(uint16_t bank, uint32_t off, const uint16_t *a, uint16_t n) SD_ATTR;
static int g_same(uint16_t bank, uint32_t off, const uint16_t *a, uint16_t n)
{
    uint16_t sr;
    volatile uint16_t *p = (volatile uint16_t *)(uintptr_t)(0x080000UL + off);
    int r = 1;
    RV_ON(sr);
    X_CTRL1(bank);
    while (n--) if (*p++ != *a++) r = 0;
    X_CTRL1(1);
    RV_OFF(sr);
    return r;
}

/* the fastest read loop this cart and card do right: 8 sectors from lba read slowly, then with each loop, compared */
static void x_calibrate(uint32_t lba, uint16_t *a, uint16_t *b) SD_ATTR;
static void x_calibrate(uint32_t lba, uint16_t *a, uint16_t *b)
{
    uint16_t i, k;
    uint8_t f, ok;
    g_close();
    x_fast = 0;
    for (k = 0; k < 8; k++)
        if (g_words(lba + k, 0, a + (k << 8), 256)) return;
    for (f = 3; f; f--) {
        g_close();
        x_fast = f;
        ok = 1;
        for (i = 0; i < 0x800; i++) b[i] = (uint16_t)~a[i];
        for (k = 0; ok && k < 8; k++)
            if (g_words(lba + k, 0, b + (k << 8), 256)) ok = 0;
        for (i = 0; ok && i < 0x800; i++) if (a[i] != b[i]) ok = 0;
        if (ok) break;
    }
    g_close();
    if (!f) x_fast = 0;
    /* X V2: the same 8 sectors the way a level goes, from the port straight into the cart (the level slot, bank 4: nothing
       is there yet), read back: the probes measured that loop into work RAM only.  A loop that is wrong there is not used */
    for (;;) {
        ok = !g_cart(lba, 4, 0, 8) && g_same(4, 0, a, 0x800);
        g_close();
        if (ok || !x_fast) break;
        x_fast--;
    }
}

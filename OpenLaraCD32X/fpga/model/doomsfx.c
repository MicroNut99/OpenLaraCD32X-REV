/* doomsfx.c - the model (doomsfx.h). Integer arithmetic only, as the RTL does it: >> is arithmetic. */
#include <string.h>
#include "doomsfx.h"

static int32_t clamp16(int32_t x) { return x > 32767 ? 32767 : x < -32768 ? -32768 : x; }

void sfx_reset(sfx_t *s)
{
    const uint16_t *ring = s->ring;
    memset(s, 0, sizeof *s);
    s->ring = ring;
    s->st[SFXS_MAGIC] = SFX_MAGIC;
    s->st[SFXS_KIT] = SFX_KIT;
}

static int nargs(uint8_t op)
{
    switch (op & 0xF0) {
    case SFX_OP_PLAY: return 7;
    case SFX_OP_UPDATE: return 6;
    case SFX_OP_STOP: return 0;
    case SFX_OP_ROOM: return 2;
    case SFX_OP_ALLOFF: return 0;
    case SFX_OP_MUSIC: return 2;
    case SFX_OP_MUSOFF: return 0;
    case SFX_OP_MUSVOL: return 1;
    }
    return -1;
}

static void run(sfx_t *s)
{
    uint8_t op = s->op, vi = op & 0x0F;
    const uint8_t *a = s->args;
    s->st[SFXS_CMDS]++;
    s->st[SFXS_LASTOP] = op;
    switch (op & 0xF0) {
    case SFX_OP_PLAY:
        if (vi >= SFX_VOICES) { s->st[SFXS_BAD]++; break; }
        s->v[vi].on = 0; s->v[vi].look = 1; s->v[vi].id = a[0];
        s->v[vi].vl = a[1]; s->v[vi].vr = a[2]; s->v[vi].pitch = (uint16_t)(a[3] << 7 | a[4]);
        s->v[vi].muffle = a[5]; s->v[vi].send = a[6];
        s->v[vi].pos = 0; s->v[vi].y = 0;
        break;
    case SFX_OP_UPDATE:
        if (vi >= SFX_VOICES) { s->st[SFXS_BAD]++; break; }
        s->v[vi].vl = a[0]; s->v[vi].vr = a[1]; s->v[vi].pitch = (uint16_t)(a[2] << 7 | a[3]);
        s->v[vi].muffle = a[4]; s->v[vi].send = a[5];
        break;
    case SFX_OP_STOP:
        if (vi >= SFX_VOICES) { s->st[SFXS_BAD]++; break; }
        s->v[vi].on = 0; s->v[vi].look = 0;
        break;
    case SFX_OP_ROOM:
        s->room = a[0]; s->mix = a[1];
        break;
    case SFX_OP_ALLOFF:
        for (int i = 0; i < SFX_VOICES; i++) { s->v[i].on = 0; s->v[i].look = 0; }
        break;
    case SFX_OP_MUSIC:
        s->m_vol = a[0]; s->m_loop = a[1] & 1; s->m_low = (a[1] >> 1) & 1; s->m_stream = (a[1] >> 2) & 1; s->m_on = 0;
        if (s->m_stream) { s->m_start = 0; s->m_sact = 1; s->m_hc = 0; s->mf_r = s->mf_w = s->mf_n = 0; s->m_rp = 0; s->m_held = 0; }
        else { s->m_start = 1; s->m_sact = 0; }
        break;
    case SFX_OP_MUSOFF:
        s->m_on = 0; s->m_start = 0; s->m_sact = 0;
        break;
    case SFX_OP_MUSVOL:
        s->m_vol = a[0];
        break;
    }
}

void sfx_byte(sfx_t *s, uint8_t b)
{
    if (b & 0x80) {
        int n = nargs(b);
        if (s->need) { s->st[SFXS_BAD]++; s->need = 0; }
        if (n < 0) { s->st[SFXS_BAD]++; return; }
        s->op = b; s->got = 0;
        if (n == 0) run(s); else s->need = (uint8_t)n;
        return;
    }
    if (!s->need) { s->st[SFXS_BAD]++; return; }
    s->args[s->got++] = b;
    if (s->got == s->need) { s->need = 0; run(s); }
}

uint16_t sfx_status(const sfx_t *s, int k)
{
    if (k == SFXS_ACTIVE) {
        uint16_t m = 0;
        for (int i = 0; i < SFX_VOICES; i++) if (s->v[i].on || s->v[i].look) m |= (uint16_t)(1 << i);
        if (s->m_on || s->m_start || s->m_sact) m |= 0x100;
        return m;
    }
    if (k == SFXS_COUNT) return s->count;
    if (k == SFXS_RING) return (uint16_t)(s->m_rp >> 2);
    if (k == SFXS_HELD) return s->m_held;
    return k < SFXS_N ? s->st[k] : 0xA55A;
}

static uint16_t rd(const uint16_t *bank, uint32_t nwords, uint32_t w) { return w < nwords ? bank[w] : 0; }

static const int16_t ima_step[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60,
    66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
    4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
    27086, 29794, 32767};
static const int8_t ima_idx[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

/* one IMA nibble into a decoder */
static void ima_dec(int nib, int32_t *pred, int16_t *idx)
{
    int32_t st = ima_step[*idx], d = st >> 3;
    if (nib & 4) d += st;
    if (nib & 2) d += st >> 1;
    if (nib & 1) d += st >> 2;
    *pred = nib & 8 ? *pred - d : *pred + d;
    if (*pred > 32767) *pred = 32767;
    if (*pred < -32768) *pred = -32768;
    *idx = (int16_t)(*idx + ima_idx[nib & 7]);
    if (*idx < 0) *idx = 0;
    if (*idx > 88) *idx = 88;
}

/* kit 7: one 8-bit code into a decoder (doomsfx.h SFX_MUSIC_8BIT) */
static const int8_t a8_idx[8] = {-1, 0, 1, 3, 6, 9, 11, 12};
static void a8_dec(int c, int32_t *pred, int16_t *idx)
{
    int m = c & 127;
    int32_t val = m < 64 ? m : (8 + (m & 7)) << (((m - 64) >> 3) + 3);
    uint32_t q = ((uint32_t)(2 * val + 1) * (uint32_t)ima_step[*idx]) >> 4;
    if (q > 65535) q = 65535;
    *pred = c & 128 ? *pred - (int32_t)q : *pred + (int32_t)q;
    if (*pred > 32767) *pred = 32767;
    if (*pred < -32768) *pred = -32768;
    *idx = (int16_t)(*idx + a8_idx[m >> 4]);
    if (*idx < 0) *idx = 0;
    if (*idx > 88) *idx = 88;
}

/* the music's samples for this output sample (doomsfx.h): left and right (a mono file: the same) */
static void music(sfx_t *s, const uint16_t *bank, uint32_t nwords, int32_t *ml, int32_t *mr)
{
    uint32_t base = s->m_low ? 0 : SFX_MUSIC_WORD;
    *ml = *mr = 0;
    if (s->m_sact && !s->m_on) {                            /* a stream's header: a word of the queue a sample */
        if (!s->mf_n) return;
        uint16_t w = s->mf[s->mf_r]; s->mf_r = (uint16_t)((s->mf_r + 1) % SFX_MFIFO); s->mf_n--;
        if (s->m_hc == 0) s->m_magic = w;
        else if (s->m_hc == 1) { s->m_st = w & SFX_MUSIC_STEREO; s->m_hi = (w & SFX_MUSIC_44K) != 0; s->m_w8 = (w & SFX_MUSIC_8BIT) != 0; }
        else if (s->m_hc == 2) s->m_lenhi = w;
        else {
            s->m_len = (uint32_t)s->m_lenhi << 16 | w;
            if (s->m_magic == SFX_MUSIC_MAGIC && s->m_len) s->m_on = 1; else s->m_sact = 0;
            s->m_pos = 0; s->m_pred = 0; s->m_idx = 0; s->m_prev = 0; s->m_phase = 0; s->m_predr = 0; s->m_idxr = 0;
        }
        s->m_hc++;
        return;
    }
    if (s->m_start) {                                       /* PLAY: the header, read at this tick */
        s->m_start = 0;
        if (rd(bank, nwords, base) == SFX_MUSIC_MAGIC) {
            s->m_st = rd(bank, nwords, base + 1) & SFX_MUSIC_STEREO;
            s->m_hi = (rd(bank, nwords, base + 1) & SFX_MUSIC_44K) != 0;
            s->m_w8 = (rd(bank, nwords, base + 1) & SFX_MUSIC_8BIT) != 0;
            s->m_len = (uint32_t)rd(bank, nwords, base + 2) << 16 | rd(bank, nwords, base + 3);
            s->m_on = s->m_len > 0;
        }
        s->m_pos = 0; s->m_pred = 0; s->m_idx = 0; s->m_prev = 0; s->m_phase = 0;
        s->m_predr = 0; s->m_idxr = 0;
    }
    if (!s->m_on) return;
    if (s->m_phase) {                                       /* the odd output sample: the sample itself */
        s->m_phase = 0;
        *ml = s->m_pred;
        *mr = s->m_st ? s->m_predr : s->m_pred;
        return;
    }
    /* the samples (frames) a word: 4-bit - 2 stereo, 4 mono; 8-bit - 1 stereo, 2 mono */
    uint32_t wmask = s->m_w8 ? (s->m_st ? 0 : 1) : (s->m_st ? 1 : 3);
    if (s->m_stream && !(s->m_pos & wmask)) {               /* a stream: the next word from the queue */
        if (!s->mf_n) {                                     /* none there: the last sample held */
            if (s->m_held != 0xFFFF) s->m_held++;
            *ml = s->m_pred;
            *mr = s->m_st ? s->m_predr : s->m_pred;
            return;
        }
        s->m_cw = s->mf[s->mf_r]; s->mf_r = (uint16_t)((s->mf_r + 1) % SFX_MFIFO); s->mf_n--;
    }
    s->m_phase = !s->m_hi;
    int32_t prev = s->m_pred, prevr = s->m_predr;
    if (s->m_w8) {
        if (s->m_st) {
            uint16_t wd = s->m_stream ? s->m_cw : rd(bank, nwords, base + 4 + s->m_pos);
            a8_dec(wd >> 8, &s->m_pred, &s->m_idx);
            a8_dec(wd & 255, &s->m_predr, &s->m_idxr);
        } else {
            uint16_t wd = s->m_stream ? s->m_cw : rd(bank, nwords, base + 4 + (s->m_pos >> 1));
            a8_dec((s->m_pos & 1) ? wd & 255 : wd >> 8, &s->m_pred, &s->m_idx);
        }
    } else if (s->m_st) {
        uint16_t wd = s->m_stream ? s->m_cw : rd(bank, nwords, base + 4 + (s->m_pos >> 1));
        int sh = (s->m_pos & 1) ? 0 : 8;
        ima_dec((wd >> (sh + 4)) & 15, &s->m_pred, &s->m_idx);
        ima_dec((wd >> sh) & 15, &s->m_predr, &s->m_idxr);
    } else {
        uint16_t wd = s->m_stream ? s->m_cw : rd(bank, nwords, base + 4 + (s->m_pos >> 2));
        ima_dec((wd >> (12 - 4 * (s->m_pos & 3))) & 15, &s->m_pred, &s->m_idx);
    }
    if (s->m_hi) { prev = s->m_pred; prevr = s->m_predr; }  /* 44,100 Hz: the sample itself */
    s->m_pos++;
    if (s->m_pos >= s->m_len) {
        if (s->m_loop) { s->m_pos = 0; s->m_pred = 0; s->m_idx = 0; s->m_predr = 0; s->m_idxr = 0; }
        else { s->m_on = 0; s->m_sact = 0; }
    }
    if (s->m_hi) { *ml = prev; *mr = s->m_st ? prevr : prev; return; }
    *ml = (prev + s->m_pred) >> 1;                          /* the even one: halfway from the last sample */
    *mr = s->m_st ? (prevr + s->m_predr) >> 1 : *ml;
}

void sfx_tick(sfx_t *s, const uint16_t *bank, uint32_t nwords, int16_t *l, int16_t *r)
{
    int32_t accl = 0, accr = 0, send = 0;
    s->st[SFXS_TICKS]++;
    for (int i = 0; i < SFX_VOICES; i++) {
        sfx_voice_t *v = &s->v[i];
        if (v->look) {                                     /* the bank's entry, read at this tick */
            v->look = 0;
            uint16_t magic = rd(bank, nwords, 0);
            s->count = rd(bank, nwords, 1);
            if (magic == SFX_BANK_MAGIC && v->id < s->count) {
                uint32_t e = 2 + 4u * v->id;
                v->start = (uint32_t)rd(bank, nwords, e) << 16 | rd(bank, nwords, e + 1);
                v->len = (uint32_t)rd(bank, nwords, e + 2) << 16 | rd(bank, nwords, e + 3);
                v->on = v->len > 0;
            }
        }
        if (!v->on) continue;
        uint32_t idx = v->pos >> 16, fr = (v->pos >> 8) & 0xFF;
        int32_t s0 = (int16_t)rd(bank, nwords, v->start + idx);
        int32_t s1 = idx + 1 < v->len ? (int16_t)rd(bank, nwords, v->start + idx + 1) : 0;
        int32_t x = s0 + (((s1 - s0) * (int32_t)fr) >> 8);
        int32_t a = 256 - 2 * v->muffle;
        v->y = v->y + (((x - v->y) * a) >> 8);
        accl += (v->y * v->vl) >> 7;
        accr += (v->y * v->vr) >> 7;
        send += (v->y * v->send) >> 7;
        v->pos += (uint32_t)v->pitch << 4;
        if ((v->pos >> 16) >= v->len) v->on = 0;
    }
    {
        int32_t ml, mr;
        /* the stream: the ring's words into the queue, SFX_PF_MAX a sample at most */
        for (int k = 0; k < SFX_PF_MAX && s->m_sact && !s->ring_busy && s->mf_n < SFX_MFIFO; k++) {
            s->mf[s->mf_w] = s->ring ? s->ring[s->m_rp] : 0;
            s->mf_w = (uint16_t)((s->mf_w + 1) % SFX_MFIFO); s->mf_n++;
            s->m_rp = (s->m_rp + 1) & (SFX_RING_WORDS - 1);
        }
        music(s, bank, nwords, &ml, &mr);
        accl += (ml * s->m_vol) >> 7;
        accr += (mr * s->m_vol) >> 7;
    }
    uint32_t d = 2048u + 56u * s->room, d2 = (d * 3u) >> 2;
    int32_t tl = s->line[(s->w - d) & (SFX_LINE - 1)];
    int32_t tr = s->line[(s->w - d2) & (SFX_LINE - 1)];
    int32_t fb = ((tl + tr) * 45) >> 7;                     /* x 0.7 of their mean */
    s->line[s->w] = (int16_t)clamp16((send >> 2) + fb);
    s->w = (uint16_t)((s->w + 1) & (SFX_LINE - 1));
    *l = (int16_t)clamp16(accl + ((tl * s->mix) >> 7));
    *r = (int16_t)clamp16(accr + ((tr * s->mix) >> 7));
}

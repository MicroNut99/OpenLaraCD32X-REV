/* roq_snd.c - OpenLara32X_SDFX: a RoQ movie's sound encoded again from the original.
 *
 *   roq_snd check <movie.ROQ> <sound.raw>            how far the movie's sound is from the original (dB)
 *   roq_snd fix   <movie.ROQ> <sound.raw> <out.ROQ>  the same movie with its sound chunks encoded again
 *
 * sound.raw: the original movie's sound, 22,050 Hz, mono, signed 16-bit little-endian
 *   (ffmpeg -i CORE.RPL -vn -ar 22050 -ac 1 -f s16le sound.raw).
 * RoQ DPCM (chunk 0x1020, mono): the chunk's argument is the first predictor; each byte adds or subtracts the
 * square of its low 7 bits, clamped to 16 bits.  Every chunk keeps its size, so the file's layout, its pictures and
 * its length do not change.  Why: some ffmpeg builds wrote this sound far from the original (CORE.ROQ: twice as loud,
 * the error 6.6 dB under the signal); this encoder follows the decoder exactly, so the two cannot drift apart. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static unsigned char *rd(const char *n, long *len) {
    FILE *f = fopen(n, "rb"); unsigned char *b;
    if (!f) { fprintf(stderr, "roq_snd: cannot open %s\n", n); exit(1); }
    fseek(f, 0, SEEK_END); *len = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc(*len + 16); if (fread(b, 1, *len, f) != (size_t)*len) exit(1); fclose(f); return b;
}
static int clamp16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

int main(int argc, char **argv) {
    long rl, sl, pos = 8, ns, i = 0, chunks = 0;
    unsigned char *roq; short *snd;
    double es = 0, ss = 0, cs = 0, cc = 0, oo = 0;
    int fix, p = 0;
    if (argc < 4 || (strcmp(argv[1], "check") && strcmp(argv[1], "fix")) || (!strcmp(argv[1], "fix") && argc < 5)) {
        fprintf(stderr, "usage: roq_snd check <movie.ROQ> <sound.raw> | roq_snd fix <movie.ROQ> <sound.raw> <out.ROQ>\n"); return 1; }
    fix = !strcmp(argv[1], "fix");
    roq = rd(argv[2], &rl); snd = (short *)rd(argv[3], &sl); ns = sl / 2;
    if (rl < 8 || roq[0] != 0x84 || roq[1] != 0x10) { fprintf(stderr, "roq_snd: %s is not a RoQ file\n", argv[2]); return 1; }
    while (pos + 8 <= rl) {
        unsigned id = roq[pos] | roq[pos + 1] << 8;
        unsigned long size = roq[pos + 2] | roq[pos + 3] << 8 | roq[pos + 4] << 16 | (unsigned long)roq[pos + 5] << 24;
        if (pos + 8 + (long)size > rl) break;
        if (id == 0x1021) { fprintf(stderr, "roq_snd: stereo sound, not handled\n"); return 1; }
        if (id == 0x1020) {
            unsigned char *b = roq + pos + 8; unsigned long j;
            if (fix) {
                if (!chunks) p = i < ns ? snd[i] : 0;           /* the first chunk starts on the first sample */
                roq[pos + 6] = (unsigned char)p; roq[pos + 7] = (unsigned char)(p >> 8);
                for (j = 0; j < size; j++, i++) {
                    int t = i < ns ? snd[i] : (ns ? snd[ns - 1] : 0), d = t - p, neg = d < 0, k, best = 0, be = 1 << 30, c;
                    k = (int)(sqrt((double)(neg ? -d : d)) + 0.5);
                    if (k > 126) k = 126;                       /* (the largest step is 127 x 127) */
                    for (c = k - 1; c <= k + 1; c++) {
                        int q, e;
                        if (c < 0 || c > 127) continue;
                        q = clamp16(p + (neg ? -c * c : c * c)); e = abs(t - q);
                        if (e < be) { be = e; best = c; }
                    }
                    p = clamp16(p + (neg ? -best * best : best * best));
                    b[j] = (unsigned char)(best | (neg ? 0x80 : 0));
                }
            }
            {   /* what a player hears from this chunk, against the original */
                int v = (short)(roq[pos + 6] | roq[pos + 7] << 8); long i0 = fix ? i - (long)size : i;
                for (j = 0; j < size; j++) {
                    int c = b[j], d = (c & 127) * (c & 127), t;
                    v = clamp16(v + ((c & 128) ? -d : d));
                    t = i0 + (long)j < ns ? snd[i0 + j] : 0;
                    es += (double)(v - t) * (v - t); ss += (double)t * t; cs += (double)v * t; cc += (double)v * v; oo += 1;
                }
                if (!fix) i += size;
            }
            chunks++;
        }
        pos += 8 + size;
    }
    if (!chunks) { fprintf(stderr, "roq_snd: %s has no sound\n", argv[2]); return 1; }
    printf("%s: %.1f s of sound in %ld chunks (the original: %.1f s); level %.2f x the original; error %.1f dB under the signal\n",
           argv[2], oo / 22050.0, chunks, ns / 22050.0, ss > 0 ? sqrt(cc / ss) : 0, es > 0 && ss > 0 ? 10 * log10(ss / es) : 99.0);
    if (fix) {
        FILE *f = fopen(argv[4], "wb");
        if (!f || fwrite(roq, 1, rl, f) != (size_t)rl) { fprintf(stderr, "roq_snd: cannot write %s\n", argv[4]); return 1; }
        fclose(f);
    }
    return 0;
}

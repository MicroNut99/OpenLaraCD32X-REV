/* ima_enc.c - signed 16-bit mono samples (stdin, little-endian) -> IMA ADPCM nibbles (stdout), two a byte, the first in the
   high nibble: the music format of fpga/doomsfx (model/doomsfx.c music(): predictor 0, index 0 at the start). The
   encoder runs the model's own decoder, so the two never drift apart. MIT licence. */
#include <stdio.h>
#include <stdint.h>
static const int16_t step_t[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60,
    66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
    4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
    27086, 29794, 32767};
static const int8_t idx_t[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
int main(void)
{
    int32_t pred = 0, idx = 0;
    int c0, c1, half = -1;
    while ((c0 = getchar()) != EOF && (c1 = getchar()) != EOF) {
        int32_t x = (int16_t)(c0 | c1 << 8), st = step_t[idx], diff = x - pred, nib = 0, d;
        if (diff < 0) { nib = 8; diff = -diff; }
        if (diff >= st) { nib |= 4; diff -= st; }
        if (diff >= st >> 1) { nib |= 2; diff -= st >> 1; }
        if (diff >= st >> 2) { nib |= 1; }
        d = st >> 3;                                  /* the decoder, as the model's */
        if (nib & 4) d += st;
        if (nib & 2) d += st >> 1;
        if (nib & 1) d += st >> 2;
        pred = nib & 8 ? pred - d : pred + d;
        if (pred > 32767) pred = 32767;
        if (pred < -32768) pred = -32768;
        idx += idx_t[nib & 7];
        if (idx < 0) idx = 0;
        if (idx > 88) idx = 88;
        if (half < 0) half = nib << 4; else { putchar(half | nib); half = -1; }
    }
    if (half >= 0) putchar(half);
    return 0;
}

// func_005692C0 (libmpeg): forms one 8x8 chroma prediction (stride 8) from the Cb or Cr part of the
// reference window (stride 16), with half-pel interpolation; with `avg` set it averages into dst.
#include <stdint.h>

void movie_pred_chroma(uint8_t *dst, const uint8_t *win, int x, int y, int mvx, int mvy, int avg) __asm__("_func_005692C0");
void movie_pred_chroma(uint8_t *dst, const uint8_t *win, int x, int y, int mvx, int mvy, int avg)
{
    const uint8_t *s = win + ((y + (mvy >> 1)) & 7) * 16 + ((x + (mvx >> 1)) & 7);
    int hx = mvx & 1, hy = mvy & 1;

    for (int r = 0; r < 8; r++, s += 16, dst += 8)
        for (int i = 0; i < 8; i++) {
            int p;
            if (hx && hy)
                p = (s[i] + s[i + 1] + s[i + 16] + s[i + 17] + 2) >> 2;
            else if (hx)
                p = (s[i] + s[i + 1] + 1) >> 1;
            else if (hy)
                p = (s[i] + s[i + 16] + 1) >> 1;
            else
                p = s[i];
            dst[i] = (uint8_t)(avg ? (p + dst[i] + 1) >> 1 : p);
        }
}

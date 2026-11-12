// func_00569938 (libmpeg): fetches the reference macroblocks a motion vector points into from the
// picture (column-major, 384-byte macroblocks) into a 2x2-macroblock window: luma 32x32 at stride 32,
// Cb at +0x400 and Cr at +0x500 (16 wide, stride 16). Only the rows/columns the block needs are copied.
#include <stdint.h>

static void Copy(uint8_t *d, const uint8_t *s, int n)
{
    for (int i = 0; i < n; i++)
        d[i] = s[i];
}

static const uint8_t *Mb(const uint8_t *pic, int col, int row)
{
    int h = *(volatile int32_t *)(uintptr_t)0x00654D84;
    return pic + (col * h + row) * 384;
}

// Whole macroblock into the top half of the window, at luma column xo / chroma column xc.
static void Full(uint8_t *win, const uint8_t *mb, int xo, int xc)
{
    for (int r = 0; r < 16; r++)
        Copy(win + r * 32 + xo, mb + r * 16, 16);
    for (int r = 0; r < 8; r++) {
        Copy(win + 0x400 + r * 16 + xc, mb + 0x100 + r * 8, 8);
        Copy(win + 0x500 + r * 16 + xc, mb + 0x140 + r * 8, 8);
    }
}

// Rows ly..15 (chroma cy..7) of the upper macroblock, at the same rows of the window.
static void Top(uint8_t *win, const uint8_t *mb, int ly, int cy, int xo, int xc)
{
    for (int r = ly; r < 16; r++)
        Copy(win + r * 32 + xo, mb + r * 16, 16);
    for (int r = cy; r < 8; r++) {
        Copy(win + 0x400 + r * 16 + xc, mb + 0x100 + r * 8, 8);
        Copy(win + 0x500 + r * 16 + xc, mb + 0x140 + r * 8, 8);
    }
}

// Rows 0..ly inclusive (chroma 0..cy) of the macroblock below, into window rows 16.. (chroma 8..).
static void Bottom(uint8_t *win, const uint8_t *mb, int ly, int cy, int xo, int xc)
{
    for (int r = 0; r <= ly; r++)
        Copy(win + 0x200 + r * 32 + xo, mb + r * 16, 16);
    for (int r = 0; r <= cy; r++) {
        Copy(win + 0x480 + r * 16 + xc, mb + 0x100 + r * 8, 8);
        Copy(win + 0x580 + r * 16 + xc, mb + 0x140 + r * 8, 8);
    }
}

void movie_fetch_ref(uint8_t *win, const uint8_t *pic, int x, int y, int mvx, int mvy) __asm__("_func_00569938");
void movie_fetch_ref(uint8_t *win, const uint8_t *pic, int x, int y, int mvx, int mvy)
{
    int cy = (y + (mvy >> 2)) & 7;
    int ly = y + (mvy >> 1);
    int row = ly >> 4;
    int col = (x + (mvx >> 1)) >> 4;
    ly &= 15;

    // Column-major: the macroblock below is the next one (+384).
    if (mvx == 0) {
        if (mvy == 0) {
            Full(win, Mb(pic, col, row), 0, 0);
            return;
        }
        Top(win, Mb(pic, col, row), ly, cy, 0, 0);
        Bottom(win, Mb(pic, col, row) + 384, ly, cy, 0, 0);
        return;
    }
    if (mvy == 0) {
        Full(win, Mb(pic, col, row), 0, 0);
        Full(win, Mb(pic, col + 1, row), 0x10, 8);
        return;
    }
    Top(win, Mb(pic, col, row), ly, cy, 0, 0);
    Bottom(win, Mb(pic, col, row) + 384, ly, cy, 0, 0);
    Top(win, Mb(pic, col + 1, row), ly, cy, 0x10, 8);
    Bottom(win, Mb(pic, col + 1, row) + 384, ly, cy, 0x10, 8);
}

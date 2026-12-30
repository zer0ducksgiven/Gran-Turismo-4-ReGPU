/* compiler: ee-gcc2.96-no-strict-aliasing */
/* The tyre variation registers a car may switch to (pit tyre change): per car, two kinds (b) of up to five
   registers between the bounds the race start set (func_0035C4D8). GT4 port: the bounds (+0xF928, 4 a car) and
   the registers (+0xF940, 0x50 a car) are six-entry arrays: cars 6.. use the grid's overflow storage. And Rygar
   Edition's snow tyres, which are outside those bounds. */
#include "grid_ext.h"
#include "rygar_tyres.h"
typedef long long s64;
typedef unsigned char u8;

extern "C" s64 func_0035C6D8(char *o, int a, int b, int c) {
    s64 r = -1;
    if (a < 0) return r;
    if (a >= *(int *)(o + 0xF8A0)) return r;
    if (b < 0) return r;
    if (b >= 2) return r;
    u8 *bounds = (u8 *)gt4_grid_slot(o, 0xF928, 4, a) + b * 2;
    int lo = bounds[0];
    int hi = bounds[1];
    if (c < lo) return gt4_rygar_tyres_change(o, a, b, c);
    if (hi < c) return gt4_rygar_tyres_change(o, a, b, c);
    return *(s64 *)((char *)gt4_grid_slot(o, 0xF940, 0x50, a) + (b * 5 + c - lo) * 8);
}

/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
/* GT4 port: grid > 6 cars: the pair flags (conductor +0xCDC8) through gt4_grid_pair, as func_004146E8 writes them */
typedef unsigned char u8;
struct Base { char p[0xF8A0]; int count; };
struct Self { Base *base; char p4[0x4C - 4]; u8 t[6][6]; };
extern "C" int func_00366018(Base *, int, int, float *);

extern "C" unsigned int func_004149D8(Self *self, int a, int *out) { u8 gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */
#define return return gt4_narrow_ret =

    struct { float v; char pad[60]; } f__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
    float &f = f__gt4buf.v;
    int best;
    u8 ret;
    int j;
    best = -1;
    int n = self->base->count;
    ret = 0;
    j = 0;
    const u8 *const flag = (const u8 *)gt4_grid_pair(self->base, 0xCDC8, 1, 0, 0); /* (looked up once) */
    const int side = gt4_grid_on() ? GT4_GRID_MAX : GT4_GRID_GAME;
    if (n > 0) {
        do {
            if (j != a) {
                u8 x = flag[a * side + j];
                u8 y = flag[j * side + a];
                if (x >= 2 || y >= 2) {
                    int r = func_00366018(self->base, a, j, &f);
                    int sc = 0;
                    if (r == 0) {
                        if (x == 3) sc = 5;
                        else if (y == 3) sc = 5;
                        else if (x == 2) sc = 4;
                        else if (y == 2) sc = 3;
                    } else {
                        sc = r < 0 ? 2 : 1;
                    }
                    if (ret < sc) {
                        best = j;
                        ret = sc;
                    }
                }
            }
            j++;
        } while (j < n);
    }
    *out = best;
    return ret;

#undef return
}

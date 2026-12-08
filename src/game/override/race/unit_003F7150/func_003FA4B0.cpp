/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
struct Table { char pad[0xDA20]; unsigned char bytes[6][4][2]; };
extern "C" int func_003FA4B0(char *t, int i, int j, unsigned char *out)
{ short gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */
#define return return gt4_narrow_ret =

    if ((unsigned)i >= 6 && gt4_grid_on()) { /* GT4 port: grid > 6 cars: no B-spec data past the game's six cars */
        if (out) out[0] = out[1] = 0;
        return 0;
    }
    if (out) {
        out[0] = ((Table *)t)->bytes[i][j][0];
        out[1] = ((Table *)t)->bytes[i][j][1];
    }
    return *(short *)(t + (i * 4 + j) * 2 + 0xD9F0);

#undef return
}

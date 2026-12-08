#include "types.h"
#include "grid_ext.h"

struct B { char pad[0xD9E4]; u16 arr[1]; };

unsigned int func_003FA498(struct B *arg0, int arg1) { u16 gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */
#define return return gt4_narrow_ret =

    if ((unsigned)arg1 >= 6 && gt4_grid_on()) return 0; /* GT4 port: grid > 6 cars: no B-spec data past the game's six cars */
    return arg0->arr[arg1];

#undef return
}

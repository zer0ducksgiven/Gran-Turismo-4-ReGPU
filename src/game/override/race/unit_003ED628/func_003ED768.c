#include "types.h"
#include "grid_ext.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

/* GT4 port: grid > 6 cars: big model buffer table (defined in func_003ED710.cpp) */
extern s32 gt4_grid_model_tbl[];

typedef struct { s32 id; s32 a; s32 b; } E;
void func_003ED768(E *arg0, s32 arg1) {
    s32 i;
    s32 free = -1;
    s32 rows = 6;
    if (gt4_grid_on()) { arg0 = (E *)gt4_grid_model_tbl; rows = gt4_grid_cars(); }
    for (i = 0; i < rows; i++) {
        if (arg0[i].id == 0) free = i;
        if (arg0[i].id == arg1) return;
    }
    if (free >= 0) { E *e = arg0 + free; e->id = arg1; }
}

/* GT4 port: Vspec tidies the names cars have (src/hal/vspec.cpp) */
#include "vspec.h"
struct Db { char p[0x1E4]; int f1E4; };
extern Db D_006235A8;
extern char D_006A6DD0[];
extern "C" long long func_004454C0(...);
extern "C" int SPEC_DATABASE__DatabaseStorage__getRow_2(void *, int, int, void *);
extern "C" const char *func_00449CD8(int, int);

extern "C" const char *func_00445370(int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3) {
    struct { int v; char pad[60]; } v__gt4buf; /* GT4 port: the callee fills a stack buffer here, not one word */
    int &v = v__gt4buf.v;
    int key = (int)((unsigned long long)func_004454C0(gt4_a0, gt4_a1, gt4_a2, gt4_a3) & 0xFFFFFFFFULL);
    if (SPEC_DATABASE__DatabaseStorage__getRow_2(&D_006235A8, key, 0x27, &v) == 0)
        return D_006A6DD0;
    return gt4_vspec_car_name((const char *)func_00449CD8(D_006235A8.f1E4, v));
}

/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
typedef int s32;
typedef unsigned int u32;
typedef unsigned char u8;

struct Self {
    char pad[0xF8A0];
    s32 n;
};
struct Car { char pad[0x5B3]; u8 rank; };

/* GT4 port: grid > 6 cars: the standings (+0xF8A4, 4 a car) past six are overflow storage */
#define IDS(a, i) (*(s32 *)gt4_grid_slot((a), 0xF8A4, 4, (i)))

extern "C" Car *func_0034C190(void *arg0, s32 id);
extern "C" u32 func_0035E3F0(void *c);

extern "C" void DynamicsConductorFreePractice__ComputeStandings(Self *a) {
    s32 i, j;
    for (i = 1; i < a->n; i++) {
        s32 key = IDS(a, i);
        for (j = i - 1; j >= 0; j--) {
            u32 s0 = func_0035E3F0(func_0034C190(a, IDS(a, j)));
            if (!(func_0035E3F0(func_0034C190(a, key)) < s0)) {
                break;
            }
            IDS(a, j + 1) = IDS(a, j);
        }
        IDS(a, j + 1) = key;
    }
    for (i = 0; i < a->n; i++) {
        func_0034C190(a, IDS(a, i))->rank = i + 1;
    }
}

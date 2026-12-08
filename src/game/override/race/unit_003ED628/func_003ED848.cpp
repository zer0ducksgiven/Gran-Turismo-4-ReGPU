/* compiler: ee-gcc2.96-nogcse */
#include "grid_ext.h"
// Provisional layout: each of the six entries holds a value and two slot IDs.
struct Entry { int value; int slots[2]; };
/* GT4 port: grid > 6 cars: big model buffer table (defined in func_003ED710.cpp) */
extern "C" int gt4_grid_model_tbl[];

static inline int remove(int *p, int n, int value) {
    for (int i = 0; i < n; i++) {
        if (p[i] == value) {
            p[i] = 0;
            return 1;
        }
    }
    return 0;
}

static inline int empty(int *p, int i, int n) {
    for (; i < n; i++) {
        if (p[i] != 0) return 0;
    }
    return 1;
}

// Clear the requested slot ID. Release an entry's value only when both slots
// have become empty; a partial removal permits the search to continue.
extern "C" int func_003ED848(Entry *p, int value) {
    int rows = 6;
    if (gt4_grid_on()) { p = (Entry *)gt4_grid_model_tbl; rows = gt4_grid_cars(); }
    int *slots = p->slots;
    for (int i = 0; i < rows; slots += 3, i++) {
        if (remove(slots, 2, value)) {
            if (empty(slots, 0, 2)) {
                slots[0] = 0;
                slots[1] = 0;
                int v = p[i].value;
                p[i].value = 0;
                return v;
            }
        }
    }
    return 0;
}

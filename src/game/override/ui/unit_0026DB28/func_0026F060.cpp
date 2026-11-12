/* GT4 port: the focus-order comparator. A tail call that passes its two items (a1, a2) through:
 * kind 0 orders by position (func_0026F2B8, offset 0), kinds 1 and 2 by func_0026EEF8, others 0. */
#include "types.h"

struct Obj {
    s32 kind;
};

extern "C" s32 func_0026EEF8(Obj *, void *, void *);
extern "C" s32 func_0026F2B8(Obj *, void *, void *, f32);

extern "C" s32 func_0026F060(Obj *self, void *a, void *b) {
    switch (self->kind) {
    case 0:
        return func_0026F2B8(self, a, b, 0.0f);
    case 1:
    case 2:
        return func_0026EEF8(self, a, b);
    }
    return 0;
}

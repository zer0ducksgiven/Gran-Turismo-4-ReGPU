#include "types.h"

struct Item { s32 w[9]; };
struct Table { char pad[0x30]; Item *items; };
struct Ctx { char pad[0x6E20]; Table *t; };
extern "C" Ctx *func_00474568(Item *, Ctx *, f32); // MIPS: a1 = ctx and f12 = t both pass through untouched

extern "C" Ctx *func_00479180(s16 *id, Ctx *ctx, f32 t) { // MIPS: t arrives in f12 and is passed on
    s32 i = *id;
    if (i >= 0) {
        func_00474568(&ctx->t->items[i], ctx, t);
    }
    return ctx;
}

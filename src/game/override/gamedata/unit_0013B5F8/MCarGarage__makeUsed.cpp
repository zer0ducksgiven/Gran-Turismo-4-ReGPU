#include "types.h"
#include "vspec.h"
#include "campaign.h"

struct VEntry_58 { s16 delta; s16 index; s32 (*fn)(void *); };
struct VObj_58 { char pad0[4]; VEntry_58 *vtbl; };
static inline s32 vcall_58(char *o) {
    VEntry_58 *e = &((VObj_58 *)o)->vtbl[11];
    return e->fn(o + e->delta);
}
extern "C" void func_0013BDC0(void *, void *);
extern "C" s32 func_00147D80(s32);
extern "C" void func_00440FB8(s32, s32, s32, s32);
extern "C" void func_0013BD68(void *, s32);

struct MCarGarage__makeUsed_arg3 {
    char pad0[0x4];
    s32 unk4;
    s32 unk8;
};

/* GT4 port: Z-tune's random used car lots (src/hal/used_lots.cpp, docs/USED-CARS.md). With the card's own number mixed
 * into the lot's seed, each card gets its own paints and mileages; a car in seven has run far more than its years say, and
 * about one in eight comes with parts fitted, which add to its price by what they do for it (gt4_used_price). The parts are fitted as the
 * tune shop fits them (MCarGarage::setParts), and kept as the shop's are once bought (func_0043FA10). Never tyres: they are
 * what events ask for. */
extern "C" void func_00147D08(s32 garage);                   /* MCarGarage::loadPartsInfo: the car's parts at +0x18 */
extern "C" void func_004401C0(s32 car, void *to);            /* MCarGarage::setupPartsBuffer: at +0x30 */
extern "C" long long func_0044A048(void *parts, long long kind, int stage);
extern "C" int func_0044A2E0(void *parts, unsigned kind, int stage); /* a part's price */
extern "C" long long func_00449F58(void *parts);              /* how many */
extern "C" long long func_00449F68(void *parts, int i) throw(); /* the i-th's id: its kind in the high word */
extern "C" int func_00449F80(void *parts, int i);             /* and its stage */
extern "C" void func_00440B50(s32 car, long long part, s32 buffer);
extern "C" s32 func_0043F4C8(s32 car, s32 kind);              /* the stage fitted */
extern "C" void func_0043FA10(void *car);                     /* what is fitted is the car's own */
extern "C" f32 func_001465D8(void *spec);                     /* power (PS), as getCurrentPower */
extern "C" s32 func_00441248(s32 car);                       /* the car's setup */
extern "C" s32 func_00445EE8(s32 setup);                     /* its engine's power in the options' unit, as the lot's list shows it (getCatPs) */
extern "C" f32 func_00146600(void *spec);                     /* torque, as getCurrentTq */
extern "C" s32 func_00445F70(s32 setup);                     /* the list's torque in the options' unit, in hundredths (getCatTq) */
extern "C" void func_00146648(void *spec);                    /* MCarGarage::updateCurrentStatus: power, torque, weight */

namespace {
/* the kinds a used car may come with (the tables' numbers): the engine's, then the chassis's and the body's */
const s32 kKinds[] = { 13 /* NA tune */, 14 /* turbo kit */, 28 /* supercharger */, 15 /* port polish */, 16 /* balance */,
                       18 /* computer */, 19 /* intercooler */, 20 /* muffler */, 3 /* suspension */, 1 /* brakes */,
                       2 /* brake controller */, 24 /* LSD */, 11 /* gearbox */, 21 /* clutch */, 22 /* flywheel */,
                       23 /* propeller shaft */, 8 /* weight reduction */, 6 /* chassis */ };
const s32 kKindCount = sizeof kKinds / sizeof kKinds[0];
inline bool induction(s32 kind) { return kind == 13 || kind == 14 || kind == 28; } /* one of these at most */

struct Rng {
    u32 s;
    u32 next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    u32 below(u32 n) { return n ? next() % n : 0; }
};

void used_parts(s32 garage, s32 car, Rng &r, s32 &add, s32 &tuned, long long *fitted_parts, s32 *fitted_kinds) {
    struct Choice { s32 kind; s32 stages[16]; s32 n; } choices[kKindCount];
    s32 count = 0, i, k, want, full;
    void *parts = (void *)(garage + 0x18);
    add = tuned = 0;
    /* one car in gt4_used_tuned_odds() (8, unless the debug panel changes it) comes with parts */
    if (r.below((u32)gt4_used_tuned_odds()) != 0) return;
    k = (s32)r.below(100);
    full = k >= 95;
    want = k < 60 ? 1 + (s32)r.below(2) : 3 + (s32)r.below(3);
    func_00147D08(garage);
    func_004401C0(car, (void *)(garage + 0x30));
    const s32 n = (s32)func_00449F58(parts);
    for (k = 0; k < kKindCount; k++) {
        const s32 fitted = func_0043F4C8(car, kKinds[k]);
        Choice &c = choices[count];
        c.kind = kKinds[k];
        c.n = 0;
        for (i = 0; i < n && c.n < 16; i++) {
            const long long id = func_00449F68(parts, i);
            const s32 stage = func_00449F80(parts, i);
            if ((s32)(id >> 32) == c.kind && stage > (fitted < 0 ? 0 : fitted) && func_0044A2E0(parts, (unsigned)c.kind, stage) > 0)
                c.stages[c.n++] = stage;
        }
        count += c.n > 0;
    }
    if (full) want = count;
    bool forced = false;
    for (k = 0; k < want && count > 0; k++) {
        const s32 at = (s32)r.below((u32)count);
        Choice c = choices[at];
        choices[at] = choices[--count];
        if (induction(c.kind)) {
            if (forced) { k--; continue; }
            forced = true;
        }
        const s32 stage = full ? c.stages[c.n - 1] : c.stages[r.below((u32)c.n)];
        const long long part = func_0044A048(parts, c.kind, stage);
        if (part == -1) continue;
        func_00440B50(car, part, garage + 0x30);
        if (tuned < 20) { fitted_parts[tuned] = part; fitted_kinds[tuned] = c.kind << 8 | stage; }
        const s32 price = func_0044A2E0(parts, (unsigned)c.kind, stage);
        add += price / 5;
        tuned++;
        gt4_used_fitted(c.kind, stage, (unsigned)part, price);
    }
    if (tuned) func_0043FA10((void *)car);
}
}

extern "C" void MCarGarage__makeUsed(s32 *arg0, void *arg1, s32 arg2, char **arg3) {
    s32 buf0[4];
    s32 v_s4;
    s32 v_s2;
    s32 v_s0;
    if (arg2 > 0) {
        v_s4 = -0x1;
        if (!((arg2 < 0x2))) {
            v_s4 = vcall_58((char *)(((struct MCarGarage__makeUsed_arg3 *)arg3)->unk4));
        }
        v_s2 = -0x1;
        if (!((arg2 < 0x3))) {
            v_s2 = vcall_58((char *)(((struct MCarGarage__makeUsed_arg3 *)arg3)->unk8));
        }
        v_s0 = vcall_58((char *)(*(s32 *)(char *)arg3));
        func_0013BDC0(buf0, arg1);
        const s32 car = func_00147D80(buf0[0]);
        const u32 salt = gt4_used_salt();
        /* GT4 port: a campaign's own offer (a "colour" below -1, src/hal/campaign/dealers.cpp): its paint, mileage and
         * price, and none of the random lots' doing */
        static int offer[4]; /* handed to the host: not on the stack, which may lie above 4 GB */
        if (v_s4 <= -2 && gt4_campaign_used_offer(-2 - v_s4, offer)) {
            func_00440FB8(car, v_s0 + offer[0], offer[1], offer[2] >= 0 ? offer[2] : v_s2);
            gt4_campaign_used_note((void *)car, offer[3]);
        } else if (!salt) {
            func_00440FB8(car, v_s0, v_s4, v_s2);
        } else {
            /* the lot's seed is the week's and the car's place; the true week goes in too, past the hundredth */
            const s32 week = gt4_used_week();
            Rng r = { (u32)v_s0 * 2654435761u ^ salt ^ (u32)(week < 0 ? 0 : week) * 40503u };
            r.s += !r.s;
            r.next();
            const s32 seed = (s32)(r.next() & 0x7FFFFFFF);
            func_00440FB8(car, seed, -1, v_s2); /* a paint of the card's, the mileage by the car's years */
            if (v_s2 < 0 && r.below(7) == 0) { /* a hard life: half as far again and 15,000 to 40,000 km */
                const u32 run = *(u32 *)((char *)car + 0x4A0);
                func_00440FB8(car, seed, -1, (s32)(run + run / 2 + 15000000u + r.below(25000000u)));
            }
            s32 add = 0, tuned = 0;
            long long parts[20];
            s32 kinds[20];
            /* power, torque and weight before and after its parts, for the Parts window and the cards of Rygar Edition's dealer:
             * the power as the car is now, worn, and the list's, which the parts don't change; they give the list's and that with the parts' gain */
            func_00146648((void *)buf0[0]);
            const s32 cat = func_00445EE8(func_00441248(car));
            const f32 ps0 = func_001465D8((void *)buf0[0]);
            const s32 cat_tq = func_00445F70(func_00441248(car));
            const f32 tq0 = func_00146600((void *)buf0[0]);
            const s32 kg0 = *(s32 *)((char *)buf0[0] + 0x174); /* as getCurrentWeight */
            used_parts(buf0[0], car, r, add, tuned, parts, kinds);
            if (tuned) func_00146648((void *)buf0[0]);
            const s32 permille = (s32)r.below(121) - 60; /* the dealer's price, six percent either way */
            gt4_used_note((void *)car, add, permille, tuned < 20 ? tuned : 20, parts, kinds, ps0, func_001465D8((void *)buf0[0]), cat,
                          tq0, func_00146600((void *)buf0[0]), cat_tq, kg0, *(s32 *)((char *)buf0[0] + 0x174));
        }
        func_0013BD68(buf0, 0x2);
    }
}

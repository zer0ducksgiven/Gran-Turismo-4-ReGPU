/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef int s32;
#include "grid_ext.h"

struct Entry {
    char pad0[0x8];
    char x[0x40];
    s32 y;
    char pad4C[0x1C];
};

struct G {
    char pad0[0xD4];
    s32 count;
    Entry e[1];
};

struct List {
    s32 count;
    s32 pad4;
    char **items;
};

struct Self {
    char pad0[0x60];
    List *list;
};

extern G *D_00622F4C;

static inline Entry *entry(G *g, s32 i) { return &g->e[i]; }

extern "C" void func_003C0700(Self *);
extern "C" int gt4_grid_extra_enemy(int k, const char **label, int *colour);
extern "C" int gt4_coop_direct(void); /* hal/coop_net.cpp */
extern "C" int gt4_coop_alive(void);
extern "C" int gt4_coop_guests(void);
extern "C" int gt4_coop_own_id(int cars);
extern "C" const char *gt4_coop_car_code(int id, int cars);
extern "C" void gt4_grid_extra_direct(const char *own, int want);
extern "C" int gt4_direct_racing; /* (func_0010B290) */
extern "C" const char *func_00445350(void *);
extern "C" s32 func_004443A8(void *, void *);
extern "C" s32 func_00445880(void *, s32);

extern "C" void func_00110938(Self *self) {
    s32 i;
    s32 m = D_00622F4C->count + 1;
    List *l = self->list;
    s32 n = l->count;
    if (m < n) n = m;
    i = 1;
    if (i < n) {
        for (;;) {
            char *c = l->items[i] + 0x20;
            func_004443A8(c, entry(D_00622F4C, i)->x);
            func_00445880(c, entry(D_00622F4C, i)->y);
            i++;
            if (i >= n) break;
            l = self->list;
        }
    }
    /* GT4 port: grid > 6 cars: the set-up block has the script's five opponents; entries past the sixth get the
       extra picks MCarData.PickUpEnemyCars kept for them (instead of the race's default enemy for all) */
    if (gt4_grid_on() && n >= GT4_GRID_GAME) {
        const char *label;
        int colour;
        if (gt4_direct_racing) gt4_grid_extra_direct(func_00445350(self->list->items[0] + 0x20), self->list->count - GT4_GRID_GAME);
        for (i = GT4_GRID_GAME; i < self->list->count; i++)
            if (gt4_grid_extra_enemy(i - GT4_GRID_GAME, &label, &colour)) {
                char *c = self->list->items[i] + 0x20;
                func_004443A8(c, (void *)label);
                func_00445880(c, colour);
            }
    }
    /* GT4 port: a race all copies were started into (GT4_DIRECT_RACE): the last cars are the other players'. An
       event's field comes after this (gt4_coop_event_field) */
    if (gt4_coop_direct() && gt4_coop_alive()) {
        const s32 cars = self->list->count, own = gt4_coop_own_id(cars);
        for (i = cars - gt4_coop_guests(); i > 0 && i < cars; i++)
            func_004443A8(self->list->items[i] + 0x20, (void *)gt4_coop_car_code(i == own ? 0 : i, cars));
    }
    func_003C0700(self);
}

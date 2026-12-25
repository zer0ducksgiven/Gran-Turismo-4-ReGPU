/* compiler: ee-gcc2.96-no-strict-aliasing */
/* A computer driver changes to another line of the course: at once, or blending into it. */
#include "rygar.h"
#include "ai_race.h"
struct Obj {
    char pad0[0x1c];
    unsigned char state;
    char pad1[4];
    unsigned char previous;
    char pad2[0xa];
    float blend;
    char pad3[0xb8];
    char *car;
    void *data;
};
extern "C" int func_0046BB48(void *, unsigned);
extern "C" int func_00463C00(Obj *, int) throw();
extern "C" void func_00467AA8(Obj *);
extern "C" int func_00463C28(Obj *self, int state, int immediate) {
    if (gt4_rygar_roll_keeps(self->car, state)) return 0; /* GT4 port */
    state = gt4_ai_line(self->car, state); /* GT4 port: ours keep to the racing line, and pass beside it */
    int next = func_0046BB48(self->data, state);
    if (next == -1) return 0;
    if (immediate == 0) {
        if (state == self->previous) self->blend = 1.0f - self->blend;
        else self->blend = 1.0f;
        int old = self->state;
        self->state = next;
        self->previous = old;
        func_00467AA8(self);
    } else {
        func_00463C00(self, next);
    }
    return 1;
}

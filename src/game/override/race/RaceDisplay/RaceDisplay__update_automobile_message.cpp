/* compiler: ee-gcc2.96-no-strict-aliasing */
/* GT4 port: Rygar Edition: a penalty's reason under the message, and a disqualification's message */
#include "rygar.h"
typedef int s32;
typedef short s16;
typedef float f32;
typedef unsigned char u8;

struct VEnt { s16 delta; s16 idx; void *fn; };
struct Msg { char pad[0x20]; s32 color; };
struct Table { char pad[0x124]; char *name; };
struct Self {
    VEnt *vtbl;
    char pad4[0x228C - 4];
    Msg msg228C;
    char pad22B0[0x22C0 - 0x228C - sizeof(Msg)];
    char osc[1];
};
struct Arg { char pad[0x6FE]; u8 b6fe; };

extern Table *DisplayRText__rtext_ptrs_;
extern "C" s32 func_0035FC80(Arg *) throw();
extern "C" void func_0057DA20(char *, char *, ...);
extern "C" void RaceMessageDisplay__setFont(void *, char *, s32);
extern "C" void Oscillator__setCount(void *, s32, s32);
extern "C" void Oscillator__setCycle(void *, f32, f32);
extern "C" void RaceMessageDisplay__setMessage(void *, char *, f32, f32);
extern char D_006A0470[];

extern "C" void gt4_gearbox_displays(const void *car) throw(); /* runtime/gearbox.c */
extern "C" int gt4_gearbox_message(const void *car, const char **text, const char **under) throw();

extern "C" void RaceDisplay__update_automobile_message(Self *self, Arg *arg) {
    char buf[0x80];
    char *osc = self->osc;
    s32 n = func_0035FC80(arg);
    Msg *m = &self->msg228C;
    const int out = gt4_rygar_display(self, m, arg); /* GT4 port */
    const char *say = 0, *under = 0;
    gt4_gearbox_displays(arg);
    const int gearbox = !out && n <= 0 && gt4_gearbox_message(arg, &say, &under);
    if (gearbox)
        gt4_rygar_under_is(under);
    if (out || gearbox)
        n = 1;
    if (n > 0) {
        if (out)
            func_0057DA20(buf, (char *)"%s", gt4_rygar_say("dq"));
        else if (gearbox)
            func_0057DA20(buf, (char *)"%s", say);
        else
        func_0057DA20(buf, DisplayRText__rtext_ptrs_->name, n);
        RaceMessageDisplay__setFont(m, D_006A0470, 1);
        m->color = gearbox ? 0x80C8C8C8 : 0x800000C8;
        Oscillator__setCount(osc, -1, 1);
        Oscillator__setCycle(osc, 1.0f, 1.0f);
        RaceMessageDisplay__setMessage(m, buf, 0x1.999998p-3f, 0.0f);
    } else {
        VEnt *e = &self->vtbl[28];
        ((void (*)(void *, s32))e->fn)((char *)self + e->delta, arg->b6fe);
    }
}

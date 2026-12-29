/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
/* Whether a car may be drawn: not while the pit crew has it away, nor beside the car whose stop is being shown.
   GT4 port: grid > 6 cars: the crew keeps one flag a car for six (gt4_grid_hide), and the cars past them read what lies
   behind the table as theirs: cars 31 to 42 and 55 to 64 raced, sounded and hit, and were not drawn. They have none. */
struct V { short delta,index; char *(*fn)(void *, int); };
struct Self { char pad[0x64]; V *vt; };
struct Car { char pad[0x544]; unsigned char index; };
struct Arg { char pad[0x18]; Car *car; };
extern "C" int Pitmen__isNotRenderOthersPeriod(void *, int);
extern "C" int RacePS2Base__is_render_pitin_car(Self *self, Arg *arg) {
    V *e = (V *)((char *)self->vt + 0xD0);
    unsigned char i = arg->car->index;
    char *o = e->fn((char *)self + e->delta, 0);
    void *pit = (char *)self + 0x3628;
    if (i < GT4_GRID_GAME && *(int *)((char *)self + i*4 + 0x3664) != 0) return 0;
    int size = 0x19C;
    int period = Pitmen__isNotRenderOthersPeriod(pit, *(short *)(o + *(int *)(o+0x9BC)*size + 0x1C));
    if (period != 0 && *(short *)(o + *(int *)(o+0x9BC)*size + 0x1C) != i) return 0;
    return 1;
}

/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"

struct Event {
    int lap;
    int pad4;
    int time;
    int point;
};
struct Packed {
    unsigned int lap : 4;
    unsigned int point : 4;
    unsigned int time : 10;
    unsigned int lap_hi : 3;
    unsigned int rest : 11;
};
union Word {
    Packed p;
    unsigned int w;
};
extern "C" void RaceDisplayCheckPointEvent__decode(Event *e, unsigned int w) {
    Word u;
    u.w = w;
    e->lap = u.p.lap | (gt4_grid_on() ? (u.p.lap_hi << 4) : 0);
    e->point = u.p.point;
    e->time = u.p.time;
}

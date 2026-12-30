#include "grid_ext.h"

struct Event {
    int lap;
    int pad4;
    int time;
    int point;
};

static inline int clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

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

extern "C" unsigned int RaceDisplayCheckPointEvent__encode(Event *e, int unused, unsigned int w) {
    Word u;
    u.w = w;
    int car = clamp(e->lap, 0, gt4_grid_on() ? GT4_GRID_MAX - 1 : 15);
    u.p.lap = car & 0xF;
    if (gt4_grid_on())
        u.p.lap_hi = (car >> 4) & 7;
    int point = clamp(e->point, 0, 15);
    u.p.point = point;
    int time = clamp(e->time, 0, 999);
    u.p.time = time;
    return u.w;
}

#include "grid_ext.h"

struct Event {
    int lap;
    int pad4;
    float speed;
};

static inline int clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

struct Packed {
    unsigned int lap : 4;
    unsigned int speed : 14;
    unsigned int lap_hi : 3;
    unsigned int rest : 11;
};

union Word {
    Packed p;
    unsigned int w;
};

extern "C" unsigned int RaceDisplaySpeedEvent__encode(Event *e, int unused, unsigned int w) {
    Word u;
    u.w = w;
    int car = clamp(e->lap, 0, gt4_grid_on() ? GT4_GRID_MAX - 1 : 15);
    u.p.lap = car & 0xF;
    if (gt4_grid_on())
        u.p.lap_hi = (car >> 4) & 7;
    int speed = clamp((int)(e->speed * 10.0f), 0, 9999);
    u.p.speed = speed;
    return u.w;
}

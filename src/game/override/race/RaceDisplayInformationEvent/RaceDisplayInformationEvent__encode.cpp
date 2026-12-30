#include "grid_ext.h"
struct Event { int level; int pad; int kind; };
inline int clamp(int x, int lo, int hi) { return x < lo ? lo : (hi < x ? hi : x); }
extern "C" unsigned int RaceDisplayInformationEvent__encode(Event *e, unsigned int flags)
{
    union {
        unsigned int raw;
        struct { unsigned int level : 4; unsigned int kind : 4; unsigned int level_hi : 3; } b;
    } u;
    u.raw = flags;
    int car = clamp(e->level, 0, gt4_grid_on() ? GT4_GRID_MAX - 1 : 15);
    u.b.level = car & 0xF;
    if (gt4_grid_on())
        u.b.level_hi = (car >> 4) & 7;
    u.b.kind = e->kind;
    return u.raw;
}

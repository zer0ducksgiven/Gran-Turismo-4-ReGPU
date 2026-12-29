struct VEntry {
    short delta;
    short index;
    void (*fn)(void *, int, int, int, int);
};
struct Obj {
    char pad0[0x10140];
    char *vtbl;
};
extern "C" int DynamicsConductor__getSpecialStart_Rolling_ByCourse(Obj *o, int, int, int, int);

/* GT4 port: Z-tune's question (runtime/solo_start.c): 0 the course's own start, 1 rolling, 2 standing */
extern "C" int gt4port_start_used;
extern "C" int DynamicsConductor__getCourseType(Obj *);
extern "C" void DynamicsConductorFreeRun__getSpecialStart(Obj *o, int a, int b, int c, int d) {
    if (gt4port_start_used == 2) { /* on the grid, at its first place, as a race from standing (GT4's own other start here rolls too) */
        *(int *)b = *(int *)c = *(int *)d = 0;
        return;
    }
    const int rolls = DynamicsConductor__getSpecialStart_Rolling_ByCourse(o, 0, (int)(b), (int)(c), (int)(d));
    if (!rolls && gt4port_start_used == 1) { /* a course GT4 has no run-up for: as its races get (DynamicsConductor__initialize.cpp) */
        const int type = DynamicsConductor__getCourseType(o), loose = type == 2 || type == 3;
        *(int *)b = 3;
        *(int *)c = loose ? -300 : -400;
        *(int *)d = loose ? 60 : 80;
        return;
    }
    if (!rolls) {
        VEntry *e = (VEntry *)(o->vtbl + 0xF8);
        e->fn((char *)o + e->delta, a, b, c, d);
    }
}

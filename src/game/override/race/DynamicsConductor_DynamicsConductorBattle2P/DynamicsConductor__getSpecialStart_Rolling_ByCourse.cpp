/* The flying start of a time trial from the course's own values: metres before the line, km/h. */
struct Item {
    char pad[0x19];
    unsigned char w;
    unsigned char h;
};

extern "C" int DynamicsConductor__getCourseType(void *o, int id);
extern "C" Item *GetADPsource(void *o, int index, int flags);
extern "C" int gt4_course_cannot_roll(void); /* src/host/events.cpp */

extern "C" int DynamicsConductor__getSpecialStart_Rolling_ByCourse(void *o, int id, int *kind, int *x, int *y) {
    Item *it = GetADPsource(o, DynamicsConductor__getCourseType(o, id), 0);
    int dx = -(it->w * 10);
    int dy = it->h * 5;
    if (dx < 0 && dy > 0) {
        *kind = 3;
        *x = dx;
        *y = dy;
        return 1;
    }
    /* GT4 port: a course without them starts 400 m back at racing speed, and the player gets the car at the line. On a mod's
       track with a hairpin there it hit the wall and never came to the line: from the grid instead, as its races do, the
       player driving. */
    if (gt4_course_cannot_roll()) {
        *kind = *x = *y = 0;
        return 1;
    }
    return 0;
}

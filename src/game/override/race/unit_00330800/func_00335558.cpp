#include "types.h"

struct Race {
    char pad[0x80];
    s32 course;
};

struct Obj {
    char pad[0x6C];
    Race *race;
};

extern "C" void RaceCourse__clearData(s32 arg0);

/* GT4 port: making a photo's file needs the course's memory on the PS2. The game gives back the whole block
 * (func_003C0008), and func_00335580 allocates it again and loads the course; with so little memory it is the same
 * block each time, and the race's own pointers into the course (the smoke, the cones, the flares) stay right. Here
 * there is memory to spare, the course came back somewhere else, and the next frame drew from where it had been.
 * So only the course's data goes and the block stays; the photo has its own 16 MB (GuestRamSizeInit, src/hal/memory.cpp). */
extern "C" void func_00335558(Obj **arg0) {
    Obj *obj = *arg0;
    if (obj != 0 && obj->race->course != 0) {
        RaceCourse__clearData(obj->race->course);
    }
}

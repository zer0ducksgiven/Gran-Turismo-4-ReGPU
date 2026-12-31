#include "types.h"

struct Obj {
    char p0[0xD4];
    s32 fD4;
};

extern char D_00697110[];

extern "C" int func_002208E8(char *dst, unsigned capacity, const char *name, const char *suffix);
extern "C" void func_004AE230(s32 *self, char *path, s32 mode);
extern "C" void free(s32 arg0);
extern "C" s32 func_00578CB0(s32 size);

extern "C" unsigned gt4_course_still_room(const void *archive); /* src/hal/vspec.cpp */
extern "C" void gt4_course_still(void *to, const void *archive);

/* The still pictures of the menus' films (mpeg/main/<name>.ipic), all in one file kept whole: Arcade's courses.
   GT4 port: with the user's Spec II image, its course's too, which the disc's file lacks. */
extern "C" void func_001FD528(Obj *arg0, const char *arg1) {
    char buf[0x80];
    s32 rec[8];
    s32 *out;
    s32 old = arg0->fD4;
    if (old != 0) {
        arg0->fD4 = 0;
        free(old);
    }
    func_002208E8(buf, 0x80, arg1, D_00697110);
    out = rec;
    func_004AE230(out, buf, 1);
    if (out[0] == 0) {
        arg0->fD4 = out[4];
        const unsigned room = out[4] ? gt4_course_still_room((const void *)out[4]) : 0;
        const s32 more = room ? func_00578CB0((s32)room) : 0;
        if (more) {
            gt4_course_still((void *)more, (const void *)out[4]);
            arg0->fD4 = more;
            free(out[4]);
        }
    }
}

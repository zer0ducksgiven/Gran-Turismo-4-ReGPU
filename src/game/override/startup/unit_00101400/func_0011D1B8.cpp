/* Two 'quick' play-mode launchers on the same screen class (inferred from the mode strings): func_0011D1B8 runs "quick-license" and
 * func_0011D270 runs "quick" (that second copy does not judge here; the matched one is func_0011D270.cpp). Each saves and clears the field at +0xF050, raises the busy flag at +0xDC of the object at +0x6C
 * (func_0011D270 also raises +0xF0), sets up the screen with func_003BC5A8 / func_00387EF0 / func_0012BFC0 / func_0012BFD0, starts
 * the mode with func_0010FE40, makes the virtual call in slot 87 and then restores everything. Same set-then-restore bracket as
 * func_00119890 ("quick-practice"). The long list of virtual stubs only reproduces the vtable slot numbering. */
#include "types.h"
#include "rygar.h"
class DB {
public:
public:
    char pad0[0x64];
    void *gt4_vptr; /* GT4 port: gcc 2.9 virtual table pointer */
};
class D : public DB {
public:
    char pad1[0x6C - 0x68];
    char *p6c;
    char pad2[0xF050 - 0x70];
    s32 fF050;
};
extern "C" void func_0010FE40(const char *);
extern "C" void func_0012BFC0(int);
extern "C" void func_0012BFD0(int);
extern "C" void func_00387EF0(void *, int, int);
extern "C" void func_003BC5A8(void *, s32);

/* GT4 port: a circuit's trial has no demonstration on the disc, so behind the menu its race stood still
   in black: it shows the course's introduction instead, as func_0011D270 does for a race without one */
extern "C" char *D_00622F4C;
extern "C" void func_0011D1B8(D *screen) {
    s32 tour = gt4_rygar_ce_kind(D_00622F4C + 0x44) != 0;
    char *session = screen->p6c;
    s32 saved = screen->fF050;
    screen->fF050 = 0;
    *(s32 *)(session + 0xDC) = 1;
    func_003BC5A8(screen, tour);
    func_00387EF0(screen, tour ? 4 : 2, 1);
    func_0012BFC0((int)screen);
    func_0012BFD0(1);
    func_0010FE40("quick-license");
    func_0012BFC0(0);
    ((void (*)(void *))(*(void *const *)(((const char *)(screen)->gt4_vptr + 704) + 4)))((char *)(screen) + *(const short *)((const char *)(screen)->gt4_vptr + 704));
    if (tour)
        func_003BC5A8(screen, 0);
    *(s32 *)(session + 0xDC) = 0;
    screen->fF050 = saved;
}

extern "C" void func_0011D270(D *screen) {
    char *session = screen->p6c;
    s32 saved = screen->fF050;
    screen->fF050 = 0;
    *(s32 *)(session + 0xDC) = 1;
    *(s32 *)(session + 0xF0) = 1;
    func_003BC5A8(screen, 1);
    func_00387EF0(screen, 4, 1);
    func_0012BFC0((int)screen);
    func_0012BFD0(1);
    func_0010FE40("quick");
    func_0012BFC0(0);
    ((void (*)(void *))(*(void *const *)(((const char *)(screen)->gt4_vptr + 704) + 4)))((char *)(screen) + *(const short *)((const char *)(screen)->gt4_vptr + 704));
    func_003BC5A8(screen, 0);
    *(s32 *)(session + 0xF0) = 0;
    *(s32 *)(session + 0xDC) = 0;
    screen->fF050 = saved;
}

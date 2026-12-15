#include "mod_events.h"
#include "vspec.h"
/* GT4 port: the race code is 64-bit (EE $a1, formatted with %016lX, an EE long). The native
   formatter reads a 32-bit long, so the code is printed as two 32-bit halves. */
extern char D_006235A8[];
extern "C" void func_00447378(char *a0);
extern "C" int func_005A5A30(char *str, unsigned int size, const char *fmt, ...);
extern "C" int func_00575E60(int, int);
extern "C" int free(int);
extern "C" void *func_004AE230(void *self, const char *path, int mode);
extern "C" int SPEC_DATABASE__RaceSpec__loadEnemyInfo(char *arg0, long long code) {
    int obj[8];
    char buf[0x100];
    func_00447378(arg0);
    func_005A5A30(buf, sizeof buf, "%sRACES/%08X%08X", D_006235A8 + 8, (unsigned)(code >> 32),
                  gt4_vspec_file_key((unsigned)(code >> 32), (unsigned)code)); /* a new event's file is its source's */
    func_004AE230(obj, buf, 1);
    if (obj[0] == 9)
        return 0;
    if (int n = (unsigned)(code >> 32) == 35 ? gt4_modevent_pool((unsigned)code, 0) : 0) { /* a mod event's own opponents */
        int p = func_00575E60(0x40, n);
        gt4_modevent_pool((unsigned)code, (void *)p);
        free(obj[4]);
        obj[4] = p;
    }
    *(int *)(arg0 + 0xA8) = obj[4];
    return 1;
}

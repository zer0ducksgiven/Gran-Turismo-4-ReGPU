#include "types.h"
#define NULL 0
void *memcpy(void *, const void *, unsigned int);

void func_0049CE68();                            /* extern */
s32 gt4_external_texset(s32 slot, s32 set);

extern void *D_008465F0;

/* GT4 port: callers pass a stack descriptor here too; see ModelSet2__registerExternalTexSet */
void func_004568C0(void *arg0) {
    arg0 = (void *)gt4_external_texset(0, (s32)arg0);
    func_0049CE68(arg0);
    D_008465F0 = arg0;
}

#include "types.h"
void *memcpy(void *, const void *, unsigned int);

s32 func_0047BA10(void *, int);                      /* extern */
s32 func_00484A70(s32, int);                         /* extern */

struct func_00477D98_arg0 {
    s32 unk0;
    s32 unk4;
};

void func_00477D98(void *arg0, int gt4_p1) {
    s32 temp_v1;

    temp_v1 = ((struct func_00477D98_arg0 *)arg0)->unk0;
    switch (temp_v1) {                              /* irregular */
    case 7:
        func_00484A70(((struct func_00477D98_arg0 *)arg0)->unk4, gt4_p1);
        return;
    case 10:
        func_0047BA10(arg0 + 4, gt4_p1);
        return;
    }
}

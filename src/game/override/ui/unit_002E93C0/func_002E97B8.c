#include "types.h"
void *memcpy(void *, const void *, unsigned int);

float mWidget__getWindowW();                            /* extern */
float mWidget__getWindowH();                            /* extern */

struct func_002E97B8_arg0 {
    char pad0[0xC4];
    s32 unkC4;
};

float func_002E97B8(struct func_002E97B8_arg0 *arg0) {
    if (arg0->unkC4 != 0) {
        return mWidget__getWindowH(arg0);
        
    }
    return mWidget__getWindowW(arg0);
}

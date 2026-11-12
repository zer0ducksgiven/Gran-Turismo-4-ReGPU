#include "types.h"
void *memcpy(void *, const void *, unsigned int);

float mWidget__getWindowW();                            /* extern */
float mWidget__getWindowH();                            /* extern */

struct func_002B1FB8_arg0 {
    char pad0[0xB0];
    s32 unkB0;
};

float func_002B1FB8(struct func_002B1FB8_arg0 *arg0) {
    if (arg0->unkB0 == 0) {
        return mWidget__getWindowH(arg0);
        
    }
    return mWidget__getWindowW(arg0);
}

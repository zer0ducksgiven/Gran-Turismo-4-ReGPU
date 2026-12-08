#include "types.h"
#include "grid_ext.h"

/* GT4 port: grid > 6 cars: the per-car 16-byte records at +0xCA58 (six, right before the push records) past six
   are overflow storage */
extern "C" char *func_005F4F40(char *arg0, s32 arg1) {
    return (char *)gt4_grid_slot(arg0, 0xCA58, 0x10, arg1);
}

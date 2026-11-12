/* GT4 port override: m2c dropped the argument passed straight through in $a0 to func_00579780
 * (date -> day number), and the 64-bit result of the tail call to func_00579BA0. */
#include "types.h"

s32 func_00579780(s32 date);
s32 func_00579A48(s32 time);
s64 func_00579BA0(s32 days, s32 seconds);

s64 func_00579B60(s32 arg0) {
    s32 days = func_00579780(arg0);
    return func_00579BA0(days, func_00579A48(arg0 + 4));
}

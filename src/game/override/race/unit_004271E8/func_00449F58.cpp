#include "types.h"
struct Obj { s64 f0; s32 f8; s32 fC; };

/* How many parts the car's list has. GT4 port: a car with no list (func_00449E10 found no file, or no such car) has none;
 * some callers take no notice of func_00449E10's answer, and the race load of an imported Spec II car closed here */
extern "C" s64 func_00449F58(Obj *o) {
    return o->f8 ? *(const s64 *)(__UINTPTR_TYPE__)(unsigned)o->f8 : 0;
}

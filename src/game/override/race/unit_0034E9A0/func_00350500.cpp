#include "types.h"

extern "C" float func_00350468(s32 arg0, void *arg1, s32 arg2, s32 arg3, s32 arg4);

/* Port: the EE returns func_00350468's float through untouched ($f0). As a void the recompiled
   race sound update (0x3B5E80) kept a stale $f0, the surface factor of the gravel noise, so it
   played on every frame from the start of a race and piled up into clipping. */
extern "C" float func_00350500(s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    s32 local[4];
    return func_00350468(arg0, local, arg1, arg2, arg3);
}

#include "mod_events.h"
typedef int s32;

extern "C" s32 func_004ACE58(s32 arg0, s32 arg1);

/* GT4 port: a file named after a mod event (its flyer) is its base event's (src/hal/mod_events.cpp) */
extern "C" s32 func_004AE1F8(s32 arg0, s32 arg1) {
    return func_004ACE58(arg1 ? (s32)gt4_modevent_path((const char *)arg1) : arg1, arg0);
}

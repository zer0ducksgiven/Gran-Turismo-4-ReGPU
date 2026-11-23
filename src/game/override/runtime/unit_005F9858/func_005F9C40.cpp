#include "types.h"

extern "C" void RaceMessageDisplay__setMessage(s32 arg0, char *msg, f32 arg1, f32 arg2);

// MIPS: a1 is untouched (our own second parameter = the message string, read by the callee); f12 = f13 = 0.0
extern "C" void func_005F9C40(s32 arg0, char *msg) {
    RaceMessageDisplay__setMessage(arg0 + 0x3C, msg, 0.0f, 0.0f);
}

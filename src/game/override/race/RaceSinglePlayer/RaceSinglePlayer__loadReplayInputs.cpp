#include "types.h"
/* port: notes the replay's physics rate (func_0034DB30.cpp) */

extern "C" void AutomobileControlRecord__Manager__load(s32 arg0, s32 arg1, s32 arg2);
extern "C" void gt4port_replay_rate_load(const char *replay) throw();

extern "C" void RaceSinglePlayer__loadReplayInputs(s32 arg0, s32 arg1) {
    gt4port_replay_rate_load((const char *)arg1);
    AutomobileControlRecord__Manager__load(arg0 + 0x124A0, arg1 + 0x1AA4, 1);
}

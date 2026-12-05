#include "types.h"
/* port: tags the replay with its physics rate (func_0034DB30.cpp) */

struct Obj {
    char pad[0x1AA0];
    s32 unk1AA0;
};

extern "C" void AutomobileControlRecord__Manager__save(s32 arg0, struct Obj *arg1, s32 arg2);
extern "C" void gt4port_replay_rate_save(char *replay) throw();

extern "C" void RaceSinglePlayer__saveReplayInputs(s32 arg0, struct Obj *arg1) {
    gt4port_replay_rate_save((char *)arg1);
    arg1->unk1AA0 = 1;
    AutomobileControlRecord__Manager__save(arg0 + 0x124A0, arg1, 1);
}

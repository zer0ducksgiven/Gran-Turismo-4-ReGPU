#include "types.h"
/* port: notes the demo's physics rate (func_0034DB30.cpp) */
void AutomobileControlRecord__Manager__load(char *a, char *b, s32 c);
void gt4port_replay_rate_load(const char *replay);
void RaceSolitaire__loadDemoInputs(char *arg0, char *arg1) {
    char *s = arg0 + 0xE48C;
    gt4port_replay_rate_load(arg1);
    AutomobileControlRecord__Manager__load(arg0 + 0xE560, arg1 + 0x1AA4, 1);
    *(s32 *)(s + 0x1D0) = 0;
}

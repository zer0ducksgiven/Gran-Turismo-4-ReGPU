/* port: the gear shown also goes to the wheel's H-shifter (src/host/wheel.cpp), which shifts until it is the lever's */
#include "types.h"
#include "gt4/RaceOnboardPanel.h"
extern "C" void gt4_wheel_gear_shown(int gear);
extern "C" void RaceOnboardPanel__setGear(struct RaceOnboardPanel *a0, s8 a1) {
    a0->unkA74 = a1;
    gt4_wheel_gear_shown(a1);
}

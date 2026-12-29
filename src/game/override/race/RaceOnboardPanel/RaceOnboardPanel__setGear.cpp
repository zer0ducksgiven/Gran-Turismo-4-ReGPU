/* port: the gear shown also goes to the wheel's H-shifter (src/host/wheel.cpp), which shifts until it is the lever's */
#include "types.h"
#include "gt4/RaceOnboardPanel.h"
extern "C" void gt4_wheel_gear_shown(int gear);
extern "C" int gt4_gearbox_shown(int gear); /* runtime/gearbox.c: "N" in a car driven with its real gearbox */
extern "C" void RaceOnboardPanel__setGear(struct RaceOnboardPanel *a0, s8 a1) {
    a0->unkA74 = gt4_gearbox_shown(a1);
    gt4_wheel_gear_shown(a1);
}

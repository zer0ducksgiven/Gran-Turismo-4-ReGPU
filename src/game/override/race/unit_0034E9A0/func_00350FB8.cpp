/* GT4 port: the driver-operated clutch (gt4port_clutch.h, gt4.ini wheel_clutch_sim). func_00350FB8 is the game's own
 * rule for its clutch state byte (+0x522: 0 open, 1 locked, 2 slipping, 3 a gear change), run at the start of every
 * physics tick (func_003511A0). For the human-driven car with a pedal bound, the pedal decides that state here
 * instead (gt4_clutch_state); every other car, and the human car without a pedal, takes the game's own rule below
 * unchanged. Everything the port adds is marked "port:". */
#include "types.h"
#include "gt4port_clutch.h"
extern "C" float func_00350E28(void *);
extern "C" int func_003F1F98(void *);
extern "C" int func_003F1F78(void *);
extern "C" int func_003F1F88(void *);
extern "C" int func_00368398(void *);

struct Inner { char pad[0x2C]; u16 u2C; };
struct Obj0 { char pad[0x10]; char *p10; };
struct S {
    char pad0[0x440];
    u8 b440;                 /* port: the player number */
    char pad0b;
    u8 b442;
    char pad1[0x466 - 0x443];
    signed char b466;
    u8 b467;
    char pad2[0x494 - 0x468];
    float f494;
    char pad3[0x4BA - 0x498];
    u16 h4BA;                /* port: the start's hold (func_00348368 opens the game's clutch while it or +0x4BC is set) */
    u8 b4BC;
    char pad3b[0x4E8 - 0x4BD];
    float f4E8, f4EC;        /* port: full-throttle torque at the engine's speed, friction torque */
    char pad4[0x4FA - 0x4F0];
    s16 s4FA;
    float f4FC;
    char pad5[0x50C - 0x500];
    float f50C, f510, f514;
    char pad6[0x520 - 0x518];
    u8 b520;
    char pad7;
    u8 b522;
    char pad8[0x53C - 0x523];
    float f53C;
};

/* port: a gearbox the pedal can work: not a stepless, one-speed, hybrid or electric one (the pedal's clutch is the
   plain gearbox's) */
static int gt4port_pedal_gearbox(char *gear)
{
    return gear[0] != 7 && gear[0x13] != 4 && !func_003F1F98(gear) && !func_003F1F78(gear) &&
           !func_003F1F88(gear) && !func_00368398(gear);
}

extern "C" void func_00350FB8(char *self) {
    S *s = (S *)(self + 0x104);
    Inner *a0 = (Inner *)(*(char **)(self + 0x10) + 0x234);
    /* port: the pedal decides the state of the human-driven car's clutch (this tick's decision is kept in
       gt4port_clutch for func_0036D818 and func_003519B8) */
    int pedal = 0;
    if (gt4port_clutch.live && s->b466 == 0 && s->b467 == 0 && s->b440 == 0) {
        gt4port_clutch.car = self;
        gt4port_clutch.serial = gt4port_phys_serial;
        gt4port_clutch.active = 0;
        float e = gt4_wheel_clutch();
        const int held = s->h4BA != 0 || s->b4BC != 0; /* the start's hold: the game's clutch is open, so is this */
        if (e >= 0.0f && held)
            e = 0.0f;
        if (e >= 0.0f && s->b442 != 0 && s->b442 != 2 && gt4port_pedal_gearbox((char *)a0)) {
            const int idle = *(u16 *)(*(char **)(self + 0x10) + 0x202); /* Engine.minRpm */
            const float cap = gt4_clutch_capacity(e, s->f4E8);
            const float te = gt4_clutch_engine_torque(s->f494, s->f4E8, s->f4EC);
            s->b522 = gt4_clutch_state(s->b522, e, cap, te, s->s4FA, idle);
            gt4port_clutch.active = 1;
            gt4port_clutch.engage = e;
            pedal = 1;
        }
    }
    if (!pedal)
    switch (s->b522) {
    case 0:
        if (s->f514 != 0.0f) {
            float f = s->f53C;
            if ((f > 0x1.638e36p+1f && s->b520 != 0) || (f < -0x1.638e36p+1f && s->b520 == 0)) {
                if (s->f494 > 0.25f) s->b522 = 2;
            } else {
                if (a0->u2C < s->s4FA) s->b522 = 2;
                else s->f514 = 0.0f;
            }
        }
        break;
    case 1:
        if (s->f514 == 0.0f) {
            s->b522 = 0;
        } else if (func_003F1F98(a0)) {
            s->f510 = func_00350E28(self);
        }
        break;
    }
    if ((u8)(s->b522 - 2) < 2) {
        u8 v = 0;
        if (s->b466 != 1 && s->b467 == 0) v = s->b442;
        s->f50C = s->f4FC;
        float r = func_00350E28(self);
        s->f510 = r;
        if (v != 3 && v != 6 && s->b522 == 3) {
            if (r < s->f50C) {
                s->f494 = 0.0f;
                return;
            }
            s->f494 = 1.0f;
        }
    }
}

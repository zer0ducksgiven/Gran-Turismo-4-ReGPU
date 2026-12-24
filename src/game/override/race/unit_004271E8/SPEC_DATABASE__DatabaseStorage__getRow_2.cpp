#include "types.h"
#include "vspec.h"

struct func_00443F00_a0 {
    char pad[0x134];
    s32 items[1];
};

extern "C" s32 SPEC_DATABASE__DatabaseTable__getRow(s32, s32, s32);
extern "C" int gt4port_disc_cars;

/* GT4 port: Vspec's car changes are in the tables; a replay from before them reads the disc's numbers instead
   (gt4port_disc_cars: func_0034DB30.cpp, src/hal/vspec.cpp) */
extern "C" s32 SPEC_DATABASE__DatabaseStorage__getRow_2(struct func_00443F00_a0 *self, s32 arg1, s32 idx, s32 arg3) {
    s32 p;
    s32 result = 0;
    /* GT4 port: a car that isn't in the tables (Spec II's, without its data) leaves its caller a part's number that was
       never read, table and all */
    if ((unsigned)idx >= 0x2Bu) {
        return result;
    }
    p = self->items[idx];
    if (p == 0) {
        return result;
    }
    result = SPEC_DATABASE__DatabaseTable__getRow(p, arg1, arg3);
    if (gt4port_disc_cars && (idx == 6 || idx == 7 || idx == 10 || idx == 12)) {
        gt4_vspec_disc_car_row((unsigned)idx, (unsigned)arg1, (void *)arg3);
    }
    if (idx == 35 && result) {
        gt4_vspec_race_row((unsigned)arg1, (void *)arg3);
    }
    return result;
}

#include "types.h"
#include "vspec.h"

struct func_00443F00_a0 {
    char pad[0x134];
    s32 items[1];
};

extern "C" s32 SPEC_DATABASE__DatabaseTable__getRow(s32, s32, s32);
extern "C" int gt4port_disc_cars;

/* GT4 port: a row that is not there (an imported Spec II car or part in a save, without its disc or specii_cars.bin) left
 * the caller's buffer as it was, and many callers never look at the answer: the game closed on what was in it. Such a car
 * reads as a small stock car and such a part as its table's first, and the answer still says "not there", so a caller
 * that does look behaves as before. Only the reading: the save keeps its own ids, and is itself again with the image. */
extern "C" int SPEC_DATABASE__DatabaseStorage__IsExistID(int storage, long long id);
extern "C" void SPEC_DATABASE__DatabaseTable__getRowN(s32 table, int index, s32 row);
extern "C" long long func_00443E00(void *db, int name, int table);

/* The stand-in car's key; 0: these tables have it not */
static s32 stand(void *db) {
    static const char label[] = "crx_15i_83";
    const long long id = func_00443E00(db, (int)label, 0);
    return id == -1 ? 0 : (s32)id;
}
/* a car (table 0) that has no row */
extern "C" int gt4_car_missing(void *db, long long id) {
    if (id == -1 || !(s32)id || (id >> 32) != 0) return 0;
    return !SPEC_DATABASE__DatabaseStorage__IsExistID((int)db, id) && stand(db) != 0;
}
extern "C" long long gt4_stand_car(void *db) { return (u32)stand(db); }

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
    /* (the car and its parts: tables 0 to 28. A wheel with no row has its own handling, func_00446ED8) */
    if (idx <= 28 && arg1 != 0 && arg1 != -1 &&
        !SPEC_DATABASE__DatabaseStorage__IsExistID((int)self, ((long long)idx << 32) | (u32)arg1)) {
        if (idx != 0) {
            SPEC_DATABASE__DatabaseTable__getRowN(p, 0, arg3);
        } else if (stand(self)) {
            SPEC_DATABASE__DatabaseTable__getRow(p, stand(self), arg3);
        }
        return 0;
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

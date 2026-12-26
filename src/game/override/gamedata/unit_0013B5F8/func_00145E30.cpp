/* The name of the car a handle holds. Port: a car that is not in the tables (a Spec II car in a save, without its disc)
 * gives no name: it reads as a stock car elsewhere (SPEC_DATABASE__DatabaseStorage__getRow_2), which is not its name. */
#include "types.h"

extern char D_006235A8[];
extern "C" s32 func_00441248(s32 a);
extern "C" s32 func_004459B0(s32 a);
extern "C" int gt4_car_missing(void *db, long long id);

extern "C" s32 func_00145E30(void *self) {
    static char none[1];
    const s32 car = func_00441248(*(s32 *)((char *)self + 0x14));
    const s32 name = gt4_car_missing(D_006235A8, *(long long *)(__UINTPTR_TYPE__)car) ? 0 : func_004459B0(car);
    return name != 0 ? name : (s32)(__UINTPTR_TYPE__)none;
}

#include "types.h"
/* Row ids keep their upper 32-bit database tag through the lookup chain. */
extern "C" int func_00448A58(long long rowId, void *buf);
extern char D_006235A8[];
extern "C" int gt4_car_missing(void *db, long long id);

struct Dest {
    long long f0;
    long long f8;
    long long f10;
};

/* A car's GENERIC_CAR row. GT4 port: of a car that is not in the tables (an imported Spec II car without its disc) the
 * stand-in's (getRow_2 has put it in buf), still answering "not there". Callers that take no notice of the answer read
 * what was on the stack: a new car's wear came out locked or not by chance, and the save kept it */
extern "C" int func_00448820(long long rowId, Dest *dest) {
    long long buf[3];
    const int found = func_00448A58(rowId, buf) != 0;
    if (found || gt4_car_missing(D_006235A8, rowId)) {
        dest->f0 = buf[0];
        dest->f8 = buf[1];
        dest->f10 = buf[2];
    }
    return found;
}

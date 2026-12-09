#include "types.h"

/* Championship points for a finishing place: 10, 6, 4, 3, 2, 1 from the table at 0x6A6EF0.
 * GT4 port: grid > 6 cars: places past the sixth score nothing (the EE read on past the table, whose
 * next ten bytes happen to be 0) */
extern "C" int func_00447598(void *arg0, int rank) { s8 gt4_narrow_ret; /* GT4 port: returns the whole register, as the EE code does */
#define return return gt4_narrow_ret =
    (void)arg0;
    if ((unsigned)rank >= 6) return 0;
    return *(s8 *)(0x6A6EF0 + rank); /* guest RAM is mapped at its own addresses */
#undef return
}

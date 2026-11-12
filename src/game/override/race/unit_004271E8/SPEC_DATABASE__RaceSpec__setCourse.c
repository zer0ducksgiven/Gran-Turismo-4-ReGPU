#include "types.h"
extern char D_006235A8[];
s32 SPEC_DATABASE__DatabaseStorage__IsExistID(char *a, s64 id);
s32 SPEC_DATABASE__RaceSpec__setCourse(char *arg0, s64 arg1) {
    if (SPEC_DATABASE__DatabaseStorage__IsExistID(D_006235A8, arg1) == 0) return 0;
    *(s64 *)(arg0 + 0xA0) = arg1;
    return 1;
}

#include "types.h"

extern s32 GT4Model__BinStreamBase__get(...);

u8 GT4Model__BinStreamReader__read8u(int gt4_a0) {
    return (u8)GT4Model__BinStreamBase__get(gt4_a0);
}

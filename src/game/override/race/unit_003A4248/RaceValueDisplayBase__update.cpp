#include "types.h"

struct RaceValueDisplay;

extern "C" float AutomaticFader__update(RaceValueDisplay *arg0, float arg1);

extern "C" float RaceValueDisplayBase__update(char *arg0) {
    return AutomaticFader__update((RaceValueDisplay *)(arg0 + 0x28), 0.016666667f);
}

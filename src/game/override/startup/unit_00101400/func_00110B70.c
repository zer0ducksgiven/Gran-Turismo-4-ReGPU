/* Arcade races and time trials: the driving aids a race's settings page starts with, from the save's ASM and TCS
   options (0 none, 1 TCS, 2 both; func_00110B90 is the way back). */
/* GT4 port: the driving aids option goes before the save's, whose aids are on in every new save. The page shows
   the option's choice, and the player can still pick another for the race. */
#include "race_options.h"

int func_00110B70(int a, int b) {
    if (gt4_driving_aids() != 0) return gt4_driving_aids() == 1;
    if (a) { if (b) return 2; }
    return b != 0;
}

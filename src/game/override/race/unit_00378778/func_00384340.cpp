/* Whether a race camera may show a car: not one it is inside of (func_00378F28 finds which those are). A virtual
 * function: the first argument is the camera, the car's number is at +0x14 of the third. Five camera classes have it.
 * GT4 port: grid > 6 cars: the camera's own table has six (gt4_grid_in_view). */
#include "grid_ext.h"

struct Entry {
    char pad[0x14];
    int car;
};

extern "C" int func_00384340(void *camera, int unused, struct Entry *entry) {
    return *gt4_grid_in_view(camera, entry->car) == 0;
}

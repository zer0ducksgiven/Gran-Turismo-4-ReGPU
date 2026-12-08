/* Field +0x2C of the car's push record (0x30 each at +0xCAB8). GT4 port: grid > 6 cars: past six, overflow */
#include "grid_ext.h"
float func_0034A888(char *t) {
    char *b = (char *)gt4_grid_slot(*(void **)(t + 4), 0xCAB8, 0x30, *(unsigned char *)(t + 0x544));
    return *(float *)(b + 0x2C);
}

/* Queues command 2 for the car (events A, a byte at +0xF910 + 4 a car). GT4 port: grid > 6 cars: past six the
   events are overflow storage */
#include "grid_ext.h"
void func_0035BFC0(void *arg0) {
    char *car = (char *)arg0;
    *(signed char *)gt4_grid_slot(*(void **)(car + 4), 0xF910, 4, *(unsigned char *)(car + 0x544)) = 2;
}

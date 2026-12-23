/* The car's model gets its paint. GT4 port: one of the player's own (paints.h) by its number in all of them */
#include "types.h"
struct VEntry { s16 delta, index; void (*fn)(void *, s32); };
s32 SPEC_DATABASE__CarEquipments__getVariationOrder(void *);
int gt4_paint_number(unsigned long long variation, int order);

void RaceEntryCar__updateBodyColor(char *self) {
    char *model = *(char **)(self + 0x2880);
    struct VEntry *e = (struct VEntry *)(*(char **)(model + 8) + 0x30);
    e->fn(model + e->delta, gt4_paint_number(*(unsigned long long *)(self + 0x30), SPEC_DATABASE__CarEquipments__getVariationOrder(self + 0x20)));
}

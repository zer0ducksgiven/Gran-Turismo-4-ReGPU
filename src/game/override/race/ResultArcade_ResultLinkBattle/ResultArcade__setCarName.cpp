/* compiler: ee-gcc2.96-no-strict-aliasing */
/* port: on the EE (0x3DFBC8) the race entry arrives in a2 and stays there for the virtual call
   (slot 10: ResultArcade__setCarName_2 / ResultLinkBattle__virtual_09, which copy the name from
   the entry's +0x350C). The decomp took only (self, index), so natively the setter read a stray
   pointer and the results screen's car column had no names. The entry is passed on. */
#include "grid_ext.h"
struct Entry { short delta; short index; void (*fn)(void *, char *, void *); };
struct Row { char pad[0x3C]; char text[0x80]; int dirty; };
struct Result { char pad[0xC]; Entry *vtbl; char pad10[0x50]; Row rows[6]; };
extern "C" void ResultArcade__setCarName(Result *self, int index, void *entry) {
    if (gt4_grid_on() && index >= GT4_GRID_GAME) return; /* GT4 port: grid > 6 cars: only 6 result rows */
    Entry *e = self->vtbl + 10;
    e->fn((char *)self + e->delta, self->rows[index].text, entry);
    self->rows[index].dirty = 1;
}

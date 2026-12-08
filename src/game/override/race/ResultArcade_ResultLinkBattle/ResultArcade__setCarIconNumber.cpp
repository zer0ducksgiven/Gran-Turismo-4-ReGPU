#include "grid_ext.h"
struct E { char pad[0x68]; int value; char p[0x54]; };
struct T { int flag; char p[0xbc]; };
union S { E entries[2]; struct { char pad[0x11c]; T entries[2]; } tail; };
/* GT4 port: kept C++-linkage as in the decomp: the live copy is the MIPS recomp one (extern "C" here could clash with it); callers already pass rows < 6 */
void ResultArcade__setCarIconNumber(S *s,int n,int v) {
    if (gt4_grid_on() && n >= GT4_GRID_GAME) return; /* GT4 port: grid > 6 cars: only 6 result rows */
    s->entries[n].value=v; s->tail.entries[n].flag=1; }

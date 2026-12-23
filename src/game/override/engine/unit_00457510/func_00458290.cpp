/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "paints.h"
struct Block { int offset; unsigned int size; char data[1]; };
struct Header {
    int a;
    Header *self;
    char pad8[8];
    unsigned short rows,cols;
    char pad14[12];
    Block *blocks[1];
};
extern "C" void *func_005A4724(void *, const void *, unsigned);
/* A paint put on a set: its patches copied over it. GT4 port: a number from GT4_PAINT_OWN on is the player's own paint,
   with the number of the paint whose finish it has above it (func_00452FA0 puts its colour on the body) */
extern "C" void func_00458290(Header *h, char *dst, int row) {
    if(h != h->self) return;
    if(row >= GT4_PAINT_OWN) row >>= 16;
    if(row < 0 || row >= h->rows) return;
    Block **p = &h->blocks[row*h->cols];
    for(int i=0; i<h->cols; i++) {
        Block *b=*p++;
        if(b) func_005A4724(dst+b->offset,b->data,b->size);
    }
}

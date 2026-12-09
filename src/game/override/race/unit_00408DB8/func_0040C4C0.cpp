#include "grid_ext.h"
struct Node { char pad[0x10]; Node *next; int value; };
struct List { char pad[0x14]; Node *first; };
struct Src { char pad[0x60]; List *list; };
extern "C" void ResultArcade__setCarName(void *ctx, int i, Node *n);
extern "C" void ResultArcade__setCarIconNumber(void *ctx, int i, int v);
extern "C" int func_003E0718(void *ctx, Src *s);
/* The results' car names and icons in list order. GT4 port: grid > 6 cars: six rows; a player past the
   sixth takes the last (gt4_grid_row) */
extern "C" void func_0040C4C0(void *ctx, Src *s)
{
    int i = 0;
    int player = func_003E0718(ctx, s);
    for (Node *n = s->list->first; n; n = n->next) {
        int row = gt4_grid_row(i, player);
        if (row >= 0) {
            ResultArcade__setCarName(ctx, row, n);
            ResultArcade__setCarIconNumber(ctx, row, n->value);
        }
        i++;
    }
}

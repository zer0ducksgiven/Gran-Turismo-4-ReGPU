#include "types.h"

struct Node {
    char pad[0x3444];
    union {
        s32 val;
        void *any;
    } u;
};

struct Tab {
    s32 count;
    char pad[0x4];
    Node **ent;
};

struct Top {
    char pad[0x60];
    Tab *tab;
};

/* Each entry's grid place from its driver slot. GT4 port: grid > 6 cars: every entry (6 in the game) */
extern "C" void func_003EE7C0(char *arg0, Top *arg1) {
    Top *t1 = arg1;
    char *t0 = arg0 + 0x2FC;
    s32 n = t1->tab->count;
    s32 i;
    for (i = 0; i < n; i++) {
        s32 v = *(s32 *)t0;
        t0 += 0x188;
        Node *n = *(Node **)((char *)t1->tab->ent + i * 4);
        n->u.val = v;
    }
}

struct VEntry {
    short delta;
    short index;
    void (*fn)(void *, int);
};

struct Target {
    char pad0[0xC];
    VEntry *vtbl;
};

struct Obj {
    char pad0[0x10];
    void *table;
};

extern "C" Target *func_00436F20(void *table, int a, int b);

extern "C" void gt4_layout_touched(void); /* GT4 port */
extern "C" void func_0018FD00(Obj *o, int value, int a, int b) {
    gt4_layout_touched(); /* GT4 port: another kind of set-up, with its own buttons: into gt4.ini too (pad_layout.c) */
    Target *t = func_00436F20(o->table, a, b);
    VEntry *e = &t->vtbl[3];
    e->fn((char *)t + e->delta, value);
}

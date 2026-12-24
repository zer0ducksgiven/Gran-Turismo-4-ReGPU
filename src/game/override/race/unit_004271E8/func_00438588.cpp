struct VEntry {
    short delta;
    short index;
    int (*fn)(void *self, int button, int function);
};

/* (written out: a class's vtable is after its members in GT4's compiler, and before them in ours) */
struct Obj {
    int m0;
    int table;
    int m8;
    VEntry *vtbl;
};

extern "C" int func_00438340(int table, int key);
extern "C" void gt4_layout_touched(void); /* GT4 port */

extern "C" int func_00438588(Obj *self, int key, int arg)
{
    gt4_layout_touched(); /* GT4 port: a button given another function: into gt4.ini too (pad_layout.c) */
    VEntry *e = &self->vtbl[9];
    return e->fn((char *)self + e->delta, func_00438340(self->table, key), arg);
}

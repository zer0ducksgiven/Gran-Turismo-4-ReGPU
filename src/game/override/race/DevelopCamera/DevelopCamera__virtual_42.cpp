struct E { short adjust, pad; int (*call)(void *, int); };
struct Slot { char pad[0x130]; int state; char tail[0x68]; inline int get() const { return state; } };
struct S {
    E *table;
    char pad[0xC];
    Slot slots[5];
    char pad8[0x9BC - 0x10 - 5 * sizeof(Slot)];
    int index;
};
extern "C" int DevelopCamera__virtual_42(S *s) {
    int index = s->index;
    Slot *slot = &s->slots[index];
    E *e = s->table + 42;
    /* GT4 port: the call was declared as returning a class with a destructor, which gcc 2.96 returned in a
       register but clang returns through a hidden first argument: the callee took that for the camera and
       read a mode at a random address (a crash, or no course introduction behind a menu) */
    int mode = e->call((char *)s + e->adjust, index);
    int result = 1;
    if ((mode ^ 5) == 0) {
        result = slot->get() == -2;
    }
    return result;
}

/* compiler: ee-gcc2.96-no-strict-aliasing */
#include "grid_ext.h"
struct VEntry { short delta,index; int (*fn)(void *); };
struct Sub { char pad[0xf8f0]; signed char entries[2]; };
struct Obj { char pad[8]; Sub sub; char pad2[0x844]; char *vt; };
extern "C" int func_0034C190(Obj *, int);
extern "C" void func_003F1790() throw();
extern "C" void func_003F1890(Obj *, int) throw();
static inline int check(Obj *o) {
    VEntry *e = (VEntry *)(o->vt + 0x30);
    return e->fn((char *)o + e->delta);
}
static inline void request(Obj *o,int index,int command,int value) {
    /* GT4 port: grid > 6 cars: the 4-byte queue entries (at +0xF8F8) past the game's six are overflow storage */
    signed char *ent = (signed char *)gt4_grid_slot(o, 0xF8F8, 4, index);

    ent[0] = command;
    ent[1] = value;
}
extern "C" int func_003F1BD8(Obj *o, int command, int index, int value) {
    if ((unsigned)(command - 1) >= 10) return -1;
    if (command == 1) { func_003F1790(); return 0; }
    if (command == 2) { func_003F1890(o,index); return 0; }
    if (command == 3) return *((unsigned char *)o + 0xcbe0) == 1;
    if (index < 0 || index >= *(int *)((char *)o + 0xf8a0)) return -1;
    int result = 0;
    char *car = (char *)func_0034C190(o,index);
    char *state = car + 0x14;
    char *body = car + 0x104;
    switch(command) {
    case 4:
        if (value < 0) result = -1;
        else if (value >= 5) result = -1;
        else if (*(unsigned char *)(state+0x6d) != value) {
            request(o,index,command,value); result=1;
        }
        break;
    case 5:
        result = -1;
        if (check(o) == 0) { request(o,index,command,value); result=1; }
        break;
    case 6:
        if (*((unsigned char *)o + 0xcbe0) != 1) result=-1;
        else if (check(o) != 0) result=-1;
        else {
            if (value != 0) {
                if (*(unsigned char *)(body+0x4b1)&8) break;
            } else {
                if ((*(unsigned char *)(body+0x4b1)&8) == 0) break;
            }
            request(o,index,command,value); result=1;
        }
        break;
    case 7: result = *(unsigned char *)(state+0x6d); break;
    case 8: result = *(unsigned char *)(state+0x6e); break;
    case 9: if (*(unsigned char *)(body+0x4b1)&8) result=1; break;
    case 10: request(o,index,command,value); result=1; break;
    }
    return result;
}

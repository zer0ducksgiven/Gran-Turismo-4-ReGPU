#include "vspec.h"
struct Node {char pad[0xC];int c;};
struct Obj {struct Node *f0;int f4;char pad8[0x1C];char sub[4];};
struct Tmp {char pad[8];int size;char pad2[0x14];};
extern "C" void func_004AE268(void*,void*,void*,int,int);
extern "C" int func_00449168(void*);
extern "C" void func_004490F8(void*,void*);
extern "C" void func_0044A6E0(void*,int,int);
extern "C" int func_00575E60(int,int);
extern "C" int free(int);
/* A per-language table, read into the caller's block (n, v bytes), which later languages are read into as well.
 * GT4 port: with Vspec's edits (src/hal/vspec.cpp) the table may outgrow it: it then moves to a bigger one, whose size the
 * next language's read gets from f4. */
extern "C" int func_00449070(struct Obj*self,void*u,struct Node*n,int v){
    struct Tmp buf;
    func_004AE268(&buf,u,n,v,1);
    int size = gt4_vspec_table((const char *)u, n, v);
    if (size) {
        if (size > v) {
            struct Node *bigger = (struct Node *)func_00575E60(0x40, size);
            free((int)n);
            n = bigger;
            v = size;
        }
        gt4_vspec_table_copy(n);
    }
    self->f0=n;
    self->f4=v;
    if(func_00449168(self)==0)return -1;
    func_004490F8(self,self->f0);
    func_0044A6E0(self->sub,self->f0->c,3);
    return self->f4;
}

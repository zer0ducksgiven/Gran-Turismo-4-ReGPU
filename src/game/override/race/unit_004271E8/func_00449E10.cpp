#include "types.h"
#include "vspec.h"
struct Obj { s64 f0; s32 f8; s32 fC; };
struct Tmp { s32 f0; s32 f4; s32 f8; s32 fC; s32 f10; char pad[0xC]; };
extern "C" void func_0044A2A8(void *);
extern "C" s32 func_004AE230(Tmp *, char *, s32);
extern "C" s32 func_0057F260(const char *);
extern "C" int func_005A5A30(char *, unsigned, const char *, ...);
struct Ent { s64 id; char name[1]; };
extern Ent D_006235A8;
extern char D_006A7AA0[];

/* GT4 port: the file lists the parts a car can have: their count, then 16 bytes for each, the row's id (its table in the top
 * half) and its stage, in order of the tables. A supercharger of Vspec's goes in between, in a list of our own. */
extern "C" void *malloc(unsigned);
extern "C" void free(void *);
static void gt4_add_supercharger(Obj *self, unsigned car) {
    unsigned row = gt4_vspec_supercharger(car);
    if (!row || !self->f8) return;
    s64 *old = (s64 *)self->f8;
    s64 n = old[0];
    s64 i = 0, j;
    while (i < n && (old[1 + i * 2] >> 32) < 28) i++;
    if (i < n && (old[1 + i * 2] >> 32) == 28) return;
    s64 *list = (s64 *)malloc((unsigned)(8 + (n + 1) * 16));
    if (!list) return;
    list[0] = n + 1;
    for (j = 0; j < i * 2; j++) list[1 + j] = old[1 + j];
    list[1 + i * 2] = ((s64)28 << 32) | row;
    list[2 + i * 2] = 1;
    for (j = i * 2; j < n * 2; j++) list[3 + j] = old[1 + j];
    free(old);
    self->f8 = (s32)list;
    self->fC = (s32)(8 + (n + 1) * 16);
}

extern "C" s32 func_00449E10(Obj *self, s64 id) {
    if ((id >> 32) == 0x26) return 0;
    if (id == self->f0) return 1;
    Tmp t;
    const char *s = (const char *)&D_006235A8;
    s += 8;
    s32 n = func_0057F260(s);
    char *buf = (char *)__builtin_alloca(n + 0x16 + 0xF & ~0xF);
    func_005A5A30(buf, n + 0x16, D_006A7AA0, s, (s64)gt4_vspec_file_key(0, (unsigned)id)); /* GT4 port: a new car's file is its source's */
    func_0044A2A8(self);
    func_004AE230(&t, buf, 1);
    if (t.f0 == 9) return 0;
    s32 a = t.f10;
    s32 b = t.f8;
    self->f0 = id;
    self->fC = b;
    self->f8 = a;
    gt4_add_supercharger(self, (unsigned)id);
    return 1;
}

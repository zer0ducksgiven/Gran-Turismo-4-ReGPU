/* GT4 port: the upstream draft used native C++ virtuals, whose vtable layout is not the EE's.
 * gcc 2.9 vtables hold 8-byte entries { s16 this-offset; s16; fn }: run() at +0x68 (5 args, the
 * last in t0) and status() at +0x28. Checks whether the card file exists (name formatted with
 * D_00694DA0) and keeps bit 2 of flags as "missing". */
struct VEntry { short off, pad; void *fn; };
struct S { char pad[36]; char name[36]; unsigned short flags; short pad2; VEntry *tab; };
struct O { VEntry *vt; };
extern char D_00694DA0[];
extern "C" void func_0057DA20(char *, const char *, ...);
typedef int (*F)(void *);
typedef int (*Run)(void *, char *, void *, int, int);

extern "C" int func_001CC528(S *s, O *o)
{
    if ((s->flags >> 2) & 1)
    {
        VEntry *v = (VEntry *)((char *)s->tab + 0x38);
        if (!((int (*)(void *, O *))v->fn)((char *)s + v->off, o)) /* a1 is still o on the EE: the slot (func_001CFD50) hands it on as the card file */
            return 0;
    }
    char buf[48];
    char out[64];
    func_0057DA20(buf, D_00694DA0, s->name);
    VEntry *run = (VEntry *)((char *)o->vt + 0x68);
    const int r = ((Run)run->fn)((char *)o + run->off, buf, out, 0, 1);
    VEntry *st = (VEntry *)((char *)o->vt + 0x28);
    if (((F)st->fn)((char *)o + st->off))
        return 0;
    if (r == 1)
        s->flags &= 0xfffb;
    else
        s->flags |= 4;
    return 1;
}

/* gcc 2.9's run-time type identification (old C++ ABI, gcc/cp/tinfo.cc), natively, on the game's
 * own type_info objects. The decomp's tinfo sources are C++ class hierarchies; clang compiles
 * their virtual calls with the Itanium layout, but the type_info objects in the game's data have
 * gcc 2.9's: { const char *name; vptr } with 8-byte vtable entries { short delta, short index,
 * fn } and the virtuals do_upcast at +0x10, do_dyncast at +0x18, do_find_public_subobj at +0x20
 * (0x005BFC20 calls the last two there). The vtables in data relocate to these functions.
 *
 *   __user_type_info  : type_info                   (no fields)
 *   __si_type_info    : __user_type_info { base }   +8
 *   __class_type_info : __user_type_info { base_list, n_bases }   +8, +0xC
 *   base_info { base; offset:29 (signed), is_virtual:1, access:2 (1 public) }
 */
enum
{
    UNKNOWN = 0,
    NOT_CONTAINED = 1,
    CONTAINED_AMBIG = 2,
    CONTAINED_MASK = 4,
    CONTAINED_VIRTUAL_MASK = 1,
    CONTAINED_PUBLIC_MASK = 2,
    CONTAINED_PRIVATE = 4,
    CONTAINED_PUBLIC = 6,
};
#define NONVIRTUAL_BASE_TYPE ((const void *)8) /* (const type_info *)0 + 1 */

typedef struct TypeInfo TypeInfo;
struct TypeInfo
{
    const char *name;
    const void *vptr;
};
typedef struct
{
    void *target_obj;
    int whole2target;
    const void *base_type;
} UpcastResult;
typedef struct
{
    void *target_obj;
    int whole2target, whole2sub, target2sub;
} DyncastResult;
typedef struct
{
    const TypeInfo *base;
    unsigned bits;
} BaseInfo;

int gt4_strcmp_tinfo(const char *a, const char *b);
static int Same(const TypeInfo *a, const TypeInfo *b) { return a == b || gt4_strcmp_tinfo(a->name, b->name) == 0; }
static int contained_p(int k) { return k >= CONTAINED_MASK; }
static int contained_nonpublic_p(int k) { return (k & CONTAINED_PUBLIC) == CONTAINED_MASK; }
static int contained_nonvirtual_p(int k) { return (k & (CONTAINED_MASK | CONTAINED_VIRTUAL_MASK)) == CONTAINED_MASK; }
static int contained_virtual_p(int k) { return (k & (CONTAINED_MASK | CONTAINED_VIRTUAL_MASK)) == (CONTAINED_MASK | CONTAINED_VIRTUAL_MASK); }

static int BaseOffset(const BaseInfo *b) { return (int)(b->bits << 3) >> 3; }
static int BaseVirtual(const BaseInfo *b) { return (b->bits >> 29) & 1; }
static int BaseAccess(const BaseInfo *b) { return (b->bits >> 30) & 3; }

struct Vent
{
    short delta, index;
    void *fn;
};
static const struct Vent *Slot(const TypeInfo *t, int off) { return (const struct Vent *)((const char *)t->vptr + off); }
typedef int (*UpcastFn)(const void *self, int access, const TypeInfo *target, void *obj, UpcastResult *r);
typedef int (*DyncastFn)(const void *self, int boff, int access, const TypeInfo *target, void *obj, const TypeInfo *subtype, void *subptr, DyncastResult *r);
typedef int (*FindFn)(const void *self, int boff, const TypeInfo *subtype, void *obj, void *subptr);
static int VUpcast(const TypeInfo *t, int access, const TypeInfo *target, void *obj, UpcastResult *r)
{
    const struct Vent *e = Slot(t, 0x10);
    return ((UpcastFn)e->fn)((const char *)t + e->delta, access, target, obj, r);
}
static int VDyncast(const TypeInfo *t, int boff, int access, const TypeInfo *target, void *obj, const TypeInfo *subtype, void *subptr, DyncastResult *r)
{
    const struct Vent *e = Slot(t, 0x18);
    return ((DyncastFn)e->fn)((const char *)t + e->delta, boff, access, target, obj, subtype, subptr, r);
}
static int VFind(const TypeInfo *t, int boff, const TypeInfo *subtype, void *obj, void *subptr)
{
    const struct Vent *e = Slot(t, 0x20);
    return ((FindFn)e->fn)((const char *)t + e->delta, boff, subtype, obj, subptr);
}
static int FindPublicSubobj(const TypeInfo *t, int boff, const TypeInfo *subtype, void *obj, void *subptr)
{
    if (boff >= 0)
        return ((char *)subptr - (char *)obj) == boff ? CONTAINED_PUBLIC : NOT_CONTAINED;
    if (boff == -2)
        return NOT_CONTAINED;
    return VFind(t, boff, subtype, obj, subptr);
}

/* ---- __user_type_info ---- */
int user_upcast(const TypeInfo *self, int access, const TypeInfo *target, void *obj, UpcastResult *r) __asm__("_func_005BFD68");
int user_upcast(const TypeInfo *self, int access, const TypeInfo *target, void *obj, UpcastResult *r)
{
    if (!Same(self, target))
        return 0;
    r->target_obj = obj;
    r->base_type = NONVIRTUAL_BASE_TYPE;
    r->whole2target = access;
    return contained_nonpublic_p(access);
}
int user_dyncast(const TypeInfo *self, int boff, int access, const TypeInfo *target, void *obj, const TypeInfo *subtype, void *subptr,
                 DyncastResult *r) __asm__("_func_005BFDC8");
int user_dyncast(const TypeInfo *self, int boff, int access, const TypeInfo *target, void *obj, const TypeInfo *subtype, void *subptr,
                 DyncastResult *r)
{
    if (obj == subptr && Same(self, subtype))
    {
        r->whole2sub = access;
        return 0;
    }
    if (Same(self, target))
    {
        r->target_obj = obj;
        r->whole2target = access;
        r->target2sub = NOT_CONTAINED;
    }
    return 0;
}
int user_find(const TypeInfo *self, int boff, const TypeInfo *subtype, void *obj, void *subptr) __asm__("_func_005BFE60");
int user_find(const TypeInfo *self, int boff, const TypeInfo *subtype, void *obj, void *subptr)
{
    return subptr == obj && Same(self, subtype) ? CONTAINED_PUBLIC : NOT_CONTAINED;
}

/* ---- __si_type_info ---- */
#define SI_BASE(self) (*(const TypeInfo *const *)((const char *)(self) + 8))
int si_upcast(const TypeInfo *self, int access, const TypeInfo *target, void *obj, UpcastResult *r) __asm__("_func_005BFE78");
int si_upcast(const TypeInfo *self, int access, const TypeInfo *target, void *obj, UpcastResult *r)
{
    if (Same(self, target))
    {
        r->target_obj = obj;
        r->base_type = NONVIRTUAL_BASE_TYPE;
        r->whole2target = access;
        return contained_nonpublic_p(access);
    }
    return VUpcast(SI_BASE(self), access, target, obj, r);
}
int si_dyncast(const TypeInfo *self, int boff, int access, const TypeInfo *target, void *obj, const TypeInfo *subtype, void *subptr,
               DyncastResult *r) __asm__("_func_005BFF28");
int si_dyncast(const TypeInfo *self, int boff, int access, const TypeInfo *target, void *obj, const TypeInfo *subtype, void *subptr,
               DyncastResult *r)
{
    if (obj == subptr && Same(self, subtype))
    {
        r->whole2sub = access;
        return 0;
    }
    if (Same(self, target))
    {
        r->target_obj = obj;
        r->whole2target = access;
        if (boff >= 0)
            r->target2sub = ((char *)subptr - (char *)obj) == boff ? CONTAINED_PUBLIC : NOT_CONTAINED;
        else if (boff == -2)
            r->target2sub = NOT_CONTAINED;
        return 0;
    }
    return VDyncast(SI_BASE(self), boff, access, target, obj, subtype, subptr, r);
}
int si_find(const TypeInfo *self, int boff, const TypeInfo *subtype, void *obj, void *subptr) __asm__("_func_005C0048");
int si_find(const TypeInfo *self, int boff, const TypeInfo *subtype, void *obj, void *subptr)
{
    if (obj == subptr && Same(self, subtype))
        return CONTAINED_PUBLIC;
    return VFind(SI_BASE(self), boff, subtype, obj, subptr);
}

/* ---- __class_type_info ---- */
#define CL_BASES(self) (*(const BaseInfo *const *)((const char *)(self) + 8))
#define CL_COUNT(self) (*(const unsigned *)((const char *)(self) + 0xC))
int class_upcast(const TypeInfo *self, int access, const TypeInfo *target, void *obj, UpcastResult *r) __asm__("_func_005C00E0");
int class_upcast(const TypeInfo *self, int access, const TypeInfo *target, void *obj, UpcastResult *r)
{
    if (Same(self, target))
    {
        r->target_obj = obj;
        r->base_type = NONVIRTUAL_BASE_TYPE;
        r->whole2target = access;
        return contained_nonpublic_p(access);
    }
    const BaseInfo *bl = CL_BASES(self);
    for (unsigned i = CL_COUNT(self); i--;)
    {
        UpcastResult r2 = { 0, UNKNOWN, 0 };
        void *p = obj;
        int sub_access = access;
        if (p)
            p = (char *)p + BaseOffset(&bl[i]);
        if (BaseVirtual(&bl[i]))
        {
            if (p)
                p = *(void **)p;
            sub_access |= CONTAINED_VIRTUAL_MASK;
        }
        if (BaseAccess(&bl[i]) != 1)
            sub_access &= ~CONTAINED_PUBLIC_MASK;
        if (VUpcast(bl[i].base, sub_access, target, p, &r2) && !contained_virtual_p(r2.whole2target))
            return 1;
        if (r2.base_type)
        {
            if (r2.base_type == NONVIRTUAL_BASE_TYPE && BaseVirtual(&bl[i]))
                r2.base_type = bl[i].base;
            if (!r->base_type)
                *r = r2;
            else if (r->target_obj != r2.target_obj)
            {
                r->target_obj = 0;
                r->whole2target = CONTAINED_AMBIG;
                return 1;
            }
            else if (r->target_obj)
                r->whole2target |= r2.whole2target;
            else
            {
                if (r2.base_type == NONVIRTUAL_BASE_TYPE || r->base_type == NONVIRTUAL_BASE_TYPE ||
                    !Same((const TypeInfo *)r2.base_type, (const TypeInfo *)r->base_type))
                {
                    r->whole2target = CONTAINED_AMBIG;
                    return 1;
                }
                r->whole2target |= r2.whole2target;
            }
        }
    }
    return 0;
}
int class_dyncast(const TypeInfo *self, int boff, int access, const TypeInfo *target, void *obj, const TypeInfo *subtype, void *subptr,
                  DyncastResult *r) __asm__("_func_005C0320");
int class_dyncast(const TypeInfo *self, int boff, int access, const TypeInfo *target, void *obj, const TypeInfo *subtype, void *subptr,
                  DyncastResult *r)
{
    if (obj == subptr && Same(self, subtype))
    {
        r->whole2sub = access;
        return 0;
    }
    if (Same(self, target))
    {
        r->target_obj = obj;
        r->whole2target = access;
        if (boff >= 0)
            r->target2sub = ((char *)subptr - (char *)obj) == boff ? CONTAINED_PUBLIC : NOT_CONTAINED;
        else if (boff == -2)
            r->target2sub = NOT_CONTAINED;
        return 0;
    }
    int ambig = 0;
    const BaseInfo *bl = CL_BASES(self);
    for (unsigned i = CL_COUNT(self); i--;)
    {
        DyncastResult r2 = { 0, UNKNOWN, UNKNOWN, UNKNOWN };
        int sub_access = access;
        void *p = (char *)obj + BaseOffset(&bl[i]);
        if (BaseVirtual(&bl[i]))
        {
            p = *(void **)p;
            sub_access |= CONTAINED_VIRTUAL_MASK;
        }
        if (BaseAccess(&bl[i]) != 1)
            sub_access &= ~CONTAINED_PUBLIC_MASK;
        const int ambig2 = VDyncast(bl[i].base, boff, sub_access, target, p, subtype, subptr, &r2);
        r->whole2sub |= r2.whole2sub;
        if (r2.target2sub == CONTAINED_PUBLIC || r2.target2sub == CONTAINED_AMBIG)
        {
            r->target_obj = r2.target_obj;
            r->whole2target = r2.whole2target;
            r->target2sub = r2.target2sub;
            return ambig2;
        }
        if (!ambig && !r->target_obj)
        {
            r->target_obj = r2.target_obj;
            r->whole2target = r2.whole2target;
            ambig = ambig2;
        }
        else if (r->target_obj && r->target_obj == r2.target_obj)
            r->whole2target |= r2.whole2target;
        else if ((r->target_obj && r2.target_obj) || (ambig && r2.target_obj) || (ambig2 && r->target_obj))
        {
            int new_k = r2.target2sub, old_k = r->target2sub;
            if (contained_nonvirtual_p(r->whole2sub))
            {
                if (old_k == UNKNOWN)
                    old_k = NOT_CONTAINED;
                if (new_k == UNKNOWN)
                    new_k = NOT_CONTAINED;
            }
            else
            {
                if (old_k >= NOT_CONTAINED)
                    ;
                else if (contained_nonvirtual_p(new_k))
                    old_k = NOT_CONTAINED;
                else
                    old_k = FindPublicSubobj(target, boff, subtype, r->target_obj, subptr);
                if (new_k >= NOT_CONTAINED)
                    ;
                else if (contained_nonvirtual_p(old_k))
                    new_k = NOT_CONTAINED;
                else
                    new_k = FindPublicSubobj(target, boff, subtype, r2.target_obj, subptr);
            }
            if (contained_p(new_k ^ old_k))
            {
                if (contained_p(new_k))
                {
                    r->target_obj = r2.target_obj;
                    r->whole2target = r2.whole2target;
                    ambig = 0;
                    old_k = new_k;
                }
                r->target2sub = old_k;
                if (r->target2sub == CONTAINED_PUBLIC)
                    return 0;
            }
            else if (contained_p(new_k & old_k))
            {
                r->target_obj = 0;
                r->target2sub = CONTAINED_AMBIG;
                return 1;
            }
            else
            {
                r->target_obj = 0;
                r->target2sub = NOT_CONTAINED;
                ambig = 1;
            }
        }
        if (r->whole2sub == CONTAINED_PRIVATE)
            return ambig;
    }
    return ambig;
}
int class_find(const TypeInfo *self, int boff, const TypeInfo *subtype, void *obj, void *subptr) __asm__("_func_005C0760");
int class_find(const TypeInfo *self, int boff, const TypeInfo *subtype, void *obj, void *subptr)
{
    if (obj == subptr && Same(subtype, self))
        return CONTAINED_PUBLIC;
    const BaseInfo *bl = CL_BASES(self);
    for (unsigned i = CL_COUNT(self); i--;)
    {
        if (BaseAccess(&bl[i]) != 1)
            continue;
        if (BaseVirtual(&bl[i]) && boff == -3)
            continue;
        void *p = (char *)obj + BaseOffset(&bl[i]);
        if (BaseVirtual(&bl[i]))
            p = *(void **)p;
        int k = VFind(bl[i].base, boff, subtype, p, subptr);
        if (contained_p(k))
        {
            if (BaseVirtual(&bl[i]))
                k |= CONTAINED_VIRTUAL_MASK;
            return k;
        }
    }
    return NOT_CONTAINED;
}

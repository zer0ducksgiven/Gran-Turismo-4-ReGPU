/* Override (GT4 port): a module that is deleted takes its answers out of the scripts' lookup cache.
   The cache (D_0061A148, 2048 entries) keeps what a name was found to be by the module's address, and a widget made with
   doCopy() has names found on its template kept as its own, onFocusEnter among them. The game's clean-up
   (hModule__clearModuleValue) only forgets the names a module defines itself; the inherited ones stayed until a page opened
   or closed (func_00327970 empties the cache). A list made anew on one page got the old one's memory and answers: a wheel's
   tile ran the maker tile's onFocusEnter, and the game crashed (Z-tune's Maker Wheels, reports issue 122). */
#include "gt4/hModule.h"
typedef int s32;

extern void *hModule__vtable;
extern "C" void func_005EEAF0(void *, void *);
extern "C" void *func_005EFEA0(void);
extern "C" void func_00326798(void *, s32, s32, const void *);
extern "C" void func_003286B8(void *);
extern "C" void hObject__structor_2(void *, s32);

struct CacheEntry { char *module; s32 name; void *value; };
struct LookupCache { char lock[0x30]; CacheEntry entries[2048]; };
extern LookupCache D_0061A148;
extern s32 D_00841B80; /* no name */
extern "C" void func_00576788(void *); /* lock and unlock (the same thread may lock again) */
extern "C" void func_005767C0(void *);
extern "C" void func_003285F8(void *); /* release */
static void forget(char *module) {
    func_00576788(&D_0061A148);
    for (s32 i = 0; i < 2048; i++) {
        CacheEntry *e = &D_0061A148.entries[i];
        if (e->module != module)
            continue;
        void *value = e->value;
        e->module = 0; /* (the whole entry before the release: that may delete another module) */
        e->name = D_00841B80;
        e->value = 0;
        if (value != 0)
            func_003285F8(value);
    }
    func_005767C0(&D_0061A148);
}

static inline void member_0(char *m) {
    if (*(void **)(m + 0x8) != 0) {
        func_005EEAF0(m, *(void **)((char *)*(void **)(m + 0x4) + 0x4));
        *(void **)((char *)*(void **)(m + 0x4) + 0x8) = *(void **)(m + 0x4);
        *(void **)((char *)*(void **)(m + 0x4) + 0x4) = 0x0;
        *(void **)((char *)*(void **)(m + 0x4) + 0xc) = *(void **)(m + 0x4);
        *(void **)(m + 0x8) = 0x0;
    }
    void *p0 = *(void **)(m + 0x4);
    void *r1 = func_005EFEA0();
    func_00326798(p0, 0x18, 0x4, *(void **)(r1));
}

extern "C" void hModule__structor_2(void *arg0, s32 arg1) {
    ((struct hModule *)arg0)->unk4 = &hModule__vtable;
    forget((char *)arg0);
    member_0((char *)arg0 + 0x18);
    if (((struct hModule *)arg0)->unk14 != 0) {
        func_003286B8(((struct hModule *)arg0)->unk14);
    }
    hObject__structor_2(arg0, 0x0);
    if ((arg1 & 0x1) != 0) {
        return func_00326798(arg0, 0x2c, 0x4, "RefCounter");
    }
}

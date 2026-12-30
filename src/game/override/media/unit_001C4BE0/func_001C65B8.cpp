/* compiler: ee-gcc2.96-no-strict-aliasing */
/* GT4 port: the slideshow's own photos. The decomp's draft declares the card file classes as C++
 * with virtuals; gcc 2.96 keeps their vptr after the base's data, at +0x4C, a native compile puts it
 * at +0 and moves every field, so the photo was copied from a word that is no pointer (Photo Lab's
 * slideshow crashed on the first picture). The layout by hand, as func_001C6918 and func_001D1598
 * have it: +0x4C vptr, +0x50 list, +0x60 a word, +0x150 the second list (its allocator's word,
 * start, end, end of storage).
 * Fetches the list's entry `index` into the buffer at self+0xBD0 and returns its length, -1 on any
 * failure or if it does not fit. */
typedef int s32;
struct Head { char p[0x4C]; char *vptr; char *table; char tail[0xC]; };
struct List { s32 alloc; char *start, *end, *cap; };
struct Entry { char p[0x24]; char name[0x24]; unsigned short flags; short p4A; char *vptr; List list; s32 x60; char p64[0x150 - 0x64]; List data; };
struct Body { char *vt; char pad[0xC]; char entries[0xC80]; s32 count; };
struct Ctx { char pad[0xBD0]; char *buffer; char pad2[0x1DD8 - 0xBD4]; s32 demo; };
extern char *D_00622F4C;
extern char D_00660CD8[], D_006611F0[], D_006614F8[], D_00661758[], D_00661B70[];
extern "C" {
void func_00575DA0(s32);
void func_001CBFE0(void *);
void func_001CC060(void *, s32);
void func_001D11D0(void *, s32);
void func_001D16E0(void *, s32);
s32 func_001C6A10(void *, s32, s32);
s32 func_001CC528(void *, void *);
s32 func_001D0CC0(void *, void *, s32, s32);
s32 func_001D1038(void *, void *, s32, s32);
void *func_001D1340(void *, s32, void *);
void *memcpy(void *, const void *, unsigned int);
}
static inline void clear(List *l) { l->start = 0; l->end = 0; l->cap = 0; }
static inline void drop(List *l) { if (l->start != 0) func_00575DA0((s32)l->start); }

extern "C" s32 func_001C65B8(Ctx *self, s32 index, s32 capacity) {
    if (self->demo) return func_001C6A10(self, index, capacity);
    Body body;
    func_001D16E0(&body, *(s32 *)(D_00622F4C + 0x39E28));
    body.count = 0;
    Head head;
    func_001CBFE0(&head);
    head.vptr = D_00661B70;
    head.table = 0;
    func_001D11D0(&head, 0);
    head.table = body.entries;
    s32 length = -1;
    if (func_001D1038(&head, &body, 0, 0) == 0 && index < body.count) {
        Entry entry;
        func_001CBFE0(&entry);
        entry.vptr = D_00661758;
        clear(&entry.list);
        entry.x60 = 0;
        clear(&entry.data);
        if (func_001D1340(body.entries, index, entry.name) && func_001CC528(&entry, &body) && !((entry.flags >> 2) & 1)
            && func_001D0CC0(&entry, &body, 0, 0) == 0) {
            length = entry.data.end - entry.data.start;
            if (length < capacity) memcpy(self->buffer, entry.data.start, length);
            else length = -1;
        }
        drop(&entry.data);
        entry.vptr = D_006611F0;
        drop(&entry.list);
        entry.vptr = D_006614F8;
        func_001CC060(&entry, 0);
    }
    head.vptr = D_006614F8;
    func_001CC060(&head, 0);
    body.vt = D_00660CD8;
    return length;
}

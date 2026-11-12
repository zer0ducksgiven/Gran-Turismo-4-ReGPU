#include <stdio.h>
/* 0x4B1C70: loads a packed archive (header of 0x40 bytes, then the body rounded up) and hands
 * the body to the table object at +0xC4. Native because the original reads the entry LSN with
 * lwl/lwr, which the importer cannot express. */
typedef unsigned u32;
void g_4B16D8(void *self) __asm__("_func_004B16D8");
int g_549130(int name, int key, void *out) __asm__("_func_00549130");
void g_577F80(void) __asm__("_func_00577F80");
void g_548640(void *dst, int lsn, int bytes, int mode) __asm__("_func_00548640");
void *g_4AC430(int bytes, int align) __asm__("_func_004AC430");
void g_4B3840(void *tbl, void *data, int bytes) __asm__("_func_004B3840");
int g_4B3BD8(int a, int b) __asm__("_func_004B3BD8");
int g_578CB0(int a) __asm__("_func_00578CB0");
void g_4B3BE8(void *o, int a, int b, int c) __asm__("_func_004B3BE8");
int g_57F260(const char *s) __asm__("_func_0057F260");
void g_5A4724(void *d, const void *s, int n) __asm__("_func_005A4724");
int g_550D28(int off, int len, int flags, const char *path) __asm__("_func_00550D28");
void g_550D88(int f, void *buf, int bytes) __asm__("_func_00550D88");
void g_550E90(int f) __asm__("_func_00550E90");
void game_4B1C70(char *self) __asm__("_func_004B1C70");

int snprintf(char *, unsigned, const char *, ...);
void gt4_tty(const char *, int);
#define F(o) (*(int *)(self + (o)))

static void Finish(char *self, void *data, int bytes)
{
    char *tbl = self + 0xC4;
    g_4B3840(tbl, data, bytes);
    char *ent = *(char **)tbl + 0x10;
    int (*fn)(void *) = *(int (**)(void *))(ent + 4);
    int r = fn(tbl + *(short *)ent);
    int n = g_4B3BD8(F(0xD4), 8);
    g_4B3BE8(self + 0xD4, r, g_578CB0(n), n);
}

void game_4B1C70(char *self)
{
    __attribute__((aligned(64))) char head[0x40];
    char info[0x30];
    g_4B16D8(self);
    if (F(0xB0)) {
        int e;
        while (!(e = g_549130(F(0xB4), F(0xEC), info)))
            g_577F80();
        u32 lsn;
        __builtin_memcpy(&lsn, (char *)e + 2, 4);
        F(0xB8) = (int)lsn + F(0xBC) + F(0xEC);
        g_548640(head, F(0xB8), 0x40, 1);
        int bytes = (*(int *)(head + 8) + 0x3F) & ~0x3F;
        void *data = g_4AC430(bytes, 1);
        g_548640(data, F(0xB8), bytes, 1);
        Finish(self, data, bytes);
        return;
    }
    const char *dir = (const char *)F(0xA8), *name = (const char *)F(0xB4);
    int dl = g_57F260(dir), nl = g_57F260(name);
    char path[512];
    g_5A4724(path, dir, dl);
    char *p = path + dl;
    if (p[-1] != '/') *p++ = '/';
    g_5A4724(p, name, nl + 1);
    F(0xB8) = F(0xBC);
    int f = g_550D28(F(0xB8) << 11, 0x7FFFFFFF, 0x8000, path);
    g_550D88(f, head, 0x40);
    g_550E90(f);
    int bytes = (*(int *)(head + 8) + 0x7FF) & ~0x7FF;
    void *data = g_4AC430(bytes, 1);
    f = g_550D28(F(0xB8) << 11, 0x7FFFFFFF, 0x8000, path);
    g_550D88(f, data, bytes);
    g_550E90(f);
    Finish(self, data, bytes);
}

/* 0x4AE0B8: runs one inflate pass of a streaming decoder object: vtable at +0x44 (old gcc
 * entries), its abort point at +0x30A0 (the native longjmp at 0x5A5930 lands here). */
void g_572D30(void *s) __asm__("_func_00572D30");
void g_573898(void *s) __asm__("_func_00573898");
void game_4AE0B8(char *self) __asm__("_func_004AE0B8");

static char *VSlot(char *self, int off, int *delta)
{
    char *e = *(char **)(self + 0x44) + off;
    *delta = *(short *)e;
    return *(char **)(e + 4);
}

void game_4AE0B8(char *self)
{
    int d;
    *(int *)(self + 0x3094) = 0;
    g_572D30(self);
    char *fn = VSlot(self, 0x30, &d);
    ((void (*)(void *))fn)(self + d);
    if (!__builtin_setjmp((void **)(self + 0x30A0)))
        g_573898(self);
    fn = VSlot(self, 0x38, &d);
    ((void (*)(void *, int))fn)(self + d, 1);
}

/* 0x4B3D38: marks the cache slot holding key as in use (clears bit 1); the slots are words
 * stored downwards from base = f4 + f8, scanned round from the last hit f10 over fC slots. */
void game_4B3D38(char *o, unsigned key) __asm__("_func_004B3D38");
void game_4B3D38(char *o, unsigned key)
{
    unsigned *w = (unsigned *)o;
    unsigned *base = (unsigned *)(w[1] + w[2]);
    unsigned i = w[4], start = i;
    if (!w[3])
        return;
    do {
        unsigned *e = base - 1 - i;
        if ((*e >> 2) == key) {
            *e &= ~2u;
            w[4] = i;
            return;
        }
        if (++i >= w[3])
            i = 0;
    } while (i != start);
}

/* 0x4B23F0 Handle::assign(id): releases the held record (manager slot 0x28), then acquires id
 * (slot 0x20). Handle { manager, id, data }; the manager's vtable pointer is its first word. */
void game_4B23F0(int *h, int id) __asm__("_func_004B23F0");
void game_4B23F0(int *h, int id)
{
    char *mgr = (char *)h[0];
    int d;
    if (h[1] != -1) {
        char *fn = *(char **)(*(char **)mgr + 0x28 + 4);
        d = *(short *)(*(char **)mgr + 0x28);
        ((void (*)(void *, int))fn)(mgr + d, h[1]);
        h[2] = 0;
        h[1] = -1;
    }
    char *fn = *(char **)(*(char **)mgr + 0x20 + 4);
    d = *(short *)(*(char **)mgr + 0x20);
    h[2] = ((int (*)(void *, int))fn)(mgr + d, id);
    if (h[2])
        h[1] = id;
}

/* 0x60B408 / 0x60B450: the aligned block pools' constructors (16- and 64-byte blocks). gcc 2.9
 * layout: base fields 0x00-0x17, vtable pointer at +0x18; the constructor resets the pool
 * through the vtable (entry at +0x10). The upstream C++ would put clang's vptr over field 0. */
void g_575AE0(void *self, int a, int b, int c) __asm__("_func_00575AE0");
void game_60B408(char *self, int a, int b, int c) __asm__("_func_0060B408");
void game_60B450(char *self, int a, int b, int c) __asm__("_func_0060B450");

static void PoolCtor(char *self, int a, int b, int c, unsigned vt)
{
    g_575AE0(self, a, b, c);
    *(unsigned *)(self + 0x18) = vt;
    char *e = (char *)vt + 0x10;
    ((void (*)(void *))*(char **)(e + 4))(self + *(short *)e);
}
void game_60B408(char *self, int a, int b, int c) { PoolCtor(self, a, b, c, 0x689158); }
void game_60B450(char *self, int a, int b, int c) { PoolCtor(self, a, b, c, 0x689138); }

/* 0x4B1B10: one-shot inflate of src[0..len) into dst[0..out) with a decoder on the stack. */
void g_4B0088(void *d) __asm__("_func_004B0088");
int g_4B0120(void *d, int src, int len, int dst, int out, int e) __asm__("_func_004B0120");
void g_4B00B8(void *d, int f) __asm__("_func_004B00B8");
int game_4B1B10(int a0, int src, int len, int dst, int out) __asm__("_func_004B1B10");
int game_4B1B10(int a0, int src, int len, int dst, int out)
{
    __attribute__((aligned(16))) char dec[0x120];
    (void)a0;
    g_4B0088(dec);
    int r = g_4B0120(dec, src, len, dst, out, 0);
    g_4B00B8(dec, 2);
    return r;
}

/* 0x498B28: rebases a texture set image ('Tex1') loaded at a new address: word +4 holds the
 * address it was built for; every non-null pointer field (+8, +0x18, the 12-byte records at
 * +0x1C (count u16 +0x16), the count-prefixed list at +0x20, the block at +0x24 (0x499418 does
 * its insides) and the table at +0x28 (count u16 +0, pointers at +0xC)) moves by the difference. */
void g_499418(void *p, int delta) __asm__("_func_00499418");
char *game_498B28(char *t) __asm__("_func_00498B28");
#define RW(o) (*(int *)(t + (o)))
char *game_498B28(char *t)
{
    if (!t)
        return t;
    int d = (int)t - RW(4);
    if (!d)
        return t;
    RW(4) = (int)t;
    if (RW(8)) RW(8) += d;
    if (RW(0x18)) RW(0x18) += d;
    if (RW(0x1C)) {
        RW(0x1C) += d;
        for (int i = 0; i < *(unsigned short *)(t + 0x16); i++)
            *(int *)(RW(0x1C) + i * 12) += d;
    }
    if (RW(0x20)) {
        RW(0x20) += d;
        int *l = (int *)RW(0x20);
        for (int n = *l++; n > 0; n--, l++)
            if (*l) *l += d;
    }
    if (RW(0x24)) {
        RW(0x24) += d;
        g_499418((void *)RW(0x24), d);
    }
    if (RW(0x28)) {
        RW(0x28) += d;
        char *h = (char *)RW(0x28);
        if (*(int *)(h + 0xC)) {
            *(int *)(h + 0xC) += d;
            int *p = (int *)*(int *)(h + 0xC);
            for (int i = 0; i < *(unsigned short *)h; i++)
                if (p[i]) p[i] += d;
        }
    }
    return t;
}
#undef RW

/* 0x4B3270: resolves a path in the volume's directory tree one component at a time
 * (0x4B30B8 per component); returns the final entry into a0, or an empty result. */
void g_4B2A18(int r) __asm__("_func_004B2A18");
void g_4B2A40(int r, void *l) __asm__("_func_004B2A40");
void g_4B30B8(void *l, int store, int id, const char *key, int len) __asm__("_func_004B30B8");
int game_4B3270(int a0, int store, int id, const char *path) __asm__("_func_004B3270");
int game_4B3270(int a0, int store, int id, const char *path)
{
    __attribute__((aligned(8))) int l[12];
    for (;;) {
        const char *s = path;
        while (*s && *s != '/')
            s++;
        g_4B30B8(l, store, id, path, (int)(s - path));
        if (!*s) {
            g_4B2A40(a0, l);
            return a0;
        }
        path = s + 1;
        if (!(((unsigned char *)l)[0x20] & 1)) {
            g_4B2A18(a0);
            return a0;
        }
        id = l[1];
    }
}

/* 0x4B3350: path lookup from the root (id 1) on a normalised copy of the path (0x4B2050). */
void g_4B2050(char *dst, const char *src) __asm__("_func_004B2050");
int game_4B3350(int ret, int ctx, const char *s) __asm__("_func_004B3350");
int game_4B3350(int ret, int ctx, const char *s)
{
    char buf[512];
    g_4B2050(buf, s);
    return game_4B3270(ret, ctx, 1, buf);
}

/* 0x4AD1C8 / 0x4B0960: the file device base and its named subclass constructors. gcc 2.9
 * layout: vtable pointer at +0xA4 (0x688D48, then 0x689050), name +0xA8, +0xAC; upstream C++
 * would place clang's vptr at +0 over the link member. */
void g_60A738(void *link, void *owner) __asm__("_func_0060A738");
void g_574D78(void *p) __asm__("_func_00574D78");
void g_60A480(void *p) __asm__("_func_0060A480");
void game_4AD1C8(char *self) __asm__("_func_004AD1C8");
void game_4B0960(char *self, const char *name, int b, int c) __asm__("_func_004B0960");
void game_4AD1C8(char *self)
{
    *(unsigned *)(self + 0xA4) = 0x688D48;
    g_60A738(self, self);
    *(int *)(self + 0xC) = 0;
    g_574D78(self + 0x10);
    g_60A480(self + 0x40);
    g_60A480(self + 0x4C);
    g_60A480(self + 0x58);
    g_574D78(self + 0x64);
    *(int *)(self + 0x94) = 0;
    *(int *)(self + 0x98) = 0;
    *(int *)(self + 0x9C) = 0;
    *(int *)(self + 0xA0) = 0;
}
void game_4B0960(char *self, const char *name, int b, int c)
{
    game_4AD1C8(self);
    *(unsigned *)(self + 0xA4) = 0x689050;
    *(int *)(self + 0xC) = c;
    *(const char **)(self + 0xA8) = name ? name : (const char *)0x6B02B0;
    *(int *)(self + 0xAC) = b;
}

/* 0x4B1600: the volume file device constructor (vtable 0x689178 at +0xA4): the named device
 * over a2/a3/t0, then +0xB4 = a1, +0xB0 = (no name), +0xB8 = 0, +0xBC = t1. */
void game_4B1600(char *self, int a1, int a2, const char *a3, int t0, int t1) __asm__("_func_004B1600");
void game_4B1600(char *self, int a1, int a2, const char *a3, int t0, int t1)
{
    game_4B0960(self, a3, a2, t0);
    *(int *)(self + 0xBC) = t1;
    *(int *)(self + 0xB0) = a3 == 0;
    *(int *)(self + 0xB4) = a1;
    *(unsigned *)(self + 0xA4) = 0x689178;
    *(int *)(self + 0xB8) = 0;
}

/* 0x4B1C10: the archive (VOL) device constructor: the volume file device with all five
 * arguments passed through, vtable 0x689268, the table at +0xC4 and its cache at +0xE8. */
void g_4B3790(void *p) __asm__("_func_004B3790");
void g_4B1A98(void *p) __asm__("_func_004B1A98");
void game_4B1C10(char *self, int a1, int a2, const char *a3, int t0, int t1) __asm__("_func_004B1C10");
void game_4B1C10(char *self, int a1, int a2, const char *a3, int t0, int t1)
{
    game_4B1600(self, a1, a2, a3, t0, t1);
    *(unsigned *)(self + 0xA4) = 0x689268;
    g_4B3790(self + 0xC4);
    g_4B1A98(self + 0xE8);
    *(int *)(self + 0xEC) = 0;
    *(char **)(self + 0xC4 + 0xC) = self + 0xE8;
}

/* 0x4AF8B8: finds the device for a path (0x4AFA78, a0 passed through) and calls its vtable
 * entry +0xA0 (vptr at +0xA4) with (a0, a1, 1). */
char *g_4AFA78(int a0) __asm__("_func_004AFA78");
int game_4AF8B8(int a0, int a1) __asm__("_func_004AF8B8");
int game_4AF8B8(int a0, int a1)
{
    char *dev = g_4AFA78(a0);
    char *e = *(char **)(dev + 0xA4) + 0xA0;
    return ((int (*)(void *, int, int, int))*(char **)(e + 4))(dev + *(short *)e, a0, a1, 1);
}

/* 0x4B0FD8: the plain file device's read(file, {dst, len}): file+0xC is the open state
 * { fd, pos, cached, cache[64] pointer }; bytes left in the cache (at its end) go first,
 * 64-byte aligned runs are read straight into dst (0x550D88 is a DMA read: aligned buffers
 * only, an unaligned dst is read into the aligned part inside it and moved down), the tail goes
 * through the cache. Returns the bytes advanced, clamped to the file size (file+4 -> +0x90). */
void g_5A47D4(void *d, const void *s, unsigned n) __asm__("_func_005A47D4");
int game_4B0FD8(void *dev, char *file, unsigned *req) __asm__("_func_004B0FD8");
int game_4B0FD8(void *dev, char *file, unsigned *req)
{
    unsigned *st = *(unsigned **)(file + 0xC);
    unsigned dst = req[0], len = req[1], pos = st[1], have = st[2];
    unsigned char *cache = (unsigned char *)st[3];
    for (;;) {
        if (have) {
            unsigned n = have < len ? have : len;
            g_5A4724((void *)dst, cache + 0x40 - have, (int)n);
            have -= n; dst += n; len -= n; pos += n;
            if (!len)
                break;
        }
        if (!(dst & 0x3F) && !(len & 0x3F)) {
            if (len)
                g_550D88((int)st[0], (void *)dst, (int)len);
            pos += len;
            break;
        }
        unsigned up = (dst + 0x3F) & ~0x3Fu;
        if (dst == up) {
            unsigned n = len & ~0x3Fu;
            if (n) {
                g_550D88((int)st[0], (void *)dst, (int)n);
                dst += n; len -= n; pos += n;
            }
        } else {
            unsigned end = (dst + len) & ~0x3Fu;
            if (up < end) {
                unsigned n = end - up;
                g_550D88((int)st[0], (void *)up, (int)n);
                g_5A47D4((void *)dst, (void *)up, n);
                dst += n; len -= n; pos += n;
            }
        }
        g_550D88((int)st[0], cache, 0x40);
        have = 0x40;
    }
    st[2] = have;
    unsigned size = *(unsigned *)(*(char **)(file + 4) + 0x90);
    unsigned np = size < pos ? size : pos;
    int r = (int)(np - st[1]);
    st[1] = np;
    return r;
}

/* 0x4B0E28: opens the file behind a request. Param { state, item, f8, conn }; Item has its
 * lock at +0x48, state at +0x74 and its 20-byte block at +0x84. State 0 asks the device to
 * locate the item (vtable +0xC8, called with the 20-byte result's address first and `this`
 * second) and to open it (+0xD0); others open it directly (0x550D58). An opened file gets a
 * connection { handle, 0, 0, 64-byte cache } from the pools at 0x84D5C0 / 0x84D5E0. */
int g_4AC798(int lock) __asm__("_func_004AC798");
void g_4AC7B8(int lock) __asm__("_func_004AC7B8");
void g_4ADD70(void *self, void *prm) __asm__("_func_004ADD70");
int g_550D58(int a, int b, int c, int d) __asm__("_func_00550D58");
void *g_575C00(void *pool, int a) __asm__("_func_00575C00");
int game_4B0E28(char *self, int *prm) __asm__("_func_004B0E28");

static void Attach(char *self, int *prm, int r)
{
    if (!r) {
        prm[0] = 9;
        return;
    }
    g_4ADD70(self, prm);
    int *c = (int *)g_575C00((void *)0x84D5C0, 0);
    c[0] = r;
    c[1] = 0;
    c[2] = 0;
    c[3] = (int)g_575C00((void *)0x84D5E0, 0);
    prm[3] = (int)c;
}

int game_4B0E28(char *self, int *prm)
{
    int r = -1;
    char *item = (char *)prm[1];
    int lock = *(int *)(item + 0x48);
    int state = *(int *)(item + 0x74);
    int ctx = g_4AC798(lock);
    if (state == 3) {
        r = 0;
    } else if (state == 0) {
        int res[8] = { 0 };
        char *e = *(char **)(self + 0xA4) + 0xC8;
        ((void (*)(void *, void *, void *))*(char **)(e + 4))(res, self + *(short *)e, item);
        int *dst = (int *)(item + 0x84);
        for (int i = 0; i < 5; i++)
            dst[i] = res[i];
        if (dst[0] == 0) {
            e = *(char **)(self + 0xA4) + 0xD0;
            r = ((int (*)(void *, int, int, int))*(char **)(e + 4))(self + *(short *)e, ctx, res[5], dst[3]);
            Attach(self, prm, r);
        }
    } else {
        r = g_550D58(0, -1, 0x8000, ctx);
        Attach(self, prm, r);
    }
    g_4AC7B8(lock);
    return r;
}

/* 0x4B1950: the file device's open(ctx, lsn, size): on a path device (+0xB0 == 0) the full
 * path (0x4B18B0) is built and the start becomes a byte offset; returns 0x550D28's handle,
 * which the upstream source dropped. */
void g_4B18B0(void *self, char *out) __asm__("_func_004B18B0");
int game_4B1950(char *self, int unused, int a, int b) __asm__("_func_004B1950");
int game_4B1950(char *self, int unused, int a, int b)
{
    (void)unused;
    char path[512], *p = 0;
    if (!*(int *)(self + 0xB0)) {
        a <<= 11;
        g_4B18B0(self, path);
        p = path;
    }
    return g_550D28(a, b, 0x8000, p);
}

/* 0x4B0210: marks a streaming decoder finished (+0x3290) and runs 0x4B0610 on it. */
void g_4B0610(void *self) __asm__("_func_004B0610");
void game_4B0210(char *self) __asm__("_func_004B0210");
void game_4B0210(char *self)
{
    *(int *)(self + 0x3290) = 1;
    g_4B0610(self);
}

/* 0x551728: an interrupt-side completion: signals the semaphore at 0x64C718 (the `ei` that
 * follows is a no-op here). */
void g_578480(int sema) __asm__("_func_00578480");
int game_551728(void) __asm__("_func_00551728");
int game_551728(void)
{
    g_578480(*(int *)0x64C718);
    return 0;
}

/* 0x30A678 / 0x305270: a task object base (vtable 0x674F30 at +4) and a derived one (vtable
 * 0x674A58) holding a value from *a1 at +0x10 and an empty red-black-tree-style map at +0x18
 * (header node of 0x18 bytes from the allocator 0x326750 on the default heap 0x5EFEA0: parent
 * 0, left = right = itself). */
void g_328420(void *self) __asm__("_func_00328420");
int *g_5EFEA0(void) __asm__("_func_005EFEA0");
int *g_326750(int size, int align, int heap) __asm__("_func_00326750");
void game_30A678(char *self) __asm__("_func_0030A678");
void game_305270(char *self, int *a1) __asm__("_func_00305270");
void game_30A678(char *self)
{
    g_328420(self);
    *(int *)(self + 0xC) = 0;
    *(int *)(self + 0x8) = 0;
    *(unsigned *)(self + 0x4) = 0x674F30;
}
void game_305270(char *self, int *a1)
{
    game_30A678(self);
    char *m = self + 0x18;
    *(unsigned *)(self + 0x4) = 0x674A58;
    *(int *)(self + 0x14) = 0;
    *(int *)(self + 0x10) = *a1;
    *(int *)(m + 4) = 0;
    int *node = g_326750(0x18, 4, *g_5EFEA0());
    *(int *)(m + 8) = 0;
    *(int **)(m + 4) = node;
    *(char *)(m + 0xC) = 0;
    node[0] = 0;
    node[1] = 0;
    node[2] = (int)node;
    node[3] = (int)node;
    *(int *)(self + 0x28) = 0;
}

/* 0x328420: the reference-counted object root: count 0, vtable 0x676958 at +4. */
void game_328420(int *self) __asm__("_func_00328420");
void game_328420(int *self)
{
    self[0] = 0;
    self[1] = 0x676958;
}

/* 0x328C60: fixed-size pool alloc: takes the first block (list at +0x30) with a free slot,
 * moving it to the front; a new block (0x328A80) when none. Pool: count of free slots +0x3C,
 * slots per block +0x44, in use +0x48 (peak +0x4C). Block: prev +4, next +8, used +0xC,
 * free list +0x10; slots carry their block pointer before the data. */
void *g_328A80(void *pool) __asm__("_func_00328A80");
void g_328BE0(void *pool, void *node) __asm__("_func_00328BE0");
void g_328C08(void *pool, void *node) __asm__("_func_00328C08");
void *game_328C60(char *pool) __asm__("_func_00328C60");
void *game_328C60(char *pool)
{
    unsigned *P = (unsigned *)pool;
    unsigned *node = 0;
    if (P[0x3C / 4]) {
        unsigned *head = (unsigned *)P[0x30 / 4];
        for (node = head; node; node = (unsigned *)node[2]) {
            unsigned total = P[0x44 / 4];
            if (node[3] < total) {
                if (node != head && node[3] < total - 1) {
                    g_328C08(pool, node);
                    g_328BE0(pool, node);
                }
                break;
            }
        }
    }
    if (!node) {
        node = (unsigned *)g_328A80(pool);
        g_328BE0(pool, node);
    }
    if (!node[4]) {
        static int n;
        if (n++ < 4) {
            char m[200];
            int k = snprintf(m, sizeof m, "[pool] %p empty block %p: used %u/%u free-count %u size %u head %p\n", pool, (void *)node, node[3], P[0x44 / 4], P[0x3C / 4], P[0x40 / 4], (void *)P[0x30 / 4]);
            gt4_tty(m, k);
        }
    }
    unsigned used = P[0x48 / 4] + 1;
    P[0x48 / 4] = used;
    if (P[0x4C / 4] < used)
        P[0x4C / 4] = used;
    P[0x3C / 4]--;
    node[3]++;
    unsigned *slot = (unsigned *)node[4];
    node[4] = *slot;
    *slot = (unsigned)node;
    return slot + 1;
}

/* 0x2F3318 hClass::hClass(): the task object over 0x83CEF0, vtable 0x6736A8 at +4, +0x2C = 0,
 * +0x30 = -1 (short), +0x34 = 0; 0x38 bytes (the upstream class gained a clang vptr). */
void game_2F3318(char *self) __asm__("_func_002F3318");
void game_2F3318(char *self)
{
    int arg = 0x83CEF0;
    game_305270(self, (int *)arg);
    *(short *)(self + 0x30) = -1;
    *(unsigned *)(self + 4) = 0x6736A8;
    *(int *)(self + 0x34) = 0;
    *(int *)(self + 0x2C) = 0;
}

/* 0x309CC0 hObject::GetClassID: the class id word at 0x619C88. */
int game_309CC0(void) __asm__("_func_00309CC0");
int game_309CC0(void) { return *(int *)0x619C88; }

/* 0x326FD8 MSymbolMap::getSymbolID(const String &): the id of a symbol in the map<String, int>
 * at +0x30, giving an unknown one the next id (+0x40). Uses the game's tree helpers (results
 * returned through a first hidden argument): find 0x5F1CA0, lower_bound 0x5F1D68, insert with
 * hint 0x5F1DE8. Strings are libstdc++ v2 reps { len, cap, ref, selfish } before the chars. */
void g_576788(void *m) __asm__("_func_00576788");
void g_5767C0(void *m) __asm__("_func_005767C0");
void g_5F1CA0(char **it, void *tree, char **key) __asm__("_func_005F1CA0");
void g_5F1D68(char **it, void *tree, char **key) __asm__("_func_005F1D68");
void g_5F1DE8(char **it, void *tree, char **hint, char **value) __asm__("_func_005F1DE8");
int g_5C2A50(const void *a, const void *b, unsigned pos, unsigned n) __asm__("_func_005C2A50");
char *g_5C2560(void *rep) __asm__("_func_005C2560");
const char **g_5C11A8(void) __asm__("_func_005C11A8");
void g_326798(void *p, int size, int align, const char *name) __asm__("_func_00326798");
int game_326FD8(char *self, char **key) __asm__("_func_00326FD8");
int game_326FD8(char *self, char **key)
{
    char *tree = self + 0x30;
    char *it;
    int r;
    g_576788(self);
    g_5F1CA0(&it, tree, key);
    if (it != *(char **)(tree + 4)) {
        r = *(int *)(it + 0x14);
    } else {
        r = (*(int *)(self + 0x40))++;
        char *lb;
        g_5F1D68(&lb, tree, key);
        if (lb == *(char **)(tree + 4) || g_5C2A50(key, lb + 0x10, 0, ~0u) < 0) {
            int *rep = (int *)(*key - 0x10);
            char *value[2];
            value[0] = rep[3] ? g_5C2560(rep) : (rep[2]++, *key);
            value[1] = 0;
            char *hint = lb;
            g_5F1DE8(&lb, tree, &hint, value);
            int *vr = (int *)(value[0] - 0x10);
            if (--vr[2] == 0)
                g_326798(vr, vr[1] + 0x10, 4, *g_5C11A8());
        }
        *(int *)(lb + 0x14) = r;
    }
    g_5767C0(self);
    return r;
}

/* 0x5EEAF0: _Rb_tree erase of a subtree of map<..., HObject> nodes (0x18 bytes: left +8,
 * right +0xC, value +0x14 released by 0x323B60): right subtrees recursively, then along the
 * left spine, each node back to the default heap. */
void g_323B60(void *v, int how) __asm__("_func_00323B60");
void game_5EEAF0(void *tree, char *node) __asm__("_func_005EEAF0");
void game_5EEAF0(void *tree, char *node)
{
    while (node) {
        game_5EEAF0(tree, *(char **)(node + 0xC));
        char *left = *(char **)(node + 8);
        g_323B60(node + 0x14, 2);
        g_326798(node, 0x18, 4, *(const char **)g_5EFEA0());
        node = left;
    }
}

/* 0x4ACBA0: does the device own this path? Checks its prefix list at +0xF4, else asks 4B0A38
   (the decomp dropped the name on that tail call). */
int g_4AE9E8(const char *prefix, const char *name) __asm__("_func_004AE9E8");
int g_4B0A38(char *self, const char *name) __asm__("_func_004B0A38");
int game_4ACBA0(char *self, const char *name) __asm__("_func_004ACBA0");
int game_4ACBA0(char *self, const char *name)
{
    const char **p = *(const char ***)(self + 0xF4);
    if (!p) return g_4B0A38(self, name);
    for (; *p; p++)
        if (g_4AE9E8(*p, name)) return 1;
    return 0;
}

/* FileInstrumentStream ctor (0x44D410): file-stream base 4AFBF8, the reset callback {0x44D540, 0}
   at +0x18 and the gcc vtable 0x6883D8 at +0x20 (after the base's data). */
void g_4AFBF8(char *self) __asm__("_func_004AFBF8");
extern char fis_reset_cb[] __asm__("_func_0044D540");
void game_44D410(char *self) __asm__("_FileInstrumentStream__structor_0");
void game_44D410(char *self)
{
    g_4AFBF8(self);
    *(void **)(self + 0x18) = fis_reset_cb;
    *(int *)(self + 0x1C) = 0;
    *(unsigned *)(self + 0x20) = 0x6883D8;
}

/* mMusic ctor (0x2C3A88): hObject base, vtable 0x66F400, two zeroed fields and a volume
   {1.0f, 0, -1} at +0x18. */
void game_2C3A88(char *self) __asm__("_mMusic__structor_0");
void game_2C3A88(char *self)
{
    game_30A678(self);
    *(unsigned *)(self + 4) = 0x66F400;
    *(int *)(self + 0x10) = 0;
    *(int *)(self + 0x14) = 0;
    *(float *)(self + 0x18) = 1.0f;
    *(int *)(self + 0x1C) = 0;
    *(int *)(self + 0x20) = -1;
}

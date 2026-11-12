/* mOSKeyboard::initialize (0x2C48A8): builds the on-screen keyboard key table from the script
   module. Missing from the decomp; written from the original's call sequence. Strings are
   libstdc++ v2 reps {len, cap, ref, sel} placed before the chars (shared empty rep 0x659FA8).
   Script values are handles (one pointer); their vtables hold 8-byte {s16 off, s16, fn} entries
   at obj+4: slot 0x70 = element(i) -> Handle*, 0x58 = int value, 0x18 = string value. */
typedef struct { int len, cap, ref, sel; } Rep;
typedef struct { const char *name; } Alloc;

/* vector<Key> at this+0x48: begin +4, end +8. Key is 0x24 bytes. */
typedef struct { int enabled; char *str[4]; int val[4]; } Key;
typedef struct { int unk0; Key *begin, *end, *cap; } KeyVec;

extern Rep g_osk_empty_rep __asm__("_D_00659FA8");
char *k_5C2560(Rep *r) __asm__("_func_005C2560");
int k_strlen(const char *s) __asm__("_strlen");
void *k_5C2630(void *s, int pos, int n, const char *lit, int len) __asm__("_func_005C2630");
Alloc *k_5C11A8(void) __asm__("_func_005C11A8");
void k_326798(void *p, int size, int align, const char *name) __asm__("_func_00326798");
int k_GetID(void *str) __asm__("_HSymID__GetID");
void k_306D98(void *o, void *name) __asm__("_func_00306D98");
int k_305CF8(int h, void *name) __asm__("_func_00305CF8");
void k_2EFBF0(void *o) __asm__("_func_002EFBF0");
void k_3069F8(int h, void *out, void *name) __asm__("_func_003069F8");
void k_5E8E40(KeyVec *v, Key *pos, unsigned n, const Key *x) __asm__("_func_005E8E40");
void k_309360(void *dst, void *src) __asm__("_func_00309360");
void k_309378(void *o, int f) __asm__("_func_00309378");
int k_25C110(int m) __asm__("_func_0025C110");
int k_getName(int m) __asm__("_hModule__getName");
char *k_229D40(int a, int name, void *str) __asm__("_func_00229D40");
void k_2ED590(void *o, const int *v) __asm__("_func_002ED590");
void k_2ED5C0(void *o, int f) __asm__("_func_002ED5C0");
void k_304188(void *o, const int *v) __asm__("_func_00304188");
void k_3041B8(void *o, int f) __asm__("_func_003041B8");
void k_3285A8(void *o) __asm__("_func_003285A8");
void k_3285F8(void *o) __asm__("_func_003285F8");

#define LIT(a) ((const char *)(a))

typedef struct { short off, pad; void *fn; } VEnt;
#define VENT(o, slot) ((VEnt *)(*(char **)((char *)(o) + 4) + (slot)))

static void **v_elem(void *o, int i) {
    VEnt *e = VENT(o, 0x70);
    return ((void **(*)(void *, int))e->fn)((char *)o + e->off, i);
}
static int v_int(void *o) {
    VEnt *e = VENT(o, 0x58);
    return ((int (*)(void *))e->fn)((char *)o + e->off);
}
static void v_str(void *o, char **ret) {
    VEnt *e = VENT(o, 0x18);
    ((void (*)(char **, void *))e->fn)(ret, (char *)o + e->off);
}
/* obj[i][k] -> int */
static int elem_int(void *o, int i) { return v_int(*v_elem(o, i)); }

static void str_empty(char **s) {
    Rep *r = &g_osk_empty_rep;
    if (r->sel) *s = k_5C2560(r);
    else { r->ref++; *s = (char *)(r + 1); }
}
static void str_init(char **s, const char *lit) {
    str_empty(s);
    k_5C2630(s, 0, -1, lit, k_strlen(lit));
}
static void str_release(char **s) {
    Rep *q = (Rep *)(*s - 0x10);
    if (--q->ref == 0) k_326798(q, q->cap + 0x10, 4, k_5C11A8()->name);
}
static void str_copy(char **dst, char *src) {
    Rep *r = (Rep *)(src - 0x10);
    if (r->sel) *dst = k_5C2560(r);
    else { r->ref++; *dst = src; }
}
static int sym(const char *lit) {
    char *s; int id;
    str_init(&s, lit);
    id = k_GetID(&s);
    str_release(&s);
    return id;
}

/* resize(keys, n, Key()) */
static void keys_resize(KeyVec *v, unsigned n) {
    Key tmp; int k; unsigned cnt;
    tmp.enabled = 0;
    for (k = 0; k < 4; k++) { str_empty(&tmp.str[k]); tmp.val[k] = 0; }
    cnt = (unsigned)(v->end - v->begin);
    if (n < cnt) {
        Key *p, *e = v->end, *nb = v->begin + n;
        for (p = nb; p != e; p++)
            for (k = 3; k >= 0; k--) str_release(&p->str[k]);
        v->end = nb;
    } else {
        k_5E8E40(v, v->end, n - cnt, &tmp);
    }
    for (k = 3; k >= 0; k--) str_release(&tmp.str[k]);
}

static void hassign(void **dst, void *src) {
    if (src) k_3285A8(src);
    if (*dst) k_3285F8(*dst);
    *dst = src;
}

int mOSKeyboard__initialize(char *self, char *rc) __asm__("_mOSKeyboard__initialize");
int mOSKeyboard__initialize(char *self, char *rc) {
    void *mod[4] = {0}, *h40[4], *h50[4], *h70[4], *h80[4], *hD0[4];
    int id, i, j, total, zero;
    char *s, *sD0;
    KeyVec *keys = (KeyVec *)(self + 0x48);

    id = sym(LIT(0x69C5B0));
    k_306D98(mod, &id);
    str_init(&s, LIT(0x69C5C0));
    i = k_305CF8((int)mod[0], &s);
    str_release(&s);
    if (i == 0) goto out;

    k_2EFBF0(h40);
    id = sym(LIT(0x69C5D0));
    k_3069F8((int)mod[0], h40, &id);
    if (h40[0]) {
        *(int *)(self + 0x30) = elem_int(h40[0], 0);
        *(int *)(self + 0x40) = elem_int(h40[0], 1);
        *(int *)(self + 0x38) = elem_int(h40[0], 2);
    }

    k_2EFBF0(h50);
    id = sym(LIT(0x69C5E0));
    k_3069F8((int)mod[0], h50, &id);
    if (h50[0]) {
        total = *(int *)(self + 0x38) * *(int *)(self + 0x40) * *(int *)(self + 0x30);
        keys_resize(keys, (unsigned)total);
        for (i = 0; i < total; i++) {
            keys->begin[i].enabled = 1;
            for (j = 0; j < 4; j++) {
                char *str;
                k_309360(h70, v_elem(h50[0], i * 4 + j));
                v_str(*v_elem(h70[0], 0), &str);
                str_release(&keys->begin[i].str[j]);
                str_copy(&keys->begin[i].str[j], str);
                str_release(&str);
                keys->begin[i].val[j] = elem_int(h70[0], 1);
                k_309378(h70, 2);
            }
        }
    }

    id = sym(LIT(0x69C5F0));
    k_3069F8((int)mod[0], h50, &id);
    if (h50[0]) {
        int m = *(int *)(rc + 0x1D08);
        int a = k_25C110(m);
        total = *(int *)(self + 0x38) * *(int *)(self + 0x40) * *(int *)(self + 0x30);
        keys_resize(keys, (unsigned)total);
        for (i = 0; i < total; i++) {
            k_309360(h70, v_elem(h50[0], i));
            keys->begin[i].enabled = elem_int(h70[0], 0) != 0;
            if (keys->begin[i].enabled) {
                for (j = 0; j < 4; j++) {
                    char *r;
                    k_309360(h80, v_elem(h70[0], j + 1));
                    v_str(*v_elem(h80[0], 0), &sD0);
                    r = k_229D40(a, k_getName(m), &sD0);
                    if (r) k_5C2630(&sD0, 0, -1, r, k_strlen(r));
                    str_release(&keys->begin[i].str[j]);
                    str_copy(&keys->begin[i].str[j], sD0);
                    keys->begin[i].val[j] = elem_int(h80[0], 1);
                    str_release(&sD0);
                    k_309378(h80, 2);
                }
            }
            k_309378(h70, 2);
        }
    }

    zero = 0; k_2ED590(hD0, &zero); hassign(h40, hD0[0]); k_2ED5C0(hD0, 2);
    zero = 0; k_2ED590(hD0, &zero); hassign(h50, hD0[0]); k_2ED5C0(hD0, 2);
    zero = 0; k_304188(hD0, &zero); hassign(mod, hD0[0]); k_3041B8(hD0, 2);
    k_2ED5C0(h50, 2);
    k_2ED5C0(h40, 2);
out:
    k_3041B8(mod, 2);
    return 0;
}

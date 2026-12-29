/* compiler: ee-gcc2.96-no-strict-aliasing */
/* A film is read from the card into the developer's buffer (2: the file is damaged, which the game says).
   GT4 port: a film names its cars and wheels, and one this game has not (a Spec II film's, without its disc or
   specii_cars.bin) closes the game as it is developed. Such a film is refused as a damaged one is. */
struct Result { int value; };
struct VEI { short delta; short index; void (*fn)(void *, int, int, float); };
struct VEF { short delta; short index; void (*fn)(void *, float); };
struct Vec { int x; char *b; char *e; char *c; };
struct Loc { char *vtbl; int a; char pad[8]; Vec v; char pad2[0x10]; };
extern "C" char D_00661718[];
extern "C" char D_0065CE00[];
extern "C" char D_006235A8[];
extern "C" Result func_001CD410(int, int, Vec *) throw();
extern "C" int func_001D4E60(char *, int, int, int, float, float);
extern "C" void *func_005A4724(void *, const void *, unsigned);
extern "C" void free(char *) throw();
extern "C" long long func_00443E00(void *db, int name, int table);
extern "C" int gt4_disc_has(const char *path);
extern "C" void gt4_dbg(const char *, ...);
static inline int status(const Result *const x) { return x->value; }
static inline void progress(Loc *const self, float value) {
    VEF *e = (VEF *)(self->vtbl + 0x10);
    e->fn((char *)self + e->delta, value);
}
static inline void fin(Loc *l, char *vt2) {
    if (l->v.b) free(l->v.b);
    l->vtbl = vt2;
}

/* The film's data is read as func_0033AA58 and func_0033A8C0 read it, but only for its names */
static const char *chunk(const char *p, const char *end, const char *id) {
    for (; p + 9 <= end; p++)
        if (p[0] == id[0] && p[1] == id[1] && p[2] == id[2] && p[3] == id[3]) return p + 8; /* (past the length) */
    return 0;
}
static const char *word(const char **p, const char *end) {
    const char *from = *p, *at = from;
    while (at < end && *at) at++;
    if (at >= end) return 0;
    *p = at + 1;
    return from;
}
static int has_car(const char *name) {
    return func_00443E00(D_006235A8, (int)name, 0) != -1 || func_00443E00(D_006235A8, (int)name, 0x26) != -1;
}
static int has_wheel(const char *name) {
    static const char none[] = "default", dir[] = "wheel/lod/";
    char path[80];
    int n = 0, i;
    for (i = 0; none[i] && name[i] == none[i]; i++) {}
    if (!*name || (!none[i] && !name[i])) return 1;
    for (i = 0; dir[i]; i++) path[n++] = dir[i];
    for (i = 0; name[i] && n < 79; i++) path[n++] = name[i];
    path[n] = 0;
    return gt4_disc_has(path);
}
/* 0: a car or a wheel in it that this game has not. A film laid out some other way is left to the game */
static int film_fits(const char *p, const char *end) {
    const char *at = chunk(p, end, "RHDR"), *s;
    int cars, i;
    if (!at) return 1;
    at++; /* version */
    if (!word(&at, end) || !word(&at, end) || at >= end) return 1; /* course (an unknown one develops), race */
    cars = (unsigned char)*at++;
    for (i = 0; i < cars; i++) {
        s = word(&at, end);
        if (!s || !word(&at, end)) return 1; /* car, colour */
        if (!has_car(s)) { gt4_dbg("film: no car %s here, not developed", s); return 0; }
        at++; /* paint */
    }
    for (i = 0; i < cars; i++) {
        const char *of = chunk(at, end, "CDTL");
        if (!of) return 1;
        at = of + 1; /* version */
        if (!word(&at, end) || !word(&at, end)) return 1; /* tyres */
        s = word(&at, end);
        if (!s) return 1;
        if (!has_wheel(s)) { gt4_dbg("film: no wheel %s here, not developed", s); return 0; }
    }
    return 1;
}

extern "C" int func_001D0828(int arg0, int arg1, char *arg2, int arg3) {
    struct { Loc v; char pad[112]; } loc__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Loc &loc = loc__gt4buf.v;
    loc.vtbl = D_00661718;
    loc.a = arg3;
    char *vt2 = D_0065CE00;
    VEF *e1 = (VEF *)(D_00661718 + 0x10);
    e1->fn((char *)&loc + e1->delta, 0.0f);
    progress(&loc, 0.98f);
    loc.v.b = 0;
    loc.v.e = 0;
    loc.v.c = 0;
    Result result = func_001CD410(arg0, arg1, &loc.v);
    int r = result.value;
    if (status(&result)) {
        fin(&loc, vt2);
        return r;
    }
    char *s0 = loc.v.b;
    int n = func_001D4E60(s0, loc.v.e - s0, 0, 1, 0x1.4f0328p-1f, 0x1.61f968p-2f);
    if (n < 0) {
        fin(&loc, vt2);
        return 2;
    }
    progress(&loc, 1.0f);
    if (n > 0x14000 || !film_fits(s0 + 8, s0 + 8 + n)) {
        fin(&loc, vt2);
        return 2;
    }
    func_005A4724(arg2, s0 + 8, n);
    *(int *)(arg2 + 0x14000) = n;
    progress(&loc, 1.0f);
    fin(&loc, vt2);
    return 0;
}

/* compiler: ee-gcc2.96-no-strict-aliasing */
struct Voice {
    char pad00[0x34];
    int stateIndex;
    char pad38[0x14];
    float accum;
    char pad50[0x10];
    int state;
};
/* gcc 2.96 member function pointers {delta, index, fn}; this table holds plain functions (index -1) */
struct Handler { short delta; short index; void (*fn)(void *); };
extern Handler D_006C89F8[];
extern "C" unsigned long long func_0055A810(Voice *);
extern "C" int func_0055B360(Voice *v) {
    { const Handler &h = D_006C89F8[v->stateIndex >> 4]; h.fn((char *)v + h.delta); }
    int done = 0;
    if (v->state != 3) {
        v->accum += (float)func_0055A810(v);
    } else {
        done = 1;
    }
    return done;
}

/* Port: the spec row id is 64 bits (table index in the high word, row in the low); the EE passes the
 * whole register through to func_00448A58. The decomp took it as a pointer, dropping the table. */
struct D_LocalBuf {
    char pad[0xF];
    unsigned char bF;
    unsigned char b10;
};

extern "C" int func_00448A58(long long id, D_LocalBuf *out);

extern "C" int func_00448788(long long id, int *arg1, int *arg2) {
    struct { D_LocalBuf v; char pad[64]; } buf__gt4buf; /* the callee fills a stack buffer longer than this struct */
    D_LocalBuf &buf = buf__gt4buf.v;
    if (func_00448A58(id, &buf)) {
        *arg1 = buf.bF;
        *arg2 = buf.b10;
        return 1;
    }
    return 0;
}

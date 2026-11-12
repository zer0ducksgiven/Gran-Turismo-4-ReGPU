/* compiler: ee-gcc2.96-no-strict-aliasing */
typedef unsigned int u32;
typedef long long s64;
struct Record { int x[6]; };
struct Obj { Record *base; u32 count; };
extern "C" void func_00461E50(Obj *, int) throw();
extern "C" long long func_0044FEC0(int);
extern "C" Record func_00462288(s64 *key, u32 *index, int gt4_p2 = 0) {
    struct { Obj v; char pad[64]; } obj__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Obj &obj = obj__gt4buf.v;
    u32 i = 0;
    func_00461E50(&obj, 12);
    if (obj.count) {
    u32 off = 0;
    do {
        Record *r = (Record *)(off + (u32)obj.base);
        if (*key == func_0044FEC0(r->x[1])) {
            if (index) *index = i;
            return *(Record *)(off + (u32)obj.base);
        }
    } while (++i < obj.count && (off += 24, 1));
    }
    if (index) *index = 0;
    return *obj.base;
}

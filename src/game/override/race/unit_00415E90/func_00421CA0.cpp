#include "types.h"
/* GT4 port: the EE wrapper passes the float argument registers through to the callee untouched;
 * natively they are carried explicitly (callers already pass them). */
typedef unsigned int u128 __attribute__((mode(TI)));
struct Mat {
    u128 row[4];
    Mat() {}
    Mat(const Mat &o) {
        row[0] = o.row[0];
        row[1] = o.row[1];
        row[2] = o.row[2];
        row[3] = o.row[3];
    }
};
extern "C" void func_004874F0(const void *q, Mat *out, f32 tx, f32 ty, f32 tz);
extern "C" Mat func_00421CA0(const void *src, f32 tx, f32 ty, f32 tz) {
    struct { Mat v; char pad[80]; } m__gt4buf; /* GT4 port: the callee fills the caller's stack buffer, which may be longer than this struct */
    Mat &m = m__gt4buf.v;
    func_004874F0(src, &m, tx, ty, tz);
    return m;
}

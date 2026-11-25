/* compiler: ee-gcc2.96-no-strict-aliasing */
/* GT4 port: func_004758B8 takes only the six floats (on the EE q sat in a0, apart from the float
 * registers, so passing it changed nothing); natively it would shift every float argument, and
 * the race pause menu's focus search (func_00475AF0) never found the next item. */
struct V { float a, b; };
struct Q { float a, b; int mode; };
extern "C" int func_004758B8(float, float, float, float, float, float);

extern "C" int func_004759B0(Q *q, char *a, char *b) {
    if (a == 0 || b == 0) return 1;
    {
        {
            int m = q->mode;
            a += 0x90;
            b += 0x90;
            V *pa = (V *)a;
            V *pb = (V *)b;
            switch (m) {
            case 0:
                return func_004758B8(-pa->b, pa->a, -pb->b, pb->a, -q->b, q->a);
            case 1:
                return func_004758B8(pa->b, -pa->a, pb->b, -pb->a, q->b, -q->a);
            case 2:
                return func_004758B8(pa->a, pa->b, pb->a, pb->b, q->a, q->b);
            case 3:
                return func_004758B8(-pa->a, -pa->b, -pb->a, -pb->b, -q->a, -q->b);
            default:
                return 0;
            }
        }
    }
}

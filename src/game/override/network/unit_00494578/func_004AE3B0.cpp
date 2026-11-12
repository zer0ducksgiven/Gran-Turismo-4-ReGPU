struct Pair { int a; int b; };
struct Key { int a; int b; int c; int d; };
struct Result { int w[6]; };

extern "C" Result func_004AE440(int x, int y, const Key *k, int z, int);

extern "C" Result func_004AE3B0(int x, int y, const Pair *p, int z, int gt4_p4 = 0) {
    Key k;
    k.a = p->a;
    k.b = p->b;
    k.c = 0;
    k.d = 0;
    return func_004AE440(x, y, &k, z, gt4_p4);
}

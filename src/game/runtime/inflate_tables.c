/* 0x572D98: builds an inflate Huffman decoding table (the Info-ZIP huft_build scheme) for the
 * decoder at 0x573360. Entries are { next, n, b, e }: e > 16 links a sub-table of e - 16 bits
 * through next, e == 16 is a literal n, e == 15 ends the block, otherwise e extra bits follow
 * and n is the base. Tables come from the stream's arena (stream + 0x2C), which the caller
 * resets before each block. Free-written for the port: the original is asm-only.
 * Returns 0 when complete, 1 for an incomplete code, 2 for an oversubscribed one. */
typedef unsigned short u16;

typedef struct Huft {
    struct Huft *next;
    u16 n;
    unsigned char b, e;
} Huft;

#define BMAX 16
int snprintf(char *, unsigned, const char *, ...);
void gt4_tty(const char *, int);

int game_572D98(char *s, const int *lens, int count, int simple, const u16 *base, const u16 *extra,
                Huft **table, int *bits, int maxbits) __asm__("_func_00572D98");

static Huft *Take(char *s, int n)
{
    Huft **next = (Huft **)(s + 0x2C);
    Huft *t = *next;
    *next = t + n;
    return t;
}

int game_572D98(char *s, const int *lens, int count, int simple, const u16 *base, const u16 *extra,
                Huft **table, int *bits, int maxbits)
{
    int c[BMAX + 1] = { 0 };
    for (int i = 0; i < count; i++)
        c[lens[i]]++;
    if (c[0] == count) {
        *table = 0;
        *bits = 0;
        return 0;
    }

    int l = maxbits, j, k, g;
    for (j = 1; j <= BMAX && !c[j]; j++)
        ;
    k = j;
    if (l < j)
        l = j;
    for (g = BMAX; g && !c[g]; g--)
        ;
    if (l > g)
        l = g;
    *bits = l;

    int y = 1 << j;
    for (int i = j; i < g; i++, y <<= 1)
        if ((y -= c[i]) < 0)
            return 2;
    if ((y -= c[g]) < 0)
        return 2;
    c[g] += y;

    int x[BMAX + 1], v[288 + 32];
    x[1] = j = 0;
    for (int i = 1; i < g; i++)
        x[i + 1] = j += c[i];
    for (int i = 0; i < count; i++)
        if (lens[i])
            v[x[lens[i]]++] = i;
    int n = x[g];

    Huft *u[BMAX], *q = 0;
    int h = -1, w = -l, z = 0, idx = 0;
    unsigned code = 0;
    x[0] = 0;
    u[0] = 0;
    int *p = v;
    Huft r;
    for (; k <= g; k++) {
        for (int a = c[k]; a--;) {
            while (k > w + l) {
                h++;
                w += l;
                z = g - w;
                if (z > l)
                    z = l;
                int f = 1 << (j = k - w);
                if (f > a + 1) {
                    f -= a + 1;
                    int *xp = c + k;
                    if (j < z)
                        while (++j < z) {
                            if ((f <<= 1) <= *++xp)
                                break;
                            f -= *xp;
                        }
                }
                z = 1 << j;
                q = Take(s, z);
                if (h == 0)
                    *table = q;
                u[h] = q;
                if (h) {
                    x[h] = code;
                    r.b = (unsigned char)l;
                    r.e = (unsigned char)(16 + j);
                    r.next = q;
                    j = code >> (w - l);
                    u[h - 1][j] = r;
                }
            }
            r.b = (unsigned char)(k - w);
            r.next = 0;
            if (p >= v + n) {
                r.e = 99;
                r.n = 0;
            } else if (*p < simple) {
                r.e = (unsigned char)(*p < 256 ? 16 : 15);
                r.n = (u16)*p++;
            } else {
                r.e = (unsigned char)extra[*p - simple];
                r.n = base[*p++ - simple];
            }
            int f = 1 << (k - w);
            for (j = code >> w; j < z; j += f)
                q[j] = r;
            for (j = 1 << (k - 1); code & j; j >>= 1)
                code ^= j;
            code ^= j;
            while ((code & ((1 << w) - 1)) != (unsigned)x[h]) {
                h--;
                w -= l;
            }
        }
    }
    (void)idx;
    return y != 0 && g != 1;
}

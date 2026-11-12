/* 0x00493C70: the game's printf engine (behind 0x490A40 / 0x491690), natively.
 *
 * (ctx, put, dst, fmt, va): put(c, dst, ctx) writes one character (0x493428 stores the byte at
 * dst when dst is set); the engine advances dst after each character and ends the text with a 0.
 * Returns the count the original keeps (literal bytes scanned plus characters converted).
 *
 * Follows the original rather than C's printf:
 * - flags - + 0 space # (space has no effect); width and precision as digits or `*` (a `*`
 *   precision sets the width, as in the original); lengths h (16-bit), l (32-bit), L (64-bit)
 * - d u: decimal; t: decimal with a point before the last `precision` digits (%.2t of 1294 is
 *   "12.94", the game's fixed-point numbers; no precision, no point)
 * - i o: octal (both; i included), with a sign; x X: hex; c s
 * - e f g E G n p: the argument is skipped and nothing printed (no floating point here)
 * - %%: a percent; any other conversion drops the percent and prints the rest as text
 * - when ctx+0x74 is 0 the format is not interpreted at all
 * - a field narrower than prefix + digits + precision zeros loses precision zeros first
 * Literal text is UTF-8, decoded through the game's length table (0x6B0C80), and put() gets the
 * code point. */
typedef int s32; typedef unsigned int u32; typedef long long s64; typedef unsigned long long u64;
typedef __builtin_va_list va_list;
#define va_arg(v, t) __builtin_va_arg(v, t)

typedef int (*PutFn)(int c, char *dst, void *ctx);

typedef struct {
    PutFn put;
    char **dst;
    void *ctx;
} Out;

/* one character; 0 on success, as put() reports */
static int Emit(Out *o, int c)
{
    if (o->put(c, *o->dst, o->ctx))
        return -1;
    if (*o->dst)
        (*o->dst)++;
    return 0;
}

static int Repeat(Out *o, int c, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (Emit(o, c))
            return -1;
    return 0;
}

/* 0x4B95D0 with 0x493438: one UTF-8 character of *p, its byte length in *len */
static int NextChar(const unsigned char **p, int *len)
{
    const unsigned char *s = *p;
    const int n = ((const signed char *)0x006B0C80)[s[0]];
    int c;
    *len = n;
    switch (n) {
    case 1: c = s[0] & 0x7F; break;
    case 2: c = (s[0] & 0x1F) << 6 | (s[1] & 0x3F); break;
    case 3: c = (s[0] & 0x0F) << 12 | (s[1] & 0x3F) << 6 | (s[2] & 0x3F); break;
    case 4: c = (s[0] & 0x07) << 18 | (s[1] & 0x3F) << 12 | (s[2] & 0x3F) << 6 | (s[3] & 0x3F); break;
    default: return 0;
    }
    *p = s + n;
    return c;
}

/* 0x493628: sign/prefix, padding and precision zeros around digits[0..len) */
static int Field(Out *o, int flags, int width, int prec, int sign, const char *digits, int len, int base)
{
    char pre[4];
    int npre = 0, lead = 0, right = 0, zeros, room, count, i;
    if (prec < 0)
        prec = 1;
    if (width < 0)
        width = 0;
    if (base < 11) {
        if (sign != '-' && (flags & 2))
            sign = '+';
        if (sign)
            pre[npre++] = (char)sign;
    }
    if ((flags & 0x10) && base >= 8) {
        pre[npre++] = '0';
        if (base >= 16)
            pre[npre++] = (base & 1) ? 'X' : 'x';
    }
    zeros = prec - len;
    if (zeros < 0)
        zeros = 0;
    if ((len | zeros) == 0) {
        lead = width;
        npre = 0;
    } else {
        room = width - (npre + len) - zeros;
        if (room < 0) {
            zeros += room;
            if (zeros <= 0)
                zeros = len < 1;
        } else if (flags & 1)
            right = room;
        else if (flags & 4)
            zeros += room;
        else
            lead = room;
    }
    if (Repeat(o, ' ', lead))
        return -1;
    for (i = 0; i < npre; i++)
        if (Emit(o, pre[i]))
            return -1;
    if (Repeat(o, '0', zeros))
        return -1;
    for (i = 0; i < len; i++)
        if (Emit(o, digits[i]))
            return -1;
    if (Repeat(o, ' ', right))
        return -1;
    count = lead + npre + zeros + len + right;
    return count;
}

/* 0x493918: decimal; point marks %t's fixed point (the precision) */
static int Decimal(Out *o, int flags, int width, int prec, int sign, u64 v, int point)
{
    static const u64 pow10[19] = {
        1000000000000000000ULL, 100000000000000000ULL, 10000000000000000ULL, 1000000000000000ULL,
        100000000000000ULL, 10000000000000ULL, 1000000000000ULL, 100000000000ULL, 10000000000ULL,
        1000000000ULL, 100000000ULL, 10000000ULL, 1000000ULL, 100000ULL, 10000ULL, 1000ULL, 100ULL,
        10ULL, 1ULL };
    char buf[24];
    int n = 0, started = 0, at = 19, i;
    if (point) {
        at = 18 - prec;
        if (at < 0 || prec < 0)
            at = 19;
    }
    for (i = 0; i < 19; i++) {
        int d = 0;
        while (v >= pow10[i]) {
            v -= pow10[i];
            d++;
        }
        if (!started && d == 0 && i != at)
            continue;
        buf[n++] = (char)('0' + d);
        if (i == at)
            buf[n++] = '.';
        started = 1;
    }
    return Field(o, flags, width, prec, sign, buf, n, 10);
}

/* 0x493A28: octal from bit 63 down, the sign kept */
static int Octal(Out *o, int flags, int width, int prec, int sign, u64 v)
{
    char buf[24];
    int n = 0, started = 0, shift;
    for (shift = 63; shift >= 0; shift -= 3) {
        const int d = (int)((v >> shift) & 7);
        if (!started && d == 0)
            continue;
        buf[n++] = (char)('0' + d);
        started = 1;
    }
    return Field(o, flags, width, prec, sign, buf, n, 8);
}

/* 0x493AB0 */
static int Hex(Out *o, int flags, int width, int prec, u64 v, int upper)
{
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char buf[16];
    int n = 0, started = 0, shift;
    for (shift = 60; shift >= 0; shift -= 4) {
        const int d = (int)((v >> shift) & 15);
        if (!started && d == 0)
            continue;
        buf[n++] = digits[d];
        started = 1;
    }
    return Field(o, flags, width, prec, 0, buf, n, upper ? 0x11 : 0x10);
}

/* 0x493468 */
static int String(Out *o, int flags, int width, int prec, const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    int n = 0, pad, lead = 0, right = 0, count = 0, done = 0;
    while (s[n])
        n++;
    if (prec >= 0 && prec < n)
        n = prec;
    pad = width - n;
    if (pad < 0)
        pad = 0;
    if (flags & 1)
        right = pad;
    else
        lead = pad;
    if (Repeat(o, (flags & 4) ? '0' : ' ', lead))
        return -1;
    count += lead;
    while (done < n) {
        int len;
        const int c = NextChar(&p, &len);
        if (Emit(o, c))
            return -1;
        if (len <= 0)
            break;
        done += len;
        count += len;
    }
    if (Repeat(o, ' ', right))
        return -1;
    return count + right;
}

static int GetNumber(const unsigned char **p)
{
    int v = 0;
    while (**p >= '0' && **p <= '9')
        v = v * 10 + (*(*p)++ - '0');
    return v;
}

int game_493C70(void *ctx, PutFn put, char *dst, const char *fmt, char *args) __asm__("_func_00493C70");
int game_493C70(void *ctx, PutFn put, char *dst, const char *fmt, char *args)
{
    va_list va;
    const unsigned char *p = (const unsigned char *)fmt;
    Out o;
    int count = 0;
    va = (va_list)args;
    o.put = put;
    o.dst = &dst;
    o.ctx = ctx;
    *(int *)((char *)ctx + 0xA0) = -1;
    for (;;) {
        int len, c, r = 0;
        c = NextChar(&p, &len);
        count += len;
        if (!c)
            break;
        if (*(int *)((char *)ctx + 0x74) == 0 || c != '%') {
            if (Emit(&o, c))
                return -1;
            continue;
        }
        if (*p == '%') {
            p++;
            if (Emit(&o, '%'))
                return -1;
            continue;
        }
        {
            const unsigned char *conv = p;
            int flags = 0, width = -1, prec = -1, size = 0, sign = 0;
            u64 v = 0;
            s64 sv = 0;
            for (;; p++) {
                if (*p == '-') flags |= 1;
                else if (*p == '+') flags |= 2;
                else if (*p == '0') flags |= 4;
                else if (*p == ' ') flags |= 8;
                else if (*p == '#') flags |= 0x10;
                else break;
            }
            if (*p >= '0' && *p <= '9')
                width = GetNumber(&p);
            else if (*p == '*') {
                p++;
                width = va_arg(va, int);
            }
            if (*p == '.') {
                p++;
                if (*p >= '0' && *p <= '9')
                    prec = GetNumber(&p);
                else if (*p == '*') {
                    p++;
                    width = va_arg(va, int); /* sic */
                }
            }
            if (*p == 'h') { size = 1; p++; }
            else if (*p == 'l') { size = 2; p++; }
            else if (*p == 'L') { size = 3; p++; }
            c = *p++;
            switch (c) {
            case 'd': case 'i': case 'o': case 't': case 'u': case 'x': case 'X':
                if (size == 3) {
                    sv = va_arg(va, s64);
                    v = (u64)sv;
                } else {
                    const int a = va_arg(va, int);
                    sv = a;
                    v = size == 1 ? (u64)(a & 0xFFFF) : (u64)(u32)a;
                }
                if (sv < 0 && (c == 'd' || c == 'i' || c == 't')) {
                    v = (u64)-sv;
                    sign = '-';
                }
                if (c == 'd' || c == 'u')
                    r = Decimal(&o, flags, width, prec, sign, v, 0);
                else if (c == 't')
                    r = Decimal(&o, flags, width, prec, sign, v, 1);
                else if (c == 'i' || c == 'o')
                    r = Octal(&o, flags, width, prec, sign, v);
                else
                    r = Hex(&o, flags, width, prec, v, c == 'X');
                break;
            case 'c':
                if (Emit(&o, va_arg(va, int)))
                    return -1;
                break;
            case 's':
                r = String(&o, flags, width, prec, va_arg(va, const char *));
                break;
            case 'e': case 'f': case 'g': case 'E': case 'G':
                (void)va_arg(va, double);
                break;
            case 'n': case 'p':
                (void)va_arg(va, void *);
                break;
            default:
                p = conv; /* the rest prints as text, the percent dropped */
                break;
            }
            if (r < 0)
                return -1;
            count += r;
        }
    }
    if (dst)
        *dst = 0;
    return count;
}

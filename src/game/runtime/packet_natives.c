/* The input packet merger with no decomp source (reached only through its vtable), from the
 * R5900 disassembly. Packets are the 0xAE-byte buffers of the libstream packet code
 * (func_0055F250 builds one from blocks): a {u16 length, u16 type} header, then blocks. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

struct PacketBuffer { u16 length, type; u16 data[0x55]; };
struct PacketSource { char *vtbl; }; /* vtable pointer first in this class */

short func_0055EF50(void *words, int i);          /* word i of a word-list block */
void *func_0055F1E0(void *packet);                 /* the packet's bitset block */
unsigned char func_0055F018(void *bits, int i);    /* byte i of a bitset block */
void func_0055F250(struct PacketBuffer *dst, u32 type, const void *words, const void *bits, const void *sized);

static struct PacketBuffer Fetch(struct PacketSource *s)
{
    /* vtable slot +0x10 {short delta, short index, fn}: the source's current packet */
    const char *e = s->vtbl + 0x10;
    struct PacketBuffer (*fn)(void *) = *(struct PacketBuffer (**)(void *))(e + 4);
    return fn((char *)s + *(const short *)e);
}

static short Clamp0(int v) { return (short)(v < 0 ? 0 : v); }

/* 0x00564C10: merge the packets of two sources (self+4: a pad of type 1..5, self+8: one of type
 * 1..3) into one of type (A << 4) | B: A's words with its four analog axes also split into
 * halves (0x7F - v, v - 0x80), A's and B's button bits, and B's first three words.
 * self+0xC: A present; self+0x10: B merged. */
struct PacketBuffer game_564C10(char *self) __asm__("_func_00564C10");
struct PacketBuffer game_564C10(char *self)
{
    struct PacketBuffer a = Fetch(*(struct PacketSource **)(self + 4));
    struct PacketBuffer b = Fetch(*(struct PacketSource **)(self + 8));
    struct PacketBuffer out;
    struct { u16 x0, count; u16 w[0x1B]; } words;
    struct { u16 x0, mask; u8 nbits; u8 bytes[11]; } bits;
    const u32 ta = a.type, tb = b.type;
    int i, n;

    *(int *)(self + 0x10) = 0;
    *(int *)(self + 0xC) = ta != 0;
    words.x0 = 0;
    words.count = 0x1B;
    for (i = 0; i < 0x1B; i++)
        words.w[i] = 0;
    words.w[0] = words.w[1] = words.w[2] = words.w[3] = 0x80;
    bits.x0 = 0;
    bits.mask = 3;
    bits.nbits = 0x30;
    for (i = 0; i < 11; i++)
        bits.bytes[i] = 0;

    if (ta != 0 && ta < 6)
    {
        if (ta != 1)
        {
            u8 *blk = (u8 *)&a + 4; /* A's word block */
            n = *(u16 *)(blk + 2);
            for (i = 0; i < n; i++)
                words.w[i] = (u16)func_0055EF50(blk, i);
            for (i = 0; i < 4; i++)
            {
                const int v = (short)words.w[i];
                words.w[0x10 + 2 * i] = (u16)Clamp0(0x7F - v);
                words.w[0x11 + 2 * i] = (u16)Clamp0(v - 0x80);
            }
        }
        {
            u8 *bb = (u8 *)func_0055F1E0(&a);
            bits.mask &= *(u16 *)(bb + 2);
            n = (bb[4] + 7) >> 3;
            for (i = 0; i < n; i++)
                bits.bytes[i] = func_0055F018(bb, i);
        }
    }
    if (tb != 0 && tb < 4)
    {
        u8 *bb = (u8 *)func_0055F1E0(&b);
        u8 *blk = (u8 *)&b + 4;
        bits.mask &= *(u16 *)(bb + 2);
        n = (bb[4] + 7) >> 3;
        for (i = 0; i < n; i++)
            bits.bytes[2 + i] = func_0055F018(bb, i);
        words.w[0x18] = (u16)func_0055EF50(blk, 0);
        words.w[0x19] = (u16)func_0055EF50(blk, 1);
        words.w[0x1A] = (u16)func_0055EF50(blk, 2);
        *(int *)(self + 0x10) = 1;
    }
    func_0055F250(&out, (ta << 4) | tb, &words, &bits, 0);
    return out;
}

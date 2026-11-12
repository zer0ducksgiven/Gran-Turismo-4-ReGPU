/* compiler: ee-gcc2.96-no-strict-aliasing */
/* IPU: issue FDEC with no shift and return the top `bits` bits of the decoded data word.
   GT4 port: through the IPU accessors (src/hal/ipu.cpp), not the access trap; this runs several
   times per macroblock. */
typedef unsigned int u32;

unsigned int gt4_ipu_rd(unsigned int);
void gt4_ipu_wr(unsigned int, unsigned int);
void func_0054D5C8();

u32 func_00563198(int bits)
{
    func_0054D5C8(bits);
    gt4_ipu_wr(0x10002000, 0x40000000);
    func_0054D5C8(bits);
    return gt4_ipu_rd(0x10002000) >> (32 - bits);
}

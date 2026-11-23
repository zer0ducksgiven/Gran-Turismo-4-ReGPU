/* compiler: ee-gcc2.9-991111 */
int func_005B72A8();
void func_005B72F8();
void func_005B7B98(unsigned int);
unsigned long long func_005B8400(); /* MIPS: v0 is 64-bit (daddu a0, v0) */
void func_005B7F08(unsigned long long); /* MIPS: a0 is the full 64-bit time */

int func_005B7DF8(int gt4_a0, int gt4_a1, int gt4_a2, int gt4_a3)
{
    int s = func_005B72A8(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    unsigned int v = *(volatile unsigned int *)0x10001010;
    if (v & 0x80) {
        if (s) func_005B72F8(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
        return 1;
    }
    func_005B7B98((v & ~0xC00) | 0x80);
    func_005B7F08(func_005B8400(gt4_a0, gt4_a1, gt4_a2, gt4_a3));
    if (s) func_005B72F8(gt4_a0, gt4_a1, gt4_a2, gt4_a3);
    return 0;
}

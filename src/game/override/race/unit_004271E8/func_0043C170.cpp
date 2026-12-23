/* port: the modern controller layout (modern_pad) is saved as GT4's own first layout, which it stands in for, so that the
 * save means the same with the option off; GT4's own chosen with the option on is marked in the record's last 2 bytes,
 * which GT4 leaves 0 (func_0043B808, func_0043C200) */
extern "C" int gt4_vspec_feature(const char *) throw();
extern "C" void *func_0043C170(void *arg0, void *arg1) {
    static const signed char first[16] = { 0, 1, 16, -1, 7, 6, 4, 5, 10, 8, 2, 3, -1, 15, 17, 9 };
    static const signed char modern[16] = { 0, 1, 16, -1, 7, 6, 3, 2, 10, 8, 5, 4, -1, 15, 17, 9 };
    const signed char *src = (const signed char *)arg0 + 0x10;
    signed char *dst = (signed char *)arg1;
    for (int i = 0; i < 30; i++) dst[i] = src[i];
    dst[30] = dst[31] = 0;
    const int mark = src[30], on = gt4_vspec_feature("modern_pad");
    if (on && mark && !__builtin_memcmp(dst + 13, modern, 16)) __builtin_memcpy(dst + 13, first, 16);
    else if ((on || mark == 2) && !__builtin_memcmp(dst + 13, first, 16)) dst[30] = 2;
    return dst + 0x20;
}

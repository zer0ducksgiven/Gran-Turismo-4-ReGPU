/* port: GT4's own first controller layout in a save becomes the modern one with modern_pad on, unless the player chose it
 * with the option on; every other layout is the player's and stays (func_0043C170 is the other way) */
extern "C" int gt4_vspec_feature(const char *) throw();
extern "C" void *func_0043C200(void *arg0, const void *arg1, int gt4_p2 = 0, int gt4_p3 = 0) {
    static const signed char first[16] = { 0, 1, 16, -1, 7, 6, 4, 5, 10, 8, 2, 3, -1, 15, 17, 9 };
    static const signed char modern[16] = { 0, 1, 16, -1, 7, 6, 3, 2, 10, 8, 5, 4, -1, 15, 17, 9 };
    signed char *dst = (signed char *)arg0 + 0x10;
    const signed char *src = (const signed char *)arg1;
    const int mark = src[30];
    for (int i = 0; i < 30; i++) dst[i] = src[i];
    dst[30] = mark == 2 ? 2 : 0;
    if (mark != 2 && gt4_vspec_feature("modern_pad") && !__builtin_memcmp(dst + 13, first, 16)) {
        __builtin_memcpy(dst + 13, modern, 16);
        dst[30] = 1;
    }
    return (char *)arg1 + 0x20;
}

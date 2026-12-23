/* A light flare's lamp has a number (include/lamp_key.h): 24 bits, in the red, green and blue of its test patch, which writes alpha
 * alone. src/hal/gs.cpp reads it there (FlareScan). 0 is no lamp's. */
#include "../include/lamp_key.h"
#include "../include/spr.h"

void func_004AA1D8(float r, float g, float b, float a) __asm__("_func_004AA1D8");
static unsigned g_key;

void gt4_lamp_is(const void *owner, const void *lamp)
{
    unsigned v = (unsigned)(unsigned long)owner * 0x9E3779B1u ^ (unsigned)(unsigned long)lamp * 0x85EBCA6Bu;
    v ^= v >> 15;
    v *= 0x2C1B3C6Du;
    g_key = (v ^ v >> 13) & 0xFFFFFF;
    if (!g_key)
        g_key = 1;
}
void gt4_lamp_colour(void)
{
    char *s = (char *)spr_base();
    func_004AA1D8(1, 1, 1, 2);
    *(unsigned *)(s + 0xC20) = (*(unsigned *)(s + 0xC20) & 0xFF000000u) | g_key; /* (what follows takes one of the two) */
    *(unsigned *)(s + 0xC24) = (*(unsigned *)(s + 0xC24) & 0xFF000000u) | g_key;
    g_key = 0;
}

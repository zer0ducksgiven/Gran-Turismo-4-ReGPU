/* GT4 port: CompatibleModel slot 4 tail-calls the model's draw callback as fn(self58, a1, a2, a3): the MIPS
 * (0x005DB738) only loads a0 and leaves a1..a3 as its caller set them. The decomp passed one argument, so
 * func_001567F8 / func_00156A80 (the mCarModelPS2 draw callbacks, (self, reflection flag)) read the flag
 * from a stale stack slot: always non-zero, so the showroom car was drawn only as its mirrored reflection
 * (upside down) and the normal pass was skipped. */
typedef void (*Cb)(int, int, int, int);

void CompatibleModel__virtual_04(char *self, int a1, int a2, int a3)
{
    (*(Cb *)(self + 0x54))(*(int *)(self + 0x58), a1, a2, a3);
}
